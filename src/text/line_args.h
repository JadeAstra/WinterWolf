// What the natives that measure and draw a line of text are given of how it is laid out.
#pragma once

#include <algorithm>
#include <cstdint>
#include <utility>

#include "../vm.h"
#include "engine.h"

namespace ww::text {

// direction (0 to the right, 1 to the left, 2 as its first letter says), the room a tab takes
// and the room an object takes, or a list of each object's, in device pixels: the arguments from
// `at` on, if there are any.
inline LineStyle lineStyleOf(VM& vm, int count, Value* args, int at) {
    LineStyle style;
    if (count < at + 3) return style;
    const int64_t direction = vm.toInt(args[at], "direction");
    style.direction = direction == 0 ? Direction::LeftToRight : direction == 1 ? Direction::RightToLeft : Direction::ByText;
    style.tab = static_cast<int>(std::clamp<int64_t>(vm.toInt(args[at + 1], "tab"), 0, 1 << 20));
    auto room = [&](Value v) { return static_cast<int>(std::clamp<int64_t>(vm.toInt(v, "object"), 0, 1 << 20)); };
    if (args[at + 2].isObjType(ObjType::List)) {
        // The last is the room of those that the others do not reach.
        ObjList* list = asList(args[at + 2]);
        for (size_t i = 0; i + 1 < list->size(); i++) style.objects.push_back(room(vm.listGet(list, i)));
        if (list->size() > 0) style.object = room(vm.listGet(list, list->size() - 1));
    } else {
        style.object = room(args[at + 2]);
    }
    return style;
}

// The characters to draw, from one up to another: the two arguments from `at` on, or all.
inline std::pair<uint32_t, uint32_t> partOf(VM& vm, int count, Value* args, int at) {
    if (count < at + 2) return {0, UINT32_MAX};
    const int64_t from = vm.toInt(args[at], "from"), to = vm.toInt(args[at + 1], "to");
    return {static_cast<uint32_t>(std::clamp<int64_t>(from, 0, UINT32_MAX)), static_cast<uint32_t>(std::clamp<int64_t>(to, 0, UINT32_MAX))};
}

}  // namespace ww::text
