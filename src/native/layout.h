// What native code's steps (steps.cpp, steps_x64.cpp) read of the VM's objects, as byte offsets,
// kept apart from the VM's headers (the steps were once compiled on their own, as stencils). Each
// number is checked against the VM's own structures when ww.exe is built (native.cpp, by
// static_assert; and std::vector's layout by `ww --native-check`), so a change to an object
// stops the build rather than reading the wrong bytes.
#pragma once

#include <atomic>
#include <cstdint>
#include <cstring>

namespace ww::native {
// A way from one region of a function straight into another, no VM between (step link, 0.10.00002): what a way out at `head` that is no
// miss goes on to, while a region has its way in there: a loop's region at the loop a whole function's leaves to it, the function's again
// where the loop ends. Before, a function whose work is one long loop left for the VM at it on every call from native code, and was
// dropped as a callee. Never changed once a cell (FunctionProto::NativeLinkCell) holds it, and kept as long as the function is; a cell's
// word 0: out to the VM.
// Two words, what going on through it reads, and its rest apart (0.10.00002): a program going through a hundred such ways in turn read three
// lines of 64 bytes at each, the cell its own and the link across two; now four of either to a line (takeWords), and the rest where it counts.
// Memory in the first two gigabytes, kept for good, where an instruction can name a place in it in four bytes; null where there is none to be
// had (code.cpp).
void* lowMemory(size_t bytes);
void* takeWords();  // sixteen bytes, side by side with those taken before and after: bytecode.cpp
void giveWords(void* words);
// Places in programs that read a field and have met objects of more than one layout, by their caches' addresses (0.10.00002): more than nothing
// where one has, or another whose address falls together with it. A read elsewhere makes sure of its object's layout for the reads after it
// (Step::pins), and goes to the VM where it is not the one it saw; here none does.
inline uint64_t mixedPlaces[65536] = {};
inline uint64_t& mixedPlace(const void* cache) { return mixedPlaces[(reinterpret_cast<uintptr_t>(cache) >> 3) * 0x9E3779B97F4A7C15ull >> 48]; }
// A read there by the VM of an object of layout `shape`, the place's cache saying `had`: noted where that was of another.
inline void seenAnother(const void* cache, uint64_t had, uint32_t shape) {
    if (had >> 32 != 0 && had >> 63 == 0 && had >> 32 != shape) std::atomic_ref<uint64_t>(mixedPlace(cache)).store(1, std::memory_order_relaxed);
}
struct NativeLinkRest {
    uint32_t* misses;
    uint64_t* entries;   // of one that counts what it runs, at its start: gone into once more, till `entriesNext`, where the VM looks
    const uint64_t* entriesNext;
    uint64_t* asks;  // and its word that is 2 where it left for its counts
    uint32_t head;
};
struct NativeLink {
    // How: whether the start of its context's heldAt is to be nothing first (NativeRegion::looks), and whether it counts (`entries`).
    static constexpr uint64_t kClears = 1, kCounts = 2, kHow = 7;
    static constexpr int kCodeAt = 8;
    void* code;
    uint64_t how;  // and in the bits above, its rest's address
    NativeLinkRest* rest() const { return reinterpret_cast<NativeLinkRest*>(static_cast<uintptr_t>(how & ~kHow)); }
    NativeLink(void* c, NativeLinkRest* r, bool clears) : code(c), how(reinterpret_cast<uintptr_t>(r) | (clears ? kClears : 0) | (r->entries != nullptr ? kCounts : 0)) {}
    // The word its cell holds for it (0.10.00002): all that going on through it reads, its code's address and how, in the cell's own line; the link
    // itself only where the one gone into counts. Never 0. Its context's `linked` is that word too, by which the VM finds the region.
    uint64_t word() const { return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(code)) << kCodeAt | (how & kHow); }
    static void* codeOf(uint64_t word) { return reinterpret_cast<void*>(static_cast<uintptr_t>(word >> kCodeAt)); }
    ~NativeLink() { delete rest(); }
    NativeLink(const NativeLink&) = delete;
    NativeLink& operator=(const NativeLink&) = delete;
    static void* operator new(size_t) { return takeWords(); }
    static void operator delete(void* p) { giveWords(p); }
};
static_assert(sizeof(NativeLink) == 16 && alignof(NativeLinkRest) == 8);
// What a call from native code reads and writes of its callee (FunctionProto::nativeCalled), side by side with other
// functions' (0.10.00002: in the prototype, a line each).
struct NativeCalled {
    void* code = nullptr;
    uint64_t made = 0;
    static void* operator new(size_t) { return takeWords(); }
    static void operator delete(void* p) { giveWords(p); }
};
static_assert(sizeof(NativeCalled) == 16);
// A function's own, where they are as long as it lives: one moved into another gives it what they say.
struct NativeCalledWords {
    NativeCalled* const words = new NativeCalled;
    NativeCalledWords() = default;
    ~NativeCalledWords() { delete words; }
    NativeCalledWords(NativeCalledWords&& o) { *words = *o.words; }
    NativeCalledWords& operator=(NativeCalledWords&& o) {
        *words = *o.words;
        return *this;
    }
    NativeCalled* operator->() const { return words; }
};
}  // namespace ww::native

