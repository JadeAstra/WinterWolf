cmake_minimum_required(VERSION 3.20)
# The version goes up with each milestone of plans/gui-plan.html: M1 is 0.1.0, M2 is 0.2.0,
# M3.5 is 0.3.5, M4 is 0.4.0, M5 is 0.5.0, M6 is 0.6.0, M6.5 is 0.6.5, M6.6 is 0.6.6, M6.6.2 is
# 0.6.6.2, M6.7 is 0.6.7, M7 is 0.7.0, M8 is 0.8.0, M9.5 (native code, plans/native-plan.html) is 0.9.5,
# M9 and M10 together (plans/M10-plan.html) are 0.10.0.
# Between milestones each minor build counts up after it (the user, 2026-11-17): 0.9.5001, 0.9.5002... and after 0.10.0:
# 0.10.00001, 0.10.00002...
project(WinterWolf VERSION 0.10.00038 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# How many compilers a build with Ninja runs at once, whatever -j says (the user, 2026-12-25, of a build that held a
# computer's 32 threads: "cpu is at 100"): a quarter of the processor's threads, but at least 8. WW_BUILD_JOBS, given to
# cmake or in the environment as it configures, sets another number; 0 is no limit.
cmake_host_system_information(RESULT WW_THREADS QUERY NUMBER_OF_LOGICAL_CORES)
math(EXPR WW_JOBS "${WW_THREADS} / 4")
if(WW_JOBS LESS 8)
  set(WW_JOBS 8)
endif()
if(DEFINED WW_BUILD_JOBS)
  set(WW_JOBS "${WW_BUILD_JOBS}")
elseif(DEFINED ENV{WW_BUILD_JOBS})
  set(WW_JOBS "$ENV{WW_BUILD_JOBS}")
endif()
if(WW_JOBS GREATER 0)
  set_property(GLOBAL PROPERTY JOB_POOLS ww_compile=${WW_JOBS})
  set(CMAKE_JOB_POOL_COMPILE ww_compile)
endif()

# Link the C++ runtime into the executable: ww.exe, and the programs that
# `ww build --exe` makes from it, then run on machines without Visual Studio's runtime.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# The standard library is written in WinterWolf (src/std/*.ww) and carried inside ww.exe.
file(GLOB WW_STD CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/std/*.ww")
list(SORT WW_STD)
string(REPLACE ";" "|" WW_STD_ARG "${WW_STD}")
add_custom_command(
  OUTPUT "${CMAKE_BINARY_DIR}/std_source.cpp"
  COMMAND ${CMAKE_COMMAND} "-DOUT=${CMAKE_BINARY_DIR}/std_source.cpp" "-DFILES=${WW_STD_ARG}"
          -P "${CMAKE_SOURCE_DIR}/cmake/embed.cmake"
  DEPENDS ${WW_STD} "${CMAKE_SOURCE_DIR}/cmake/embed.cmake"
  COMMENT "Packing the standard library"
  VERBATIM)

# The libraries that come with WinterWolf (lib/: Jade) are carried inside ww.exe too
# (2026-11-18), so that a lone ww.exe runs a program that imports them; a lib folder beside it,
# where there is one, is looked in first (src/command.cpp, libraryPaths).
# Frostfang's (lib/Frostfang) is carried by ff.exe alone, beside them (plans/frostfang-plan.html,
# part F0): ww.exe has none of it.
file(GLOB_RECURSE WW_LIB_ALL RELATIVE "${CMAKE_SOURCE_DIR}/lib" CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/lib/*")
list(SORT WW_LIB_ALL)
set(WW_LIB)
set(FF_LIB)
foreach(file ${WW_LIB_ALL})
  if(file MATCHES "^Frostfang/")
    list(APPEND FF_LIB ${file})
  else()
    list(APPEND WW_LIB ${file})
  endif()
endforeach()
string(REPLACE ";" "|" WW_LIB_ARG "${WW_LIB}")
string(REPLACE ";" "|" FF_LIB_ARG "${FF_LIB}")
list(TRANSFORM FF_LIB PREPEND "${CMAKE_SOURCE_DIR}/lib/" OUTPUT_VARIABLE FF_LIB_FILES)
add_custom_command(
  OUTPUT "${CMAKE_BINARY_DIR}/ff_lib_source.cpp"
  COMMAND ${CMAKE_COMMAND} "-DOUT=${CMAKE_BINARY_DIR}/ff_lib_source.cpp" "-DROOT=${CMAKE_SOURCE_DIR}/lib" "-DFILES=${FF_LIB_ARG}" -DEXTRA=ON
          -P "${CMAKE_SOURCE_DIR}/cmake/embed_lib.cmake"
  DEPENDS ${FF_LIB_FILES} "${CMAKE_SOURCE_DIR}/cmake/embed_lib.cmake"
  COMMENT "Packing Frostfang's library, for ff.exe"
  VERBATIM)
list(TRANSFORM WW_LIB PREPEND "${CMAKE_SOURCE_DIR}/lib/" OUTPUT_VARIABLE WW_LIB_FILES)
add_custom_command(
  OUTPUT "${CMAKE_BINARY_DIR}/lib_source.cpp"
  COMMAND ${CMAKE_COMMAND} "-DOUT=${CMAKE_BINARY_DIR}/lib_source.cpp" "-DROOT=${CMAKE_SOURCE_DIR}/lib" "-DFILES=${WW_LIB_ARG}"
          -P "${CMAKE_SOURCE_DIR}/cmake/embed_lib.cmake"
  DEPENDS ${WW_LIB_FILES} "${CMAKE_SOURCE_DIR}/cmake/embed_lib.cmake"
  COMMENT "Packing the libraries that come with WinterWolf"
  VERBATIM)

# Unicode's licence, which its data's copies must have with them (NOTICE): every ww carries tables
# made from that data, and so does every program ww builds, so the text is in the core, which a
# built program keeps. ww --licenses prints it.
add_custom_command(
  OUTPUT "${CMAKE_BINARY_DIR}/unicode_license.cpp"
  COMMAND ${CMAKE_COMMAND} "-DOUT=${CMAKE_BINARY_DIR}/unicode_license.cpp" "-DFILE=${CMAKE_SOURCE_DIR}/LICENSE-Unicode.txt"
          -DNAME=kUnicodeLicense -P "${CMAKE_SOURCE_DIR}/cmake/embed_text.cmake"
  DEPENDS "${CMAKE_SOURCE_DIR}/LICENSE-Unicode.txt" "${CMAKE_SOURCE_DIR}/cmake/embed_text.cmake"
  COMMENT "Packing Unicode's licence"
  VERBATIM)
# And Lucide's, for the icons in lib/Jade/ToolbarIcons.ww, which goes where Jade does.
add_custom_command(
  OUTPUT "${CMAKE_BINARY_DIR}/lucide_license.cpp"
  COMMAND ${CMAKE_COMMAND} "-DOUT=${CMAKE_BINARY_DIR}/lucide_license.cpp" "-DFILE=${CMAKE_SOURCE_DIR}/LICENSE-Lucide.txt"
          -DNAME=kLucideLicense -P "${CMAKE_SOURCE_DIR}/cmake/embed_text.cmake"
  DEPENDS "${CMAKE_SOURCE_DIR}/LICENSE-Lucide.txt" "${CMAKE_SOURCE_DIR}/cmake/embed_text.cmake"
  COMMENT "Packing Lucide's licence"
  VERBATIM)

# The executable in three parts (M6.5 part 5, D161): what every program needs to run, Jade's
# window with the text engine and the image codecs, and the compiler side with the ww command.
# The last two are compiled into sections of their own (src/section_*.h), which `ww build`
# leaves out of a built program that does not need them.
add_library(ww_core OBJECT
  src/value.cpp
  src/bytecode.cpp
  src/vm.cpp
  src/builtins.cpp
  src/stdlib.cpp
  src/reflect.cpp
  src/threads.cpp
  src/program_exit.cpp
  src/profile.cpp
  src/debug.cpp
  src/io.cpp
  src/host.cpp
  src/sandbox.cpp
  src/registers.cpp
  src/charset.cpp
  src/grid.cpp
  src/regex.cpp
  src/unicode.cpp
  "${CMAKE_BINARY_DIR}/unicode_license.cpp"
  "${CMAKE_BINARY_DIR}/lucide_license.cpp"
  src/regex_api.cpp
  src/timezone.cpp
  src/weak.cpp
  src/utf16.cpp
  src/numtext.cpp
  src/xml_scan.cpp
  src/codec.cpp
  src/bits_api.cpp
  src/picture.cpp
  src/numeric.cpp
  src/fmath.cpp
  src/lanes.cpp
  src/foreign.cpp
  src/worker.cpp
  src/parallel.cpp
  src/run.cpp
  src/crypto/random.cpp
)
# WinterWolf's own math functions give the same bits everywhere: no multiply and add fused into
# one step there (o-complex-linux). The file says so to Clang and MSVC itself; this says it to
# GCC, and to Clang told -ffp-contract=fast, which leaves the file's word aside.
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC")
  set_source_files_properties(src/fmath.cpp PROPERTIES COMPILE_OPTIONS "/clang:-ffp-contract=off")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  set_source_files_properties(src/fmath.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()
# What the core calls only where it is there (run.h), each left out of a built program that names
# nothing of it: Tensor, WebP, the names of characters, import Crypto's primitives.
add_library(ww_tensor OBJECT src/tensor.cpp)
add_library(ww_webp OBJECT src/webp.cpp)
add_library(ww_names OBJECT src/unicode_names.cpp)
# ForeignCallback's trampolines (projects-needs plan, part 5): slots 0-255, 256-511 and 512-1023, a built
# program keeping those its ForeignCallback.slots asks for, none where it makes no callback.
foreach(part 1 2 3)
  add_library(ww_slots${part} OBJECT src/foreign_slots.cpp)
  target_compile_definitions(ww_slots${part} PRIVATE WW_SLOTS_PART=${part})
endforeach()
add_library(ww_crypto OBJECT
  src/crypto/common.cpp
  src/crypto/sha2.cpp
  src/crypto/sha3.cpp
  src/crypto/legacy.cpp
  src/crypto/mac.cpp
  src/crypto/argon2.cpp
  src/crypto/aes_gcm.cpp
  src/crypto/tls_cbc.cpp
  src/crypto/chacha_poly.cpp
  src/crypto/curve25519.cpp
  src/crypto/ec.cpp
  src/crypto/rsa.cpp
  src/crypto/mlkem.cpp
  src/crypto/mldsa.cpp
  src/crypto/api.cpp
)
add_library(ww_window OBJECT
  src/jade/platform_win.cpp
  src/jade/portal_linux.cpp
  src/jade/gl.cpp
  src/jade/render.cpp
  src/jade/api.cpp
  src/text/characters.cpp
  src/text/face.cpp
  src/text/layout.cpp
  src/text/grammar.cpp
  src/text/shape.cpp
  src/text/shape_arabic.cpp
  src/text/shape_indic.cpp
  src/text/shape_universal.cpp
  src/text/cff.cpp
  src/text/variation.cpp
  src/text/raster.cpp
  src/text/color.cpp
  src/text/bitmaps.cpp
  src/text/system.cpp
  src/text/fonts.cpp
  src/text/engine.cpp
  src/text/shapes.cpp
  src/text/api.cpp
  src/image/png.cpp
)
# Frostfang (plans/frostfang-plan.html, part F0), in ff.exe alone: its C++, in a section of its own
# (src/section_frostfang.h) that ff build leaves out of a program naming none of it; and what makes
# ff.exe ff, with Frostfang's library carried beside lib/'s own (src/frostfang/linked.cpp). ww.exe
# links src/frostfang_absent.cpp in their place.
add_library(ff_engine OBJECT
  src/frostfang/gamepad.cpp
  src/frostfang/api.cpp
  src/frostfang/draw.cpp
  src/frostfang/space.cpp
)
# Its sound (jadegate-plan.html, part E6), a part of its own (.wwa, src/section_ffsound.h): a game
# that plays none is built without it.
add_library(ff_sound OBJECT
  src/frostfang/sound/mixer.cpp
  src/frostfang/sound/device.cpp
  src/frostfang/sound/vorbis.cpp
  src/frostfang/sound/api.cpp
)
# Its serving to browsers (plans/browser-plan.html, part W1), a part of its own (.wwr,
# src/section_ffserve.h) that no built program keeps: ff serve runs a game from its source.
add_library(ff_serve OBJECT
  src/frostfang/serve/recorder.cpp
  src/frostfang/serve/remote.cpp
)
add_library(ff_lib OBJECT
  "${CMAKE_BINARY_DIR}/ff_lib_source.cpp"
  src/frostfang/linked.cpp
)
add_library(ww_compiler OBJECT
  "${CMAKE_BINARY_DIR}/std_source.cpp"
  "${CMAKE_BINARY_DIR}/lib_source.cpp"
  src/lexer.cpp
  src/parser.cpp
  src/checker.cpp
  src/cache.cpp
  src/compiler.cpp
  src/command.cpp
  src/script.cpp
  src/snippy.cpp
  src/lykos.cpp
  src/templates.cpp
  src/doc.cpp
  src/native/x64_check.cpp
)
set(WW_PARTS ww ff ww_core ww_tensor ww_webp ww_names ww_slots1 ww_slots2 ww_slots3 ww_crypto ww_window ww_compiler ff_engine ff_sound ff_serve ff_lib ww_proof ww_proof_plain)
# Jade's windows on Linux (plans/linux-gui-plan.html): Wayland, talked to directly, as Win32 is on
# Windows. ww is linked with none of the system's libraries for it (wayland-client, wayland-egl,
# EGL, xkbcommon): src/jade/platform_linux.cpp opens them as the first window is made, so ww runs
# where they are missing. The descriptions of the protocols it speaks are made from their XML by
# wayland-scanner as ww is built, and included by platform_linux.cpp; where the scanner, the
# protocols or the headers are missing, ww is built with no windows on Linux, as before.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_program(WW_WAYLAND_SCANNER wayland-scanner)
  set(WW_WAYLAND_CORE /usr/share/wayland/wayland.xml)
  set(WW_PROTOCOLS /usr/share/wayland-protocols)
  set(WW_WAYLAND_EXTENSIONS
      "xdg-shell|${WW_PROTOCOLS}/stable/xdg-shell/xdg-shell.xml"
      "viewporter|${WW_PROTOCOLS}/stable/viewporter/viewporter.xml"
      "fractional-scale|${WW_PROTOCOLS}/staging/fractional-scale/fractional-scale-v1.xml"
      "xdg-decoration|${WW_PROTOCOLS}/unstable/xdg-decoration/xdg-decoration-unstable-v1.xml"
      "xdg-activation|${WW_PROTOCOLS}/staging/xdg-activation/xdg-activation-v1.xml"
      "pointer-constraints|${WW_PROTOCOLS}/unstable/pointer-constraints/pointer-constraints-unstable-v1.xml"
      "relative-pointer|${WW_PROTOCOLS}/unstable/relative-pointer/relative-pointer-unstable-v1.xml"
      "xdg-foreign|${WW_PROTOCOLS}/unstable/xdg-foreign/xdg-foreign-unstable-v2.xml"
      "text-input|${WW_PROTOCOLS}/unstable/text-input/text-input-unstable-v3.xml")
  set(WW_WAYLAND_FOUND ON)
  foreach(needed ${WW_WAYLAND_CORE} /usr/include/wayland-client-core.h /usr/include/wayland-egl-core.h /usr/include/EGL/egl.h
          /usr/include/xkbcommon/xkbcommon.h /usr/include/xkbcommon/xkbcommon-compose.h)
    if(NOT EXISTS ${needed})
      set(WW_WAYLAND_FOUND OFF)
    endif()
  endforeach()
  foreach(extension ${WW_WAYLAND_EXTENSIONS})
    string(REPLACE "|" ";" parts "${extension}")
    list(GET parts 1 xml)
    if(NOT EXISTS ${xml})
      set(WW_WAYLAND_FOUND OFF)
    endif()
  endforeach()
  if(WW_WAYLAND_SCANNER AND WW_WAYLAND_FOUND)
    set(made "${CMAKE_BINARY_DIR}/wayland")
    file(MAKE_DIRECTORY ${made})
    set(WW_WAYLAND_MADE "${made}/core-protocol.c")
    add_custom_command(OUTPUT "${made}/core-protocol.c"
                       COMMAND ${WW_WAYLAND_SCANNER} private-code ${WW_WAYLAND_CORE} "${made}/core-protocol.c"
                       DEPENDS ${WW_WAYLAND_CORE} VERBATIM)
    foreach(extension ${WW_WAYLAND_EXTENSIONS})
      string(REPLACE "|" ";" parts "${extension}")
      list(GET parts 0 name)
      list(GET parts 1 xml)
      add_custom_command(OUTPUT "${made}/${name}-protocol.c" "${made}/${name}-client.h"
                         COMMAND ${WW_WAYLAND_SCANNER} private-code ${xml} "${made}/${name}-protocol.c"
                         COMMAND ${WW_WAYLAND_SCANNER} client-header ${xml} "${made}/${name}-client.h"
                         DEPENDS ${xml} VERBATIM)
      list(APPEND WW_WAYLAND_MADE "${made}/${name}-protocol.c" "${made}/${name}-client.h")
    endforeach()
    add_custom_target(ww_wayland_protocols DEPENDS ${WW_WAYLAND_MADE})
    target_sources(ww_window PRIVATE src/jade/platform_linux.cpp)
    set_source_files_properties(src/jade/platform_linux.cpp PROPERTIES OBJECT_DEPENDS "${WW_WAYLAND_MADE}")
    add_dependencies(ww_window ww_wayland_protocols)
    target_include_directories(ww_window PRIVATE ${made})
    target_compile_definitions(ww_window PRIVATE WW_WAYLAND=1)
  else()
    message(STATUS "Jade's windows on Linux left out: wayland-scanner, the Wayland protocols or the headers of wayland-client, wayland-egl, EGL or xkbcommon are missing")
  endif()
endif()

# Native code (M9.5, plans/native-plan.html; the emitter plan, plans/emitter-plan.html): machine
# code made as a program runs, each step written by the encoder of the processor ww is built for
# (src/native/steps_x64.cpp, src/native/steps_arm64.cpp) or a call of its function in C++
# (src/native/steps.cpp), plain C++ any compiler builds. On x86-64 Windows and Linux, and ARM64
# Linux (part 5); elsewhere ww is built without native code. Checked by ww itself as the build's
# step. Both encoders are built everywhere: the check tests each one's forms.
target_sources(ww_core PRIVATE src/native/native.cpp src/native/regions.cpp src/native/ssa.cpp src/native/ssa_registers.cpp src/native/ssa_code.cpp src/native/ssa_inline.cpp src/native/ssa_objects.cpp src/native/ssa_clean.cpp src/native/x64.cpp src/native/steps.cpp src/native/code.cpp)
set(WW_NATIVE_HERE OFF)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
  target_sources(ww_core PRIVATE src/native/arm64.cpp src/native/steps_arm64.cpp)
  if(CMAKE_SIZEOF_VOID_P EQUAL 8 AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(WW_NATIVE_HERE ON)
  endif()
else()
  target_sources(ww_core PRIVATE src/native/steps_x64.cpp)
  target_sources(ww_compiler PRIVATE src/native/arm64.cpp)  # for its forms' check alone
  if(CMAKE_SIZEOF_VOID_P EQUAL 8 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|x86_64)$" AND (WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux"))
    set(WW_NATIVE_HERE ON)
  endif()
endif()
if(WW_NATIVE_HERE)
  target_compile_definitions(ww_core PRIVATE WW_NATIVE=1)
  if(NOT (CMAKE_CROSSCOMPILING AND NOT CMAKE_CROSSCOMPILING_EMULATOR))  # (as ww_runs_here, below)
    add_custom_target(ww_check_native ALL
      COMMAND $<TARGET_FILE:ww> --native-check
      DEPENDS ww
      COMMENT "Checking the native code"
      VERBATIM)
  endif()
else()
  target_compile_definitions(ww_core PRIVATE WW_NATIVE=0)
endif()

# The instruction loop (VM::run) runs as fast whatever is linked before it: with Clang, the
# benchmarks' build, every jump target in vm.cpp starts on 32 bytes (and VM::run on 64, in
# vm.cpp). Without this, code growing elsewhere moved numeric by 14% (G42). On x86-64 only: it
# was measured there, and on ARM64 Windows Clang 19 cannot then work out a function's length for
# its unwind information (a crash of the compiler's back end, emitter plan part 1).
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|x86_64)$")
  set_source_files_properties(src/vm.cpp PROPERTIES COMPILE_OPTIONS "-mllvm;-align-all-nofallthru-blocks=5")
endif()
# Everything the parts make that a built program can be without goes in sections of their own,
# which `ww build` leaves out (cmake/leave_out.cpp): their code already says so for its own
# functions (section_compiler.h, section_window.h). On Windows with Clang and on Linux (2026-12-02:
# cmake/left_out.ld puts them at the end of the code's segment there), where what is built here can
# run here; elsewhere the objects are linked as they are. The compiler side comes last in the
# link, after the parts its templates may be shared with, and in a run of the tool of its own.
# Not with a sanitizer, which has each file do something as the program starts.
set(WW_PART_OBJECTS)
set(WW_COMPILER_OBJECTS)
set(FF_PART_OBJECTS)  # Frostfang's, ff.exe's alone (plans/frostfang-plan.html, part F0)
string(TOUPPER "CMAKE_CXX_FLAGS_${CMAKE_BUILD_TYPE}" flags)
string(CONCAT flags "${CMAKE_CXX_FLAGS} " "${${flags}}")
set(ww_leave_out_here OFF)
if(NOT CMAKE_CROSSCOMPILING AND NOT flags MATCHES "fsanitize")
  if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC")
    set(ww_leave_out_here ON)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(ww_leave_out_here ON)
  endif()
endif()
if(ww_leave_out_here)
  add_executable(ww_leave_out cmake/leave_out.cpp)
  set_target_properties(ww_leave_out PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/proof")
  foreach(run "ww_tensor|.wwm;ww_webp|.wwp;ww_names|.wwn;ww_slots1|.wwf;ww_slots2|.wwg;ww_slots3|.wwh;ww_crypto|.wwy;ww_window|.wwt;ff_engine|.wwq;ff_sound|.wwa;ff_serve|.wwr" "ww_compiler|.wwc")
    set(made)
    set(madeFf)
    set(kept)
    set(arguments)
    set(needs)
    foreach(entry ${run})
      string(REPLACE "|" ";" words "${entry}")
      list(GET words 0 part)
      list(GET words 1 section)
      if(arguments)
        list(APPEND arguments --)
      endif()
      if(part STREQUAL "ww_compiler" AND MSVC)
        set(kept --kept "$<TARGET_FILE_DIR:ww_proof>/ww_proof.map")
        list(APPEND needs ww_proof)
      endif()
      list(APPEND arguments ${section} "$<TARGET_OBJECTS:${part}>")
      list(APPEND needs "$<TARGET_OBJECTS:${part}>")
      set(number 0)
      get_target_property(sources ${part} SOURCES)
      foreach(source ${sources})
        get_filename_component(name ${source} NAME)
        if(part MATCHES "^ff_")
          list(APPEND madeFf "${CMAKE_BINARY_DIR}/left_out/${section}-${number}-${name}${CMAKE_CXX_OUTPUT_EXTENSION}")
        else()
          list(APPEND made "${CMAKE_BINARY_DIR}/left_out/${section}-${number}-${name}${CMAKE_CXX_OUTPUT_EXTENSION}")
        endif()
        math(EXPR number "${number} + 1")
      endforeach()
    endforeach()
    add_custom_command(OUTPUT ${made} ${madeFf}
      COMMAND ww_leave_out ${kept} "${CMAKE_BINARY_DIR}/left_out" ${arguments}
      DEPENDS ww_leave_out ${needs}
      COMMENT "Putting what a built program can be without in sections of its own"
      COMMAND_EXPAND_LISTS VERBATIM)
    set_source_files_properties(${made} ${madeFf} PROPERTIES EXTERNAL_OBJECT ON GENERATED ON)
    if(run MATCHES "^ww_compiler")
      list(APPEND WW_COMPILER_OBJECTS ${made})
    else()
      list(APPEND WW_PART_OBJECTS ${made})
      list(APPEND FF_PART_OBJECTS ${madeFf})
    endif()
  endforeach()
else()
  foreach(part ww_tensor ww_webp ww_names ww_slots1 ww_slots2 ww_slots3 ww_crypto ww_window)
    list(APPEND WW_PART_OBJECTS $<TARGET_OBJECTS:${part}>)
  endforeach()
  set(WW_COMPILER_OBJECTS $<TARGET_OBJECTS:ww_compiler>)
  set(FF_PART_OBJECTS $<TARGET_OBJECTS:ff_engine> $<TARGET_OBJECTS:ff_sound> $<TARGET_OBJECTS:ff_serve>)
endif()
# The core's objects first: what it and a part both make is the core's, which every program keeps.
# ff.exe (plans/frostfang-plan.html, part F0): all of ww.exe, and Frostfang's part and library.
add_executable(ww src/main.cpp src/frostfang_absent.cpp $<TARGET_OBJECTS:ww_core> ${WW_PART_OBJECTS} ${WW_COMPILER_OBJECTS})
add_executable(ff src/main.cpp $<TARGET_OBJECTS:ww_core> ${WW_PART_OBJECTS} ${FF_PART_OBJECTS} ${WW_COMPILER_OBJECTS} $<TARGET_OBJECTS:ff_lib>)
if(ww_leave_out_here AND NOT MSVC)
  foreach(linked ww ff)
    target_link_options(${linked} PRIVATE "LINKER:-T,${CMAKE_SOURCE_DIR}/cmake/left_out.ld")
    set_property(TARGET ${linked} APPEND PROPERTY LINK_DEPENDS "${CMAKE_SOURCE_DIR}/cmake/left_out.ld")
  endforeach()
endif()

# The proof that what a built program keeps needs nothing left out of it: the core and the
# window linked without the compiler side, and the core alone, the window's two entry points
# (which the core calls only when the window's section is there) standing in. Either fails to
# link if anything kept names what is left out. Neither is shipped.
add_executable(ww_proof src/proof_main.cpp $<TARGET_OBJECTS:ww_core> $<TARGET_OBJECTS:ww_tensor> $<TARGET_OBJECTS:ww_webp>
               $<TARGET_OBJECTS:ww_names> $<TARGET_OBJECTS:ww_slots1>
               $<TARGET_OBJECTS:ww_slots2> $<TARGET_OBJECTS:ww_slots3> $<TARGET_OBJECTS:ww_crypto> $<TARGET_OBJECTS:ww_window>
               $<TARGET_OBJECTS:ff_engine> $<TARGET_OBJECTS:ff_sound> $<TARGET_OBJECTS:ff_serve> $<TARGET_OBJECTS:ff_lib>)
add_executable(ww_proof_plain src/proof_main.cpp src/parts_absent.cpp src/window_absent.cpp src/frostfang_absent.cpp $<TARGET_OBJECTS:ww_core>)
foreach(proof ww_proof ww_proof_plain)
  set_target_properties(${proof} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/proof")
endforeach()
foreach(part ${WW_PARTS})
  target_compile_definitions(${part} PRIVATE WW_VERSION="${PROJECT_VERSION}")
endforeach()
if(WIN32)
  foreach(linked ww ff ww_proof ww_proof_plain)
    target_link_libraries(${linked} PRIVATE opengl32 ws2_32 bcrypt crypt32 shell32 ole32 iphlpapi imm32 ntdll)
  endforeach()
  # __HrLoadAllImportsForDll, which the native layer calls whether or not the program
  # delay-loads OpenGL (only ww does, below).
  target_link_libraries(ww_proof PRIVATE delayimp)
endif()

# Floats give the same bits on every machine (emitter plan, "the same answers"): no multiply and
# add fused into one step anywhere in ww's C++, not in fmath.cpp alone. Clang fuses them by
# default where the processor has the instruction, ARM64 always (x86-64's baseline has none):
# under QEMU, Grid.convolve's sum gave 3.6666666666666665 where x86 gives 3.666666666666667
# (emitter plan part 1).
foreach(part ${WW_PARTS})
  if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC")
    target_compile_options(${part} PRIVATE /clang:-ffp-contract=off)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${part} PRIVATE -ffp-contract=off)
  endif()
endforeach()

# No math function sets errno for ww (nothing in it reads errno after a sum): with it, glibc 2.43
# gave sqrtf a version of its own for how it sets errno, and a ww built on 2.43 would not start
# on an older one; without it ww asks for glibc 2.38 at most and runs on Fedora 43 (2.42) as it
# is (the remote test plan, part 5; tools/linux/glibc-needs.sh checks it).
if(NOT WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  foreach(part ${WW_PARTS})
    target_compile_options(${part} PRIVATE -fno-math-errno)
  endforeach()
endif()

# No copy of lib/ is put next to the executable (it was until 2026-11-18): ww carries lib/
# inside itself, and a lib folder beside it would be used in its place, so the suite would not
# test what a lone ww.exe does.

if(MSVC)
  foreach(part ${WW_PARTS})
    target_compile_options(${part} PRIVATE /W4 /utf-8 /permissive-)
    target_compile_definitions(${part} PRIVATE _CRT_SECURE_NO_WARNINGS)
    # Under AddressSanitizer, the Microsoft library marks a vector's room past its end as not to
    # be touched; native code's list add writes there and moves the end on (2026-11-15), which
    # the library's marks would not follow. (libstdc++ marks nothing unless asked.)
    target_compile_definitions(${part} PRIVATE _DISABLE_VECTOR_ANNOTATION _DISABLE_STRING_ANNOTATION)
  endforeach()
  # The parser and compiler recurse over nested source; give them room.
  foreach(linked ww ff)
    target_link_options(${linked} PRIVATE /STACK:16777216)
  endforeach()
  # OpenGL, the shell, input methods and IP Helper (Dns.servers) are loaded when first used, not when ww
  # starts: loading opengl32.dll costs about 57 ms, which every script paid, window or not. A
  # delay-loaded DLL whose functions take float arguments is loaded whole before any is called
  # (__HrLoadAllImportsForDll): lld-link's stub for a first call can lose the second float
  # argument (src/jade/platform_win.cpp, WinPlatform::start).
  foreach(linked ww ff)
    target_link_libraries(${linked} PRIVATE delayimp)
    target_link_options(${linked} PRIVATE /DELAYLOAD:opengl32.dll /DELAYLOAD:shell32.dll /DELAYLOAD:ole32.dll /DELAYLOAD:iphlpapi.dll /DELAYLOAD:imm32.dll)
  endforeach()
else()
  foreach(part ${WW_PARTS})
    target_compile_options(${part} PRIVATE -Wall -Wextra)
  endforeach()
endif()

# A ww built for another processor with nothing here to run it (Windows on ARM built on
# x64; an emulator, as cmake/aarch64-linux.cmake names, runs it) cannot run its own checks:
# the section check and attaching the standard library are left out.
set(ww_runs_here ON)
if(CMAKE_CROSSCOMPILING AND NOT CMAKE_CROSSCOMPILING_EMULATOR)
  set(ww_runs_here OFF)
endif()

# The check of what a built program leaves out (D161): nothing of it runs as the program starts,
# and every function the proofs need is in ww.exe in a section a built program keeps.
if(MSVC)
  foreach(linked ww ff ww_proof ww_proof_plain)
    target_link_options(${linked} PRIVATE "/MAP:$<TARGET_FILE_DIR:${linked}>/${linked}.map")
  endforeach()
  if(ww_runs_here)
    foreach(checked ww ff)
      add_custom_target(${checked}_check_sections ALL
        COMMAND $<TARGET_FILE:${checked}> --check-sections "$<TARGET_FILE_DIR:${checked}>/${checked}.map"
                "$<TARGET_FILE_DIR:ww_proof>/ww_proof.map" "$<TARGET_FILE_DIR:ww_proof_plain>/ww_proof_plain.map"
        DEPENDS ${checked} ww_proof ww_proof_plain
        COMMENT "Checking what a program ${checked} builds leaves out"
        VERBATIM)
    endforeach()
  endif()
elseif(ww_leave_out_here AND ww_runs_here)
  # On Linux: nothing of the parts runs as the program starts, and they are where `ww build` cuts
  # them (the end of the code's segment); the proofs' links say the rest.
  foreach(checked ww ff)
    add_custom_target(${checked}_check_sections ALL
      COMMAND $<TARGET_FILE:${checked}> --check-sections
      DEPENDS ${checked} ww_proof ww_proof_plain
      COMMENT "Checking what a program ${checked} builds leaves out"
      VERBATIM)
  endforeach()
endif()

# The standard library, compiled once as the build's last step and attached to ww.exe, so
# that no script compiles it or checks it again (D145). Off, ww compiles it at each start.
option(WW_ATTACH_PRELUDE "Attach the compiled standard library to ww.exe" ${ww_runs_here})
if(WW_ATTACH_PRELUDE)
  foreach(linked ww ff)
    add_custom_command(TARGET ${linked} POST_BUILD
      COMMAND $<TARGET_FILE:${linked}> --attach-prelude $<TARGET_FILE_DIR:${linked}>/${linked}-attached.exe
      COMMAND ${CMAKE_COMMAND} -E rename $<TARGET_FILE_DIR:${linked}>/${linked}-attached.exe $<TARGET_FILE:${linked}>
      COMMENT "Attaching the compiled standard library to ${linked}"
      VERBATIM)
  endforeach()
endif()
