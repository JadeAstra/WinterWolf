// OpenGL recorded for browsers (plans/browser-plan.html, part W1): the list of src/jade/gl.h made
// once more, each call kept as the page's WebGL2 is to make it (serve.h, Op) instead of made on a
// graphics card. What a call would ask the card is answered here: names for new objects, where a
// uniform is (from the shaders' own text), that a shader compiled (Frostfang's subset of GLSL has
// been checked already; the page says if its WebGL2 refuses one), the largest picture.
//
// A copy of what the card would hold is kept (pictures sent from memory, buffers, programs and
// their uniforms, vertex arrays, framebuffers, the state), so that a viewer who comes late is sent
// all of it first, and so that a buffer's bytes go only to the viewers whose draws use them.

#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "../../jade/gl.h"
#include "serve.h"

#include "../../section_ffserve.h"  // last: this file's own code goes in its section (D161)

namespace ww::frostfang::serve {

namespace {

using jade::gl;

const GLenum kDrawFramebuffer = 0x8CA9, kTexture0 = 0x84C0, kInfoLogLength = 0x8B84, kActiveUniforms = 0x8B86;
const GLenum kUnpackRowLength = 0x0CF2, kUnpackSkipRows = 0x0CF3, kUnpackSkipPixels = 0x0CF4;

// -- Bytes out --
struct Out {
    std::string bytes;
    void u8(uint8_t v) { bytes.push_back(static_cast<char>(v)); }
    void u32(uint32_t v) {
        char b[4] = {static_cast<char>(v), static_cast<char>(v >> 8), static_cast<char>(v >> 16), static_cast<char>(v >> 24)};
        bytes.append(b, 4);
    }
    void i32(int32_t v) { u32(static_cast<uint32_t>(v)); }
    void f32(float v) {
        uint32_t u;
        std::memcpy(&u, &v, 4);
        u32(u);
    }
    void raw(const void* p, size_t n) { bytes.append(static_cast<const char*>(p), n); }
    // A count in as few bytes as it needs, seven bits a byte, the low first (LEB128).
    void varint(size_t v) {
        while (v >= 0x80) {
            bytes.push_back(static_cast<char>((v & 0x7F) | 0x80));
            v >>= 7;
        }
        bytes.push_back(static_cast<char>(v));
    }
    void text(const std::string& s) {
        u32(static_cast<uint32_t>(s.size()));
        bytes.append(s);
    }
};

// -- What the card would hold --
struct Texture {
    int width = 0, height = 0;
    GLint internal = 0;
    GLenum format = 0, type = 0;
    std::vector<uint8_t> pixels;  // empty where nothing was sent from memory (a surface drawn on)
    std::map<GLenum, GLint> params;
};
struct Buffer {
    std::vector<uint8_t> bytes;
    size_t written = 0;  // how much of it has been given since it was last sized
    uint64_t version = 1;
};
struct Shader {
    GLenum type = 0;
    std::string source;
    bool deleted = false;  // by the program: it lives on in the programs it is attached to
};
struct UniformValue {
    uint8_t kind = 0;
    uint32_t count = 0;
    std::string numbers;
};
struct Active {
    std::string name;
    GLenum type = 0;
    GLint size = 1;
};
struct Program {
    std::vector<GLuint> shaders;
    bool linked = false;
    std::vector<Active> actives;
    std::map<std::string, GLint> locations;
    std::map<GLint, UniformValue> values;
    GLint nextLocation = 0;
};
struct Attrib {
    bool enabled = false, pointed = false;
    GLint size = 4;
    GLenum type = 0x1406;
    bool normalized = false;
    GLsizei stride = 0;
    uint32_t offset = 0;
    GLuint buffer = 0;
    GLuint divisor = 0;
};
const int kAttribs = 16;
struct VertexArray {
    Attrib attribs[kAttribs];
};
struct Framebuffer {
    GLuint texture = 0;
};

struct Viewer {
    Out out;
    std::map<GLuint, uint64_t> buffers;  // the version of each buffer its page holds
    std::map<GLuint, std::string> held;  // and its bytes, so that only what changes need be sent
};

struct Recorder {
    GLuint next = 1;
    std::map<GLuint, Texture> textures;
    std::map<GLuint, Buffer> buffers;
    std::map<GLuint, Shader> shaders;
    std::map<GLuint, Program> programs;
    std::map<GLuint, VertexArray> arrays;
    std::map<GLuint, Framebuffer> framebuffers;
    VertexArray noArray;  // vertex array 0, never drawn with

    // State.
    GLuint program = 0, array = 0, arrayBuffer = 0, drawFb = 0, readFb = 0;
    GLenum activeUnit = kTexture0;
    std::map<GLenum, GLuint> unitTextures;  // what each unit has bound (TEXTURE_2D)
    GLint viewport[4] = {0, 0, 0, 0}, scissor[4] = {0, 0, 0, 0};
    bool viewportSet = false, scissorSet = false;  // a page's are its canvas's size until they are set
    std::set<GLenum> enabled, disabled;            // a capability is known once it has been sent (dithering begins on)
    GLenum blend[4] = {GL_ONE, GL_ZERO, GL_ONE, GL_ZERO};
    GLboolean colorMask[4] = {1, 1, 1, 1};
    GLfloat clearColor[4] = {0, 0, 0, 0};
    GLint unpackAlignment = 4, unpackRowLength = 0, unpackSkipRows = 0, unpackSkipPixels = 0;
    GLint packAlignment = 4;

    std::map<int, Viewer> viewers;
    int drawFor = 0;

    Out call;  // the call being recorded, before it goes to its viewers

    VertexArray& currentArray() {
        auto found = arrays.find(array);
        return found != arrays.end() ? found->second : noArray;
    }
    Texture* boundTexture() {
        auto bound = unitTextures.find(activeUnit);
        if (bound == unitTextures.end()) return nullptr;
        auto found = textures.find(bound->second);
        return found != textures.end() ? &found->second : nullptr;
    }