namespace ww::native::layout {

// A value: its kind in the first byte, its payload 8 bytes in.
constexpr int kValueSize = 16, kValuePayload = 8;
constexpr uint8_t kKindNull = 0, kKindBool = 1, kKindInt = 2, kKindFloat = 3, kKindObj = 4, kKindByte = 10;

// Every object (Obj): what it is, the core of a parallel section that owns it (0: shared), and
// whether it is frozen.
constexpr int kObjType = 16, kObjCore = 17, kObjFrozen = 18, kObjOutside = 19;
constexpr uint8_t kTypeList = 1, kTypeBytes = 12;

// A list (ObjList): its packed items, a pointer (null where the list is not packed).
constexpr int kListPack = 32;
// What it was made to hold (ObjList::type, an ObjTypeInfo), just before.
constexpr int kListType = 24;
// A string (ObjString, ObjType::String): its length in characters.
constexpr uint8_t kTypeString = 0;
constexpr int kStringLength = 32;
// A string's characters (ObjString::units_, a std::string) and its hash (bit 32 set where it has
// been worked out; ObjString::hash_), for native code's probing of string keys (2026-11-16).
constexpr int kStringUnits = 40, kStringHash = 72, kStringWidth = 25;
// The first character's address in a std::string, by the standard library's layout: MSVC's keeps
// up to 15 bytes in the object itself, a pointer past that (its room 8 bytes after its size);
// libstdc++'s always a pointer first. Checked as ww starts its native code (native.cpp,
// stringAsRead): where it does not hold, no step reads a string's characters.
inline const uint8_t* stringUnits(const uint8_t* s) {
#if defined(_MSC_VER)
    uint64_t room;
    std::memcpy(&room, s + 24, 8);
    if (room < 16) return s;
#endif
    const uint8_t* p;
    std::memcpy(&p, s, 8);
    return p;
}
// A type (ObjTypeInfo): its class, and its arguments (a std::vector, its first one's address first).
constexpr int kTypeInfoCls = 32, kTypeInfoArgs = 40;
// A class (ObjClass): its number among the value types kept in the value itself (0 for none), and its number
// in method calls' caches and tables (ObjClass::callId, never two classes' alike: emitter plan part 7.4). The
// standard library's containers before it differ in size: MSVC's and libstdc++'s.
#if defined(_MSC_VER)
constexpr int kClassSmallId = 828;
constexpr int kClassCallId = 1120;
#else
constexpr int kClassSmallId = 796;
constexpr int kClassCallId = 1088;
#endif
// A map's or a set's table (ObjMap::map, ObjSet::items, a ValueMap), and a set's map where it is a
// view of one; in the table, the entries (a std::vector of Entry: a key, a value, whether it is
// live, its hash), the slots (a std::vector of uint32_t: an entry's place plus one, 0 empty,
// all ones gone), the live entries' count and the shift for the first slot a hash tries.
constexpr int kTableAt = 24, kSetViewOf = 104;
constexpr uint8_t kTypeMapObj = 2, kTypeSetObj = 17;  // ObjType::Map, ObjType::Set
constexpr int kTableEntries = 0, kTableSlots = 24, kTableLive = 48, kTableShift = 56;
constexpr int kEntrySize = 40, kEntryValue = 16, kEntryLive = 32, kEntryHash = 36;
// The table's version (moved on with every key added or taken out), a set's flags where it is a
// view (of the map's entries, of its values), and the version an iterator began with.
constexpr int kTableVersion = 64, kSetEntries = 112, kSetValues = 113, kIterVersion = 64;
// Packed items (PackedItems): how they are kept, whether any may be null, how many there are,
// and the block holding them (a std::vector: its first item's address first).
constexpr int kPackStore = 0, kPackNullable = 1, kPackCount = 24, kPackBlock = 40;
// Where nullable: a bit per item, set where it is null (a std::vector of words, its first one's address first).
constexpr int kPackNulls = 64;
constexpr uint8_t kStoreInts = 1, kStoreFloats = 2, kStoreBools = 3;  // ListStore's Ints, Floats, Bools (a byte each, 0 or 1)
// A list of a value type's items: the bytes an item takes, and the value type (an ObjClass).
constexpr int kPackWidth = 4, kPackItemClass = 32;
constexpr uint8_t kStoreItems = 5;
// A list of narrow items (List<byte>, ...): ListStore::Narrow, what each is at kPackNarrow.
constexpr uint8_t kStoreNarrow = 4, kNarrowByte = 1;
// And the whole numbers of two and four bytes (Narrow's Int16, Int32, Uint16, Uint32, 2026-11-18),
// read and set by native code as ints; a list of them looked at once says so as 16 + which.
constexpr uint8_t kNarrowInt16 = 3, kNarrowInt32 = 4, kNarrowUint16 = 5, kNarrowUint32 = 6, kHeldNarrow = 16;
// And a List<float32>'s 32-bit floats, read as floats and set rounded to the nearest (0.9.50381).
constexpr uint8_t kNarrowFloat32 = 7;
// A captured variable's cell (ObjUpvalue): where its value is.
constexpr int kUpvalueLocation = 24;
// A function (ObjClosure, ObjType::Closure): its prototype, and the cells of the variables it captures (a
// std::vector, its first item's address first) (2026-12-04: a captured function called by its prototype, CallInfo::captured).
constexpr uint8_t kTypeClosure = 4;
constexpr int kClosureProto = 24, kClosureUpvalues = 32;
constexpr int kPackNarrow = 2;

// Bytes (ObjBytes): a std::vector of bytes, its first byte's address, then the end's.
constexpr int kBytesData = 24;

// A list's own items where it is not packed: a std::vector of values.
constexpr int kListItems = 40;

// An iterator (ObjIterator): what it goes through (a value), and the next item's index.
constexpr int kIterSource = 24, kIterIndex = 40, kIterEnd = 72, kIterStop = 80;
// (Over a range, 0.9.50321: its next number and how many are left, and the range's step, an ObjRange's.)
constexpr int kIterNextValue = 48, kIterRemaining = 56, kRangeStep = 40;
constexpr uint8_t kTypeRange = 3;
constexpr uint8_t kTypeIterator = 11;

// An object of a class (ObjInstance): its layout's number, and after the object itself the bits
// saying which of its fields kept as payloads alone hold one (payloadData). A field is where a
// place's cache says (GetProp's: the layout in its top 32 bits, the field's offset in the 16
// below, 0x80 for a payload alone with its kind in the low 2 bits).
constexpr uint8_t kTypeInstance = 8;
constexpr int kInstShape = 32, kInstData = 48;
constexpr int kInstClass = 24;  // its class (ObjInstance::cls)
constexpr int kInstConstructing = 40;  // whether it is being made (ObjInstance::constructing, 0.9.50277: cleared where native code made it, mkblank)
constexpr int kClassSuper = 48;  // a class's parent (ObjClass::super; before any std container, alike everywhere)
constexpr uint8_t kKindUndefined = 5, kKindRef = 7;
// A value of a value type (M9.5 B1): a Ref (the object holding it, a list of items say, the item's
// position, the place in the item and how deep it is) or a Small value (its bytes in the payload,
// its type's number); a list's items' own type and where in an item it is kept (G4); and the
// object a frame keeps its variables' values in.
constexpr uint8_t kKindSmall = 8;
constexpr uint8_t kKindChar = 9;  // a char, which equals a string of it alone as a key
constexpr int kRefDepth = 1, kRefOffset = 2, kRefIndex = 4;
constexpr int kPackItemType = 16, kPackTypeSlot = 8;
constexpr uint8_t kTypePlaces = 19;
constexpr uint8_t kTypeValue = 16;  // a value of a value type in a box (ObjValue, 2026-11-15)
constexpr uint8_t kTypeIdInt = 1, kTypeIdFloat = 2;
// A place of a frame's (ObjPlace): the class of the value it holds, that value's own type (null
// for none), and where its bytes start (2026-11-13: a value made where a call leaves it).
constexpr int kPlaceClass = 24, kPlaceType = 32, kPlaceData = 40;
// A value of a value type in a box (ObjValue): its fields' bytes, as a place keeps them (2026-11-15).
constexpr int kValueData = 40;
// The places a line of execution keeps values of its frames' variables in (PlaceArena), each
// this many bytes on from the one before: a frame's place k is k strides down from its first.
constexpr int kPlaceStride = 104, kPlaceBytes = 64;

// How many times round a region made first counts what it runs before it is made again from the
// counts (registers-plan.html part B, 2026-11-17): its back edge leaves for the VM at this count.
constexpr uint64_t kCountedRounds = 1000;

// A thread's pool of blocks (objectMemory::Pool, value.h), as part 11's mkobjq takes one: its lists of free blocks, one
// for each 16 bytes of size up to kPoolLargest, then what is left of its chunk (from where, to where).
constexpr int kPoolLargest = 512, kPoolFree = 0, kPoolCut = 8 * (kPoolLargest / 16 + 1), kPoolCutEnd = kPoolCut + 8;

}  // namespace ww::native::layout
