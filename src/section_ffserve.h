// Included last, after its other includes, in each file of Frostfang's serving to browsers
// (src/frostfang/serve, in ff.exe alone; plans/browser-plan.html, part W1): the functions the file
// defines after it go in a section of the executable of their own (.wwr), which `ff build` leaves out
// of every program it builds (a game is served from its source, by ff.exe itself: D161). See
// section_compiler.h.
// No include guard: each file that includes it is to have it.

#if defined(_MSC_VER)
#pragma code_seg(".wwr")
#endif
