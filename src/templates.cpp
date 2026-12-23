// Page templates (plans/templates-plan.html, part 1): a template (Name.ww.html) is made into
// WinterWolf source as the compiler reads it, by the translator in lib/Web/Templates (written in
// WinterWolf, run here in a VM of its own, as Snippy's is), and is compiled from there as any file
// is: run, built, kept and imported in the same ways. Each line of what it is made into is the
// template's line of the same number; its columns are mapped back to the template's (lexer.h,
// setPositionMap), so that an error names the template's own line and column.

#include "cache.h"
#include "compiler.h"
#include "vm.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <mutex>

#include "section_compiler.h"

namespace ww {

std::vector<std::string> commandLibraryPaths();  // command.cpp
std::vector<std::string> commandLibraryPathsNow();
int commandLoadProgram(const std::string& path, VM& vm, CompilerSession*& session, Program*& program,
                       std::unique_ptr<CompilerSession>& sessionOwner, std::unique_ptr<Program>& programOwner);

namespace {

// The translator, loaded once for the process the first time a template is read.
struct TemplateTranslator {
    std::unique_ptr<VM> vm;
    std::unique_ptr<CompilerSession> session;
    std::unique_ptr<Program> program;
    Value translate = Value::null();
    std::string failure;
    // As the process ends: the cache's writer may still be writing the program kept for it, which
    // must not be freed under it (a check that ended at once, as the translator failed to start).
    // It only waits, starting nothing more: what is still queued may be the units of a `ww build`
    // session already freed, kept for no one (waitForKeeping).
    TemplateTranslator() = default;
    TemplateTranslator(TemplateTranslator&&) = default;
    ~TemplateTranslator() {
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
        const fs::path at = fs::path(library) / "Web" / "Templates" / "Translator.ww";
        if (fs::is_regular_file(at, ec)) return at.string();
    }
    return {};
}

TemplateTranslator& translator() {
    static TemplateTranslator t = [] {
        TemplateTranslator made;
        const std::string path = translatorPath(true);
        if (path.empty()) {
            made.failure = "the templates' translator (Web/Templates/Translator.ww) is not among the libraries";
            return made;
        }
        made.vm = std::make_unique<VM>(true);
        CompilerSession* session = nullptr;
        Program* program = nullptr;
        if (commandLoadProgram(path, *made.vm, session, program, made.session, made.program) != 0) {
            made.failure = "the templates' translator could not be compiled";
            return made;
        }
        try {
            made.vm->load(*program);
            made.vm->runModule(program->entry);
            made.translate = made.vm->globalNamed("templateTranslate");
        } catch (WwThrow&) {
            made.failure = "the templates' translator could not start";
        }
        return made;
    }();
    return t;
}

}  // namespace

bool isTemplatePath(const std::string& path) {
    const std::string suffix = ".ww.html";
    return path.size() > suffix.size() && path.compare(path.size() - suffix.size(), suffix.size(), suffix) == 0;
}

std::vector<std::string> templateTranslatorFiles() {
    namespace fs = std::filesystem;
    std::vector<std::string> files;
    const std::string path = translatorPath();
    if (path.empty()) return files;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(fs::path(path).parent_path(), ec))
        if (entry.is_regular_file(ec) && entry.path().extension() == ".ww") files.push_back(entry.path().string());
    std::sort(files.begin(), files.end());
    return files;
}

void loadTemplateTranslator() {
    std::lock_guard<std::mutex> one(translating());
    if (const std::string& why = translator().failure; !why.empty()) translatorFailed(why);
}

std::string translateTemplate(const std::string& path, const std::string& name, const std::string& source) {
    std::lock_guard<std::mutex> one(translating());
    setPositionMap(name, {});  // none of an earlier translation's, for what this one says
    TemplateTranslator& t = translator();
    if (!t.failure.empty()) throw CompileError(name, 1, 1, t.failure);
    VM& vm = *t.vm;
    Value args[2] = {vm.str(source), vm.str(path)};
    TempRoot keepSource(vm, args[0]);
    TempRoot keepPath(vm, args[1]);
    std::string made;
    try {
        made = asString(vm.call(t.translate, 2, args))->utf8();
    } catch (WwThrow& thrown) {
        std::string text;
        try {
            text = vm.stringify(thrown.value);
        } catch (const WwThrow&) {
            text = "an error";
        }
        for (const std::string& line : thrown.trace) text += "\n  " + line;
        throw CompileError(name, 1, 1, "the templates' translator failed: " + text);
    }
    // A template that cannot be read: "\x01line\x01col\x01text".
    if (!made.empty() && made[0] == '\x01') {
        const size_t a = made.find('\x01', 1), b = made.find('\x01', a + 1);
        throw CompileError(name, std::stoi(made.substr(1, a - 1)), std::stoi(made.substr(a + 1, b - a - 1)), made.substr(b + 1));
    }
    // The code, then "\x02" and its columns' places in the template: "line|g,tl,tc;...\n".
    const size_t split = made.find('\x02');
    if (split == std::string::npos) return made;
    PositionMap map;
    size_t at = split + 1;
    while (at < made.size()) {
        const size_t end = std::min(made.find('\n', at), made.size());
        const size_t bar = made.find('|', at);
        if (bar != std::string::npos && bar < end) {
            const int line = std::stoi(made.substr(at, bar - at));
            std::vector<PositionMark>& marks = map[line];
            size_t p = bar + 1;
            while (p < end) {
                const size_t semi = std::min(made.find(';', p), end);
                const size_t c1 = made.find(',', p), c2 = made.find(',', c1 + 1);
                if (c1 < semi && c2 < semi)
                    marks.push_back({std::stoi(made.substr(p, c1 - p)), std::stoi(made.substr(c1 + 1, c2 - c1 - 1)),
                                     std::stoi(made.substr(c2 + 1, semi - c2 - 1))});
                p = semi + 1;
            }
        }
        at = end + 1;
    }
    setPositionMap(name, std::move(map));
    return made.substr(0, split);
}

}  // namespace ww
