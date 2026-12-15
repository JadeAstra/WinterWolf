// ECMAScript's pattern syntax (Lykos's RegExp): a pattern read as ECMA-262 reads one (22.2.1),
// with Annex B.1.2's additions where neither u nor v is given, into the parser's nodes. Included
// inside class Parser (regex.cpp), whose nodes, classes and flags it fills.
//
// The pattern comes as code points with a surrogate as its own value (U+D800 to U+DFFF), and,
// without u or v, a character past U+FFFF as its two surrogates: what ECMAScript reads a pattern
// as. A surrogate in the nodes is kept as a string keeps a lone one (kKeptSurrogateBase in
// value.h, U+10F800 on), and the text is matched in the same form: without u or v each character
// past U+FFFF as its two surrogates, so that a position is a UTF-16 one (regex_api.cpp's
// findEcma does that). The words of each error are V8's.

    static constexpr uint32_t kKeptBase = 0x10F800;  // value.h's kKeptSurrogateBase

    int eGroups_ = 0;                 // capturing groups in the whole pattern
    bool eNamed_ = false;             // whether it has a named group anywhere
    std::vector<std::string> eLive_;  // names a new group may not take: those of groups that could take part with it

    bool eU() const { return (flags_ & kEcmaUnicode) != 0; }
    bool eV() const { return (flags_ & kEcmaSets) != 0; }
    int eFoldMode() const { return (flags_ & kCaseInsensitive) == 0 ? 0 : eU() ? 5 : 4; }
    [[noreturn]] void eFail(const char* what) { fail(what, static_cast<int>(at_)); }

    static uint32_t eKept(uint32_t c) { return c >= 0xD800 && c <= 0xDFFF ? c - 0xD800 + kKeptBase : c; }
    static bool eDigit(char32_t c) { return c >= '0' && c <= '9'; }
    static int eHex(char32_t c) {
        if (c >= '0' && c <= '9') return static_cast<int>(c - '0');
        if (c >= 'a' && c <= 'f') return static_cast<int>(c - 'a' + 10);
        if (c >= 'A' && c <= 'F') return static_cast<int>(c - 'A' + 10);
        return -1;
    }
    static bool eLetter(char32_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
    static bool eSyntaxChar(char32_t c) { return c != 0 && std::strchr("^$\\.*+?()[]{}|", static_cast<int>(c)) != nullptr; }

    // A range of characters, a surrogate's part as the kept ones.
    static void eRange(std::vector<std::pair<uint32_t, uint32_t>>& out, uint32_t lo, uint32_t hi) {
        if (hi < 0xD800 || lo > 0xDFFF) {
            out.push_back({lo, hi});
            return;
        }
        if (lo < 0xD800) out.push_back({lo, 0xD7FF});
        out.push_back({eKept(std::max<uint32_t>(lo, 0xD800)), eKept(std::min<uint32_t>(hi, 0xDFFF))});
        if (hi > 0xDFFF) out.push_back({0xE000, hi});
    }

    // ---- The pattern as a whole ----

    // The groups and whether any is named, known before reading: \5 is a back reference only
    // where the pattern has five groups, and \k one only where it has a named group.
    void eScan() {
        int classDepth = 0;
        for (size_t k = 0; k < s_.size(); k++) {
            const char32_t c = s_[k];
            if (c == '\\') {
                k++;
            } else if (classDepth > 0) {
                if (c == ']') classDepth--;
                else if (c == '[' && eV()) classDepth++;
            } else if (c == '[') {
                classDepth = 1;
            } else if (c == '(') {
                if (k + 1 < s_.size() && s_[k + 1] == '?') {
                    if (k + 3 < s_.size() && s_[k + 2] == '<' && s_[k + 3] != '=' && s_[k + 3] != '!') {
                        eGroups_++;
                        eNamed_ = true;
                    }
                } else {
                    eGroups_++;
                }
            }
        }
    }

    int ecmaParseAll() {
        eScan();
        const int root = eDisjunction();
        if (more()) eFail("Unmatched ')'");  // the one thing that ends a disjunction early
        for (Node& n : nodes_) {
            if (n.kind != Node::BackRef || n.groupName.empty()) continue;
            std::vector<int> found;
            for (const auto& [name, index] : p_.ecmaNames)
                if (name == n.groupName) found.push_back(index);
            if (found.empty()) fail("Invalid named capture referenced", n.nameAt);
            if (found.size() == 1) {
                n.group = found[0];
            } else {
                n.refSet = static_cast<int>(p_.refSets.size());
                p_.refSets.push_back(found);
                n.group = found[0];
            }
        }
        return root;
    }

    int eDisjunction() {
        const size_t mark = eLive_.size();
        std::vector<std::string> named;  // the names of every alternative, live together after it
        std::vector<int> branches;
        for (;;) {
            branches.push_back(eAlternative());
            named.insert(named.end(), eLive_.begin() + static_cast<std::ptrdiff_t>(mark), eLive_.end());
            eLive_.resize(mark);
            if (!more() || peek() != '|') break;
            at_++;
        }
        eLive_.insert(eLive_.end(), named.begin(), named.end());
        if (branches.size() == 1) return branches[0];
        Node alt{Node::Alt};
        alt.kids = std::move(branches);
        return add(alt);
    }

    int eAlternative() {
        Node seq{Node::Concat};
        while (more() && peek() != '|' && peek() != ')') seq.kids.push_back(eTerm());
        if (seq.kids.size() == 1) return seq.kids[0];
        return add(seq);
    }

    // {n}, {n,} or {n,m} from the {: true and the numbers, or false (and where it was) where
    // what follows is not one. A number past 2^31 - 1 is taken as that, as V8 takes it.
    bool eBraces(int64_t& min, int64_t& max) {
        const size_t back = at_;
        auto number = [&](int64_t& out) {
            if (!more() || !eDigit(peek())) return false;
            out = 0;
            while (more() && eDigit(peek())) {
                out = std::min<int64_t>(out * 10 + static_cast<int64_t>(peek() - '0'), INT32_MAX);
                at_++;
            }
            return true;
        };
        at_++;
        if (!number(min)) {
            at_ = back;
            return false;
        }
        max = min;
        if (more() && peek() == ',') {
            at_++;
            if (!number(max)) max = -1;
        }
        if (!more() || peek() != '}') {
            at_ = back;
            return false;
        }
        at_++;
        return true;
    }

    bool lookQuantifier_ = false;  // the atom just read is a look-around that may not be repeated

    int eTerm() {
        const int groupsBefore = p_.groups;
        bool quantifiable = true;
        lookQuantifier_ = false;
        const int atom = eAtom(quantifiable);
        if (!more()) return atom;
        int64_t min, max;
        const char32_t ch = peek();
        if (ch == '*') {
            min = 0, max = -1, at_++;
        } else if (ch == '+') {
            min = 1, max = -1, at_++;
        } else if (ch == '?') {
            min = 0, max = 1, at_++;
        } else if (ch == '{') {
            if (!eBraces(min, max)) {
                // (V8's words: after an assertion, a lone bracket.)
                if (eU()) eFail(quantifiable || lookQuantifier_ ? "Incomplete quantifier" : "Lone quantifier brackets");
                return atom;  // Annex B: a { that starts no quantifier is itself
            }
            if (max >= 0 && max < min) eFail("numbers out of order in {} quantifier");
        } else {
            return atom;
        }
        if (!quantifiable) eFail("Nothing to repeat");
        if (lookQuantifier_) eFail("Invalid quantifier");
        Node rep{Node::Repeat};
        rep.kids = {atom};
        rep.min = static_cast<int>(std::min<int64_t>(min, INT32_MAX));
        rep.max = max < 0 ? -1 : static_cast<int>(std::min<int64_t>(max, INT32_MAX));
        rep.ecma = true;
        rep.capFrom = groupsBefore + 1;
        rep.capTo = p_.groups;
        if (more() && peek() == '?') {
            rep.greed = Node::Lazy;
            at_++;
        }
        return add(rep);
    }

    // ---- Atoms ----

    int eChar(uint32_t c) {
        Node n{Node::Char};
        c = eKept(c);
        const int mode = eFoldMode();
        if (mode != 0 && ecmaCaseOthers(mode, c)) {
            n.ecmaFold = mode;
            n.c = ecmaCanon(mode, c);
        } else {
            n.c = c;
        }
        return add(n);
    }

    int eClassNode(ClassNode c, bool caseless = true) {
        p_.classes.push_back(std::move(c));
        p_.classFold.push_back(static_cast<uint8_t>(caseless ? eFoldMode() : 0));
        Node n{Node::Class};
        n.cls = static_cast<int>(p_.classes.size()) - 1;
        return add(n);
    }

    int eAssert(Op op, int variant = 0) {
        Node n{Node::Assert};
        n.assertOp = op;
        n.variant = variant;
        return add(n);
    }

    int eAtom(bool& quantifiable) {
        const char32_t ch = s_[at_++];
        switch (ch) {
            case '^':
                quantifiable = false;
                return (flags_ & kMultiline) ? eAssert(Op::LineStart, 2) : eAssert(Op::Begin);
            case '$':
                quantifiable = false;
                return (flags_ & kMultiline) ? eAssert(Op::LineEnd, 2) : eAssert(Op::End);
            case '\\':
                return eAtomEscape(quantifiable);
            case '(':
                return eGroup(quantifiable);
            case '.': {
                if (flags_ & kDotAll) {
                    Node n{Node::Dot};
                    n.dotAll = true;
                    return add(n);
                }
                ClassNode c;
                c.negated = true;
                c.ranges = {{'\n', '\n'}, {'\r', '\r'}, {0x2028, 0x2029}};
                return eClassNode(std::move(c), false);
            }
            case '[':
                return eV() ? eSetClassAtom() : eClass();
            case '*':
            case '+':
            case '?':
                at_--;
                eFail("Nothing to repeat");
            case '{': {
                at_--;
                int64_t min, max;
                if (eBraces(min, max)) eFail("Nothing to repeat");
                if (eU()) eFail("Lone quantifier brackets");
                at_++;
                return eChar('{');
            }
            case '}':
            case ']':
                if (eU()) {
                    at_--;
                    eFail("Lone quantifier brackets");
                }
                return eChar(static_cast<uint32_t>(ch));
            default:
                return eChar(static_cast<uint32_t>(ch));
        }
    }

    // A group's name, after its <: RegExpIdentifierName, up to and past the >.
    std::string eGroupName() {
        std::string name;
        bool first = true;
        for (;;) {
            if (!more()) eFail("Invalid capture group name");
            uint32_t c = static_cast<uint32_t>(s_[at_++]);
            if (c == '>' && !first) break;
            if (c == '\\') {
                if (!more() || s_[at_] != 'u') eFail("Invalid capture group name");
                at_++;
                if (!eUnicodeEscape(c, true)) eFail("Invalid Unicode escape");
            } else if (c >= 0xD800 && c <= 0xDBFF && more() && s_[at_] >= 0xDC00 && s_[at_] <= 0xDFFF) {
                c = 0x10000 + ((c - 0xD800) << 10) + (static_cast<uint32_t>(s_[at_++]) - 0xDC00);
            }
            const bool ok = first ? (c == '$' || c == '_' || unicode::isIdStart(c))
                                  : (c == '$' || c == 0x200C || c == 0x200D || unicode::isIdContinue(c));
            if (!ok) eFail("Invalid capture group name");
            appendUtf8(name, c);
            first = false;
        }
        return name;
    }

    // After "(".
    int eGroup(bool& quantifiable) {
        const Nest nest(*this, at_ - 1);
        int index = -1;
        Node::Kind kind = Node::Group;
        bool negative = false, behind = false, noRepeat = false;
        const uint32_t saved = flags_;
        if (more() && peek() == '?') {
            at_++;
            if (!more()) eFail("Invalid group");
            const char32_t ch = s_[at_++];
            if (ch == ':') {
                // (?:...)
            } else if (ch == '=' || ch == '!') {
                kind = Node::Look;
                negative = ch == '!';
                noRepeat = eU();  // Annex B: a look-ahead may be repeated, without u or v
            } else if (ch == '<' && more() && (peek() == '=' || peek() == '!')) {
                kind = Node::Look;
                behind = true;
                negative = s_[at_++] == '!';
                noRepeat = true;
            } else if (ch == '<') {
                const std::string name = eGroupName();
                for (const std::string& live : eLive_)
                    if (live == name) eFail("Duplicate capture group name");
                eLive_.push_back(name);
                index = ++p_.groups;
                p_.ecmaNames.push_back({name, index});
            } else {
                // Modifiers: (?ims-ims:...), each flag once, not both on and off.
                at_--;
                uint32_t on = 0, off = 0;
                bool dash = false;
                for (;;) {
                    if (!more()) eFail("Invalid group");
                    const char32_t f = s_[at_++];
                    if (f == ':') break;
                    if (f == '-') {
                        if (dash) eFail("Multiple dashes in flag group");
                        dash = true;
                        continue;
                    }
                    const uint32_t bit = f == 'i' ? kCaseInsensitive : f == 'm' ? kMultiline : f == 's' ? kDotAll : 0;
                    if (bit == 0) eFail("Invalid group");
                    if ((on | off) & bit) eFail("Repeated flag in flag group");
                    (dash ? off : on) |= bit;
                }
                if (dash && on == 0 && off == 0) eFail("Invalid flag group");
                flags_ = (flags_ | on) & ~off;
            }
        } else {
            index = ++p_.groups;
        }
        const int body = eDisjunction();
        if (!more() || peek() != ')') eFail("Unterminated group");
        at_++;
        flags_ = saved;
        Node g{kind};
        g.group = index;
        g.kids = {body};
        g.negative = negative;
        g.behind = behind;
        g.ecma = true;
        lookQuantifier_ = noRepeat;
        return add(g);
    }

    // After "\u": a code point, true; false (and where it was) where none is written. With u or
    // v (or `always`, in a group's name), \u{...} and a pair of surrogates as two escapes are one.
    bool eUnicodeEscape(uint32_t& out, bool always = false) {
        const size_t back = at_;
        const bool full = eU() || always;
        if (full && more() && peek() == '{') {
            at_++;
            uint32_t n = 0;
            size_t digits = 0;
            while (more() && eHex(peek()) >= 0) {
                n = n * 16 + static_cast<uint32_t>(eHex(s_[at_++]));
                if (n > 0x10FFFF) {
                    at_ = back;
                    return false;
                }
                digits++;
            }
            if (digits == 0 || !more() || peek() != '}') {
                at_ = back;
                return false;
            }
            at_++;
            out = n;
            return true;
        }
        auto four = [&](uint32_t& v) {
            if (at_ + 4 > s_.size()) return false;
            v = 0;
            for (int k = 0; k < 4; k++) {
                const int d = eHex(s_[at_ + static_cast<size_t>(k)]);
                if (d < 0) return false;
                v = v * 16 + static_cast<uint32_t>(d);
            }
            at_ += 4;
            return true;
        };
        uint32_t lead;
        if (!four(lead)) {
            at_ = back;
            return false;
        }
        out = lead;
        if (full && lead >= 0xD800 && lead <= 0xDBFF && at_ + 1 < s_.size() && s_[at_] == '\\' && s_[at_ + 1] == 'u') {
            const size_t mid = at_;
            at_ += 2;
            uint32_t trail;
            if (four(trail) && trail >= 0xDC00 && trail <= 0xDFFF) out = 0x10000 + ((lead - 0xD800) << 10) + (trail - 0xDC00);
            else at_ = mid;
        }
        return true;
    }

    // Annex B's octal escape, its first digit at at_ - 1: up to three digits, at most \377.
    uint32_t eOctal() {
        uint32_t n = static_cast<uint32_t>(s_[at_ - 1] - '0');
        for (int k = 0; k < 2 && more() && peek() >= '0' && peek() <= '7'; k++) {
            const uint32_t longer = n * 8 + static_cast<uint32_t>(peek() - '0');
            if (longer > 0377) break;
            n = longer;
            at_++;
        }
        return n;
    }

    // The character a CharacterEscape (or Annex B's identity escape) stands for, `c` the one
    // after the backslash, already read. In a class, `inClass`: Annex B's \c with a digit or _.
    uint32_t eCharEscape(char32_t c, bool inClass) {
        switch (c) {
            case 'f': return '\f';
            case 'n': return '\n';
            case 'r': return '\r';
            case 't': return '\t';
            case 'v': return 0x0B;
            case 'c':
                if (more() && (eLetter(peek()) || (inClass && !eU() && (eDigit(peek()) || peek() == '_'))))
                    return static_cast<uint32_t>(s_[at_++]) % 32;
                if (eU()) eFail("Invalid Unicode escape");
                at_--;  // Annex B: the backslash is itself, and the c is read next
                return '\\';
            case 'x':
                if (at_ + 2 <= s_.size() && eHex(s_[at_]) >= 0 && eHex(s_[at_ + 1]) >= 0) {
                    const uint32_t v = static_cast<uint32_t>(eHex(s_[at_]) * 16 + eHex(s_[at_ + 1]));
                    at_ += 2;
                    return v;
                }
                if (eU()) eFail("Invalid escape");
                return 'x';
            case 'u': {
                uint32_t v;
                if (eUnicodeEscape(v)) return v;
                if (eU()) eFail("Invalid Unicode escape");
                return 'u';
            }
            default:
                break;
        }
        if (eU()) {
            if (eSyntaxChar(c) || c == '/' || (inClass && c == '-')) return static_cast<uint32_t>(c);
            eFail("Invalid escape");
        }
        if (c == 'k' && eNamed_) eFail("Invalid named reference");
        return static_cast<uint32_t>(c);
    }

    // \d, \s, \w and their opposites, and \p{...} with u or v: true and the class's tests.
    bool eClassEscape(char32_t c, ClassNode& into, bool inClass) {
        const bool wordUI = eU() && (flags_ & kCaseInsensitive);
        switch (c) {
            case 'd': into.preds.push_back({Pred::AsciiDigit, false}); return true;
            case 'D': into.preds.push_back({Pred::AsciiDigit, true}); return true;
            case 's': into.preds.push_back({Pred::EcmaSpace, false}); return true;
            case 'S': into.preds.push_back({Pred::EcmaSpace, true}); return true;
            case 'w': into.preds.push_back({wordUI ? Pred::EcmaWordUI : Pred::AsciiWord, false}); return true;
            case 'W': into.preds.push_back({wordUI ? Pred::EcmaWordUI : Pred::AsciiWord, true}); return true;
            case 'p':
            case 'P':
                if (!eU()) return false;
                eProperty(c == 'P', into, inClass);
                return true;
            default:
                return false;
        }
    }

    // After \p or \P: {name} or {name=value}, as ECMAScript's tables name them.
    struct EPropertyName {
        std::string name, value;
        bool equals = false;
    };
    EPropertyName eReadProperty(bool inClass) {
        const char* bad = inClass ? "Invalid property name in character class" : "Invalid property name";
        if (!more() || peek() != '{') eFail(bad);
        at_++;
        EPropertyName n;
        for (;;) {
            if (!more()) eFail(bad);
            const char32_t ch = s_[at_++];
            if (ch == '}') break;
            if (ch == '=' && !n.equals) {
                n.equals = true;
                continue;
            }
            if (!(eLetter(ch) || eDigit(ch) || ch == '_')) eFail(bad);
            (n.equals ? n.value : n.name).push_back(static_cast<char>(ch));
        }
        if (n.name.empty() || (n.equals && n.value.empty())) eFail(bad);
        return n;
    }

    // The set of kPropSets a binary property's name (or alias), or a script's ("sc=" or "scx="
    // and a script's name or alias), names; -1 for none.
    static int ePropSet(const std::string& property, const std::string& value) {
        static const auto tables = [] {
            struct Tables {
                std::unordered_map<std::string, int> sets;
                std::unordered_map<std::string, std::string> binary, scripts;
            } t;
            for (size_t k = 0; k < std::size(unicode_props::kPropSets); k++) t.sets[unicode_props::kPropSets[k].key] = static_cast<int>(k);
            for (const auto& n : unicode_props::kPropBinaryNames) t.binary[n.name] = n.key;
            for (const auto& n : unicode_props::kPropScriptNames) t.scripts[n.name] = n.key;
            return t;
        }();
        std::string key;
        if (property.empty()) {
            const auto f = tables.binary.find(value);
            if (f == tables.binary.end()) return -1;
            key = f->second;
        } else {
            const auto f = tables.scripts.find(value);
            if (f == tables.scripts.end()) return -1;
            key = property + "=" + f->second;
        }
        const auto f = tables.sets.find(key);
        return f == tables.sets.end() ? -1 : f->second;
    }

    // The property of strings a name names (kPropStrings), -1 for none.
    static int eStringProperty(const EPropertyName& n) {
        if (n.equals) return -1;
        for (size_t k = 0; k < std::size(unicode_props::kPropStrings); k++)
            if (n.name == unicode_props::kPropStrings[k].name) return static_cast<int>(k);
        return -1;
    }

    void eProperty(bool opposite, ClassNode& into, bool inClass) { eApplyProperty(eReadProperty(inClass), opposite, into, inClass); }

    void eApplyProperty(const EPropertyName& n, bool opposite, ClassNode& into, bool inClass) {
        const char* bad = inClass ? "Invalid property name in character class" : "Invalid property name";
        const std::string& name = n.name;
        const std::string& value = n.value;
        const bool equals = n.equals;
        static const std::map<std::string, Pred> categories = {
            {"L", Pred::MajorL}, {"Letter", Pred::MajorL}, {"LC", Pred::CasedLetter}, {"Cased_Letter", Pred::CasedLetter},
            {"Lu", Pred::CatLu}, {"Uppercase_Letter", Pred::CatLu}, {"Ll", Pred::CatLl}, {"Lowercase_Letter", Pred::CatLl},
            {"Lt", Pred::CatLt}, {"Titlecase_Letter", Pred::CatLt}, {"Lm", Pred::CatLm}, {"Modifier_Letter", Pred::CatLm},
            {"Lo", Pred::CatLo}, {"Other_Letter", Pred::CatLo}, {"M", Pred::MajorM}, {"Mark", Pred::MajorM}, {"Combining_Mark", Pred::MajorM},
            {"Mn", Pred::CatMn}, {"Nonspacing_Mark", Pred::CatMn}, {"Mc", Pred::CatMc}, {"Spacing_Mark", Pred::CatMc},
            {"Me", Pred::CatMe}, {"Enclosing_Mark", Pred::CatMe}, {"N", Pred::MajorN}, {"Number", Pred::MajorN},
            {"Nd", Pred::CatNd}, {"Decimal_Number", Pred::CatNd}, {"digit", Pred::CatNd}, {"Nl", Pred::CatNl}, {"Letter_Number", Pred::CatNl},
            {"No", Pred::CatNo}, {"Other_Number", Pred::CatNo}, {"P", Pred::MajorP}, {"Punctuation", Pred::MajorP}, {"punct", Pred::MajorP},
            {"Pc", Pred::CatPc}, {"Connector_Punctuation", Pred::CatPc}, {"Pd", Pred::CatPd}, {"Dash_Punctuation", Pred::CatPd},
            {"Ps", Pred::CatPs}, {"Open_Punctuation", Pred::CatPs}, {"Pe", Pred::CatPe}, {"Close_Punctuation", Pred::CatPe},
            {"Pi", Pred::CatPi}, {"Initial_Punctuation", Pred::CatPi}, {"Pf", Pred::CatPf}, {"Final_Punctuation", Pred::CatPf},
            {"Po", Pred::CatPo}, {"Other_Punctuation", Pred::CatPo}, {"S", Pred::MajorS}, {"Symbol", Pred::MajorS},
            {"Sm", Pred::CatSm}, {"Math_Symbol", Pred::CatSm}, {"Sc", Pred::CatSc}, {"Currency_Symbol", Pred::CatSc},
            {"Sk", Pred::CatSk}, {"Modifier_Symbol", Pred::CatSk}, {"So", Pred::CatSo}, {"Other_Symbol", Pred::CatSo},
            {"Z", Pred::MajorZ}, {"Separator", Pred::MajorZ}, {"Zs", Pred::CatZs}, {"Space_Separator", Pred::CatZs},
            {"Zl", Pred::CatZl}, {"Line_Separator", Pred::CatZl}, {"Zp", Pred::CatZp}, {"Paragraph_Separator", Pred::CatZp},
            {"C", Pred::MajorC}, {"Other", Pred::MajorC}, {"Cc", Pred::CatCc}, {"Control", Pred::CatCc}, {"cntrl", Pred::CatCc},
            {"Cf", Pred::CatCf}, {"Format", Pred::CatCf}, {"Cs", Pred::CatCs}, {"Surrogate", Pred::CatCs},
            {"Co", Pred::CatCo}, {"Private_Use", Pred::CatCo}, {"Cn", Pred::CatCn}, {"Unassigned", Pred::CatCn},
        };
        Pred pred;
        if (equals) {
            if (name == "General_Category" || name == "gc") {
                auto f = categories.find(value);
                if (f == categories.end()) eFail(bad);
                pred = f->second;
            } else {
                const char* property = name == "Script" || name == "sc" ? "sc" : name == "Script_Extensions" || name == "scx" ? "scx" : nullptr;
                if (property == nullptr) eFail(bad);
                const int set = ePropSet(property, value);
                if (set < 0) eFail(bad);
                into.props.push_back({set, opposite});
                return;
            }
        } else if (auto f = categories.find(name); f != categories.end()) {
            pred = f->second;
        } else if (const int set = ePropSet("", name); set >= 0) {
            into.props.push_back({set, opposite});
            return;
        } else {
            eFail(bad);
        }
        if (pred == Pred::CatCs) {
            // A lone surrogate is held as a kept one.
            if (opposite) {
                ClassNode other;
                other.negated = true;
                other.ranges.push_back({eKept(0xD800), eKept(0xDFFF)});
                p_.classes.push_back(std::move(other));
                p_.classFold.push_back(0);
                into.kids.push_back(static_cast<int>(p_.classes.size()) - 1);
            } else {
                into.ranges.push_back({eKept(0xD800), eKept(0xDFFF)});
            }
            return;
        }
        into.preds.push_back({pred, opposite});
    }

    int eAtomEscape(bool& quantifiable) {
        if (!more()) eFail("\\ at end of pattern");
        const char32_t c = s_[at_++];
        if (c == 'b' || c == 'B') {
            quantifiable = false;
            const int variant = eU() && (flags_ & kCaseInsensitive) ? 3 : 2;
            return eAssert(c == 'b' ? Op::WordBoundary : Op::NotWordBoundary, variant);
        }
        if (c >= '1' && c <= '9') {
            const size_t first = at_ - 1;
            int64_t n = 0;
            at_ = first;
            while (more() && eDigit(peek())) n = std::min<int64_t>(n * 10 + static_cast<int64_t>(s_[at_++] - '0'), INT32_MAX);
            if (n <= eGroups_) {
                Node ref{Node::BackRef};
                ref.group = static_cast<int>(n);
                ref.foldMode = eFoldMode();
                ref.ecma = true;
                return add(ref);
            }
            if (eU()) eFail("Invalid escape");
            at_ = first + 1;
            if (c >= '8') return eChar(static_cast<uint32_t>(c));
            return eChar(eOctal());
        }
        if (c == '0') {
            if (more() && eDigit(peek())) {
                if (eU()) eFail("Invalid decimal escape");
                return eChar(eOctal());
            }
            return eChar(0);
        }
        if (c == 'k' && (eU() || eNamed_)) {
            if (!more() || peek() != '<') eFail("Invalid named reference");
            at_++;
            Node ref{Node::BackRef};
            ref.groupName = eGroupName();
            ref.nameAt = static_cast<int>(at_) - 1;
            ref.foldMode = eFoldMode();
            ref.ecma = true;
            return add(ref);
        }
        if (eV() && (c == 'p' || c == 'P')) {
            // With v, \p{RGI_Emoji} and the other properties of strings match their strings.
            const EPropertyName n = eReadProperty(false);
            if (const int k = eStringProperty(n); k >= 0) {
                if (c == 'P') eFail("Invalid property name");
                return eSetNode(eStringSet(k));
            }
            ClassNode cls;
            eApplyProperty(n, c == 'P', cls, false);
            return eClassNode(std::move(cls));
        }
        ClassNode cls;
        if (eClassEscape(c, cls, false)) return eClassNode(std::move(cls));
        return eChar(eCharEscape(c, false));
    }

    // ---- Classes without v ----

    // One ClassAtom: true and the character, or false with its tests put in `into` (\d, \p{...}).
    bool eClassAtom(uint32_t& out, ClassNode& into) {
        const char32_t ch = s_[at_++];
        if (ch != '\\') {
            out = static_cast<uint32_t>(ch);
            return true;
        }
        if (!more()) eFail("\\ at end of pattern");
        const char32_t e = s_[at_++];
        if (e == 'b') {
            out = 8;
            return true;
        }
        if (e == '-' && eU()) {
            out = '-';
            return true;
        }
        if (eDigit(e)) {
            if (e == '0' && !(more() && eDigit(peek()))) {
                out = 0;
                return true;
            }
            if (eU()) eFail("Invalid class escape");
            out = e >= '8' ? static_cast<uint32_t>(e) : eOctal();
            return true;
        }
        if (eClassEscape(e, into, true)) return false;
        if (e == 'k' && eU()) eFail("Invalid class escape");
        out = eCharEscape(e, true);
        return true;
    }

    // After "[".
    int eClass() {
        const Nest nest(*this, at_ - 1);
        ClassNode node;
        if (more() && peek() == '^') {
            node.negated = true;
            at_++;
        }
        for (;;) {
            if (!more()) eFail("Unterminated character class");
            if (peek() == ']') {
                at_++;
                break;
            }
            uint32_t lo;
            ClassNode loTests;
            const bool loChar = eClassAtom(lo, loTests);
            if (more() && peek() == '-' && at_ + 1 < s_.size() && s_[at_ + 1] != ']') {
                at_++;
                uint32_t hi;
                ClassNode hiTests;
                const bool hiChar = eClassAtom(hi, hiTests);
                if (!loChar || !hiChar) {
                    if (eU()) eFail("Invalid character class");
                    // Annex B: [\d-z] is \d, - and z.
                    for (ClassNode* part : {&loTests, &hiTests}) eMerge(node, *part);
                    if (loChar) eRange(node.ranges, lo, lo);
                    if (hiChar) eRange(node.ranges, hi, hi);
                    node.ranges.push_back({'-', '-'});
                    continue;
                }
                if (hi < lo) eFail("Range out of order in character class");
                eRange(node.ranges, lo, hi);
            } else if (loChar) {
                eRange(node.ranges, lo, lo);
            } else {
                eMerge(node, loTests);
            }
        }
        return eClassNode(std::move(node));
    }

    static void eMerge(ClassNode& into, ClassNode& from) {
        into.ranges.insert(into.ranges.end(), from.ranges.begin(), from.ranges.end());
        into.preds.insert(into.preds.end(), from.preds.begin(), from.preds.end());
        into.props.insert(into.props.end(), from.props.begin(), from.props.end());
        into.kids.insert(into.kids.end(), from.kids.begin(), from.kids.end());
    }

    // ---- Classes with v: sets, which may hold strings ----

    // A set: its one characters as a class (an index into p_.classes), and its strings (of any
    // length but one, the empty one too).
    struct ESet {
        int cls = -1;
        std::set<std::u32string> strings;
    };

    int eAddClass(ClassNode c) {
        p_.classes.push_back(std::move(c));
        p_.classFold.push_back(static_cast<uint8_t>(eFoldMode()));
        return static_cast<int>(p_.classes.size()) - 1;
    }

    ESet eSingle(uint32_t lo, uint32_t hi) {
        ClassNode c;
        eRange(c.ranges, lo, hi);
        ESet s;
        s.cls = eAddClass(std::move(c));
        return s;
    }

    static bool eSetSyntax(char32_t c) { return c != 0 && std::strchr("()[]{}/-\\|", static_cast<int>(c)) != nullptr; }
    static bool eDoublePunct(char32_t c) { return c != 0 && std::strchr("&!#$%*+,.:;<=>?@^`~", static_cast<int>(c)) != nullptr; }

    // A ClassSetCharacter, or false where what is there is not one.
    bool eSetChar(uint32_t& out) {
        if (!more()) eFail("Unterminated character class");
        const char32_t ch = peek();
        if (ch == '\\') {
            if (at_ + 1 >= s_.size()) eFail("\\ at end of pattern");
            const char32_t e = s_[at_ + 1];
            if (e == 'd' || e == 'D' || e == 's' || e == 'S' || e == 'w' || e == 'W' || e == 'p' || e == 'P' || e == 'q') return false;
            at_ += 2;
            if (e == 'b') {
                out = 8;
                return true;
            }
            if (e != 0 && std::strchr("&-!#%,:;<=>@`~", static_cast<int>(e)) != nullptr) {
                out = static_cast<uint32_t>(e);
                return true;
            }
            if (e == '0' && !(more() && eDigit(peek()))) {
                out = 0;
                return true;
            }
            if (eDigit(e)) eFail("Invalid class escape");
            out = eCharEscape(e, true);
            return true;
        }
        if (ch == '[' || ch == ']') return false;
        if (eSetSyntax(ch)) eFail("Invalid character in character class");
        if (eDoublePunct(ch) && at_ + 1 < s_.size() && s_[at_ + 1] == ch) eFail("Invalid set operation in character class");
        at_++;
        out = static_cast<uint32_t>(ch);
        return true;
    }

    // A ClassSetOperand that is not one character: a nested class, \d and the like, \q{...}.
    ESet eSetOperand() {
        if (peek() == '[') {
            at_++;
            return eSetClass();
        }
        // A backslash: \d..., \p{...} or \q{...}.
        at_++;
        const char32_t e = s_[at_++];
        if (e == 'q') {
            if (!more() || peek() != '{') eFail("Invalid escape");
            at_++;
            ESet s;
            ClassNode singles;
            std::u32string current;
            for (;;) {
                if (!more()) eFail("Unterminated character class");
                if (peek() == '}' || peek() == '|') {
                    const char32_t end = s_[at_++];
                    if (current.size() == 1) eRange(singles.ranges, static_cast<uint32_t>(current[0]), static_cast<uint32_t>(current[0]));
                    else s.strings.insert(current);
                    current.clear();
                    if (end == '}') break;
                    continue;
                }
                uint32_t c;
                if (!eSetChar(c)) eFail("Invalid escape");
                current.push_back(static_cast<char32_t>(c));
            }
            s.cls = eAddClass(std::move(singles));
            return s;
        }
        if (e == 'p' || e == 'P') {
            const EPropertyName n = eReadProperty(true);
            if (const int k = eStringProperty(n); k >= 0) {
                if (e == 'P') eFail("Invalid property name in character class");
                return eStringSet(k);
            }
            ClassNode tests;
            eApplyProperty(n, e == 'P', tests, true);
            ESet s;
            s.cls = eAddClass(std::move(tests));
            return s;
        }
        ClassNode tests;
        if (!eClassEscape(e, tests, true)) eFail("Invalid class escape");
        ESet s;
        s.cls = eAddClass(std::move(tests));
        return s;
    }

    // A property of strings as a set: its one code points, and its strings.
    ESet eStringSet(int k) {
        const unicode_props::PropStrings& ps = unicode_props::kPropStrings[k];
        ClassNode singles;
        for (uint32_t r = 0; r < ps.count; r++) {
            const uint32_t* range = unicode_props::kPropRanges + 2 * static_cast<size_t>(ps.first + r);
            eRange(singles.ranges, range[0], range[1]);
        }
        ESet s;
        const uint32_t* chars = unicode_props::kPropStringChars + ps.charsFirst;
        for (uint32_t n = 0; n < ps.strings; n++) {
            const uint32_t len = *chars++;
            std::u32string str;
            for (uint32_t i = 0; i < len; i++) str.push_back(static_cast<char32_t>(*chars++));
            s.strings.insert(std::move(str));
        }
        s.cls = eAddClass(std::move(singles));
        return s;
    }

    // After "[" inside v: the set it writes.
    ESet eSetClass() {
        const Nest nest(*this, at_ - 1);
        bool negated = false;
        if (more() && peek() == '^') {
            negated = true;
            at_++;
        }
        ESet result;
        ClassNode unionNode;
        int op = 0;  // 0 not known yet, 1 union, 2 &&, 3 --
        bool first = true;
        for (;;) {
            if (!more()) eFail("Unterminated character class");
            if (peek() == ']') {
                at_++;
                break;
            }
            const bool andAnd = peek() == '&' && at_ + 1 < s_.size() && s_[at_ + 1] == '&';
            const bool minusMinus = peek() == '-' && at_ + 1 < s_.size() && s_[at_ + 1] == '-';
            if (andAnd || minusMinus) {
                const int want = andAnd ? 2 : 3;
                if (first || (op != 0 && op != want)) eFail("Invalid set operation in character class");
                op = want;
                at_ += 2;
                if (more() && andAnd && peek() == '&') eFail("Invalid character in character class");
                ESet right;
                uint32_t c;
                if (more() && eSetChar(c)) right = eSingle(c, c);
                else if (more() && peek() != ']') right = eSetOperand();
                else eFail("Invalid set operation in character class");
                ClassNode both;
                if (want == 2) both.intersection = true;
                else both.difference = true;
                both.a = result.cls;
                both.b = right.cls;
                std::set<std::u32string> kept;
                for (const auto& str : result.strings)
                    if ((want == 2) == (right.strings.count(str) != 0)) kept.insert(str);
                result.strings = std::move(kept);
                result.cls = eAddClass(std::move(both));
                continue;
            }
            if (op >= 2) eFail("Invalid set operation in character class");
            ESet part;
            uint32_t lo;
            if (eSetChar(lo)) {
                if (more() && peek() == '-' && !(at_ + 1 < s_.size() && s_[at_ + 1] == '-')) {
                    at_++;
                    uint32_t hi;
                    if (!eSetChar(hi)) eFail("Invalid character class");
                    if (hi < lo) eFail("Range out of order in character class");
                    part = eSingle(lo, hi);
                } else {
                    part = eSingle(lo, lo);
                }
            } else {
                part = eSetOperand();
            }
            if (first) {
                result = std::move(part);
            } else {
                op = 1;
                ClassNode either;
                either.kids = {result.cls, part.cls};
                for (const auto& str : part.strings) result.strings.insert(str);
                result.cls = eAddClass(std::move(either));
            }
            first = false;
        }
        if (result.cls < 0) result.cls = eAddClass(ClassNode{});
        if (negated) {
            if (!result.strings.empty()) eFail("Negated character class may contain strings");
            ClassNode other;
            other.negated = true;
            other.kids = {result.cls};
            result.cls = eAddClass(std::move(other));
        }
        (void)unionNode;
        return result;
    }

    // A class with v: one Class node, or the strings longest first and then the class.
    int eSetClassAtom() { return eSetNode(eSetClass()); }

    int eSetNode(ESet s) {
        Node one{Node::Class};
        one.cls = s.cls;
        const int cls = add(one);
        if (s.strings.empty()) return cls;
        std::vector<const std::u32string*> order;
        for (const auto& str : s.strings) order.push_back(&str);
        std::stable_sort(order.begin(), order.end(), [](const std::u32string* a, const std::u32string* b) { return a->size() > b->size(); });
        Node alt{Node::Alt};
        bool classAdded = false;
        for (const std::u32string* str : order) {
            if (str->empty() && !classAdded) {
                alt.kids.push_back(cls);
                classAdded = true;
            }
            Node seq{Node::Concat};
            for (char32_t ch : *str) seq.kids.push_back(eChar(static_cast<uint32_t>(ch)));
            alt.kids.push_back(add(seq));
        }
        if (!classAdded) {
            // The one characters before the empty string: longer first.
            auto emptyAt = std::find_if(alt.kids.begin(), alt.kids.end(), [&](int k) { return nodes_[static_cast<size_t>(k)].kids.empty(); });
            alt.kids.insert(emptyAt, cls);
        }
        return add(alt);
    }
