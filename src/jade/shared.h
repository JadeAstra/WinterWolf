// What Jade's native layer lends to drawing done beside its own: Frostfang's sprites, marks and
// shaders (jadegate-plan.html, part E2), which draw into the pictures Jade keeps, with the checks
// Jade's own drawing calls make.
#pragma once

#include "../value.h"

namespace ww {
class VM;
}

namespace ww::jade {

class Renderer;

// The renderer, as Jade's drawing calls reach it: from the main thread only, and an error if there
// is nothing to draw with here.
Renderer& drawingRenderer(VM& vm);
// A picture by the value Jade gives for it (a Surface's handle, an Image's copy on the card from
// imageCard, a window's number), checked as Jade checks it: code in a sandbox reaches only the
// pictures made in it, and draws from an image's copy but never on it. An error if it has been
// disposed of.
int drawingSurface(VM& vm, Value picture, bool write);
// A surface made for a program (Renderer::adoptSurface), as the value a program has for one of its own
// making (surfaceCreate): the code running now may draw on it, the collector lets go of it.
Value drawingValue(VM& vm, int surface);

}  // namespace ww::jade
