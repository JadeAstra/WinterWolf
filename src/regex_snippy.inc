// Snippy's pattern syntax: a pattern read as Python's re module reads one, into the parser's
// nodes. Included inside class Parser (regex.cpp), whose nodes, classes and flags it fills.
//
// What a pattern means is Python's documentation of re (its syntax, its flags, its escapes).
// What the documentation leaves open is taken from what CPython 3.14 answers, kept as tests in
// tests/snippy_programs/lib/mod_re_syntax.py: which of two mistakes is reported, with which
// words, and at which index of the pattern.
//
// The reader walks the pattern a unit at a time: a unit is one character, or a backslash and
// the character after it. A backslash that ends the pattern alone is reported ("bad escape (end
// of pattern)") the moment the reader comes up to it, whatever it was doing.

    size_t at2_ = 0;            // the start of the next unit
    bool inBytes_ = false;      // a bytes pattern: its characters are bytes, ASCII's classes
    int pyFlags_ = 0;           // the flags in force where the reader is, by Python's numbers
    int behindFrom_ = -1;       // inside a look-behind: the number its first own group gets; else -1
    std::vector<std::pair<uint64_t, uint64_t>> spans_{{0, 0}};  // each finished group's width, by number
    std::vector<bool> finished_{false};                          // whether each group is closed yet
    std::vector<std::pair<uint64_t, int>> condRefs_;             // (?(n)...): each n, where it was first written

    static constexpr int kTypeFlags = kSnippyAscii | kSnippyLocale | kSnippyUnicode;

    // ---- Units ----

    size_t unitLength(size_t k) const {
        if (k >= s_.size()) return 0;
        return s_[k] == '\\' && k + 1 < s_.size() ? 2 : 1;
    }
    void moveTo(size_t k) {
        at2_ = k;
        if (k + 1 == s_.size() && s_[k] == '\\') pyError("bad escape (end of pattern)", static_cast<int>(k));
    }
    bool atEnd() const { return at2_ >= s_.size(); }
    // Whether the next unit is the plain character `c`.
    bool sees(char32_t c) const { return unitLength(at2_) == 1 && s_[at2_] == c; }
    bool takes(char32_t c) {
        if (!sees(c)) return false;
        moveTo(at2_ + 1);
        return true;
    }
    // The next unit's one character where it is a plain one in `set`, else 0.
    char32_t seesOneOf(const char32_t* set) const {
        if (unitLength(at2_) != 1) return 0;
        for (const char32_t* p = set; *p; p++)
            if (*p == s_[at2_]) return *p;
        return 0;
    }
    std::string textOf(size_t from, size_t to) const {
        std::string out;
        for (size_t k = from; k < to && k < s_.size(); k++) appendUtf8(out, static_cast<uint32_t>(s_[k]));
        return out;
    }
    static std::string textOf(const std::u32string& s) {
        std::string out;
        for (char32_t ch : s) appendUtf8(out, static_cast<uint32_t>(ch));
        return out;
    }

    // An error at index `at` (-1 for one with no place); `kind` 0 re.error, 1 OverflowError,
    // 2 ValueError; `arg` the text a WW_SNIPPY_REPR or WW_SNIPPY_ASCII in `msg` stands for.
    [[noreturn]] void pyError(const std::string& msg, int at, int kind = 0, std::u32string arg = {}) {
        SyntaxError e(msg, at, utf8_);
        e.kind = kind;
        e.arg = std::move(arg);
        throw e;
    }
    [[noreturn]] void pyError(const std::string& msg, size_t at, std::u32string arg = {}) { pyError(msg, static_cast<int>(at), 0, std::move(arg)); }

    static bool asciiDigit(char32_t c) { return c >= '0' && c <= '9'; }
    static bool octalDigit(char32_t c) { return c >= '0' && c <= '7'; }
    static int hexValue(char32_t c) {
        if (c >= '0' && c <= '9') return static_cast<int>(c - '0');
        if (c >= 'a' && c <= 'f') return static_cast<int>(c - 'a') + 10;
        if (c >= 'A' && c <= 'F') return static_cast<int>(c - 'A') + 10;
        return -1;
    }
    static bool asciiLetter(char32_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

    // The decimal number `digits` stands for, stopping at `cap` + 1 where it is larger.
    static uint64_t numberOf(const std::u32string& digits, uint64_t cap) {
        uint64_t n = 0;
        for (char32_t d : digits) {
            n = n * 10 + static_cast<uint64_t>(d - '0');
            if (n > cap) return cap + 1;
        }
        return n;
    }
    // A run of ASCII digits as Python's int() then %d writes it.
    static std::string numberText(const std::u32string& digits) {
        size_t k = 0;
        while (k + 1 < digits.size() && digits[k] == '0') k++;
        return textOf(digits.substr(k));
    }

    // ---- What the nodes are made of ----

    // The flags in force, and the parser's own flags made from them.
    void useFlags(int f) {
        pyFlags_ = f;
        uint32_t own = kSnippy | kUnixLines | (inBytes_ ? kSnippyBytes : 0);
        if (f & kSnippyIgnoreCase) own |= kCaseInsensitive;
        if (f & kSnippyMultiline) own |= kMultiline;
        if (f & kSnippyDotAll) own |= kDotAll;
        if (f & kSnippyVerbose) own |= kComments;
        flags_ = own;
    }
    // Unicode's classes and case: a str pattern with neither ASCII nor LOCALE.
    bool unicodeRules() const { return !inBytes_ && !(pyFlags_ & (kSnippyAscii | kSnippyLocale)); }

    int literal(uint32_t c) {
        Node n{Node::Char};
        n.c = c;
        if (flags_ & kCaseInsensitive) {
            if (unicodeRules()) {
                if (snippyCased(c)) {
                    n.snippyFold = true;
                    n.c = snippyForm(c);
                }
            } else if (asciiLetter(static_cast<char32_t>(c))) {
                n.asciiFold = true;
                n.c = c | 0x20;
            }
        }
        return add(n);
    }
    int anchor(Op op, int variant = 0) {
        Node n{Node::Assert};
        n.assertOp = op;
        n.unixLines = true;
        n.variant = variant;
        return add(n);
    }
    // \d, \s, \w and their capitals: a test of a character, and whether it is turned round.
    std::pair<Pred, bool> categoryOf(char32_t c) {
        const bool u = unicodeRules();
        const bool upper = c >= 'A' && c <= 'Z';
        const char32_t which = upper ? c + ('a' - 'A') : c;
        const Pred p = which == 'd' ? (u ? Pred::SnippyDecimal : Pred::AsciiDigit) : which == 's' ? (u ? Pred::SnippySpace : Pred::AsciiSpace)
                                                                                     : (u ? Pred::SnippyWord : Pred::AsciiWord);
        return {p, upper};
    }
    int classNode(ClassNode c, bool cased) {
        p_.classes.push_back(std::move(c));
        uint8_t fold = 0;
        if (flags_ & kCaseInsensitive) fold = unicodeRules() ? (cased ? 3 : 0) : 1;
        p_.classFold.push_back(fold);
        Node n{Node::Class};
        n.cls = static_cast<int>(p_.classes.size()) - 1;
        return add(n);
    }
    int backReference(int group) {
        Node n{Node::BackRef};
        n.group = group;
        if (flags_ & kCaseInsensitive) n.foldMode = unicodeRules() ? 3 : 1;
        return add(n);
    }

    // ---- Groups by number and name ----

    bool groupFinished(uint64_t g) const { return g < finished_.size() && finished_[static_cast<size_t>(g)]; }
    // Inside a look-behind, a reference must be to a group closed before the look-behind began.
    void behindRule(uint64_t g) {
        if (behindFrom_ < 0) return;
        if (!groupFinished(g)) pyError("cannot refer to an open group", at2_);
        if (g >= static_cast<uint64_t>(behindFrom_)) pyError("cannot refer to group defined in the same lookbehind subpattern", at2_);
    }
    // A group's name must be a Python identifier (ASCII alone in a bytes pattern).
    void nameRule(const std::u32string& name, size_t at) {
        bool ascii = true;
        for (char32_t c : name) ascii = ascii && c < 0x80;
        if (inBytes_ && !ascii) pyError("bad character in group name " WW_SNIPPY_ASCII, at, name);
        bool ok = !name.empty() && snippyIs(static_cast<uint32_t>(name[0]), kSnippyIdStart);
        for (size_t k = 1; ok && k < name.size(); k++) ok = snippyIs(static_cast<uint32_t>(name[k]), kSnippyIdContinue);
        if (!ok) pyError("bad character in group name " WW_SNIPPY_REPR, at, name);
    }
    // The units up to `end` (a plain character), which is passed over; `what` names the text in
    // the errors: none at all, or no `end`.
    std::u32string textUpTo(char32_t end, const char* what) {
        const size_t from = at2_;
        for (;;) {
            const size_t len = unitLength(at2_);
            if (len == 1 && s_[at2_] == end) {
                if (at2_ == from) pyError(std::string("missing ") + what, from);
                const std::u32string text = s_.substr(from, at2_ - from);
                moveTo(at2_ + 1);
                return text;
            }
            if (len == 0) {
                if (at2_ == from) pyError(std::string("missing ") + what, from);
                pyError(std::string("missing ") + static_cast<char>(end) + ", unterminated name", from);
            }
            moveTo(at2_ + len);
        }
    }

    // ---- Escapes ----

    // After \x, \u or \U: its hex digits, two, four or eight of them.
    uint32_t hexEscape(size_t slash, int digits) {
        uint64_t v = 0;
        int got = 0;
        while (got < digits && unitLength(at2_) == 1 && hexValue(s_[at2_]) >= 0) {
            v = v * 16 + static_cast<uint64_t>(hexValue(s_[at2_]));
            moveTo(at2_ + 1);
            got++;
        }
        if (got < digits) pyError("incomplete escape " + textOf(slash, at2_), slash);
        if (v > 0x10FFFF) pyError("bad escape " + textOf(slash, at2_), slash);
        return static_cast<uint32_t>(v);
    }
    // After \N: {name}, the character of that name or alias.
    uint32_t namedEscape(size_t slash) {
        if (!takes('{')) pyError("missing {", at2_);
        const std::u32string name = textUpTo('}', "character name");
        const int64_t code = name.size() > 256 ? -1 : unicode::codeNamed(textOf(name), true);
        if (code < 0) pyError("undefined character name " WW_SNIPPY_REPR, slash, name);
        return static_cast<uint32_t>(code);
    }
    // \x, \u, \U and \N, the same in a set and out of one: true where `c` began one (\u, \U and
    // \N only in a str pattern).
    bool codeEscape(size_t slash, char32_t c, uint32_t& out) {
        if (c == 'x') out = hexEscape(slash, 2);
        else if (c == 'u' && !inBytes_) out = hexEscape(slash, 4);
        else if (c == 'U' && !inBytes_) out = hexEscape(slash, 8);
        else if (c == 'N' && !inBytes_) out = namedEscape(slash);
        else return false;
        return true;
    }
    // A character by up to `more` further octal digits after `first`, at most 0o377.
    uint32_t octalEscape(size_t slash, char32_t first, int more) {
        uint32_t v = static_cast<uint32_t>(first - '0');
        for (int k = 0; k < more && unitLength(at2_) == 1 && octalDigit(s_[at2_]); k++) {
            v = v * 8 + static_cast<uint32_t>(s_[at2_] - '0');
            moveTo(at2_ + 1);
        }
        if (v > 0377) pyError("octal escape value " + textOf(slash, at2_) + " outside of range 0-0o377", slash);
        return v;
    }
    static uint32_t controlEscape(char32_t c, bool inSet) {
        switch (c) {
            case 'a': return 7;
            case 'b': return inSet ? 8 : UINT32_MAX;
            case 'f': return '\f';
            case 'n': return '\n';
            case 'r': return '\r';
            case 't': return '\t';
            case 'v': return 0x0B;
            case '\\': return '\\';
            default: return UINT32_MAX;
        }
    }

    // What a set holds: a character, or a category.
    struct SetPart {
        bool category = false;
        uint32_t c = 0;
        std::pair<Pred, bool> pred{Pred::Any, false};
    };

    // An escape inside a set, the backslash at `slash`, the reader past its unit.
    SetPart setEscape(size_t slash) {
        const char32_t c = s_[slash + 1];
        SetPart part;
        if (const uint32_t v = controlEscape(c, true); v != UINT32_MAX) {
            part.c = v;
        } else if (c == 'd' || c == 'D' || c == 's' || c == 'S' || c == 'w' || c == 'W') {
            part.category = true;
            part.pred = categoryOf(c);
        } else if (codeEscape(slash, c, part.c)) {
        } else if (octalDigit(c)) {
            part.c = octalEscape(slash, c, 2);
        } else if (asciiDigit(c) || asciiLetter(c)) {
            pyError("bad escape " + textOf(slash, slash + 2), slash);
        } else {
            part.c = static_cast<uint32_t>(c);
        }
        return part;
    }

    // \1 to \99 out of a set: a reference to a group already closed; or, three octal digits, a
    // character.
    int numberedEscape(size_t slash) {
        std::u32string digits{s_[slash + 1]};
        if (unitLength(at2_) == 1 && asciiDigit(s_[at2_])) {
            digits.push_back(s_[at2_]);
            moveTo(at2_ + 1);
            if (octalDigit(digits[0]) && octalDigit(digits[1]) && unitLength(at2_) == 1 && octalDigit(s_[at2_])) {
                moveTo(at2_ + 1);
                const uint32_t v = static_cast<uint32_t>((digits[0] - '0') * 64 + (digits[1] - '0') * 8 + (s_[at2_ - 1] - '0'));
                if (v > 0377) pyError("octal escape value " + textOf(slash, at2_) + " outside of range 0-0o377", slash);
                return literal(v);
            }
        }
        const uint64_t g = numberOf(digits, 100);
        if (g > static_cast<uint64_t>(p_.groups)) pyError("invalid group reference " + numberText(digits), slash + 1);
        if (!groupFinished(g)) pyError("cannot refer to an open group", slash);
        behindRule(g);
        return backReference(static_cast<int>(g));
    }

    // An escape out of a set, the backslash at `slash`, the reader past its unit.
    int outerEscape(size_t slash) {
        const char32_t c = s_[slash + 1];
        switch (c) {
            case 'A': return anchor(Op::Begin);
            case 'z': case 'Z': return anchor(Op::End);
            case 'b': return anchor(Op::WordBoundary, unicodeRules() ? 1 : 0);
            case 'B': return anchor(Op::NotWordBoundary, unicodeRules() ? 1 : 0);
            case 'd': case 'D': case 's': case 'S': case 'w': case 'W': {
                ClassNode cls;
                cls.preds.push_back(categoryOf(c));
                return classNode(std::move(cls), false);
            }
            default: break;
        }
        if (const uint32_t v = controlEscape(c, false); v != UINT32_MAX) return literal(v);
        uint32_t code;
        if (codeEscape(slash, c, code)) return literal(code);
        if (c == '0') return literal(octalEscape(slash, '0', 2));
        if (asciiDigit(c)) return numberedEscape(slash);
        if (asciiLetter(c)) pyError("bad escape " + textOf(slash, slash + 2), slash);
        return literal(static_cast<uint32_t>(c));
    }

    // ---- Sets ----

    // A set, its "[" at `open`, the reader past it: a class, or the one character it holds.
    int characterSet(size_t open) {
        const bool negated = takes('^');
        std::vector<SetPart> singles;
        std::vector<std::pair<uint32_t, uint32_t>> ranges;
        // Read one member's unit: the end of the pattern ends the set unfinished.
        auto member = [&](size_t& at, size_t& len) {
            at = at2_;
            len = unitLength(at);
            if (len == 0) pyError("unterminated character set", open);
        };
        for (bool firstMember = true;; firstMember = false) {
            size_t at, len;
            member(at, len);
            if (!firstMember && len == 1 && s_[at] == ']') {
                moveTo(at + 1);
                break;
            }
            moveTo(at + len);
            const SetPart low = len == 2 ? setEscape(at) : SetPart{false, static_cast<uint32_t>(s_[at]), {Pred::Any, false}};
            if (!takes('-')) {
                singles.push_back(low);
                continue;
            }
            size_t at2, len2;
            member(at2, len2);
            moveTo(at2 + len2);
            if (len2 == 1 && s_[at2] == ']') {  // "a-]": a, and the - itself
                singles.push_back(low);
                singles.push_back(SetPart{false, '-', {Pred::Any, false}});
                break;
            }
            const SetPart high = len2 == 2 ? setEscape(at2) : SetPart{false, static_cast<uint32_t>(s_[at2]), {Pred::Any, false}};
            if (low.category || high.category || high.c < low.c)
                pyError("bad character range " + textOf(at, at + len) + "-" + textOf(at2, at2 + len2), at);
            ranges.push_back({low.c, high.c});
        }
        // One character, however often written, is that character.
        if (!negated && ranges.empty()) {
            bool one = true;
            for (const SetPart& s : singles) one = one && !s.category && s.c == singles[0].c;
            if (one) return literal(singles[0].c);
        }
        ClassNode cls;
        cls.negated = negated;
        bool cased = false;
        for (const SetPart& s : singles) {
            if (s.category) {
                cls.preds.push_back(s.pred);
            } else {
                cls.ranges.push_back({s.c, s.c});
                cased = cased || snippyCased(s.c);
            }
        }
        const bool caseMatters = (flags_ & kCaseInsensitive) && unicodeRules();
        for (const auto& r : ranges) {
            cls.ranges.push_back(r);
            if (cased || !caseMatters) continue;
            if (r.second - r.first < 0x400) {
                for (uint32_t x = r.first; x <= r.second && !cased; x++) cased = snippyCased(x);
            } else {
                for (const auto& e : snippyCases().groups) cased = cased || (e[1] >= r.first && e[1] <= r.second);
            }
        }
        return classNode(std::move(cls), cased);
    }

    // ---- Repeats ----

    // After *, +, ? or {...}: makes the last item a repeat of it, `open` where the repeat began.
    void repeatLast(std::vector<int>& items, size_t open, int64_t least, int64_t most) {
        if (items.empty() || nodes_[static_cast<size_t>(items.back())].kind == Node::Assert) pyError("nothing to repeat", open);
        if (nodes_[static_cast<size_t>(items.back())].kind == Node::Repeat) pyError("multiple repeat", open);
        Node rep{Node::Repeat};
        rep.kids = {items.back()};
        // Past what the engine counts the pattern is too large to compile in any case.
        rep.min = static_cast<int>(std::min<int64_t>(least, INT32_MAX));
        rep.max = most < 0 ? -1 : static_cast<int>(std::min<int64_t>(most, INT32_MAX));
        if (takes('?')) rep.greed = Node::Lazy;
        else if (takes('+')) rep.greed = Node::Possessive;
        items.back() = add(rep);
    }

    // After "{" (at `open`): {m}, {m,}, {,n} or {m,n} as a repeat, true; false, the reader back
    // after the "{", where what follows is not one ("{" then stands for itself).
    bool counted(std::vector<int>& items, size_t open) {
        std::u32string low, high;
        while (unitLength(at2_) == 1 && asciiDigit(s_[at2_])) {
            low.push_back(s_[at2_]);
            moveTo(at2_ + 1);
        }
        const bool comma = takes(',');
        if (comma) {
            while (unitLength(at2_) == 1 && asciiDigit(s_[at2_])) {
                high.push_back(s_[at2_]);
                moveTo(at2_ + 1);
            }
        }
        if (!takes('}')) {
            moveTo(open + 1);
            return false;
        }
        constexpr uint64_t kLimit = 4294967295u;  // a count must be below it
        int64_t least = 0, most = -1;
        if (!low.empty()) {
            const uint64_t v = numberOf(low, kLimit);
            if (v >= kLimit) pyError("the repetition number is too large", -1, 1);
            least = static_cast<int64_t>(v);
        }
        const std::u32string& top = comma ? high : low;
        if (!top.empty()) {
            const uint64_t v = numberOf(top, kLimit);
            if (v >= kLimit) pyError("the repetition number is too large", -1, 1);
            most = static_cast<int64_t>(v);
            if (most < least) pyError("min repeat greater than max repeat", open + 1);
        }
        repeatLast(items, open, least, most);
        return true;
    }

    // ---- Groups ----

    // After "(?" and a flag letter or "-": the flags turned on and off, the reader past the ")"
    // or ":" that ends them; true for ")", the pattern's own flags.
    bool inlineFlags(int& on, int& off) {
        auto flagAt = [&]() -> int {
            if (unitLength(at2_) != 1) return 0;
            switch (s_[at2_]) {
                case 'i': return kSnippyIgnoreCase;
                case 'L': return kSnippyLocale;
                case 'm': return kSnippyMultiline;
                case 's': return kSnippyDotAll;
                case 'x': return kSnippyVerbose;
                case 'a': return kSnippyAscii;
                case 'u': return kSnippyUnicode;
                default: return 0;
            }
        };
        auto letterAt = [&]() { return unitLength(at2_) == 1 && snippyIs(static_cast<uint32_t>(s_[at2_]), kSnippyAlpha); };
        on = off = 0;
        if (!sees('-')) {
            for (;;) {
                const int f = flagAt();
                moveTo(at2_ + 1);
                if (f == kSnippyLocale && !inBytes_) pyError("bad inline flags: cannot use 'L' flag with a str pattern", at2_);
                if (f == kSnippyUnicode && inBytes_) pyError("bad inline flags: cannot use 'u' flag with a bytes pattern", at2_);
                on |= f;
                if ((f & kTypeFlags) && (on & kTypeFlags) != f) pyError("bad inline flags: flags 'a', 'u' and 'L' are incompatible", at2_);
                if (atEnd()) pyError("missing -, : or )", at2_);
                if (sees(')') || sees('-') || sees(':')) break;
                if (!flagAt()) pyError(letterAt() ? "unknown flag" : "missing -, : or )", at2_);
            }
            if (takes(')')) return true;
        }
        if (takes('-')) {
            if (atEnd()) pyError("missing flag", at2_);
            if (!flagAt()) pyError(letterAt() ? "unknown flag" : "missing flag", at2_);
            for (;;) {
                const int f = flagAt();
                moveTo(at2_ + 1);
                if (f & kTypeFlags) pyError("bad inline flags: cannot turn off flags 'a', 'u' and 'L'", at2_);
                off |= f;
                if (atEnd()) pyError("missing :", at2_);
                if (sees(':')) break;
                if (!flagAt()) pyError(letterAt() ? "unknown flag" : "missing :", at2_);
            }
        }
        moveTo(at2_ + 1);  // the ":"
        if (on & off) pyError("bad inline flags: flag turned on and off", at2_ - 1);
        return false;
    }

    // The ")" that closes what began at `open`.
    void closes(size_t open, const char* what = "missing ), unterminated subpattern") {
        if (!takes(')')) pyError(what, open);
    }

    // The width a node matches: its fewest and most characters (UINT64_MAX for no end), as Python's
    // look-behinds need them.
    std::pair<uint64_t, uint64_t> widthOf(int i) const {
        constexpr uint64_t kAll = UINT64_MAX;
        auto sum = [](uint64_t a, uint64_t b) { return a > kAll - b ? kAll : a + b; };
        auto product = [](uint64_t a, uint64_t b) { return a == 0 || b == 0 ? 0 : a > kAll / b ? kAll : a * b; };
        if (i < 0) return {0, 0};
        const Node& n = nodes_[static_cast<size_t>(i)];
        switch (n.kind) {
            case Node::Char: case Node::Class: case Node::Dot: return {1, 1};
            case Node::Empty: case Node::Assert: case Node::Look: return {0, 0};
            case Node::BackRef: return spans_[static_cast<size_t>(n.group)];
            case Node::Group: case Node::Atomic: return widthOf(n.kids[0]);
            case Node::Concat: {
                std::pair<uint64_t, uint64_t> w{0, 0};
                for (int k : n.kids) {
                    const auto [lo, hi] = widthOf(k);
                    w = {sum(w.first, lo), sum(w.second, hi)};
                }
                return w;
            }
            case Node::Alt: {
                std::pair<uint64_t, uint64_t> w{kAll, 0};
                for (int k : n.kids) {
                    const auto [lo, hi] = widthOf(k);
                    w = {std::min(w.first, lo), std::max(w.second, hi)};
                }
                return w;
            }
            case Node::Repeat: {
                const auto [lo, hi] = widthOf(n.kids[0]);
                // With no most, any width but none at all has no end.
                return {product(lo, static_cast<uint64_t>(n.min)), n.max < 0 ? (hi == 0 ? 0 : kAll) : product(hi, static_cast<uint64_t>(n.max))};
            }
            case Node::Cond: {
                const auto yes = widthOf(n.kids[0]);
                if (n.kids[1] < 0) return {0, yes.second};
                const auto no = widthOf(n.kids[1]);
                return {std::min(yes.first, no.first), std::max(yes.second, no.second)};
            }
        }
        return {0, 0};
    }

    // After "(" (at `open`): the group's node; -1 for nothing ((?#...)); -2 for the pattern's own
    // flags ((?i) at its start). `startOfPattern`: nothing yet read in the pattern's first
    // branch.
    int group(size_t open, bool verbose, bool startOfPattern) {
        int number = -1;  // a capturing group's
        bool atomic = false;
        std::u32string name;
        size_t nameAt = 0;
        int on = 0, off = 0;
        if (takes('?')) {
            const size_t question = open + 1;
            const size_t len = unitLength(at2_);
            if (len == 0) pyError("unexpected end of pattern", at2_);
            const size_t what = at2_;
            const char32_t kind = len == 1 ? s_[what] : 0;
            moveTo(what + len);
            switch (kind) {
                case ':': break;
                case '>': atomic = true; break;
                case '#':
                    for (;;) {
                        const size_t l = unitLength(at2_);
                        if (l == 0) pyError("missing ), unterminated comment", open);
                        const bool end = l == 1 && s_[at2_] == ')';
                        moveTo(at2_ + l);
                        if (end) return -1;
                    }
                case 'P': {
                    const size_t len2 = unitLength(at2_);
                    if (len2 == 0) pyError("unexpected end of pattern", at2_);
                    if (takes('<')) {
                        nameAt = at2_;
                        name = textUpTo('>', "group name");
                        nameRule(name, nameAt);
                        number = 0;  // numbered below
                        break;
                    }
                    if (takes('=')) {
                        const size_t at = at2_;
                        const std::u32string ref = textUpTo(')', "group name");
                        nameRule(ref, at);
                        const auto found = p_.names.find(textOf(ref));
                        if (found == p_.names.end()) pyError("unknown group name " WW_SNIPPY_REPR, at, ref);
                        if (!groupFinished(static_cast<uint64_t>(found->second))) pyError("cannot refer to an open group", at);
                        behindRule(static_cast<uint64_t>(found->second));
                        return backReference(found->second);
                    }
                    pyError("unknown extension ?P" + textOf(at2_, at2_ + len2), question);
                }
                case '=': case '!': case '<': return lookAround(open, question, kind, verbose);
                case '(': return conditional(open, verbose);
                default:
                    if (kind && std::u32string_view(U"iLmsxau-").find(kind) != std::u32string_view::npos) {
                        moveTo(what);
                        if (inlineFlags(on, off)) {
                            if (!startOfPattern) pyError("global flags not at the start of the expression", open);
                            useFlags(pyFlags_ | on);
                            return -2;
                        }
                        break;
                    }
                    pyError("unknown extension ?" + textOf(what, what + len), question);
            }
        } else {
            number = 0;
        }
        if (number == 0) {
            number = p_.groups + 1;
            if (!name.empty()) {
                const std::string key = textOf(name);
                if (const auto had = p_.names.find(key); had != p_.names.end())
                    pyError("redefinition of group name " WW_SNIPPY_REPR " as group " + std::to_string(number) + "; was group " + std::to_string(had->second), nameAt,
                            name);
                p_.names[key] = number;
            }
            p_.groups = number;
            spans_.push_back({0, 0});
            finished_.push_back(false);
        }
        const int outside = pyFlags_;
        int inside = outside;
        if (on & kTypeFlags) inside &= ~kTypeFlags;
        useFlags((inside | on) & ~off);
        const bool verboseInside = (verbose || (on & kSnippyVerbose)) && !(off & kSnippyVerbose);
        const int body = branches(verboseInside, false);
        closes(open);
        useFlags(outside);
        if (number > 0) {
            spans_[static_cast<size_t>(number)] = widthOf(body);
            finished_[static_cast<size_t>(number)] = true;
        }
        Node g{atomic ? Node::Atomic : Node::Group};
        g.group = number;
        g.kids = {body};
        return add(g);
    }

    // (?=...), (?!...), (?<=...) and (?<!...), after "(?" and `kind`.
    int lookAround(size_t open, size_t question, char32_t kind, bool verbose) {
        bool behind = false;
        if (kind == '<') {
            const size_t len = unitLength(at2_);
            if (len == 0) pyError("unexpected end of pattern", at2_);
            const char32_t c = len == 1 ? s_[at2_] : 0;
            if (c != '=' && c != '!') pyError("unknown extension ?<" + textOf(at2_, at2_ + len), question);
            moveTo(at2_ + 1);
            kind = c;
            behind = true;
        }
        const bool outermost = behind && behindFrom_ < 0;
        if (outermost) behindFrom_ = p_.groups + 1;
        const int body = branches(verbose, false);
        if (outermost) behindFrom_ = -1;
        closes(open);
        Node look{Node::Look};
        look.kids = {body};
        look.negative = kind == '!';
        look.behind = behind;
        return add(look);
    }

    // (?(group)yes|no), after "(?(".
    int conditional(size_t open, bool verbose) {
        const size_t at = at2_;
        const std::u32string ref = textUpTo(')', "group name");
        bool number = true;
        for (char32_t c : ref) number = number && asciiDigit(c);
        uint64_t g;
        if (number) {
            constexpr uint64_t kGroupsLimit = 1073741823;  // a group's number must be below it
            g = numberOf(ref, kGroupsLimit);
            if (g == 0) pyError("bad group number", at);
            if (g >= kGroupsLimit) pyError("invalid group reference " + numberText(ref), at);
            bool seen = false;
            for (const auto& r : condRefs_) seen = seen || r.first == g;
            if (!seen) condRefs_.push_back({g, static_cast<int>(at)});
        } else {
            nameRule(ref, at);
            const auto found = p_.names.find(textOf(ref));
            if (found == p_.names.end()) pyError("unknown group name " WW_SNIPPY_REPR, at, ref);
            g = static_cast<uint64_t>(found->second);
        }
        behindRule(g);
        const int yes = sequence(verbose, false);
        int no = -1;
        if (takes('|')) {
            no = sequence(verbose, false);
            if (sees('|')) pyError("conditional backref with more than two branches", at2_);
        }
        closes(open);
        Node c{Node::Cond};
        c.group = static_cast<int>(g);
        c.kids = {yes, no};
        return add(c);
    }

    // ---- Branches ----

    // Branches split by "|", to the end of the pattern or a ")". At the top (`top`) a branch is
    // verbose by the pattern's own flags as they stand when it begins.
    int branches(bool verbose, bool top) {
        const Nest nest(*this, at2_);
        std::vector<int> alternatives;
        do {
            if (top) verbose = (pyFlags_ & kSnippyVerbose) != 0;
            alternatives.push_back(sequence(verbose, top && alternatives.empty()));
        } while (takes('|'));
        if (alternatives.size() == 1) return alternatives[0];
        Node alt{Node::Alt};
        alt.kids = std::move(alternatives);
        return add(alt);
    }

    // The items of one branch. `firstBranch`: the pattern's first, where its own flags may stand
    // before anything else.
    int sequence(bool verbose, bool firstBranch) {
        std::vector<int> items;
        for (;;) {
            const size_t at = at2_;
            const size_t len = unitLength(at);
            if (len == 0) break;
            if (len == 2) {
                moveTo(at + 2);
                items.push_back(outerEscape(at));
                continue;
            }
            const char32_t c = s_[at];
            if (c == '|' || c == ')') break;
            moveTo(at + 1);
            if (verbose && (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == '\f')) continue;
            if (verbose && c == '#') {
                // To the end of the line (a "\" and a line end within it do not end it).
                for (;;) {
                    const size_t l = unitLength(at2_);
                    if (l == 0) break;
                    const bool lineEnd = l == 1 && s_[at2_] == '\n';
                    moveTo(at2_ + l);
                    if (lineEnd) break;
                }
                continue;
            }
            switch (c) {
                case '[': items.push_back(characterSet(at)); break;
                case '*': repeatLast(items, at, 0, -1); break;
                case '+': repeatLast(items, at, 1, -1); break;
                case '?': repeatLast(items, at, 0, 1); break;
                case '{':
                    if (sees('}') || !counted(items, at)) items.push_back(literal('{'));
                    break;
                case '.': {
                    Node n{Node::Dot};
                    n.dotAll = (flags_ & kDotAll) != 0;
                    n.unixLines = true;
                    items.push_back(add(n));
                    break;
                }
                case '^': items.push_back(anchor((flags_ & kMultiline) ? Op::LineStart : Op::Begin, 1)); break;
                case '$': items.push_back(anchor((flags_ & kMultiline) ? Op::LineEnd : Op::EndFinal)); break;
                case '(': {
                    const int g = group(at, verbose, firstBranch && items.empty());
                    if (g == -2) verbose = (pyFlags_ & kSnippyVerbose) != 0;
                    else if (g >= 0) items.push_back(g);
                    break;
                }
                default: items.push_back(literal(static_cast<uint32_t>(c))); break;
            }
        }
        Node seq{Node::Concat};
        seq.kids = std::move(items);
        return add(seq);
    }

    // ---- The whole pattern ----

    // Every look-behind of one width, as Python's compiler asks, the first in the pattern's order
    // that is not reported.
    void behindWidths(int i) {
        if (i < 0) return;
        if (nodes_[static_cast<size_t>(i)].kind == Node::Look && nodes_[static_cast<size_t>(i)].behind) {
            const auto [lo, hi] = widthOf(nodes_[static_cast<size_t>(i)].kids[0]);
            if (lo > 0xFFFFFFFFu) pyError("looks too much behind", -1);
            if (lo != hi) pyError("look-behind requires fixed-width pattern", -1);
            nodes_[static_cast<size_t>(i)].behindWidth = static_cast<int64_t>(lo);
        }
        const std::vector<int> kids = nodes_[static_cast<size_t>(i)].kids;
        for (int k : kids) behindWidths(k);
    }

    int snippyParseAll() {
        inBytes_ = (flags_ & kSnippyBytes) != 0;
        useFlags(static_cast<int>(flags_ >> kSnippyFlagsShift));
        moveTo(0);
        const int root = branches(false, true);
        // The flags of the whole: one of str's kinds (Unicode where none is named), at most one of
        // bytes'.
        int f = pyFlags_;
        if (!inBytes_) {
            if (f & kSnippyLocale) pyError("cannot use LOCALE flag with a str pattern", -1, 2);
            if (!(f & kSnippyAscii)) f |= kSnippyUnicode;
            else if (f & kSnippyUnicode) pyError("ASCII and UNICODE flags are incompatible", -1, 2);
        } else {
            if (f & kSnippyUnicode) pyError("cannot use UNICODE flag with a bytes pattern", -1, 2);
            if ((f & kSnippyLocale) && (f & kSnippyAscii)) pyError("ASCII and LOCALE flags are incompatible", -1, 2);
        }
        if (!atEnd()) pyError("unbalanced parenthesis", at2_);
        for (const auto& [g, at] : condRefs_)
            if (g > static_cast<uint64_t>(p_.groups)) pyError("invalid group reference " + std::to_string(g), at);
        behindWidths(root);
        p_.snippy = true;
        p_.snippyFlags = f;
        p_.lastSlot = 2 * (p_.groups + 1);
        return root;
    }
