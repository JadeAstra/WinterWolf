# ww for aarch64 Linux, built on x86-64 Linux with Clang (emitter plan part 1). Needs the
# aarch64 cross C++ library and QEMU's user mode (Ubuntu: g++-aarch64-linux-gnu, qemu-user):
#
#   export QEMU_LD_PREFIX=/usr/aarch64-linux-gnu
#   cmake -S . -B build-arm64 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-linux.cmake
#   cmake --build build-arm64
#
# The build runs the new ww once, to attach the standard library: QEMU runs it, finding
# aarch64's libraries through QEMU_LD_PREFIX. ARM64 has no native code yet (part 5): its
# programs run in the VM.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(triple aarch64-linux-gnu)
set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_C_COMPILER_TARGET ${triple})
set(CMAKE_CXX_COMPILER_TARGET ${triple})
set(CMAKE_FIND_ROOT_PATH /usr/${triple})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_CROSSCOMPILING_EMULATOR qemu-aarch64;-L;/usr/${triple})
