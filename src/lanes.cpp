// std's Float4, Float2, Mask4 and Mask2 (src/std/numbers4.ww) in the VM: their operations done here at once, with the answers the
// methods written there give, not by a call of each (0.9.50408). A method that makes a Float4 of eight fields read is some twenty
// instructions, 600 ns; here 30. Native code has its own steps for them (native/wide_steps.inc); this is for the program's first
// seconds, before there is any, and for the code native code does not take.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <string>
#include <string_view>

#include "vm.h"

namespace ww {

namespace {

enum Lanes : uint8_t {
    NotAsked, NoLanes, Add, Sub, Mul, Div, Neg, Abs, Sqrt, Below, AtMost, Above, AtLeast, Same, Low, High, Firsts, Lasts, Sum, Write,
    Pick, Both, Either, Turned, Read, All, Of, Min, Max
};

Lanes lanesOf(std::string_view name, uint8_t several, bool ofClass, int argc) {
    const bool mask = several == 2 || several == 4;
    if (ofClass) {
        if (mask) return NoLanes;
        if (argc == 2 && name == "read") return Read;
        if (argc == 1 && name == "all") return All;
        if (argc == (several == 1 ? 4 : 2) && name == "of") return Of;
        if (argc == 2 && name == "min") return Min;
        if (argc == 2 && name == "max") return Max;
        return NoLanes;
    }
    if (mask) {
        if (argc == 2 && name == "pick") return Pick;
        if (argc == 1 && name == "both") return Both;
        if (argc == 1 && name == "either") return Either;
        if (argc == 0 && name == "turned") return Turned;
        return NoLanes;
    }
    if (argc == 1 && name.size() > 1 && name[1] == '(') return name[0] == '+' ? Add : name[0] == '-' ? Sub : name[0] == '*' ? Mul : name[0] == '/' ? Div : NoLanes;
    if (argc == 0) return name == "unary-" ? Neg : name == "abs" ? Abs : name == "sqrt" ? Sqrt : name == "sum" ? Sum : NoLanes;
    if (argc == 2) return name == "write" ? Write : NoLanes;
    if (argc != 1) return NoLanes;
    static constexpr std::pair<std::string_view, Lanes> kNames[] = {{"below", Below}, {"atMost", AtMost}, {"above", Above}, {"atLeast", AtLeast}, {"same", Same},
                                                                    {"low", Low},     {"high", High},     {"firsts", Firsts}, {"lasts", Lasts}};
    for (const auto& [word, op] : kNames)
        if (name == word) return several == 3 && (op == Low || op == High) ? NoLanes : op;
    return NoLanes;
}

// What each does, of N numbers of the type F.
template <typename F, int N>
void sum(Lanes op, const F* a, const F* b, F* to) {
    switch (op) {
        case Add: for (int k = 0; k < N; k++) to[k] = a[k] + b[k]; break;
        case Sub: for (int k = 0; k < N; k++) to[k] = a[k] - b[k]; break;
        case Mul: for (int k = 0; k < N; k++) to[k] = a[k] * b[k]; break;
        case Div: for (int k = 0; k < N; k++) to[k] = a[k] / b[k]; break;
        case Min: for (int k = 0; k < N; k++) to[k] = a[k] < b[k] ? a[k] : b[k]; break;
        case Max: for (int k = 0; k < N; k++) to[k] = a[k] > b[k] ? a[k] : b[k]; break;
        case Neg: for (int k = 0; k < N; k++) to[k] = -a[k]; break;
        case Abs: for (int k = 0; k < N; k++) to[k] = std::fabs(a[k]); break;
        case Sqrt: for (int k = 0; k < N; k++) to[k] = std::sqrt(a[k]); break;
        case Low: for (int k = 0; k < N / 2; k++) to[2 * k] = a[k], to[2 * k + 1] = b[k]; break;
        case High: for (int k = 0; k < N / 2; k++) to[2 * k] = a[N / 2 + k], to[2 * k + 1] = b[N / 2 + k]; break;
        case Firsts: for (int k = 0; k < N / 2; k++) to[k] = a[k], to[N / 2 + k] = b[k]; break;
        case Lasts: for (int k = 0; k < N / 2; k++) to[k] = a[N / 2 + k], to[N / 2 + k] = b[N / 2 + k]; break;
        default: break;
    }
}
template <typename F, int N>
void compare(Lanes op, const F* a, const F* b, uint8_t* to) {
    for (int k = 0; k < N; k++)
        to[k] = op == Below ? a[k] < b[k] : op == AtMost ? a[k] <= b[k] : op == Above ? a[k] > b[k] : op == AtLeast ? a[k] >= b[k] : a[k] == b[k];
}

const bool kOff = std::getenv("WW_LANES_VM") != nullptr, kNoSpare = std::getenv("WW_LANES_NO_SPARE") != nullptr;

}  // namespace

// `function`, of the class `cls` (several != 0), called `name`, with `at[0]` the receiver or the class and `argc` arguments after it:
// done, what it gives in `out`; or false, for the function itself to do (anything out of the usual: what is no such value, an item
// not in the list, a list of another core's). `spare`: a box nobody else has, for what it makes where that is of its class; or null.
bool VM::lanesDirect(const FunctionProto& function, ObjClass* cls, const ObjString* name, const Value* at, int argc, ObjValue* spare, Value& out) {
    const bool ofClass = at[0].isObjType(ObjType::Class);
    std::atomic_ref<uint8_t> known(const_cast<uint8_t&>(function.lanes));
    Lanes op = static_cast<Lanes>(known.load(std::memory_order_relaxed));
    if (op == NotAsked) known.store(op = kOff ? NoLanes : lanesOf(name->utf8(), cls->several, ofClass, argc), std::memory_order_relaxed);
    if (op == NoLanes || pendingEnums_ != 0 || cls->paired == nullptr) return false;
    const bool four = cls->several <= 2;
    const size_t width = four ? 4 : 8, count = four ? 4 : 2;
    ObjClass* const numbers = cls->several == 1 || cls->several == 3 ? cls : cls->paired;
    ObjClass* const masks = numbers->paired;
    // The box for what it makes: the spare one, or one kept; the spare one kept where it is not of the class.
    const auto keep = [&] {
        if (spare != nullptr && !kNoSpare) lanesKept_[spare->cls->several - 1] = spare;
    };
    const auto box = [&](ObjClass* of) {
        if (kNoSpare) return newValue(of);
        if (spare != nullptr && spare->cls == of) return spare;
        keep();
        ObjValue*& kept = lanesKept_[of->several - 1];
        if (kept == nullptr) return newValue(of);
        ObjValue* const got = kept;
        kept = nullptr;
        return got;
    };
    // The most of them first: two Float4s, or two Float2s, to one of the same, each in its box or in a frame's place.
    if (op >= Add && op <= Mul || op >= Low && op <= Lasts) {
        const Value &p = at[0], &q = at[1];
        const auto quick = [&](const Value& v) -> const uint8_t* {
            if (v.isObjType(ObjType::Value)) return static_cast<const ObjValue*>(v.as.obj)->cls == cls ? static_cast<const ObjValue*>(v.as.obj)->data() : nullptr;
            if (v.kind == ValueKind::Ref && v.refDepth == 0 && v.refOffset == 0 && v.as.obj->type == ObjType::Places)
                return static_cast<const ObjPlace*>(v.as.obj)->cls == cls ? static_cast<const ObjPlace*>(v.as.obj)->data() : nullptr;
            return nullptr;
        };
        const uint8_t *const x = quick(p), *const y = quick(q);
        if (x != nullptr && y != nullptr && cls == numbers) {
            alignas(16) float g[4], h[4], r[4];
            std::memcpy(g, x, 16);
            std::memcpy(h, y, 16);
            if (four) {
                sum<float, 4>(op, g, h, r);
            } else {
                double gd[2], hd[2], rd[2];
                std::memcpy(gd, g, 16);
                std::memcpy(hd, h, 16);
                sum<double, 2>(op, gd, hd, rd);
                std::memcpy(r, rd, 16);
            }
            ObjValue* const made = box(cls);
            std::memcpy(made->data(), r, 16);
            out = Value::object(made);
            return true;
        }
    }
    // A value's bytes, of the class `of`: in its box, or where it is kept.
    const auto bytesOf = [&](const Value& v, const ObjClass* of) -> const uint8_t* {
        if (v.isObjType(ObjType::Value)) return asValue(v)->cls == of ? asValue(v)->data() : nullptr;
        if (v.isRef() && v.refDepth == 0 && refClassOrNull(v) == of) return refQuickly(v, false);
        return nullptr;
    };
    alignas(16) uint8_t a[16] = {}, b[16] = {}, to[16] = {};
    const auto take = [&](const Value& v, const ObjClass* of, uint8_t* into) {
        const uint8_t* const from = bytesOf(v, of);
        if (from == nullptr) return false;
        if (of != masks) std::memcpy(into, from, 16);
        else if (four) std::memcpy(into, from, 4);
        else std::memcpy(into, from, 2);
        return true;
    };
    const auto number = [&](const Value& v, uint8_t* into, size_t k) {
        if (!v.isFloat() && !v.isInt()) return false;
        const double d = v.isFloat() ? v.as.d : static_cast<double>(v.as.i);
        if (four) {
            const float f = static_cast<float>(d);
            std::memcpy(into + 4 * k, &f, 4);
        } else {
            std::memcpy(into + 8 * k, &d, 8);
        }
        return true;
    };
    const auto work = [&] {
        if (four) sum<float, 4>(op, reinterpret_cast<const float*>(a), reinterpret_cast<const float*>(b), reinterpret_cast<float*>(to));
        else sum<double, 2>(op, reinterpret_cast<const double*>(a), reinterpret_cast<const double*>(b), reinterpret_cast<double*>(to));
    };
    // The bytes of `count` items of a list, from `index` on.
    const auto items = [&](const Value& list, const Value& index, bool write) -> uint8_t* {
        if (!list.isObjType(ObjType::List) || !index.isInt()) return nullptr;
        ObjList* const l = asList(list);
        if (write ? l->core != coreId_ || l->frozen != 0 : l->core != 0 && l->core != coreId_) return nullptr;
        PackedItems* const pack = l->pack.get();
        if (pack == nullptr || pack->nullable || pack->width != width || (four ? pack->store != ListStore::Narrow || pack->narrow != Narrow::Float32 : pack->store != ListStore::Floats))
            return nullptr;
        if (index.as.i < 0 || pack->count < count || static_cast<uint64_t>(index.as.i) > pack->count - count) return nullptr;
        return pack->block.data() + static_cast<size_t>(index.as.i) * width;
    };
    ObjClass* gives = numbers;
    switch (op) {
        case Add: case Sub: case Mul: case Div:
            if (!take(at[0], numbers, a)) return false;
            if (at[1].isFloat() || at[1].isInt()) {
                for (size_t k = 0; k < count; k++) number(at[1], b, k);
            } else if (!take(at[1], numbers, b)) {
                return false;
            }
            work();
            break;
        case Neg: case Abs: case Sqrt:
            if (!take(at[0], numbers, a)) return false;
            work();
            break;
        case Low: case High: case Firsts: case Lasts:
            if (!take(at[0], numbers, a) || !take(at[1], numbers, b)) return false;
            work();
            break;
        case Min: case Max:
            if (!take(at[1], numbers, a) || !take(at[2], numbers, b)) return false;
            work();
            break;
        case Below: case AtMost: case Above: case AtLeast: case Same:
            if (!take(at[0], numbers, a) || !take(at[1], numbers, b)) return false;
            if (four) compare<float, 4>(op, reinterpret_cast<const float*>(a), reinterpret_cast<const float*>(b), to);
            else compare<double, 2>(op, reinterpret_cast<const double*>(a), reinterpret_cast<const double*>(b), to);
            gives = masks;
            break;
        case Sum: {
            if (!take(at[0], numbers, a)) return false;
            double all = 0;
            for (size_t k = 0; k < count; k++) {
                const double one = four ? static_cast<double>(reinterpret_cast<const float*>(a)[k]) : reinterpret_cast<const double*>(a)[k];
                all = k == 0 ? one : all + one;
            }
            keep();
            out = Value::number(all);
            return true;
        }
        case Write: {
            uint8_t* const into = items(at[1], at[2], true);
            if (into == nullptr || !take(at[0], numbers, a)) return false;
            std::memcpy(into, a, 16);
            keep();
            out = Value::null();
            return true;
        }
        case Read: {
            const uint8_t* const from = items(at[1], at[2], false);
            if (from == nullptr) return false;
            std::memcpy(to, from, 16);
            break;
        }
        case All:
            for (size_t k = 0; k < count; k++)
                if (!number(at[1], to, k)) return false;
            break;
        case Of:
            for (size_t k = 0; k < count; k++)
                if (!number(at[1 + k], to, k)) return false;
            break;
        case Pick: {
            uint8_t which[16];
            if (!take(at[0], masks, which) || !take(at[1], numbers, a) || !take(at[2], numbers, b)) return false;
            for (size_t k = 0; k < count; k++) std::memcpy(to + k * width, (which[k] != 0 ? a : b) + k * width, width);
            break;
        }
        case Both: case Either: case Turned:
            if (!take(at[0], masks, a) || (op != Turned && !take(at[1], masks, b))) return false;
            for (size_t k = 0; k < count; k++) to[k] = op == Both ? a[k] & b[k] : op == Either ? a[k] | b[k] : a[k] ^ 1;
            gives = masks;
            break;
        default: return false;
    }
    ObjValue* const made = box(gives);
    if (gives != masks) std::memcpy(made->data(), to, 16);
    else if (four) std::memcpy(made->data(), to, 4);
    else std::memcpy(made->data(), to, 2);
    out = Value::object(made);
    return true;
}

}  // namespace ww
