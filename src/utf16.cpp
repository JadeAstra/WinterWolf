// A string's UTF-16 positions, as JavaScript and Java count them (for Lykos, and for anything
// that talks to them): a character past U+FFFF is two units, a pair of surrogates; one that
// keeps a lone surrogate (src/std/string.ww, 0x110000 and up) is one, that surrogate. A string
// held at one or two bytes a character has nothing past U+FFFF, so its UTF-16 positions are its
// characters' and every answer is there at once; for one at four, a few strings at a time keep
// an index of where each 64th character starts (VM::utf16Indexes_), made at the first question.
#include "builtins.h"
#include "vm.h"

namespace ww {

namespace {

constexpr uint32_t kKeptBase = kKeptSurrogateBase;
constexpr size_t kBlock = 64;

bool isKept(uint32_t c) { return isKeptSurrogate(c); }
size_t unitsOf(uint32_t c) { return c >= 0x10000 && !isKept(c) ? 2 : 1; }

// The unit a character gives at its first (or, past U+FFFF, its second) place.
uint32_t unitOf(uint32_t c, bool second) {
    if (isKept(c)) return c - kKeptBase + 0xD800;
    if (c < 0x10000) return c;
    return second ? 0xDC00 + ((c - 0x10000) & 0x3FF) : 0xD800 + ((c - 0x10000) >> 10);
}

ObjString* textOf(VM& vm, Value v) {
    if (!v.isString()) throw vm.runtimeError(Thrown::IllegalArgumentException, "UTF-16 positions are a string's, not " + vm.typeName(v));
    return asString(v);
}

// The index of a string at four bytes a character, made where it is not kept already.
const VM::Utf16Index& indexOf(VM& vm, ObjString* text) {
    for (const VM::Utf16Index& kept : vm.utf16Indexes_) {
        if (kept.text.isObj() && kept.text.as.obj == text) return kept;
    }
    VM::Utf16Index& made = vm.utf16Indexes_[vm.utf16Next_];
    vm.utf16Next_ = (vm.utf16Next_ + 1) % static_cast<int>(vm.utf16Indexes_.size());
    made.text = Value::object(text);
    made.blockStarts.clear();
    size_t position = 0;
    for (size_t i = 0; i < text->length; i++) {
        if (i % kBlock == 0) made.blockStarts.push_back(position);
        position += unitsOf(text->at(i));
    }
    made.size = position;
    return made;
}

size_t utf16Size(VM& vm, ObjString* text) { return text->width < 4 ? text->length : indexOf(vm, text).size; }

// The character a UTF-16 position falls in, and whether it is that character's second unit.
std::pair<size_t, bool> characterAt(VM& vm, ObjString* text, size_t position) {
    if (text->width < 4) return {position, false};
    const VM::Utf16Index& index = indexOf(vm, text);
    if (position >= index.size) return {text->length, false};
    const auto block = std::upper_bound(index.blockStarts.begin(), index.blockStarts.end(), position) - 1;
    size_t i = static_cast<size_t>(block - index.blockStarts.begin()) * kBlock;
    size_t at = *block;
    while (true) {
        const size_t units = unitsOf(text->at(i));
        if (position < at + units) return {i, position != at};
        at += units;
        i++;
    }
}

// The UTF-16 position of character `i` (the string's UTF-16 size for its size).
size_t positionOf(VM& vm, ObjString* text, size_t i) {
    if (text->width < 4) return i;
    const VM::Utf16Index& index = indexOf(vm, text);
    if (i >= text->length) return index.size;
    size_t at = index.blockStarts[i / kBlock];
    for (size_t k = i / kBlock * kBlock; k < i; k++) at += unitsOf(text->at(k));
    return at;
}

size_t positionArgument(VM& vm, Value v, size_t limit, const char* what) {
    const int64_t n = vm.toInt(v, what);
    if (n < 0 || static_cast<uint64_t>(n) > limit) {
        throw vm.runtimeError(Thrown::IndexOutOfBoundsException, std::string(what) + " " + std::to_string(n) + " is outside 0 to " + std::to_string(limit));
    }
    return static_cast<size_t>(n);
}

void appendCharacter(Characters& to, uint32_t c) {
    char bytes[4];
    std::memcpy(bytes, &c, 4);
    to.append(bytes, 1, 4);
}

// A unit standing alone: itself, or a surrogate kept as its character.
uint32_t lone(uint32_t unit) { return unit >= 0xD800 && unit <= 0xDFFF ? kKeptBase + unit - 0xD800 : unit; }

void define(VM& vm, ObjClass* on, const char* name, int minArgs, int maxArgs, NativeFn fn) {
    on->statics.set(vm.intern(name), Value::object(vm.alloc<ObjNative>(on->name->utf8() + "." + name, minArgs, maxArgs, fn)));
}

}  // namespace

void registerUtf16(VM& vm) {
    ObjClass* utf16 = vm.alloc<ObjClass>(vm.intern("utf16"));
    vm.defineGlobal("__utf16", Value::object(utf16));

    // The character keeping lone surrogate `surrogate` (charKeepingSurrogate).
    define(vm, utf16, "keptChar", 1, 1, [](VM& vm, int, Value* args) -> Value {
        const int64_t unit = vm.toInt(args[0], "surrogate");
        if (unit < 0xD800 || unit > 0xDFFF)
            throw vm.runtimeError(Thrown::IllegalArgumentException, std::to_string(unit) + " is not a surrogate: they are 55296 to 57343");
        return Value::character(kKeptBase + static_cast<uint32_t>(unit) - 0xD800);
    });

    define(vm, utf16, "size", 1, 1, [](VM& vm, int, Value* args) -> Value {
        return Value::integer(static_cast<int64_t>(utf16Size(vm, textOf(vm, args[0]))));
    });
    // The unit at a UTF-16 position.
    define(vm, utf16, "unitAt", 2, 2, [](VM& vm, int, Value* args) -> Value {
        ObjString* text = textOf(vm, args[0]);
        const size_t size = utf16Size(vm, text);
        const int64_t position = vm.toInt(args[1], "position");
        if (position < 0 || static_cast<uint64_t>(position) >= size) {
            throw vm.runtimeError(Thrown::IndexOutOfBoundsException, "UTF-16 position " + std::to_string(position) + " is outside 0 to " + std::to_string(static_cast<int64_t>(size) - 1));
        }
        const auto [i, second] = characterAt(vm, text, static_cast<size_t>(position));
        return Value::integer(unitOf(text->at(i), second));
    });
    // The text between two UTF-16 positions; a pair cut in two leaves its half kept alone.
    define(vm, utf16, "slice", 3, 3, [](VM& vm, int, Value* args) -> Value {
        ObjString* text = textOf(vm, args[0]);
        const size_t size = utf16Size(vm, text);
        const size_t from = positionArgument(vm, args[1], size, "from");
        const size_t to = positionArgument(vm, args[2], size, "to");
        if (to < from) throw vm.runtimeError(Thrown::IndexOutOfBoundsException, "to " + std::to_string(to) + " is before from " + std::to_string(from));
        if (text->width < 4) return vm.str(text->slice(from, to));
        auto [first, firstCut] = characterAt(vm, text, from);
        auto [last, lastCut] = characterAt(vm, text, to);
        if (from == to) return vm.str(std::string());
        Characters out;
        size_t begin = first;
        if (firstCut) {
            appendCharacter(out, lone(unitOf(text->at(first), true)));
            begin++;
        }
        const size_t end = last;
        if (begin < end) out.append(text->slice(begin, end));
        if (lastCut) appendCharacter(out, lone(unitOf(text->at(last), false)));
        return vm.str(std::move(out));
    });
    // The UTF-16 position of character `index`.
    define(vm, utf16, "position", 2, 2, [](VM& vm, int, Value* args) -> Value {
        ObjString* text = textOf(vm, args[0]);
        return Value::integer(static_cast<int64_t>(positionOf(vm, text, positionArgument(vm, args[1], text->length, "index"))));
    });
    // The character a UTF-16 position falls in.
    define(vm, utf16, "index", 2, 2, [](VM& vm, int, Value* args) -> Value {
        ObjString* text = textOf(vm, args[0]);
        return Value::integer(static_cast<int64_t>(characterAt(vm, text, positionArgument(vm, args[1], utf16Size(vm, text), "position")).first));
    });
    // A string from UTF-16 units: a pair made one character, a surrogate alone kept.
    define(vm, utf16, "fromUnits", 1, 1, [](VM& vm, int, Value* args) -> Value {
        if (!args[0].isObjType(ObjType::List)) throw vm.runtimeError(Thrown::IllegalArgumentException, "UTF-16 units are a list of ints, not " + vm.typeName(args[0]));
        ObjList* units = static_cast<ObjList*>(args[0].as.obj);
        const size_t count = units->size();
        Characters out;
        for (size_t i = 0; i < count; i++) {
            const int64_t u = vm.toInt(vm.listGet(units, i), "UTF-16 unit");
            if (u < 0 || u > 0xFFFF) throw vm.runtimeError(Thrown::IllegalArgumentException, "a UTF-16 unit is 0 to 65535, not " + std::to_string(u));
            uint32_t c = static_cast<uint32_t>(u);
            if (c >= 0xD800 && c <= 0xDBFF && i + 1 < count) {
                const int64_t next = vm.toInt(vm.listGet(units, i + 1), "UTF-16 unit");
                if (next >= 0xDC00 && next <= 0xDFFF) {
                    c = 0x10000 + ((c - 0xD800) << 10) + static_cast<uint32_t>(next - 0xDC00);
                    i++;
                }
            }
            appendCharacter(out, lone(c));
        }
        return vm.str(std::move(out));
    });
    // `first` and `second` joined, a high surrogate kept at the end of the one and a low one at
    // the start of the other made the pair's character, as joining JavaScript's strings does.
    define(vm, utf16, "join", 2, 2, [](VM& vm, int, Value* args) -> Value {
        ObjString* first = textOf(vm, args[0]);
        ObjString* second = textOf(vm, args[1]);
        if (first->length == 0) return args[1];
        if (second->length == 0) return args[0];
        const uint32_t end = first->at(first->length - 1), start = second->at(0);
        const bool meet = isKept(end) && isKept(start) && end - kKeptBase < 0x400 && start - kKeptBase >= 0x400;
        Characters out;
        if (!meet) {
            appendText(out, first);
            appendText(out, second);
            return vm.str(std::move(out));
        }
        out.append(first->slice(0, first->length - 1));
        appendCharacter(out, 0x10000 + ((end - kKeptBase) << 10) + (start - kKeptBase - 0x400));
        out.append(second->slice(1, second->length));
        return vm.str(std::move(out));
    });
}

}  // namespace ww
