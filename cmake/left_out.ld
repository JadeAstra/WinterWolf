/* What a built program can be made without (D161), on Linux (2026-12-02): each part's code and
   constants, named by cmake/leave_out.cpp, put at the end of the segment of ww's code, after
   .fini, each in a section of its own from a page's start. `ww build` cuts the parts a program
   needs none of from the end of that segment, so they are in the order programs keep them: the
   window first (every Jade program), then WebP (Jade reads it), Frostfang's C++ (in ff alone,
   every game; plans/frostfang-plan.html, part F0), its sound (games that play any), Crypto, Tensor, the names of
   characters, ForeignCallback's slots (the first 256, the next 256, the last 512), Frostfang's serving to
   browsers (ff serve alone, which no built program keeps; plans/browser-plan.html, part W1), and the compiler
   side last (only a program that compiles as it runs keeps it).
   Each part's start is a symbol run.cpp and command.cpp look for; __ww_parts_end ends them all.
   The rest of GNU ld's own script stays as it is (INSERT). */
SECTIONS
{
  .wwt ALIGN(CONSTANT(MAXPAGESIZE)) : { PROVIDE_HIDDEN(__ww_part_wwt = .); *(.wwt) }
  .wwp ALIGN(CONSTANT(MAXPAGESIZE)) : { PROVIDE_HIDDEN(__ww_part_wwp = .); *(.wwp) }
  .wwq ALIGN(CONSTANT(MAXPAGESIZE)) : { PROVIDE_HIDDEN(__ww_part_wwq = .); *(.wwq) }
  .wwa ALIGN(CONSTANT(MAXPAGESIZE)) : { PROVIDE_HIDDEN(__ww_part_wwa = .); *(.wwa) }
  .wwy ALIGN(CONSTANT(MAXPAGESIZE)) : { PROVIDE_HIDDEN(__ww_part_wwy = .); *(.wwy) }
  .wwm ALIGN(CONSTANT(MAXPAGESIZE)) : { PROVIDE_HIDDEN(__ww_part_wwm = .); *(.wwm) }
  .wwn ALIGN(CONSTANT(MAXPAGESIZE)) : { PROVIDE_HIDDEN(__ww_part_wwn = .); *(.wwn) }
  .wwf ALIGN(CONSTANT(MAXPAGESIZE)) : { PROVIDE_HIDDEN(__ww_part_wwf = .); *(.wwf) }
  .wwg ALIGN(CONSTANT(MAXPAGESIZE)) : { PROVIDE_HIDDEN(__ww_part_wwg = .); *(.wwg) }
  .wwh ALIGN(CONSTANT(MAXPAGESIZE)) : { PROVIDE_HIDDEN(__ww_part_wwh = .); *(.wwh) }
  .wwr ALIGN(CONSTANT(MAXPAGESIZE)) : { PROVIDE_HIDDEN(__ww_part_wwr = .); *(.wwr) }
  .wwc ALIGN(CONSTANT(MAXPAGESIZE)) : { PROVIDE_HIDDEN(__ww_part_wwc = .); *(.wwc) PROVIDE_HIDDEN(__ww_parts_end = .); }
}
INSERT AFTER .fini;
