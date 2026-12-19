// Included last, after its other includes, in each file of Frostfang's sound (src/frostfang/sound,
// in ff.exe alone; plans/jadegate-plan.html, part E6): the functions the file defines after it go
// in a section of the executable of their own (.wwa), which `ff build` leaves out of a program
// that plays no sound (D161), as it leaves out the rest of Frostfang (section_frostfang.h) from one
// that names none of it. See section_compiler.h.
// No include guard: each file that includes it is to have it.

#if defined(_MSC_VER)
#pragma code_seg(".wwa")
#endif