    // What a call sets that every page has already (every call that sets state goes to every page,
    // and none is lost, so a page holds what is here), goes nowhere: Drift's frames bound the same
    // programs, arrays, framebuffers and uniforms again and again, some 3 KB of a frame's 14.
    // The call recorded goes to every viewer.
    void toAll() {
        for (auto& [id, v] : viewers) v.out.bytes += call.bytes;
        call.bytes.clear();
    }
    // A draw goes to the viewer drawn for, or to all.
    template <typename F>
    void toDrawn(F before) {
        if (drawFor != 0) {
            auto found = viewers.find(drawFor);
            if (found != viewers.end()) {
                before(found->second);
                found->second.out.bytes += call.bytes;
            }
        } else {
            for (auto& [id, v] : viewers) {
                before(v);
                v.out.bytes += call.bytes;
            }
        }
        call.bytes.clear();
    }
};

Recorder& rec() {
    static Recorder* made = new Recorder();  // never destroyed (see sound/device.cpp)
    return *made;
}

// -- Uniforms from the shaders' text --

GLenum typeNamed(const std::string& name) {
    static const std::map<std::string, GLenum> types = {
        {"float", 0x1406}, {"vec2", 0x8B50}, {"vec3", 0x8B51}, {"vec4", 0x8B52}, {"int", 0x1404}, {"ivec2", 0x8B53}, {"ivec3", 0x8B54},
        {"ivec4", 0x8B55}, {"bool", 0x8B56}, {"bvec2", 0x8B57}, {"bvec3", 0x8B58}, {"bvec4", 0x8B59}, {"mat2", 0x8B5A}, {"mat3", 0x8B5B},
        {"mat4", 0x8B5C}, {"sampler2D", 0x8B5E}, {"uint", 0x1405},
    };
    auto found = types.find(name);
    return found != types.end() ? found->second : 0;
}

// The uniforms a shader's text declares, in order: `uniform [precision] type name[n], ...;`.
void uniformsOf(const std::string& source, std::vector<Active>& into) {
    // Comments out first.
    std::string text;
    text.reserve(source.size());
    for (size_t i = 0; i < source.size(); i++) {
        if (source.compare(i, 2, "//") == 0) {
            while (i < source.size() && source[i] != '\n') i++;
            text.push_back('\n');
        } else if (source.compare(i, 2, "/*") == 0) {
            const size_t end = source.find("*/", i + 2);
            i = end == std::string::npos ? source.size() : end + 1;
            text.push_back(' ');
        } else {
            text.push_back(source[i]);
        }
    }
    auto isWord = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
    size_t at = 0;
    std::vector<std::string> words;
    while ((at = text.find("uniform", at)) != std::string::npos) {
        const bool starts = at == 0 || !isWord(text[at - 1]);
        const size_t after = at + 7;
        at = after;
        if (!starts || (after < text.size() && isWord(text[after]))) continue;
        const size_t end = text.find(';', after);
        if (end == std::string::npos) break;
        const std::string declaration = text.substr(after, end - after);
        at = end + 1;
        if (declaration.find('{') != std::string::npos) continue;  // a block: not in the subset
        // Words and brackets.
        words.clear();
        std::string word;
        for (char c : declaration) {
            if (isWord(c)) {
                word.push_back(c);
            } else {
                if (!word.empty()) words.push_back(word), word.clear();
                if (c == ',' || c == '[' || c == ']') words.push_back(std::string(1, c));
            }
        }
        if (!word.empty()) words.push_back(word);
        size_t w = 0;
        while (w < words.size() && (words[w] == "lowp" || words[w] == "mediump" || words[w] == "highp")) w++;
        if (w >= words.size()) continue;
        const GLenum type = typeNamed(words[w++]);
        if (type == 0) continue;
        while (w < words.size()) {
            Active a;
            a.name = words[w++];
            a.type = type;
            if (w + 2 < words.size() + 0 && words[w] == "[") {
                a.size = std::max(1, std::atoi(words[w + 1].c_str()));
                a.name += "[0]";
                w += 3;
            }
            if (w < words.size() && words[w] == ",") w++;
            const bool known = std::any_of(into.begin(), into.end(), [&](const Active& b) { return b.name == a.name; });
            if (!known) into.push_back(a);
        }
    }
}

// -- The calls --

GLuint APIENTRY createShader(GLenum type) {
    const GLuint id = rec().next++;
    rec().shaders[id].type = type;
    return id;
}
void APIENTRY shaderSource(GLuint shader, GLsizei count, const char* const* strings, const GLint* lengths) {
    auto found = rec().shaders.find(shader);
    if (found == rec().shaders.end()) return;
    std::string& s = found->second.source;
    s.clear();
    for (GLsizei i = 0; i < count; i++) s.append(strings[i], lengths != nullptr && lengths[i] >= 0 ? static_cast<size_t>(lengths[i]) : std::strlen(strings[i]));
}
void APIENTRY compileShader(GLuint shader) {
    Recorder& r = rec();
    auto found = r.shaders.find(shader);
    if (found == r.shaders.end()) return;
    r.call.u8(opShader);
    r.call.u32(shader);
    r.call.u32(found->second.type);
    r.call.text(found->second.source);
    r.toAll();
}
void APIENTRY getShaderiv(GLuint, GLenum name, GLint* out) {
    *out = name == jade::kCompileStatus ? 1 : 0;  // the info log's length 0, too
}
void APIENTRY getShaderInfoLog(GLuint, GLsizei size, GLsizei* length, char* log) {
    if (length != nullptr) *length = 0;
    if (size > 0) log[0] = 0;
}
GLuint APIENTRY createProgram() {
    const GLuint id = rec().next++;
    rec().programs[id];
    return id;
}
void APIENTRY attachShader(GLuint program, GLuint shader) {
    auto found = rec().programs.find(program);
    if (found != rec().programs.end()) found->second.shaders.push_back(shader);
}
void APIENTRY linkProgram(GLuint program) {
    Recorder& r = rec();
    auto found = r.programs.find(program);
    if (found == r.programs.end()) return;
    Program& p = found->second;
    p.linked = true;
    p.actives.clear();
    p.values.clear();  // linking sets every uniform to 0 again
    for (GLuint s : p.shaders) {
        auto shader = r.shaders.find(s);
        if (shader != r.shaders.end()) uniformsOf(shader->second.source, p.actives);
    }
    r.call.u8(opProgram);
    r.call.u32(program);
    r.call.u32(static_cast<uint32_t>(p.shaders.size()));
    for (GLuint s : p.shaders) r.call.u32(s);
    r.toAll();
}
void APIENTRY getProgramiv(GLuint program, GLenum name, GLint* out) {
    *out = 0;
    if (name == jade::kLinkStatus) *out = 1;
    if (name == kActiveUniforms) {
        auto found = rec().programs.find(program);
        if (found != rec().programs.end()) *out = static_cast<GLint>(found->second.actives.size());
    }
}
void APIENTRY getProgramInfoLog(GLuint, GLsizei size, GLsizei* length, char* log) { getShaderInfoLog(0, size, length, log); }
void APIENTRY getActiveUniform(GLuint program, GLuint index, GLsizei size, GLsizei* length, GLint* count, GLenum* type, char* name) {
    if (length != nullptr) *length = 0;
    if (size > 0) name[0] = 0;
    *count = 0;
    *type = 0;
    auto found = rec().programs.find(program);
    if (found == rec().programs.end() || index >= found->second.actives.size()) return;
    const Active& a = found->second.actives[index];
    const size_t n = std::min(a.name.size(), static_cast<size_t>(std::max(size - 1, 0)));
    std::memcpy(name, a.name.data(), n);
    if (size > 0) name[n] = 0;
    if (length != nullptr) *length = static_cast<GLsizei>(n);
    *count = a.size;
    *type = a.type;
}
void APIENTRY useProgram(GLuint program) {
    Recorder& r = rec();
    if (r.program == program) return;
    r.program = program;
    r.call.u8(opUseProgram);
    r.call.u32(program);
    r.toAll();
}
GLint APIENTRY getUniformLocation(GLuint program, const char* name) {
    Recorder& r = rec();
    auto found = r.programs.find(program);
    if (found == r.programs.end()) return -1;
    Program& p = found->second;
    std::string n = name;
    auto known = p.locations.find(n);
    if (known != p.locations.end()) return known->second;
    // Declared? "x" and "x[0]" both name an array's first.
    std::string base = n;
    if (base.size() > 3 && base.compare(base.size() - 3, 3, "[0]") == 0) base.resize(base.size() - 3);
    const bool declared = std::any_of(p.actives.begin(), p.actives.end(), [&](const Active& a) { return a.name == n || a.name == base + "[0]" || a.name == base; });
    if (!declared) return -1;
    const GLint location = p.nextLocation++;
    p.locations[n] = location;
    r.call.u8(opUniformName);
    r.call.u32(program);
    r.call.i32(location);
    r.call.text(n);
    r.toAll();
    return location;
}

int widthOf(uint8_t kind) {
    switch (kind) {
        case u2f: case u2fv: return 2;
        case u3fv: return 3;
        case u4fv: case uMat2: return 4;
        case uMat3: return 9;
        case uMat4: return 16;
        default: return 1;
    }
}
void uniform(GLint location, uint8_t kind, GLsizei count, const void* numbers) {
    Recorder& r = rec();
    if (location < 0 || count < 0) return;
    const size_t bytes = static_cast<size_t>(count) * static_cast<size_t>(widthOf(kind)) * 4;
    auto found = r.programs.find(r.program);
    if (found != r.programs.end()) {
        UniformValue& v = found->second.values[location];
        if (v.kind == kind && v.count == static_cast<uint32_t>(count) && v.numbers.size() == bytes && std::memcmp(v.numbers.data(), numbers, bytes) == 0) return;
        v.kind = kind;
        v.count = static_cast<uint32_t>(count);
        v.numbers.assign(static_cast<const char*>(numbers), bytes);
    }
    r.call.u8(opUniform);
    r.call.i32(location);
    r.call.u8(kind);
    r.call.u32(static_cast<uint32_t>(count));
    r.call.raw(numbers, bytes);
    r.toAll();
}
void APIENTRY uniform1i(GLint location, GLint v) { uniform(location, u1i, 1, &v); }
void APIENTRY uniform1f(GLint location, GLfloat v) { uniform(location, u1f, 1, &v); }
void APIENTRY uniform2f(GLint location, GLfloat a, GLfloat b) {
    const GLfloat v[2] = {a, b};
    uniform(location, u2f, 1, v);
}
void APIENTRY uniform1fv(GLint location, GLsizei count, const GLfloat* v) { uniform(location, u1fv, count, v); }
void APIENTRY uniform2fv(GLint location, GLsizei count, const GLfloat* v) { uniform(location, u2fv, count, v); }
void APIENTRY uniform3fv(GLint location, GLsizei count, const GLfloat* v) { uniform(location, u3fv, count, v); }
void APIENTRY uniform4fv(GLint location, GLsizei count, const GLfloat* v) { uniform(location, u4fv, count, v); }
void APIENTRY uniform1iv(GLint location, GLsizei count, const GLint* v) { uniform(location, u1iv, count, v); }
// Transposed matrices are not in the list's use; they go as given.
void APIENTRY uniformMatrix2fv(GLint location, GLsizei count, GLboolean, const GLfloat* v) { uniform(location, uMat2, count, v); }
void APIENTRY uniformMatrix3fv(GLint location, GLsizei count, GLboolean, const GLfloat* v) { uniform(location, uMat3, count, v); }
void APIENTRY uniformMatrix4fv(GLint location, GLsizei count, GLboolean, const GLfloat* v) { uniform(location, uMat4, count, v); }

void APIENTRY genVertexArrays(GLsizei n, GLuint* out) {
    Recorder& r = rec();
    for (GLsizei i = 0; i < n; i++) {
        out[i] = r.next++;
        r.arrays[out[i]];
        r.call.u8(opVaoCreate);
        r.call.u32(out[i]);
    }
    r.toAll();
}
void APIENTRY bindVertexArray(GLuint array) {
    Recorder& r = rec();
    if (r.array == array) return;
    r.array = array;
    r.call.u8(opVaoBind);
    r.call.u32(array);
    r.toAll();
}
void APIENTRY genBuffers(GLsizei n, GLuint* out) {
    Recorder& r = rec();
    for (GLsizei i = 0; i < n; i++) {
        out[i] = r.next++;
        r.buffers[out[i]];
        r.call.u8(opBufferCreate);
        r.call.u32(out[i]);
    }
    r.toAll();
}
void APIENTRY bindBuffer(GLenum target, GLuint buffer) {
    Recorder& r = rec();
    if (target == jade::kArrayBuffer) {
        if (r.arrayBuffer == buffer) return;
        r.arrayBuffer = buffer;
    }
    r.call.u8(opBufferBind);
    r.call.u32(target);
    r.call.u32(buffer);
    r.toAll();
}
// A buffer's bytes are kept here, and sent to a viewer when a draw of theirs uses them. What is
// written again as it was changes nothing, and nothing is sent: Frostfang's marks fill their buffer
// afresh each frame (BufferData with no bytes, then BufferSubData), 1.2 MB a frame for Drift's stars,
// which are the same every frame.
void APIENTRY bufferData(GLenum target, ptrdiff_t size, const void* data, GLenum) {
    Recorder& r = rec();
    if (target != jade::kArrayBuffer) return;
    auto found = r.buffers.find(r.arrayBuffer);
    if (found == r.buffers.end() || size < 0) return;
    Buffer& b = found->second;
    const size_t n = static_cast<size_t>(size);
    if (data == nullptr) {
        // Fresh room, its bytes undefined: those held are kept, as good as any.
        if (n == b.bytes.size()) return;
        b.bytes.resize(n);
        b.written = std::min(b.written, n);
        b.version++;
        return;
    }
    if (n == b.bytes.size() && b.written == n && std::memcmp(b.bytes.data(), data, n) == 0) return;
    b.bytes.resize(n);
    std::memcpy(b.bytes.data(), data, n);
    b.written = n;
    b.version++;
}
void APIENTRY bufferSubData(GLenum target, ptrdiff_t offset, ptrdiff_t size, const void* data) {
    Recorder& r = rec();
    if (target != jade::kArrayBuffer) return;
    auto found = r.buffers.find(r.arrayBuffer);
    if (found == r.buffers.end() || offset < 0 || size < 0) return;
    Buffer& b = found->second;
    const size_t end = static_cast<size_t>(offset + size);
    if (end <= b.written && std::memcmp(b.bytes.data() + offset, data, static_cast<size_t>(size)) == 0) return;
    if (end > b.bytes.size()) b.bytes.resize(end);
    std::memcpy(b.bytes.data() + offset, data, static_cast<size_t>(size));
    b.written = std::max(b.written, end);
    b.version++;
}
void APIENTRY enableVertexAttribArray(GLuint index) {
    Recorder& r = rec();
    if (index < kAttribs) {
        if (r.currentArray().attribs[index].enabled) return;
        r.currentArray().attribs[index].enabled = true;
    }
    r.call.u8(opAttribEnable);
    r.call.u32(index);
    r.toAll();
}
void APIENTRY vertexAttribPointer(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void* offset) {
    Recorder& r = rec();
    const uint32_t at = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(offset));
    if (index < kAttribs) {
        Attrib& a = r.currentArray().attribs[index];
        if (a.pointed && a.size == size && a.type == type && a.normalized == (normalized != 0) && a.stride == stride && a.offset == at && a.buffer == r.arrayBuffer) return;
        a.pointed = true;
        a.size = size;
        a.type = type;
        a.normalized = normalized != 0;
        a.stride = stride;
        a.offset = at;
        a.buffer = r.arrayBuffer;
    }
    r.call.u8(opAttribPointer);
    r.call.u32(index);
    r.call.i32(size);
    r.call.u32(type);
    r.call.u8(normalized ? 1 : 0);
    r.call.i32(stride);
    r.call.u32(at);
    r.toAll();
}
void APIENTRY vertexAttribDivisor(GLuint index, GLuint divisor) {
    Recorder& r = rec();
    if (index < kAttribs) {
        if (r.currentArray().attribs[index].divisor == divisor) return;
        r.currentArray().attribs[index].divisor = divisor;
    }
    r.call.u8(opAttribDivisor);
    r.call.u32(index);
    r.call.u32(divisor);
    r.toAll();
}
// FNV-1a over bytes: what a buffer's change says the buffer is to be once applied, so that a page
// (and the test of ff serve) can tell it has every byte right.
uint32_t fnv(const uint8_t* p, size_t n) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

// How many bytes from the start of the two are alike, of `most`.
size_t alike(const uint8_t* a, const uint8_t* b, size_t most) {
    size_t n = 0;
    while (n + 8 <= most) {
        uint64_t x, y;
        std::memcpy(&x, a + n, 8);
        std::memcpy(&y, b + n, 8);
        if (x != y) break;
        n += 8;
    }
    while (n < most && a[n] == b[n]) n++;
    return n;
}
// Where the blocks of a buffer are, by a number made of a block's bytes: the first block of each number. One table, kept from
// buffer to buffer (a buffer of 60 KB has 15,000 blocks, every one an allocation of its own in a std::unordered_map: a tenth of
// a served game's time until 0.9.50371); an entry of an earlier buffer is known by its round.
struct Blocks {
    struct Entry {
        uint64_t key = 0;
        uint32_t at = 0;
        uint32_t round = 0;
    };
    std::vector<Entry> entries;
    size_t mask = 0;
    uint32_t round = 0;
    void begin(size_t blocks) {
        size_t size = 1024;
        while (size < blocks * 2) size *= 2;
        if (size > entries.size() || ++round == 0) {
            entries.assign(std::max(size, entries.size()), Entry{});
            round = 1;
        }
        mask = entries.size() - 1;
    }
    size_t place(uint64_t key) const {
        size_t i = static_cast<size_t>((key * 0x9E3779B97F4A7C15ull) >> 32) & mask;
        while (entries[i].round == round && entries[i].key != key) i = (i + 1) & mask;
        return i;
    }
    void add(uint64_t key, uint32_t at) {
        Entry& e = entries[place(key)];
        if (e.round != round) e = {key, at, round};
    }
    const Entry* find(uint64_t key) const {
        const Entry& e = entries[place(key)];
        return e.round == round ? &e : nullptr;
    }
};

// A buffer's bytes, to a viewer. Where the page holds the buffer already, what is to be made of
// what it holds, where that is shorter than the bytes (opBufferChange): its bytes kept where they
// are (a game's text, drawn the same frame after frame, is the same bytes in its buffer, 76 a
// letter), its bytes taken from where they were (a thing more or less earlier in the buffer moves
// all after it along), and the rest sent. Drift's text was sent whole every frame for a number
// changed in it, 60 KB of a frame's 64.
void sendBuffer(Viewer& v, GLuint id, const Buffer& b) {
    Out& o = v.out;
    const uint8_t* now = b.bytes.data();
    const size_t n = b.written;
    std::string& was = v.held[id];
    v.buffers[id] = b.version;
    if (!was.empty() && n > 0) {
        const auto* old = reinterpret_cast<const uint8_t*>(was.data());
        const size_t oldN = was.size();
        Out steps;
        size_t i = 0, literal = 0;  // literal: where the bytes still to be sent as they are begin
        auto sendLiteral = [&](size_t upto) {
            if (upto <= literal) return;
            steps.varint((upto - literal) << 1);
            steps.raw(now + literal, upto - literal);
        };
        auto copy = [&](size_t from, size_t count) {
            sendLiteral(i);
            steps.varint(count << 1 | 1);
            steps.varint(from);
            i += count;
            literal = i;
        };
        // Where each 16 bytes of what the page holds are, at every fourth byte: made only when the
        // bytes are not where they were.
        static thread_local Blocks blocks;
        bool made = false;
        auto key = [](const uint8_t* p) {
            uint64_t a, c;
            std::memcpy(&a, p, 8);
            std::memcpy(&c, p + 8, 8);
            return a * 0x9E3779B97F4A7C15ull ^ (c + (c << 17));
        };
        while (i < n && steps.bytes.size() < n) {
            const size_t same = i < oldN ? alike(now + i, old + i, std::min(n, oldN) - i) : 0;
            if (same >= 6 || (same > 0 && i + same == n)) {
                copy(i, same);
                continue;
            }
            if (i + 16 <= n && oldN >= 16) {
                if (!made) {
                    blocks.begin(oldN / 4);
                    for (size_t j = 0; j + 16 <= oldN; j += 4) blocks.add(key(old + j), static_cast<uint32_t>(j));
                    made = true;
                }
                const Blocks::Entry* found = blocks.find(key(now + i));
                if (found != nullptr && std::memcmp(old + found->at, now + i, 16) == 0) {
                    const size_t from = found->at;
                    const size_t count = 16 + alike(now + i + 16, old + from + 16, std::min(n - i, oldN - from) - 16);
                    if (count >= 24) {
                        copy(from, count);
                        continue;
                    }
                }
            }
            i++;
        }
        if (i >= n) {
            sendLiteral(n);
            if (steps.bytes.size() + 12 < n) {
                o.u8(opBufferChange);
                o.u32(id);
                o.u32(static_cast<uint32_t>(n));
                o.u32(fnv(now, n));
                o.raw(steps.bytes.data(), steps.bytes.size());
                was.assign(reinterpret_cast<const char*>(now), n);
                return;
            }
        }
    }
    o.u8(opBufferContent);
    o.u32(id);
    o.u32(static_cast<uint32_t>(n));
    o.raw(now, n);
    was.assign(reinterpret_cast<const char*>(now), n);
}
void APIENTRY drawArraysInstanced(GLenum mode, GLint first, GLsizei count, GLsizei instances) {
    Recorder& r = rec();
    r.call.u8(opDrawInstanced);
    r.call.u32(mode);
    r.call.i32(first);
    r.call.i32(count);
    r.call.i32(instances);
    VertexArray& array = r.currentArray();
    r.toDrawn([&](Viewer& v) {
        // The bytes of the buffers this draw reads, where the page has not got them as they are.
        for (const Attrib& a : array.attribs) {
            if (!a.enabled || !a.pointed || a.buffer == 0) continue;
            auto found = r.buffers.find(a.buffer);
            if (found == r.buffers.end()) continue;
            auto held = v.buffers.find(a.buffer);
            if (held == v.buffers.end() || held->second != found->second.version) sendBuffer(v, a.buffer, found->second);
        }
    });
}
void APIENTRY activeTexture(GLenum unit) {
    Recorder& r = rec();
    if (r.activeUnit == unit) return;
    r.activeUnit = unit;
    r.call.u8(opActiveTexture);
    r.call.u32(unit);
    r.toAll();
}
void APIENTRY genFramebuffers(GLsizei n, GLuint* out) {
    Recorder& r = rec();
    for (GLsizei i = 0; i < n; i++) {
        out[i] = r.next++;
        r.framebuffers[out[i]];
        r.call.u8(opFbCreate);
        r.call.u32(out[i]);
    }
    r.toAll();
}
void APIENTRY bindFramebuffer(GLenum target, GLuint fb) {
    Recorder& r = rec();
    if ((target == kDrawFramebuffer && r.drawFb == fb) || (target == jade::kReadFramebuffer && r.readFb == fb) ||
        (target == jade::kFramebuffer && r.drawFb == fb && r.readFb == fb))
        return;
    if (target == jade::kFramebuffer || target == kDrawFramebuffer) r.drawFb = fb;
    if (target == jade::kFramebuffer || target == jade::kReadFramebuffer) r.readFb = fb;
    r.call.u8(opFbBind);
    r.call.u32(target);
    r.call.u32(fb);
    r.toAll();
}
void APIENTRY framebufferTexture2D(GLenum target, GLenum attachment, GLenum textureTarget, GLuint texture, GLint level) {
    Recorder& r = rec();
    const GLuint fb = target == jade::kReadFramebuffer ? r.readFb : r.drawFb;
    auto found = r.framebuffers.find(fb);
    if (found != r.framebuffers.end() && attachment == jade::kColorAttachment0) found->second.texture = texture;
    r.call.u8(opFbTexture);
    r.call.u32(target);
    r.call.u32(attachment);
    r.call.u32(textureTarget);
    r.call.u32(texture);
    r.call.i32(level);
    r.toAll();
}
GLenum APIENTRY checkFramebufferStatus(GLenum) { return jade::kFramebufferComplete; }

void deleted(uint8_t kind, GLuint id) {
    Recorder& r = rec();
    r.call.u8(opDelete);
    r.call.u8(kind);
    r.call.u32(id);
    r.toAll();
}
void APIENTRY deleteFramebuffers(GLsizei n, const GLuint* ids) {
    for (GLsizei i = 0; i < n; i++)
        if (ids[i] != 0 && rec().framebuffers.erase(ids[i]) != 0) {
            if (rec().drawFb == ids[i]) rec().drawFb = 0;  // deleting what is bound unbinds it
            if (rec().readFb == ids[i]) rec().readFb = 0;
            deleted(0, ids[i]);
        }
}
void APIENTRY deleteBuffers(GLsizei n, const GLuint* ids) {
    for (GLsizei i = 0; i < n; i++) {
        if (ids[i] == 0 || rec().buffers.erase(ids[i]) == 0) continue;
        if (rec().arrayBuffer == ids[i]) rec().arrayBuffer = 0;
        for (auto& [id, v] : rec().viewers) {
            v.buffers.erase(ids[i]);
            v.held.erase(ids[i]);
        }
        deleted(1, ids[i]);
    }
}
void APIENTRY deleteVertexArrays(GLsizei n, const GLuint* ids) {
    for (GLsizei i = 0; i < n; i++)
        if (ids[i] != 0 && rec().arrays.erase(ids[i]) != 0) {
            if (rec().array == ids[i]) rec().array = 0;
            deleted(2, ids[i]);
        }
}
void APIENTRY deleteProgram(GLuint id) {
    if (id != 0 && rec().programs.erase(id) != 0) deleted(3, id);
}
// A shader attached to a program lives on in it; the program here keeps only its number, and its
// uniforms were read at linking.
void APIENTRY deleteShader(GLuint id) {
    auto found = rec().shaders.find(id);
    if (id == 0 || found == rec().shaders.end() || found->second.deleted) return;
    found->second.deleted = true;
    deleted(4, id);
}
void APIENTRY blitFramebuffer(GLint x0, GLint y0, GLint x1, GLint y1, GLint dx0, GLint dy0, GLint dx1, GLint dy1, GLbitfield mask, GLenum filter) {
    Recorder& r = rec();
    r.call.u8(opBlit);
    for (GLint v : {x0, y0, x1, y1, dx0, dy0, dx1, dy1}) r.call.i32(v);
    r.call.u32(mask);
    r.call.u32(filter);
    r.toDrawn([](Viewer&) {});
}
void APIENTRY blendFuncSeparate(GLenum a, GLenum b, GLenum c, GLenum d) {
    Recorder& r = rec();
    if (r.blend[0] == a && r.blend[1] == b && r.blend[2] == c && r.blend[3] == d) return;
    r.blend[0] = a, r.blend[1] = b, r.blend[2] = c, r.blend[3] = d;
    r.call.u8(opBlendFunc);
    for (GLenum v : {a, b, c, d}) r.call.u32(v);
    r.toAll();
}

void APIENTRY pixelStorei(GLenum name, GLint value) {
    Recorder& r = rec();
    if (name == GL_UNPACK_ALIGNMENT) r.unpackAlignment = value;
    if (name == GL_PACK_ALIGNMENT) r.packAlignment = value;
    if (name == kUnpackRowLength) r.unpackRowLength = value;
    if (name == kUnpackSkipRows) r.unpackSkipRows = value;
    if (name == kUnpackSkipPixels) r.unpackSkipPixels = value;
    // The page unpacks tightly packed rows alone: what is sent is packed so here.
}
int bytesPerPixel(GLenum format) { return format == GL_RGBA ? 4 : format == jade::kRed ? 1 : 4; }
// The pixels a call gives, `w` by `h`, as tightly packed rows.
std::vector<uint8_t> packed(const void* data, int w, int h, GLenum format) {
    Recorder& r = rec();
    const size_t pixel = static_cast<size_t>(bytesPerPixel(format));
    const size_t rowPixels = static_cast<size_t>(r.unpackRowLength > 0 ? r.unpackRowLength : w);
    const size_t align = static_cast<size_t>(std::max(r.unpackAlignment, 1));
    const size_t stride = (rowPixels * pixel + align - 1) / align * align;
    const size_t row = static_cast<size_t>(w) * pixel;
    std::vector<uint8_t> out(row * static_cast<size_t>(h));
    const auto* in = static_cast<const uint8_t*>(data) + static_cast<size_t>(r.unpackSkipRows) * stride + static_cast<size_t>(r.unpackSkipPixels) * pixel;
    for (int y = 0; y < h; y++) std::memcpy(out.data() + static_cast<size_t>(y) * row, in + static_cast<size_t>(y) * stride, row);
    return out;
}
// A picture's bytes as the page reads them: u32 their length (0, none), u32 how many runs, then each
// run: u32 zeros left out, u32 bytes written, the bytes. Runs of 32 zeros or more are left out: a
// glyph atlas starts empty (Jade's two are 8 MB), and a late browser is sent each picture whole.
void pixelsOut(Out& o, const std::vector<uint8_t>& pixels) {
    const size_t n = pixels.size();
    o.u32(static_cast<uint32_t>(n));
    if (n == 0) return;
    const size_t countAt = o.bytes.size();
    o.u32(0);
    uint32_t runs = 0;
    size_t i = 0;
    while (i < n) {
        size_t zeros = 0;
        while (i + zeros < n && pixels[i + zeros] == 0) zeros++;
        // Each run but the first starts at a gap of 32 or more (a shorter one is written in the run before).
        size_t start = i + zeros, end = start;
        if (start == n) break;
        while (end < n) {
            if (pixels[end] != 0) {
                end++;
                continue;
            }
            size_t gap = end;
            while (gap < n && pixels[gap] == 0 && gap - end < 32) gap++;
            if (gap == n || gap - end >= 32) break;
            end = gap;
        }
        o.u32(static_cast<uint32_t>(zeros));
        o.u32(static_cast<uint32_t>(end - start));
        o.raw(pixels.data() + start, end - start);
        runs++;
        i = end;
    }
    std::memcpy(o.bytes.data() + countAt, &runs, 4);
}
void APIENTRY texImage2D(GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLint, GLenum format, GLenum type, const void* data) {
    Recorder& r = rec();
    Texture* t = r.boundTexture();
    std::vector<uint8_t> pixels;
    if (data != nullptr && w > 0 && h > 0) pixels = packed(data, w, h, format);
    if (t != nullptr && level == 0) {
        t->width = w;
        t->height = h;
        t->internal = internal;
        t->format = format;
        t->type = type;
        t->pixels = pixels;
    }
    r.call.u8(opTexImage);
    r.call.u32(target);
    r.call.i32(level);
    r.call.i32(internal);
    r.call.i32(w);
    r.call.i32(h);
    r.call.u32(format);
    r.call.u32(type);
    pixelsOut(r.call, pixels);
    r.toAll();
}
void APIENTRY texSubImage2D(GLenum target, GLint level, GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, const void* data) {
    Recorder& r = rec();
    if (w <= 0 || h <= 0 || data == nullptr) return;
    std::vector<uint8_t> pixels = packed(data, w, h, format);
    Texture* t = r.boundTexture();
    if (t != nullptr && level == 0 && t->width > 0 && t->height > 0 && x >= 0 && y >= 0 && x + w <= t->width && y + h <= t->height) {
        const size_t pixel = static_cast<size_t>(bytesPerPixel(t->format));
        if (t->pixels.empty()) t->pixels.assign(static_cast<size_t>(t->width) * static_cast<size_t>(t->height) * pixel, 0);
        const size_t row = static_cast<size_t>(w) * pixel;
        for (int j = 0; j < h; j++)
            std::memcpy(t->pixels.data() + (static_cast<size_t>(y + j) * static_cast<size_t>(t->width) + static_cast<size_t>(x)) * pixel,
                        pixels.data() + static_cast<size_t>(j) * row, row);
    }
    r.call.u8(opTexSubImage);
    r.call.u32(target);
    r.call.i32(level);
    r.call.i32(x);
    r.call.i32(y);
    r.call.i32(w);
    r.call.i32(h);
    r.call.u32(format);
    r.call.u32(type);
    pixelsOut(r.call, pixels);
    r.toAll();
}
void APIENTRY bindTexture(GLenum target, GLuint texture) {
    Recorder& r = rec();
    if (target == GL_TEXTURE_2D) {
        auto bound = r.unitTextures.find(r.activeUnit);
        if ((bound == r.unitTextures.end() ? 0u : bound->second) == texture) return;
    }
    r.unitTextures[r.activeUnit] = texture;
    r.call.u8(opTexBind);
    r.call.u32(target);
    r.call.u32(texture);
    r.toAll();
}
void APIENTRY texParameteri(GLenum target, GLenum name, GLint value) {
    Recorder& r = rec();
    if (Texture* t = r.boundTexture()) t->params[name] = value;
    r.call.u8(opTexParam);
    r.call.u32(target);
    r.call.u32(name);
    r.call.i32(value);
    r.toAll();
}
void APIENTRY genTextures(GLsizei n, GLuint* out) {
    Recorder& r = rec();
    for (GLsizei i = 0; i < n; i++) {
        out[i] = r.next++;
        r.textures[out[i]];
        r.call.u8(opTexCreate);
        r.call.u32(out[i]);
    }
    r.toAll();
}
void APIENTRY deleteTextures(GLsizei n, const GLuint* ids) {
    for (GLsizei i = 0; i < n; i++) {
        if (ids[i] == 0 || rec().textures.erase(ids[i]) == 0) continue;
        for (auto& [unit, bound] : rec().unitTextures)
            if (bound == ids[i]) bound = 0;
        deleted(5, ids[i]);
    }
}
void APIENTRY enable(GLenum cap) {
    Recorder& r = rec();
    if (!r.enabled.insert(cap).second) return;
    r.disabled.erase(cap);
    r.call.u8(opEnable);
    r.call.u32(cap);
    r.toAll();
}
void APIENTRY disable(GLenum cap) {
    Recorder& r = rec();
    if (!r.disabled.insert(cap).second) return;
    r.enabled.erase(cap);
    r.call.u8(opDisable);
    r.call.u32(cap);
    r.toAll();
}
void APIENTRY clearColor(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha) {
    Recorder& r = rec();
    if (r.clearColor[0] == red && r.clearColor[1] == green && r.clearColor[2] == blue && r.clearColor[3] == alpha) return;
    r.clearColor[0] = red, r.clearColor[1] = green, r.clearColor[2] = blue, r.clearColor[3] = alpha;
    r.call.u8(opClearColor);
    for (GLfloat v : {red, green, blue, alpha}) r.call.f32(v);
    r.toAll();
}
void APIENTRY clear(GLbitfield mask) {
    Recorder& r = rec();
    r.call.u8(opClear);
    r.call.u32(mask);
    r.toDrawn([](Viewer&) {});
}
void APIENTRY viewport(GLint x, GLint y, GLsizei w, GLsizei h) {
    Recorder& r = rec();
    if (r.viewportSet && r.viewport[0] == x && r.viewport[1] == y && r.viewport[2] == w && r.viewport[3] == h) return;
    r.viewportSet = true;
    r.viewport[0] = x, r.viewport[1] = y, r.viewport[2] = w, r.viewport[3] = h;
    r.call.u8(opViewport);
    for (GLint v : {x, y, w, h}) r.call.i32(v);
    r.toAll();
}
void APIENTRY scissor(GLint x, GLint y, GLsizei w, GLsizei h) {
    Recorder& r = rec();
    if (r.scissorSet && r.scissor[0] == x && r.scissor[1] == y && r.scissor[2] == w && r.scissor[3] == h) return;
    r.scissorSet = true;
    r.scissor[0] = x, r.scissor[1] = y, r.scissor[2] = w, r.scissor[3] = h;
    r.call.u8(opScissor);
    for (GLint v : {x, y, w, h}) r.call.i32(v);
    r.toAll();
}
void APIENTRY colorMask(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha) {
    Recorder& r = rec();
    if (r.colorMask[0] == red && r.colorMask[1] == green && r.colorMask[2] == blue && r.colorMask[3] == alpha) return;
    r.colorMask[0] = red, r.colorMask[1] = green, r.colorMask[2] = blue, r.colorMask[3] = alpha;
    r.call.u8(opColorMask);
    for (GLboolean v : {red, green, blue, alpha}) r.call.u8(v ? 1 : 0);
    r.toAll();
}
// Nothing is on a card here: a picture read back is clear. (plans/outstanding.html, o-serve-read.)
void APIENTRY readPixels(GLint, GLint, GLsizei w, GLsizei h, GLenum format, GLenum, void* out) {
    if (w <= 0 || h <= 0) return;
    const size_t pixel = static_cast<size_t>(bytesPerPixel(format));
    const size_t align = static_cast<size_t>(std::max(rec().packAlignment, 1));
    const size_t stride = (static_cast<size_t>(w) * pixel + align - 1) / align * align;
    std::memset(out, 0, stride * static_cast<size_t>(h));
}
void APIENTRY getIntegerv(GLenum name, GLint* out) {
    // WebGL2 promises 2048; every browser of the last years has 4096 at least.
    *out = name == GL_MAX_TEXTURE_SIZE ? 4096 : 0;
}
const GLubyte* APIENTRY getString(GLenum name) {
    static const char renderer[] = "Frostfang's recorder (drawn by a browser's WebGL2)";
    static const char version[] = "3.3 (recorded for WebGL2)";
    return reinterpret_cast<const GLubyte*>(name == GL_RENDERER ? renderer : name == GL_VERSION ? version : "");
}
void APIENTRY finish() {}

// -- A viewer who comes late: all the card holds, as the calls that would make it --

void catchUp(Viewer& v) {
    Recorder& r = rec();
    Out& o = v.out;
    for (const auto& [id, t] : r.textures) {
        o.u8(opTexCreate);
        o.u32(id);
        o.u8(opTexBind);
        o.u32(GL_TEXTURE_2D);
        o.u32(id);
        for (const auto& [name, value] : t.params) {
            o.u8(opTexParam);
            o.u32(GL_TEXTURE_2D);
            o.u32(name);
            o.i32(value);
        }
        if (t.width > 0) {
            o.u8(opTexImage);
            o.u32(GL_TEXTURE_2D);
            o.i32(0);
            o.i32(t.internal);
            o.i32(t.width);
            o.i32(t.height);
            o.u32(t.format);
            o.u32(t.type);
            pixelsOut(o, t.pixels);
        }
    }
    for (const auto& [id, b] : r.buffers) {
        o.u8(opBufferCreate);
        o.u32(id);
    }
    for (const auto& [id, s] : r.shaders) {
        o.u8(opShader);
        o.u32(id);
        o.u32(s.type);
        o.text(s.source);
    }
    for (const auto& [id, p] : r.programs) {
        if (!p.linked) continue;
        o.u8(opProgram);
        o.u32(id);
        o.u32(static_cast<uint32_t>(p.shaders.size()));
        for (GLuint s : p.shaders) o.u32(s);
        for (const auto& [name, location] : p.locations) {
            o.u8(opUniformName);
            o.u32(id);
            o.i32(location);
            o.text(name);
        }
        if (p.values.empty()) continue;
        o.u8(opUseProgram);
        o.u32(id);
        for (const auto& [location, value] : p.values) {
            o.u8(opUniform);
            o.i32(location);
            o.u8(value.kind);
            o.u32(value.count);
            o.bytes += value.numbers;
        }
    }
    // Shaders that live on only in their programs go now.
    for (const auto& [id, s] : r.shaders) {
        if (!s.deleted) continue;
        o.u8(opDelete);
        o.u8(4);
        o.u32(id);
    }
    for (const auto& [id, a] : r.arrays) {
        o.u8(opVaoCreate);
        o.u32(id);
        o.u8(opVaoBind);
        o.u32(id);
        for (int i = 0; i < kAttribs; i++) {
            const Attrib& at = a.attribs[i];
            if (at.pointed) {
                o.u8(opBufferBind);
                o.u32(jade::kArrayBuffer);
                o.u32(at.buffer);
                o.u8(opAttribPointer);
                o.u32(static_cast<uint32_t>(i));
                o.i32(at.size);
                o.u32(at.type);
                o.u8(at.normalized ? 1 : 0);
                o.i32(at.stride);
                o.u32(at.offset);
            }
            if (at.enabled) {
                o.u8(opAttribEnable);
                o.u32(static_cast<uint32_t>(i));
            }
            if (at.divisor != 0) {
                o.u8(opAttribDivisor);
                o.u32(static_cast<uint32_t>(i));
                o.u32(at.divisor);
            }
        }
    }
    for (const auto& [id, f] : r.framebuffers) {
        o.u8(opFbCreate);
        o.u32(id);
        if (f.texture == 0) continue;
        o.u8(opFbBind);
        o.u32(jade::kFramebuffer);
        o.u32(id);
        o.u8(opFbTexture);
        o.u32(jade::kFramebuffer);
        o.u32(jade::kColorAttachment0);
        o.u32(GL_TEXTURE_2D);
        o.u32(f.texture);
        o.i32(0);
    }
    // The state, as it is now.
    o.u8(opVaoBind);
    o.u32(r.array);
    o.u8(opBufferBind);
    o.u32(jade::kArrayBuffer);
    o.u32(r.arrayBuffer);
    o.u8(opUseProgram);
    o.u32(r.program);
    for (const auto& [unit, texture] : r.unitTextures) {
        o.u8(opActiveTexture);
        o.u32(unit);
        o.u8(opTexBind);
        o.u32(GL_TEXTURE_2D);
        o.u32(texture);
    }
    o.u8(opActiveTexture);
    o.u32(r.activeUnit);
    o.u8(opFbBind);
    o.u32(kDrawFramebuffer);
    o.u32(r.drawFb);
    o.u8(opFbBind);
    o.u32(jade::kReadFramebuffer);
    o.u32(r.readFb);
    if (r.viewportSet) {
        o.u8(opViewport);
        for (GLint x : r.viewport) o.i32(x);
    }
    if (r.scissorSet) {
        o.u8(opScissor);
        for (GLint x : r.scissor) o.i32(x);
    }
    for (GLenum cap : r.enabled) {
        o.u8(opEnable);
        o.u32(cap);
    }
    for (GLenum cap : r.disabled) {
        o.u8(opDisable);
        o.u32(cap);
    }
    o.u8(opBlendFunc);
    for (GLenum x : r.blend) o.u32(x);
    o.u8(opColorMask);
    for (GLboolean x : r.colorMask) o.u8(x ? 1 : 0);
    o.u8(opClearColor);
    for (GLfloat x : r.clearColor) o.f32(x);
}

}  // namespace

