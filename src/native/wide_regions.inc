    // ---- Float4, Mask4, Float2 and Mask2 (0.9.50408, src/std/numbers4.ww) ----
    //
    // Each operation of one is one step on a float register holding it whole (wide_steps.inc): read whole from where it is (valpq, valpm,
    // valpn), and what it gives made in a box, its bytes written whole (boxq, boxm, boxn), which the second tier mostly keeps in the
    // register (ssa_objects.cpp). The classes are known by ObjClass::several, which only std's four have. A receiver or an argument that is
    // no such value as it runs, a frozen list to write to, a place not in a list: the VM's, as the methods themselves say.
    // WW_LANES_VM=1: every one the VM's.

    static uint8_t severalOf(const ObjClass* cls) { return cls == nullptr || lanesVm() ? 0 : cls->several; }
    static bool isMask(uint8_t several) { return several == 2 || several == 4; }
    static std::string wideStep(const char* family, uint8_t several) { return std::string(family) + (several == 2 ? "m" : several == 4 ? "n" : "q"); }
    // The slot whose memory holds what slot `slot` does: itself, or the one it copies; -1 where the region holds it in a register.
    static int heldIn(const State& s, int slot) {
        const K k = s.kind(slot);
        if (k.bits == kEntry || inMemory(k)) return slot;
        if ((k.bits & ~kCopies) == 0 && k.src >= 0 && (s.kind(k.src).bits == kEntry || inMemory(s.kind(k.src)))) return k.src;
        return -1;
    }
    // Which of the four classes slot `slot`'s value is of, as far as the region or the frame says; null for none.
    const ObjClass* lanesClass(const State& s, int slot) const {
        const int from = heldIn(s, slot);
        if (from < 0) return nullptr;
        for (const int at : {slot, from}) {
            const ObjClass* cls = valueClass(s, at);
            if (cls == nullptr) cls = frameValueClass(s, at);
            if (cls != nullptr) return severalOf(cls) != 0 ? cls : nullptr;
        }
        return nullptr;
    }
    // The class of slot `slot`'s value where nothing is known of it (0.9.50408: a branch not run yet when the region is made, whose every
    // operation was then the VM's, one after another: Solver2D.push refused for it now and then): `cls`, a guess, checked where it is
    // read; null where the frame holds something else there, or a register does.
    const ObjClass* lanesGuess(const State& s, int slot, const ObjClass* cls) const {
        static const bool off = std::getenv("WW_LANES_KNOWN_ONLY") != nullptr;
        if (off || cls == nullptr || severalOf(cls) == 0 || heldIn(s, slot) < 0) return nullptr;
        const Value* const now = frameAt(heldIn(s, slot));
        return now == nullptr || now->isNull() || now->isRef() || now->isObjType(ObjType::Value) ? cls : nullptr;
    }
    // The class an operation's name says its argument is of, "*(Float4)"; null where it says none.
    const ObjClass* lanesNamed(const std::string& word) const {
        if (seen == nullptr) return nullptr;
        if (word.find("(Float4)") != std::string::npos) return seen->several[0];
        if (word.find("(Float2)") != std::string::npos) return seen->several[2];
        return nullptr;
    }
    // The class a method is called on, where the region does not know: the one this call met; where it has met none, what its name and its
    // argument say.
    const ObjClass* lanesCalledOn(const Ctx& c, int own, const std::string& word, int argument) const {
        if (seen == nullptr) return nullptr;
        bool many = false;
        const auto* const met = callClassesSeen(u16(c.x, 12), many);
        if (many) return nullptr;
        if (met != nullptr && !met->empty()) return met->size() == 1 ? lanesGuess(c.s, own, (*met)[0].cls) : nullptr;
        if (const ObjClass* const named = lanesNamed(word)) return lanesGuess(c.s, own, named);
        if (word == "low" || word == "high") return lanesGuess(c.s, own, seen->several[0]);
        const ObjClass* const with = argument >= 0 ? lanesClass(c.s, argument) : nullptr;
        if (with == nullptr) return nullptr;
        if (word == "pick") return isMask(with->several) ? nullptr : lanesGuess(c.s, own, with->paired);
        static const std::set<std::string> alike = {"below", "atMost", "above", "atLeast", "same", "firsts", "lasts", "both", "either"};
        return alike.count(word) != 0 ? lanesGuess(c.s, own, with) : nullptr;
    }
    static Reg wideTemp(int k) { return Reg{-100 - k, CF}; }
    // Slot `slot`'s value, of the class `cls` (checked), whole in float register `k` of the instruction's own.
    Reg wideRead(Ctx& c, int slot, const ObjClass* cls, int k) {
        const int from = heldIn(c.s, slot);
        if (from < 0) island();
        const Reg to = wideTemp(k);
        LOp& l = c.op(wideStep("valp", cls->several), {to}, {}, {to});
        l.slot = from;
        l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
        c.leaves(l);
        return to;
    }
    // A value of the class `cls` made of a register, in a box in slot `a`.
    void wideBox(Ctx& c, int a, const ObjClass* cls, const Reg& from) {
        c.writeMemoryLater(a);
        LOp& made = c.op("mkbox");
        made.slot = -1;
        made.slot2 = a;
        made.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
        made.ret = -1;
        c.leaves(made);
        LOp& l = c.op(wideStep("box", cls->several), {from}, {from});
        l.slot = a;
        c.write(a, K{kMem});
        noteValue(c.s, a, cls);
        wideMade.insert(c.i);
    }
    // One made of a register for each of its fields, in order: four or two floats, or bools as 0 or 1.
    Reg wideOf(Ctx& c, uint8_t several, const std::vector<Reg>& parts, int k) {
        const Reg to = wideTemp(k), more = wideTemp(k + 1);
        if (several == 3) {
            c.op("vfirsts", {to, parts[0], parts[1]}, {parts[0], parts[1]}, {to});
        } else if (several == 1) {
            c.op("v4of", {to, parts[0], parts[1]}, {parts[0], parts[1]}, {to});
            c.op("v4of", {more, parts[2], parts[3]}, {parts[2], parts[3]}, {more});
            c.op("vfirsts", {to, to, more}, {to, more}, {to});
        } else {
            island();
        }
        return to;
    }
    // A number (a constant, or a slot's int or float) as a float in register `k`, or where it is.
    Reg wideNumber(Ctx& c, int slot, const Value* given, int k) {
        const Reg to = wideTemp(k);
        if (given != nullptr) {
            if (!given->isFloat() && !given->isInt()) island();
            c.op("setfk", {to}, {}, {to}).kf = given->isFloat() ? given->as.d : static_cast<double>(given->as.i);
            return to;
        }
        const Cls cls = c.guess(slot);
        const Reg from = c.number(slot, cls, true);
        if (cls == CF) return from;
        c.op("cvtif", {to, from}, {from}, {to});
        return to;
    }

    // The step's name of a sum, a difference, a product or a quotient: the operators have a form for each type they take, "*(Float4)", "*(float)" and
    // "*(int)", and those of a number and one of them are extensions, "*[float](Float4)"; null for any other name.
    static const char* lanesSum(const std::string& word) {
        const char* const stem = word[0] == '+' ? "add" : word[0] == '-' ? "sub" : word[0] == '*' ? "mul" : word[0] == '/' ? "div" : nullptr;
        if (stem == nullptr) return nullptr;
        for (const char* const form : {"(Float4)", "(Float2)", "(float)", "(int)"})
            if (word.compare(1, std::string::npos, form) == 0) return stem;
        return lanesOfNumber(word) ? stem : nullptr;
    }
    static bool lanesOfNumber(const std::string& word) {
        for (const char* const form : {"[float](Float4)\x02" "p:<builtin>", "[int](Float4)\x02" "p:<builtin>", "[float](Float2)\x02" "p:<builtin>", "[int](Float2)\x02" "p:<builtin>"})
            if (word.compare(1, std::string::npos, form) == 0) return true;
        return false;
    }
    // The names of what they do, with how many arguments: what mayDo asks before anything of the program is known.
    static bool lanesName(const Value& name, int argc) {
        if (lanesVm() || !name.isObjType(ObjType::String)) return false;
        static const std::set<std::pair<std::string, int>> names = {
            {"below", 1}, {"atMost", 1}, {"above", 1}, {"atLeast", 1}, {"same", 1}, {"low", 1}, {"high", 1},
            {"firsts", 1}, {"lasts", 1}, {"both", 1}, {"either", 1}, {"abs", 0}, {"sqrt", 0}, {"sum", 0}, {"turned", 0}, {"pick", 2}, {"write", 2},
            {"read", 2}, {"min", 2}, {"max", 2}, {"of", 2}, {"of", 4}, {"all", 1}};
        return names.count({asString(name)->utf8(), argc}) != 0 || (argc == 1 && lanesSum(asString(name)->utf8()) != nullptr);
    }
    // A method of one of them, or a function of Float4 or Float2 itself, called at an R_INVOKE: done, or false where it is no such call.
    bool lanes(Ctx& c, const Value& name, int a, int argc, int flags) {
        if (!lanesName(name, argc)) return false;
        const Ins& x = c.x;
        const std::string& word = asString(name)->utf8();
        const char* const sum = argc == 1 ? lanesSum(word) : nullptr;
        const auto given = [&](int k) -> const Value* {
            const int at = u8(x, 6 + k);
            return (flags & (1 << k)) != 0 && static_cast<size_t>(at) < f.constants.size() ? &f.constants[static_cast<size_t>(at)] : nullptr;
        };
        const auto slotOf = [&](int k) { return u8(x, 6 + k); };
        const auto two = [&](const std::string& stem, const Reg& p, const Reg& q, int k) {
            const Reg to = wideTemp(k);
            c.op(stem, {to, p, q}, {p, q}, {to});
            return to;
        };
        const auto one = [&](const std::string& stem, const Reg& p, int k) {
            const Reg to = wideTemp(k);
            c.op(stem, {to, p}, {p}, {to});
            return to;
        };
        // An argument of the class `cls` itself.
        const auto same = [&](int k, const ObjClass* cls, int into) {
            if (given(k) != nullptr) island();
            const ObjClass* const its = lanesClass(c.s, slotOf(k));
            if (its != cls && (its != nullptr || lanesGuess(c.s, slotOf(k), cls) == nullptr)) island();
            return wideRead(c, slotOf(k), cls, into);
        };
        if (sum != nullptr && lanesOfNumber(word)) {  // (a number and one of them)
            const ObjClass* its = given(0) == nullptr ? lanesClass(c.s, slotOf(0)) : nullptr;
            if (its == nullptr && given(0) == nullptr) its = lanesGuess(c.s, slotOf(0), lanesNamed(word));
            if (its == nullptr || isMask(its->several)) return false;
            const std::string v = its->several == 1 ? "v4" : "v2";
            const Reg p = one(v + "all", wideNumber(c, u8(x, 1), nullptr, 0), 1), q = wideRead(c, slotOf(0), its, 2);
            wideBox(c, a, its, two(v + sum, p, q, 3));
            return true;
        }
        const int own = heldIn(c.s, u8(x, 1));
        if (own < 0) return false;
        // The place in a list of the first of several numbers, read or written.
        const auto place = [&](int k) {
            if (const Value* const v = given(k)) {
                if (!v->isInt()) island();
                const Reg at{kScratchI, CI};
                c.op("setik", {at}, {}, {at}).ki = v->as.i;
                return at;
            }
            return c.number(slotOf(k), CI, true);
        };
        if (const Value* const known = knownValue(c.s, own); known != nullptr && known->isObjType(ObjType::Class)) {
            const ObjClass* const cls = asClass(*known);
            const uint8_t several = severalOf(cls);
            if (several != 1 && several != 3) return false;
            const bool four = several == 1;
            LOp& check = c.op("objcls");
            check.slot = own;
            check.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
            c.leaves(check);
            Reg made{};
            if (word == "all" && argc == 1) {
                made = one(four ? "v4all" : "v2all", wideNumber(c, slotOf(0), given(0), 0), 1);
            } else if (word == "of" && argc == (four ? 4 : 2)) {
                std::vector<Reg> parts;
                for (int k = 0; k < argc; k++) parts.push_back(wideNumber(c, slotOf(k), given(k), 4 + k));
                made = wideOf(c, several, parts, 0);
            } else if (word == "min" || word == "max") {
                const Reg p = same(0, cls, 0), q = same(1, cls, 1);
                made = two((four ? "v4" : "v2") + word, p, q, 2);
            } else if (word == "read") {
                if (given(0) != nullptr) island();
                const int list = heldIn(c.s, slotOf(0));
                if (list < 0) island();
                const Reg at = place(1);
                made = wideTemp(0);
                LOp& l = c.op(four ? "idxv4" : "idxv2", {made, at}, {at}, {made});
                l.slot = list;
                c.leaves(l);
            } else {
                return false;
            }
            wideBox(c, a, cls, made);
            return true;
        }
        const ObjClass* cls = lanesClass(c.s, own);
        if (cls == nullptr) cls = lanesCalledOn(c, own, word, argc > 0 && given(0) == nullptr ? slotOf(0) : -1);
        if (cls == nullptr) return false;
        const uint8_t several = cls->several;
        const bool four = several <= 2;
        const std::string v = four ? "v4" : "v2";
        if (isMask(several)) {
            Reg made{};
            const ObjClass* gives = cls;
            if (word == "both" || word == "either") {
                const Reg p = wideRead(c, own, cls, 0), q = same(0, cls, 1);
                made = two(word == "both" ? "vand" : "vor", p, q, 2);
            } else if (word == "turned") {
                made = one("vnot", wideRead(c, own, cls, 0), 1);
            } else if (word == "pick") {
                gives = cls->paired;
                if (gives == nullptr) island();
                const Reg m = wideRead(c, own, cls, 0), yes = same(0, gives, 1), no = same(1, gives, 2);
                const Reg first = two("vand", m, yes, 3), second = two("vandn", m, no, 4);
                made = two("vor", first, second, 5);
            } else {
                return false;
            }
            wideBox(c, a, gives, made);
            return true;
        }
        // (`swapped`: a above b is b below a.)
        static const std::map<std::string, std::pair<std::string, bool>> asks = {
            {"below", {"lt", false}}, {"atMost", {"le", false}}, {"above", {"lt", true}}, {"atLeast", {"le", true}}, {"same", {"eq", false}}};
        if (word == "write") {
            if (given(0) != nullptr) island();
            const int list = heldIn(c.s, slotOf(0));
            if (list < 0) island();
            const Reg p = wideRead(c, own, cls, 0), at = place(1);
            c.writeMemoryLater(a);
            LOp& l = c.op(four ? "setv4" : "setv2", {p, at}, {p, at});
            l.slot = list;
            c.leaves(l);
            c.op("setnull").slot = a;
            c.write(a, K{kMem});
            return true;
        }
        if (word == "sum") {
            const Reg p = wideRead(c, own, cls, 0), dst{a, CF};
            c.op(v + "sum", {dst, p}, {p}, {dst});
            c.write(a, K{kFloat});
            return true;
        }
        Reg made{};
        const ObjClass* gives = cls;
        if (sum != nullptr) {
            const Reg p = wideRead(c, own, cls, 0);
            Reg q{};
            if (given(0) == nullptr && (lanesClass(c.s, slotOf(0)) == cls || (lanesNamed(word) == cls && lanesClass(c.s, slotOf(0)) == nullptr && lanesGuess(c.s, slotOf(0), cls) != nullptr))) q = wideRead(c, slotOf(0), cls, 1);
            else if (given(0) == nullptr && heldIn(c.s, slotOf(0)) >= 0 && lanesClass(c.s, slotOf(0)) != nullptr) island();
            else q = one(v + "all", wideNumber(c, slotOf(0), given(0), 1), 2);
            made = two(v + sum, p, q, 3);
        } else if (const auto ask = asks.find(word); ask != asks.end()) {
            gives = cls->paired;
            if (gives == nullptr) island();
            const Reg p = wideRead(c, own, cls, 0), q = same(0, cls, 1);
            made = ask->second.second ? two(v + ask->second.first, q, p, 2) : two(v + ask->second.first, p, q, 2);
        } else if (word == "firsts" || word == "lasts" || (four && (word == "low" || word == "high"))) {
            const Reg p = wideRead(c, own, cls, 0), q = same(0, cls, 1);
            made = two(word == "firsts" || word == "lasts" ? "v" + word : "v4" + word, p, q, 2);
        } else if (word == "abs" || word == "sqrt") {
            made = one(v + word, wideRead(c, own, cls, 0), 1);
        } else {
            return false;
        }
        wideBox(c, a, gives, made);
        return true;
    }
    // One of its numbers or answers read (`v.x`), or a mask's all or any, into slot `a`; false where slot `obj` holds none of them.
    bool lanesField(Ctx& c, int obj, int a, const ObjString* named) {
        if (lanesVm() || named == nullptr) return false;
        const ObjClass* const cls = lanesClass(c.s, obj);
        if (cls == nullptr) return false;
        const std::string& word = named->utf8();
        const uint8_t several = cls->several;
        const bool four = several <= 2;
        const int lane = word == "x" ? 0 : word == "y" ? 1 : word == "z" && four ? 2 : word == "w" && four ? 3 : -1;
        if (!isMask(several)) {
            if (lane < 0) return false;
            const Reg p = wideRead(c, obj, cls, 0), dst{a, CF};
            c.op(four ? "v4lane" : "v2lane", {dst, p}, {p}, {dst}).ki = lane;
            c.write(a, K{kFloat});
            return true;
        }
        if (lane < 0 && word != "all" && word != "any") return false;
        const Reg p = wideRead(c, obj, cls, 0), dst{a, CI};
        c.op(four ? "m4bits" : "m2bits", {dst, p}, {p}, {dst});
        c.write(a, K{static_cast<uint16_t>(kInt)});
        if (lane >= 0) c.op("andik", {dst, dst}, {dst}, {dst}).ki = int64_t{1} << lane;
        c.op(word == "all" ? "eqik" : "gtik", {dst}, {dst}).ki = word == "all" ? (four ? 15 : 3) : 0;
        c.write(a, K{kBool});
        return true;
    }
    // A Float4 or a Float2 that never changes (`Float4.zero`), into slot `a` by its numbers; false where `v` is none, or one is no number.
    bool lanesConstant(Ctx& c, int a, const Value& v) {
        if (!v.isObjType(ObjType::Value)) return false;
        const ObjClass* const cls = static_cast<const ObjValue*>(v.as.obj)->cls;
        const uint8_t several = severalOf(cls);
        if (several != 1 && several != 3) return false;
        const uint8_t* const from = reinterpret_cast<const uint8_t*>(v.as.obj) + layout::kValueData;
        std::vector<double> parts;
        for (int k = 0; k < (several == 1 ? 4 : 2); k++) {
            double d = 0;
            float f32 = 0;
            if (several == 1) std::memcpy(&f32, from + 4 * k, 4), d = f32;
            else std::memcpy(&d, from + 8 * k, 8);
            if (d != d) return false;
            parts.push_back(d);
        }
        bool alike = true;
        for (const double d : parts) alike = alike && std::memcmp(&d, &parts[0], 8) == 0;
        std::vector<Reg> regs;
        for (size_t k = 0; k < (alike ? 1 : parts.size()); k++) {
            regs.push_back(wideTemp(4 + static_cast<int>(k)));
            c.op("setfk", {regs.back()}, {}, {regs.back()}).kf = parts[k];
        }
        Reg made = wideTemp(0);
        if (alike) c.op(several == 1 ? "v4all" : "v2all", {made, regs[0]}, {regs[0]}, {made});
        else made = wideOf(c, several, regs, 0);
        wideBox(c, a, cls, made);
        return true;
    }
    // `-v`, into slot `a`; false where slot `obj` holds no Float4 or Float2.
    bool lanesTurned(Ctx& c, int obj, int a) {
        const ObjClass* const cls = lanesVm() ? nullptr : lanesClass(c.s, obj);
        if (cls == nullptr || isMask(cls->several)) return false;
        const Reg p = wideRead(c, obj, cls, 0), to = wideTemp(1);
        c.op(cls->several == 1 ? "v4neg" : "v2neg", {to, p}, {p}, {to});
        wideBox(c, a, cls, to);
        return true;
    }

