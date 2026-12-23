// Snippy, a Python-like language, on WinterWolf's VM (plans/snippy-plan.html, part 5.2): a Snippy file (.py or
// .snippy) is made into WinterWolf source as the compiler reads it, by the translator in
// lib/Snippy (written in WinterWolf, run here in a VM of its own), and is compiled from there as
// any file is: run, built, kept and imported in the same ways. Each line of what it is made into
// is the Snippy line it came from, so that errors and tracebacks name the script's own lines.

#include "cache.h"
#include "compiler.h"
#include "vm.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <mutex>

namespace ww {

std::vector<std::string> commandLibraryPaths();  // command.cpp
std::vector<std::string> commandLibraryPathsNow();  // the same, what has gone from ww's own put back now
int commandLoadProgram(const std::string& path, VM& vm, CompilerSession*& session, Program*& program,
                       std::unique_ptr<CompilerSession>& sessionOwner, std::unique_ptr<Program>& programOwner);

namespace {

// The translator, loaded once for the process the first time a Snippy file is read: a VM of its
// own, with lib/Snippy/Translator/Translator.ww compiled (or taken from the cache, as any program is).
struct Translator {
    std::unique_ptr<VM> vm;
    std::unique_ptr<CompilerSession> session;
    std::unique_ptr<Program> program;
    Value translate = Value::null();
    std::string failure;  // why it could not be loaded, if it could not
    // As the process ends: the cache's writer may still be writing the program kept for it, which
    // must not be freed under it (a check that ended at once, as it failed to start).
    // It only waits, starting nothing more: what is still queued may be the units of a `ww build`
    // session already freed, kept for no one (waitForKeeping).
    Translator() = default;
    Translator(Translator&&) = default;
    ~Translator() {
        if (program != nullptr || session != nullptr) waitForKeeping();
    }
};

std::mutex translating;

Translator& translator() {
    static Translator t = [] {
        Translator made;
        namespace fs = std::filesystem;
        std::string path;
        std::error_code ec;
        for (const std::string& library : commandLibraryPathsNow())
            if (fs::is_regular_file(fs::path(library) / "Snippy" / "Translator" / "Translator.ww", ec)) {
                path = (fs::path(library) / "Snippy" / "Translator" / "Translator.ww").string();
                break;
            }
        if (path.empty()) {
            made.failure = "Snippy's translator (Snippy/Translator/Translator.ww) is not among the libraries";
            return made;
        }
        made.vm = std::make_unique<VM>(true);
        CompilerSession* session = nullptr;
        Program* program = nullptr;
        if (commandLoadProgram(path, *made.vm, session, program, made.session, made.program) != 0) {
            made.failure = "Snippy's translator could not be compiled";
            return made;
        }
        try {
            made.vm->load(*program);
            made.vm->runModule(program->entry);
            made.translate = made.vm->globalNamed("snippyTranslate");
        } catch (WwThrow&) {
            made.failure = "Snippy's translator could not start";
        }
        return made;
    }();
    return t;
}

}  // namespace

namespace {
struct Failed {
    std::mutex lock;
    std::string why;
};
Failed& failed() {  // made on first use: nothing of the compiler's runs as a program starts
    static Failed f;
    return f;
}
}  // namespace
std::string translatorFailure() {
    std::lock_guard<std::mutex> hold(failed().lock);
    return failed().why;
}
void translatorFailed(const std::string& why) {
    std::lock_guard<std::mutex> hold(failed().lock);
    if (failed().why.empty()) failed().why = why;
}

std::vector<std::string> snippyTranslatorFiles() {
    namespace fs = std::filesystem;
    std::vector<std::string> files;
    std::error_code ec;
    for (const std::string& library : commandLibraryPaths()) {
        const fs::path root = fs::path(library) / "Snippy";
        if (!fs::is_regular_file(root / "Translator" / "Translator.ww", ec)) continue;
        for (const fs::path& dir : {root, root / "Text", root / "Translator"}) {
            for (const auto& entry : fs::directory_iterator(dir, ec)) {
                if (entry.is_regular_file(ec) && entry.path().extension() == ".ww") files.push_back(entry.path().string());
            }
        }
        break;
    }
    std::sort(files.begin(), files.end());
    return files;
}

void loadSnippyTranslator() {
    std::lock_guard<std::mutex> one(translating);
    if (const std::string& why = translator().failure; !why.empty()) translatorFailed(why);
}

bool isSnippyPath(const std::string& path) {
    const std::string ext = std::filesystem::path(path).extension().string();
    return ext == ".py" || ext == ".snippy";
}

// What `source`, the Snippy file at `path`, is made into; `main` for the program's own file,
// whose module is __main__ and runs as the program starts; `script` for a script's or compiled
// code's (compiler.h). A SyntaxError is a CompileError.
std::string translateSnippy(const std::string& path, const std::string& name, const std::string& source, bool main,
                            bool script, const std::string& exposed) {
    std::lock_guard<std::mutex> one(translating);
    Translator& t = translator();
    if (!t.failure.empty()) throw CompileError(name, 1, 1, t.failure);
    VM& vm = *t.vm;
    Value args[5] = {vm.str(source), vm.str(path), Value::boolean(main), Value::boolean(script), vm.str(exposed)};
    TempRoot keepSource(vm, args[0]);
    TempRoot keepPath(vm, args[1]);
    TempRoot keepExposed(vm, args[4]);
    std::string made;
    try {
        const Value out = vm.call(t.translate, 5, args);
        made = asString(out)->utf8();
    } catch (WwThrow& thrown) {
        std::string text;
        try {
            text = vm.stringify(thrown.value);
        } catch (const WwThrow&) {
            text = "an error";
        }
        for (const std::string& line : thrown.trace) text += "\n  " + line;
        throw CompileError(name, 1, 1, "Snippy's translator failed: " + text);
    }
    // A syntax error comes back as "\x01line\x01col\x01endLine\x01endCol\x01text".
    if (!made.empty() && made[0] == '\x01') {
        size_t at[5];
        at[0] = 0;
        for (int i = 1; i < 5; i++) at[i] = made.find('\x01', at[i - 1] + 1);
        const auto field = [&](int i) { return std::stoi(made.substr(at[i] + 1, at[i + 1] - at[i] - 1)); };
        CompileError error(name, field(0), field(1), made.substr(at[4] + 1));
        error.hasEnd = true;
        error.endLine = field(2);
        error.endCol = field(3);
        throw error;
    }
    return made;
}

}  // namespace ww
