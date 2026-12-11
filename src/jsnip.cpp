// JSnip, a JavaScript-like language, on WinterWolf's VM (plans/jsnip-plan.html, part J2): a JSnip
// file (.js, .mjs, .cjs, .jsnip) is made into WinterWolf source as the compiler reads it, by the
// translator in lib/JSnip (written in WinterWolf, run here in a VM of its own), and is compiled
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
int commandLoadProgram(const std::string& path, VM& vm, CompilerSession*& session, Program*& program,
                       std::unique_ptr<CompilerSession>& sessionOwner, std::unique_ptr<Program>& programOwner);

namespace {

// The translator, loaded once for the process the first time a JSnip file is read: a VM of its
// own, with lib/JSnip/Translator/Translator.ww compiled (or taken from the cache).
struct JsnipTranslator {
    std::unique_ptr<VM> vm;
    std::unique_ptr<CompilerSession> session;
    std::unique_ptr<Program> program;
    Value translate = Value::null();
    Value translateScript = Value::null();  // a script's (Script.compile and the rest)
    std::string failure;
    JsnipTranslator() = default;
    JsnipTranslator(JsnipTranslator&&) = default;
    ~JsnipTranslator() {
        if (program != nullptr || session != nullptr) waitForKeeping();
    }
};

std::mutex& translating() {
    static std::mutex m;
    return m;
}

std::string translatorPath() {
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const std::string& library : commandLibraryPaths()) {
        const fs::path at = fs::path(library) / "JSnip" / "Translator" / "Translator.ww";
        if (fs::is_regular_file(at, ec)) return at.string();
    }
    return "";
}

JsnipTranslator& translator() {
    static JsnipTranslator t = [] {
        JsnipTranslator made;
        const std::string path = translatorPath();
        if (path.empty()) {
            made.failure = "JSnip's translator (JSnip/Translator/Translator.ww) is not among the libraries";
            return made;
        }
        made.vm = std::make_unique<VM>(true);
        CompilerSession* session = nullptr;
        Program* program = nullptr;
        if (commandLoadProgram(path, *made.vm, session, program, made.session, made.program) != 0) {
            made.failure = "JSnip's translator could not be compiled";
            return made;
        }
        try {
            made.vm->load(*program);
            made.vm->runModule(program->entry);
            made.translate = made.vm->globalNamed("jsnipTranslate");
            made.translateScript = made.vm->globalNamed("jsnipTranslateScript");
        } catch (WwThrow&) {
            made.failure = "JSnip's translator could not start";
        }
        return made;
    }();
    return t;
}

}  // namespace

bool isJsnipPath(const std::string& path) {
    const std::string ext = std::filesystem::path(path).extension().string();
    return ext == ".js" || ext == ".mjs" || ext == ".cjs" || ext == ".jsnip";
}

std::vector<std::string> jsnipTranslatorFiles() {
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

void loadJsnipTranslator() {
    std::lock_guard<std::mutex> one(translating());
    (void)translator();
}

namespace {
// The translator's function `script` or not called with `args` (the source first): what the
// source is made into. A SyntaxError is a CompileError at its place.
std::string callTranslator(JsnipTranslator& t, bool script, const std::string& name, Value* args, int count) {
    VM& vm = *t.vm;
    TempRoot keepSource(vm, args[0]);
    TempRoot keepSecond(vm, args[1]);
    TempRoot keepThird(vm, args[2]);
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
        throw CompileError(name, 1, 1, "JSnip's translator failed: " + text);
    }
    // A syntax error comes back as "\x01line\x01col\x01text".
    if (!made.empty() && made[0] == '\x01') {
        const size_t a = made.find('\x01', 1), b = made.find('\x01', a + 1);
        throw CompileError(name, std::stoi(made.substr(1, a - 1)), std::stoi(made.substr(a + 1, b - a - 1)), made.substr(b + 1));
    }
    return made;
}
}  // namespace

// What `source`, the JSnip file at `path`, is made into; `main` for the program's own file. A
// SyntaxError is a CompileError at its place.
std::string translateJsnip(const std::string& path, const std::string& name, const std::string& source, bool main) {
    std::lock_guard<std::mutex> one(translating());
    JsnipTranslator& t = translator();
    if (!t.failure.empty()) throw CompileError(name, 1, 1, t.failure);
    VM& vm = *t.vm;
    Value args[3] = {vm.str(source), vm.str(path), Value::boolean(main)};
    return callTranslator(t, false, name, args, 3);
}

// What `source`, a JSnip script named `name` (Script.compile, a ScriptVM, Compiler.compile), is
// made into; `exposed` what it sees of WinterWolf's ("v:api;c:Class", Translate.ww).
std::string translateJsnipScript(const std::string& name, const std::string& source, const std::string& exposed) {
    std::lock_guard<std::mutex> one(translating());
    JsnipTranslator& t = translator();
    if (!t.failure.empty()) throw CompileError(name, 1, 1, t.failure);
    VM& vm = *t.vm;
    if (t.translateScript.isNull()) throw CompileError(name, 1, 1, "JSnip's translator takes no scripts");
    Value args[3] = {vm.str(source), vm.str(name), vm.str(exposed)};
    return callTranslator(t, true, name, args, 3);
}

}  // namespace ww