void installRecorder() {
    jade::GlApi& g = jade::gl;
    g.CreateShader = createShader;
    g.ShaderSource = shaderSource;
    g.CompileShader = compileShader;
    g.GetShaderiv = getShaderiv;
    g.GetShaderInfoLog = getShaderInfoLog;
    g.CreateProgram = createProgram;
    g.AttachShader = attachShader;
    g.LinkProgram = linkProgram;
    g.GetProgramiv = getProgramiv;
    g.UseProgram = useProgram;
    g.GetUniformLocation = getUniformLocation;
    g.Uniform1i = uniform1i;
    g.Uniform1f = uniform1f;
    g.Uniform2f = uniform2f;
    g.GenVertexArrays = genVertexArrays;
    g.BindVertexArray = bindVertexArray;
    g.GenBuffers = genBuffers;
    g.BindBuffer = bindBuffer;
    g.BufferData = bufferData;
    g.BufferSubData = bufferSubData;
    g.EnableVertexAttribArray = enableVertexAttribArray;
    g.VertexAttribPointer = vertexAttribPointer;
    g.VertexAttribDivisor = vertexAttribDivisor;
    g.DrawArraysInstanced = drawArraysInstanced;
    g.ActiveTexture = activeTexture;
    g.GenFramebuffers = genFramebuffers;
    g.BindFramebuffer = bindFramebuffer;
    g.FramebufferTexture2D = framebufferTexture2D;
    g.CheckFramebufferStatus = checkFramebufferStatus;
    g.DeleteFramebuffers = deleteFramebuffers;
    g.DeleteBuffers = deleteBuffers;
    g.DeleteVertexArrays = deleteVertexArrays;
    g.DeleteProgram = deleteProgram;
    g.DeleteShader = deleteShader;
    g.BlitFramebuffer = blitFramebuffer;
    g.BlendFuncSeparate = blendFuncSeparate;
    g.GetProgramInfoLog = getProgramInfoLog;
    g.GetActiveUniform = getActiveUniform;
    g.Uniform1fv = uniform1fv;
    g.Uniform2fv = uniform2fv;
    g.Uniform3fv = uniform3fv;
    g.Uniform4fv = uniform4fv;
    g.Uniform1iv = uniform1iv;
    g.UniformMatrix2fv = uniformMatrix2fv;
    g.UniformMatrix3fv = uniformMatrix3fv;
    g.UniformMatrix4fv = uniformMatrix4fv;
    g.PixelStorei = pixelStorei;
    g.TexImage2D = texImage2D;
    g.TexSubImage2D = texSubImage2D;
    g.BindTexture = bindTexture;
    g.TexParameteri = texParameteri;
    g.GenTextures = genTextures;
    g.DeleteTextures = deleteTextures;
    g.Enable = enable;
    g.Disable = disable;
    g.ClearColor = clearColor;
    g.Clear = clear;
    g.Viewport = viewport;
    g.Scissor = scissor;
    g.ColorMask = colorMask;
    g.ReadPixels = readPixels;
    g.GetIntegerv = getIntegerv;
    g.GetString = getString;
    g.Finish = finish;
}

void recorderAddViewer(int viewer) {
    Recorder& r = rec();
    if (r.viewers.count(viewer) != 0) return;
    catchUp(r.viewers[viewer]);
}

void recorderRemoveViewer(int viewer) {
    rec().viewers.erase(viewer);
    if (rec().drawFor == viewer) rec().drawFor = 0;
}

void recorderDrawFor(int viewer) { rec().drawFor = viewer; }

std::string recorderTakeFrame(int viewer, uint32_t number) {
    auto found = rec().viewers.find(viewer);
    Out o;
    o.u32(number);
    if (found != rec().viewers.end()) {
        o.bytes += found->second.out.bytes;
        found->second.out.bytes.clear();
    }
    o.u8(opPresent);
    return std::move(o.bytes);
}

}  // namespace ww::frostfang::serve
