// The ww executable's start (M6.5 part 5): a program built into the executable runs, and
// otherwise this is the ww command. In no section a built program leaves out, and not in
// the build's proofs, which have a start of their own (proof_main.cpp): it names the command,
// and the scripts a program compiles as it runs, both on the compiler side.

#include "run.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>

namespace {

// WW_CRASH_STACK=1: a crash (an exception nothing handles) writes to standard error the calls
// the crashing thread was in, as addresses a debugger names (cdb's ln, in any process of the
// same executable until the machine restarts), for a crash that a debugger attached beforehand
// would change the timing of and so never see (2026-11-19, o-native-results-crash).
LONG WINAPI writeCrashStack(EXCEPTION_POINTERS* info) {
    std::fprintf(stderr, "ww: crashed: exception %08lX at %p (thread %lu), the calls it was in:\n", info->ExceptionRecord->ExceptionCode,
                 info->ExceptionRecord->ExceptionAddress, GetCurrentThreadId());
    CONTEXT context = *info->ContextRecord;
#if !defined(_M_ARM64) && !defined(__aarch64__)
    // The address read or written, the registers, and the code's bytes about the place (made code has no other record).
    if (info->ExceptionRecord->NumberParameters >= 2)
        std::fprintf(stderr, "  %s %p\n", info->ExceptionRecord->ExceptionInformation[0] == 0 ? "reading" : "writing",
                     reinterpret_cast<void*>(info->ExceptionRecord->ExceptionInformation[1]));
    const DWORD64 values[16] = {context.Rax, context.Rcx, context.Rdx, context.Rbx, context.Rsp, context.Rbp, context.Rsi, context.Rdi,
                                context.R8, context.R9, context.R10, context.R11, context.R12, context.R13, context.R14, context.R15};
    static const char* const names[16] = {"rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15"};
    for (int i = 0; i < 16; i++) std::fprintf(stderr, "  %s=%016llX%s", names[i], static_cast<unsigned long long>(values[i]), i % 4 == 3 ? "\n" : "");
    if (const auto* code = reinterpret_cast<const unsigned char*>(context.Rip); info->ExceptionRecord->ExceptionInformation[1] != context.Rip) {
        std::fprintf(stderr, "  code from %p:", static_cast<const void*>(code - 160));
        for (int i = -160; i < 48; i++) std::fprintf(stderr, "%s%02X", i == 0 ? " >" : " ", code[i]);
        std::fprintf(stderr, "\n");
    }
#endif
#if defined(_M_ARM64) || defined(__aarch64__)
    DWORD64& pc = context.Pc;
#else
    DWORD64& pc = context.Rip;
#endif
    for (int i = 0; i < 48 && pc != 0; i++) {
        std::fprintf(stderr, "  %p\n", reinterpret_cast<void*>(pc));
        DWORD64 imageBase = 0;
        PRUNTIME_FUNCTION function = RtlLookupFunctionEntry(pc, &imageBase, nullptr);
        if (function == nullptr) {
            // A function with no unwind information (a leaf, or code ww made): its return
            // address on top of the stack on x86-64, in the link register on ARM64.
#if defined(_M_ARM64) || defined(__aarch64__)
            if (pc == context.Lr) break;
            pc = context.Lr;
#else
            pc = *reinterpret_cast<DWORD64*>(context.Rsp);
            context.Rsp += 8;
#endif
            continue;
        }
        void* handlerData = nullptr;
        DWORD64 establisher = 0;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, pc, function, &context, &handlerData, &establisher, nullptr);
    }
    std::fflush(stderr);
    return EXCEPTION_CONTINUE_SEARCH;
}

}  // namespace
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    if (const char* asked = std::getenv("WW_CRASH_STACK"); asked != nullptr && *asked != 0 && *asked != '0') SetUnhandledExceptionFilter(writeCrashStack);
#endif
    ww::registerScripts = ww::registerScriptsHere;  // called only where that side is in the file
    return ww::startExecutable(argc, argv, ww::wwCommandMain);
}
