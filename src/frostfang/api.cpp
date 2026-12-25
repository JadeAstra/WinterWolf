// Frostfang's native layer as the library sees it: the built-in __frostfang, which lib/Frostfang
// is written on. In ff.exe alone (plans/frostfang-plan.html, part F0): ww.exe has none of it, and
// a program ff builds that names none of Frostfang has this file's code left out (.wwq).

#include <vector>

#include "../builtins.h"
#include "../vm.h"
#include "gamepad.h"

#include "../section_frostfang.h"  // last: this file's own code goes in its section (D161)

namespace ww::frostfang {
void (*padsSource)(std::vector<PadState>& pads) = nullptr;
}

namespace ww {

void registerFrostfangDrawing(VM& vm, ObjClass* lib);  // draw.cpp
void registerFrostfangSpace(VM& vm, ObjClass* lib);    // space.cpp

void registerFrostfang(VM& vm) {
    ObjClass* lib = vm.alloc<ObjClass>(vm.intern("frostfang"));
    auto def = [&](const char* name, int minArgs, int maxArgs, NativeFn fn) {
        lib->statics.set(vm.intern(name), Value::object(vm.alloc<ObjNative>(std::string("frostfang.") + name, minArgs, maxArgs, fn)));
    };

    // ---- Game controllers (gamepad.h) ----
    // pads(): for each of the places, ten values: connected, its name (null where not), the
    // buttons held (bit 1 << PadButton's place), the six axes, whether it can rumble.
    def("pads", 0, 0, [](VM& vm, int, Value*) -> Value {
        std::vector<frostfang::PadState> pads;
        if (frostfang::padsSource != nullptr)
            frostfang::padsSource(pads);  // served to browsers: the pages' (src/frostfang/serve)
        else
            frostfang::padsPoll(pads);
        ObjList* list = newList(vm);
        TempRoot keep(vm, Value::object(list));
        for (const frostfang::PadState& pad : pads) {
            list->values().push_back(Value::boolean(pad.connected));
            list->values().push_back(pad.connected ? vm.str(pad.name) : Value::null());
            list->values().push_back(Value::integer(pad.buttons));
            for (float a : pad.axes) list->values().push_back(Value::number(a));
            list->values().push_back(Value::boolean(pad.canRumble));
        }
        return Value::object(list);
    });
    // padRumble(place, low, high, millis): its motors, 0 to 1 each.
    def("padRumble", 4, 4, [](VM& vm, int, Value* args) -> Value {
        frostfang::padRumble(vm.toInt32(args[0], "place"), static_cast<float>(vm.toNumber(args[1], "low")),
                             static_cast<float>(vm.toNumber(args[2], "high")), vm.toInt32(args[3], "millis"));
        return Value::null();
    });

    // ---- Drawing for games: sprites, marks and shaders (draw.cpp) ----
    registerFrostfangDrawing(vm, lib);
    // ---- Drawing in three dimensions, with Vulkan (space.cpp) ----
    registerFrostfangSpace(vm, lib);

    // Those native code calls itself (ObjNative::leaf, 0.9.50371): they run no WinterWolf code, whatever they are given.
    for (const char* name : {"pads", "marksLook", "shaderUniforms", "shaderSet", "shaderDraw", "marksMake", "marksDraw", "spriteTransform", "sprite"})
        asNative(*lib->statics.find(vm.intern(name)))->leaf = true;
    vm.defineGlobal("__frostfang", Value::object(lib));
    vm.markNotParallel("__frostfang");
}

}  // namespace ww
