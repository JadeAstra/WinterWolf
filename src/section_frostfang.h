// Included last, after its other includes, in each file of Frostfang's C++ (src/frostfang, in
// ff.exe alone: plans/frostfang-plan.html): the functions the file defines after it go in a
// section of the executable of their own, which `ff build` leaves out of a program that names
// none of Frostfang (D161). See section_compiler.h. Clang's build then puts all else those files
// make (templates, constants, unwind data) there too (cmake/leave_out.cpp).
// No include guard: each file that includes it is to have it.

#if defined(_MSC_VER)
#pragma code_seg(".wwq")
#endif
