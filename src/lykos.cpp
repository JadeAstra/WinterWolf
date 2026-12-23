// Lykos, a JavaScript-like language, on WinterWolf's VM (plans/lykos-plan.html, part J2): a Lykos
// file (.js, .mjs, .cjs, .lykos) is made into WinterWolf source as the compiler reads it, by the
// translator in lib/Lykos (written in WinterWolf, run here in a VM of its own), and is compiled
// from there as any file is. What it is made into carries line marks (lexer.cpp), each the line
// of the script that the code after it came from, so that errors and traces name the script's
// own lines wherever the translator put the code (a hoisted function at the top of its scope).

#include "cache.h"
#include "compiler.h"
#include "vm.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <mutex>

namespace ww {

std::vector<std::string> commandLibraryPaths();  // command.cpp
std::vector<std::string> commandLibraryPathsNow();
int commandLoadProgram(const std::string& path, VM& vm, CompilerSession*& session, Program*& program,
                       std::unique_ptr<CompilerSession>& sessionOwner, std::unique_ptr<Program>& programOwner);

namespace {

// The translator, loaded once for the process the first time a Lykos file is read: a VM of its
// own, with lib/Lykos/Translator/Translator.ww compiled (or taken from the cache).
struct LykosTranslator {
    std::unique_ptr<VM> vm;
    std::unique_ptr<CompilerSession> session;
    std::unique_ptr<Program> program;
    Value translate = Value::null();
    Value translateScript = Value::null();  // a script's (Script.compile and the rest)
    std::string failure;
    LykosTranslator() = default;
    LykosTranslator(LykosTranslator&&) = default;
    ~LykosTranslator() {
        if (program != nullptr || session != nullptr) waitForKeeping();
    }
};

std::mutex& translating() {
    static std::mutex m;
    return m;
}

std::string translatorPath(bool now = false) {
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const std::string& library : now ? commandLibraryPathsNow() : commandLibraryPaths()) {
        const fs::path at = fs::path(library) / "Lykos" / "Translator" / "Translator.ww";
        if (fs::is_regular_file(at, ec)) return at.string();
    }
    return "";
}

LykosTranslator& translator() {
    static LykosTranslator t = [] {
        LykosTranslator made;
        const std::string path = translatorPath(true);
        if (path.empty()) {
            made.failure = "Lykos's translator (Lykos/Translator/Translator.ww) is not among the libraries";
            return made;
        }
        made.vm = std::make_unique<VM>(true);
        CompilerSession* session = nullptr;
        Program* program = nullptr;
        if (commandLoadProgram(path, *made.vm, session, program, made.session, made.program) != 0) {
            made.failure = "Lykos's translator could not be compiled";
            return made;
        }
        try {
            made.vm->load(*program);
            made.vm->runModule(program->entry);
            made.translate = made.vm->globalNamed("lykosTranslate");
            made.translateScript = made.vm->globalNamed("lykosTranslateScript");
        } catch (WwThrow&) {
            made.failure = "Lykos's translator could not start";
        }
        return made;
    }();
    return t;
}

}  // namespace

bool isLykosPath(const std::string& path) {
    const std::string ext = std::filesystem::path(path).extension().string();
    return ext == ".js" || ext == ".mjs" || ext == ".cjs" || ext == ".lykos";
}

std::vector<std::string> lykosTranslatorFiles() {
    namespace fs = std::filesystem;
    std::vector<std::string> files;
    std::error_code ec;
    const std::string path = translatorPath();
    if (path.empty()) return files;
    const fs::path root = fs::path(path).parent_path().parent_path();
    for (const fs::path& dir : {root, root / "Translator", root / "Runtime"})
        for (const auto& entry : fs::directory_iterator(dir, ec))
            if (entry.is_regular_file(ec) && entry.path().extension() == ".ww") files.push_back(entry.path().string());
    std::sort(files.begin(), files.end());
    return files;
}

void loadLykosTranslator() {
    std::lock_guard<std::mutex> one(translating());
    if (const std::string& why = translator().failure; !why.empty()) translatorFailed(why);
}

namespace {
// The translator's function `script` or not called with `args` (the source first): what the
// source is made into. A SyntaxError is a CompileError at its place.
std::string callTranslator(LykosTranslator& t, bool script, const std::string& name, Value* args, int count) {
    VM& vm = *t.vm;
    TempRoot keepSource(vm, args[0]);
    TempRoot keepSecond(vm, args[1]);
    TempRoot keepThird(vm, args[2]);
    TempRoot keepFourth(vm, args[3]);
    TempRoot keepFifth(vm, args[4]);
    std::string made;
    try {
        made = asString(vm.call(script ? t.translateScript : t.translate, count, args))->utf8();
    } catch (WwThrow& thrown) {
        std::string text;
        try {
            text = vm.stringify(thrown.value);
        } catch (const WwThrow&) {
            text = "an error";
        }
        for (const std::string& line : thrown.trace) text += "\n  " + line;
        throw CompileError(name, 1, 1, "Lykos's translator failed: " + text);
    }
    // A syntax error comes back as "\x01line\x01col\x01text".
    if (!made.empty() && made[0] == '\x01') {
        const size_t a = made.find('\x01', 1), b = made.find('\x01', a + 1);
        throw CompileError(name, std::stoi(made.substr(1, a - 1)), std::stoi(made.substr(a + 1, b - a - 1)), made.substr(b + 1));
    }
    return made;
}
}  // namespace

// What `source`, the Lykos file at `path`, is made into; `main` for the program's own file; `given`
// what a script's host allows its imports ("limited" for a safe one's, the folder of the files the
// host gave, then each's name, a line each).
// A SyntaxError is a CompileError at its place.
std::string translateLykos(const std::string& path, const std::string& name, const std::string& source, bool main,
                           const std::string& given) {
    std::lock_guard<std::mutex> one(translating());
    LykosTranslator& t = translator();
    if (!t.failure.empty()) throw CompileError(name, 1, 1, t.failure);
    VM& vm = *t.vm;
    Value args[5] = {vm.str(source), vm.str(path), Value::boolean(main), vm.str(given), Value::null()};
    return callTranslator(t, false, name, args, 4);
}

// What `source`, a Lykos script named `name` (Script.compile, a ScriptVM, Compiler.compile), is
// made into; `path` its name in its folder, `exposed` what it sees of WinterWolf's
// ("v:api;c:Class", Translate.ww), `given` as translateLykos's.
std::string translateLykosScript(const std::string& path, const std::string& name, const std::string& source, const std::string& exposed,
                                 const std::string& given) {
    std::lock_guard<std::mutex> one(translating());
    LykosTranslator& t = translator();
    if (!t.failure.empty()) throw CompileError(name, 1, 1, t.failure);
    VM& vm = *t.vm;
    if (t.translateScript.isNull()) throw CompileError(name, 1, 1, "Lykos's translator takes no scripts");
    Value args[5] = {vm.str(source), vm.str(name), vm.str(exposed), vm.str(path), vm.str(given)};
    return callTranslator(t, true, name, args, 5);
}

}  // namespace ww
