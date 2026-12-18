// Frostfang's drawing for games (jadegate-plan.html, part E2): sprites, marks by the ten thousand,
// and shaders of the game's own, drawn into the pictures Jade keeps, among Jade's own drawing.
//
// Sprites go into Jade's batch as Jade's shapes do (Renderer::sprite): a picture turned, stretched
// and tinted is one record more, drawn with the rest in the same call to the card. Marks and shaders
// are drawn by the card with programs of their own (Renderer::beginOwn): what Jade has batched so
// far goes first, so that everything lands in the order it was drawn.
//
// A shader is a fragment shader in a subset of GLSL 3.30 (docs/frostfang.md, "Shaders"; the plan's
// question 5): the game writes `vec4 shade()`, giving the colour of one pixel, not multiplied by its
// alpha, and declares the uniforms it wants. What it is given is put before it here:
//
//   uv              where in what is drawn, (0, 0) at its top left corner and (1, 1) at the opposite one
//   local           the same in units
//   size            its size in units
//   pixel           the pixel being drawn, in the picture drawn on, from its top left corner
//   pixelsPerUnit   how many pixels a unit is across, here
//   time            seconds, as the game sets it
//   color, frame    a mark's own (marks only)
//   straight(c)     a colour read from a picture, whose colours are kept multiplied by its alpha, as
//                   it is
//
// Positions come in units and go through the canvas's transform to the pixels (`m`, six numbers:
// x' = m0 x + m2 y + m4, y' = m1 x + m3 y + m5, as Transform's fields are in order).
//
// Everything here is the main thread's, as Jade's drawing is.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "../builtins.h"
#include "../vm.h"
#include "../jade/gl.h"
#include "../jade/render.h"
#include "../jade/shared.h"

#include "../section_frostfang.h"  // last: this file's own code goes in its section (D161)

namespace ww {

namespace {

using jade::gl;
using jade::Renderer;
using jade::Surface;

const GLenum kTextureUnits = 8;  // pictures a shader may read at once
const GLenum kFloatType = 0x1406, kFloatVec2 = 0x8B50, kFloatVec3 = 0x8B51, kFloatVec4 = 0x8B52;
const GLenum kIntType = 0x1404, kIntVec2 = 0x8B53, kIntVec3 = 0x8B54, kIntVec4 = 0x8B55;
const GLenum kBoolType = 0x8B56, kBoolVec2 = 0x8B57, kBoolVec3 = 0x8B58, kBoolVec4 = 0x8B59;
const GLenum kFloatMat2 = 0x8B5A, kFloatMat3 = 0x8B5B, kFloatMat4 = 0x8B5C, kSampler2D = 0x8B5E;
const GLenum kActiveUniforms = 0x8B86, kInfoLogLength = 0x8B84;

// ---- The sources put round a shader's own ----

const char* const kRectVertex = R"(#version 330 core
uniform vec2 ff_target;
uniform vec2 ff_origin;
uniform vec2 ff_across;
uniform vec2 ff_down;
uniform vec2 ff_size;
out vec2 uv;
out vec2 local;
void main() {
    vec2 corner = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));
    vec2 p = ff_origin + ff_across * corner.x + ff_down * corner.y;
    uv = corner;
    local = corner * ff_size;
    gl_Position = vec4(p.x / ff_target.x * 2.0 - 1.0, p.y / ff_target.y * 2.0 - 1.0, 0.0, 1.0);
})";

const char* const kRectFragment = R"(#version 330 core
in vec2 uv;
in vec2 local;
uniform vec2 ff_size;
uniform float ff_alpha;
uniform float ff_ppu;
uniform float time;
out vec4 ff_out;
vec2 size;
vec2 pixel;
float pixelsPerUnit;
vec4 straight(vec4 c) { return c.a > 0.0 ? vec4(c.rgb / c.a, c.a) : vec4(0.0); }
vec4 shade();
void main() {
    size = ff_size;
    pixel = gl_FragCoord.xy;
    pixelsPerUnit = ff_ppu;
    vec4 c = clamp(shade(), 0.0, 1.0);
    ff_out = vec4(c.rgb * c.a, c.a) * ff_alpha;
}
#line 1
)";

// Each mark: x, y, its size (the side of its square), the angle it is turned by; its colour, four
// bytes; which frame of a picture.
struct Mark {
    float x, y, size, angle;
    uint8_t r, g, b, a;
    float frame;
};

const char* const kMarksVertex = R"(#version 330 core
layout(location = 0) in vec4 ff_mark;
layout(location = 1) in vec4 ff_rgba;
layout(location = 2) in float ff_frameIn;
uniform vec2 ff_target;
uniform vec3 ff_row0;
uniform vec3 ff_row1;
uniform float ff_margin;
out vec2 uv;
out vec2 local;
flat out vec4 ff_color;
flat out float ff_frame;
flat out float ff_side;
void main() {
    vec2 corner = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1)) * 2.0 - 1.0;
    float side = max(ff_mark.z, 0.0);
    float halfSide = side * 0.5 + ff_margin;
    float c = cos(ff_mark.w), s = sin(ff_mark.w);
    vec2 off = corner * halfSide;
    vec3 w = vec3(ff_mark.xy + vec2(off.x * c - off.y * s, off.x * s + off.y * c), 1.0);
    vec2 p = vec2(dot(ff_row0, w), dot(ff_row1, w));
    uv = corner * (halfSide / max(side * 0.5, 1e-6)) * 0.5 + 0.5;
    local = uv * side;
    ff_color = ff_rgba;
    ff_frame = ff_frameIn;
    ff_side = side;
    gl_Position = vec4(p.x / ff_target.x * 2.0 - 1.0, p.y / ff_target.y * 2.0 - 1.0, 0.0, 1.0);
})";

const char* const kMarksFragment = R"(#version 330 core
in vec2 uv;
in vec2 local;
flat in vec4 ff_color;
flat in float ff_frame;
flat in float ff_side;
uniform float ff_alpha;
uniform float ff_ppu;
uniform float time;
out vec4 ff_out;
vec2 size;
vec2 pixel;
float pixelsPerUnit;
vec4 color;
float frame;
vec4 straight(vec4 c) { return c.a > 0.0 ? vec4(c.rgb / c.a, c.a) : vec4(0.0); }
vec4 shade();
void main() {
    size = vec2(ff_side);
    pixel = gl_FragCoord.xy;
    pixelsPerUnit = ff_ppu;
    color = ff_color;
    frame = ff_frame;
    vec4 c = clamp(shade(), 0.0, 1.0);
    ff_out = vec4(c.rgb * c.a, c.a) * ff_alpha;
}
#line 1
)";

// The looks marks have without a shader of the game's: a round dot and a square, their edges
// smoothed over a pixel; and a picture, or one frame of it where it holds `frames` (columns, rows)
// of them, tinted by the mark's colour.
const char* const kDotLook = R"(vec4 shade() {
    float r = size.x * 0.5 * pixelsPerUnit;
    float d = (length(uv * 2.0 - 1.0) - 1.0) * r;
    return vec4(color.rgb, color.a * clamp(0.5 - d, 0.0, 1.0) * clamp(r * 2.0, 0.0, 1.0));
}
)";
const char* const kSquareLook = R"(vec4 shade() {
    float r = size.x * 0.5 * pixelsPerUnit;
    vec2 q = abs(uv * 2.0 - 1.0);
    float d = (max(q.x, q.y) - 1.0) * r;
    return vec4(color.rgb, color.a * clamp(0.5 - d, 0.0, 1.0) * clamp(r * 2.0, 0.0, 1.0));
}
)";
const char* const kPictureLook = R"(uniform sampler2D picture;
uniform vec2 frames;
vec4 shade() {
    vec2 grid = max(frames, vec2(1.0));
    float f = floor(frame + 0.5);
    vec2 cell = vec2(mod(f, grid.x), floor(f / grid.x));
    // Within its frame, half a pixel in from its edges, never taking in the next frame's colour.
    vec2 halfTexel = 0.5 / vec2(textureSize(picture, 0));
    vec2 at = clamp((cell + clamp(uv, 0.0, 1.0)) / grid, cell / grid + halfTexel, (cell + 1.0) / grid - halfTexel);
    return straight(texture(picture, at)) * color;
}
)";

// ---- Shaders ----

struct Uniform {
    std::string name;
    GLint location = -1;
    GLenum type = 0;
    GLint count = 1;              // its length, for an array
    std::vector<float> numbers;   // what it is set to, as floats (ints and bools too); empty: never set
    int picture = 0;              // a sampler's: the picture it reads, by Jade's number
};

struct Shader {
    bool marks = false;
    float margin = 0;  // pixels round each mark, for a look whose edges are smoothed
    GLuint program = 0;
    GLint target = -1, origin = -1, across = -1, down = -1, size = -1, alpha = -1, ppu = -1, time = -1, row0 = -1, row1 = -1, marginAt = -1;
    std::vector<Uniform> uniforms;  // the game's own
};

struct MarksBuffer {
    GLuint vao = 0, vbo = 0;
    ptrdiff_t room = 0;
    std::vector<Mark> staged;
};

struct State {
    std::map<int64_t, std::unique_ptr<Shader>> shaders;
    std::map<int64_t, std::unique_ptr<MarksBuffer>> buffers;
    int64_t next = 1;
    GLuint rectVao = 0;  // drawing a rectangle needs a vertex array bound, with nothing in it
    // The transform sprites are drawn through (spriteTransform).
    double m[6] = {1, 0, 0, 1, 0, 0};
};

State& state() {
    static auto* made = new State();  // never destroyed: this file's code may be left out of a program (F0's lesson)
    return *made;
}

// Let go of by the collector, which runs on any thread: done on the main thread at the next drawing.
std::mutex& releasedMutex() {
    static auto* m = new std::mutex();
    return *m;
}
std::vector<int64_t>& released() {
    static auto* ids = new std::vector<int64_t>();
    return *ids;
}
void releaseLater(int64_t id) {
    std::lock_guard<std::mutex> hold(releasedMutex());
    released().push_back(id);
}

void destroy(int64_t id) {
    State& s = state();
    if (auto found = s.shaders.find(id); found != s.shaders.end()) {
        gl.DeleteProgram(found->second->program);
        s.shaders.erase(found);
    }
    if (auto found = s.buffers.find(id); found != s.buffers.end()) {
        gl.DeleteBuffers(1, &found->second->vbo);
        gl.DeleteVertexArrays(1, &found->second->vao);
        s.buffers.erase(found);
    }
}

void drainReleased() {
    std::vector<int64_t> gone;
    {
        std::lock_guard<std::mutex> hold(releasedMutex());
        gone.swap(released());
    }
    for (int64_t id : gone) destroy(id);
}

Renderer& renderer(VM& vm) {
    Renderer& r = jade::drawingRenderer(vm);
    drainReleased();
    return r;
}

std::string compileLog(GLuint shader) {
    GLint length = 0;
    gl.GetShaderiv(shader, kInfoLogLength, &length);
    std::string log(static_cast<size_t>(std::max(length, 1)), '\0');
    gl.GetShaderInfoLog(shader, length, nullptr, log.data());
    log.resize(std::strlen(log.c_str()));
    while (!log.empty() && (log.back() == '\n' || log.back() == '\r' || log.back() == ' ')) log.pop_back();
    return log;
}

GLuint compileOne(GLenum kind, const std::string& source, std::string& error) {
    const GLuint shader = gl.CreateShader(kind);
    const char* text = source.c_str();
    gl.ShaderSource(shader, 1, &text, nullptr);
    gl.CompileShader(shader);
    GLint ok = 0;
    gl.GetShaderiv(shader, jade::kCompileStatus, &ok);
    if (!ok) {
        error = compileLog(shader);
        if (error.empty()) error = "the graphics card's driver gave no reason";
        gl.DeleteShader(shader);
        return 0;
    }
    return shader;
}

const char* typeName(GLenum type) {
    switch (type) {
        case kFloatType: return "float";
        case kFloatVec2: return "vec2";
        case kFloatVec3: return "vec3";
        case kFloatVec4: return "vec4";
        case kIntType: return "int";
        case kIntVec2: return "ivec2";
        case kIntVec3: return "ivec3";
        case kIntVec4: return "ivec4";
        case kBoolType: return "bool";
        case kBoolVec2: return "bvec2";
        case kBoolVec3: return "bvec3";
        case kBoolVec4: return "bvec4";
        case kFloatMat2: return "mat2";
        case kFloatMat3: return "mat3";
        case kFloatMat4: return "mat4";
        case kSampler2D: return "sampler2D";
        default: return "?";
    }
}
// How many numbers one of a type takes.
int widthOf(GLenum type) {
    switch (type) {
        case kFloatVec2: case kIntVec2: case kBoolVec2: return 2;
        case kFloatVec3: case kIntVec3: case kBoolVec3: return 3;
        case kFloatVec4: case kIntVec4: case kBoolVec4: case kFloatMat2: return 4;
        case kFloatMat3: return 9;
        case kFloatMat4: return 16;
        default: return 1;
    }
}
// The types a game's uniform may have: Frostfang's subset of GLSL leaves out vectors of ints and
// bools, which a second drawing back end would not all have.
bool inSubset(GLenum type) {
    return type == kFloatType || type == kFloatVec2 || type == kFloatVec3 || type == kFloatVec4 || type == kIntType || type == kBoolType || type == kFloatMat2 ||
           type == kFloatMat3 || type == kFloatMat4 || type == kSampler2D;
}

// Compiles a game's shader, `body` after what is put before it; null with `error` if the card's
// driver refuses it.
std::unique_ptr<Shader> makeShader(bool marks, const std::string& body, float margin, std::string& error) {
    const std::string fragment = std::string(marks ? kMarksFragment : kRectFragment) + body + "\n";
    std::string vertexError;
    const GLuint vs = compileOne(jade::kVertexShader, marks ? kMarksVertex : kRectVertex, vertexError);
    if (vs == 0) {
        error = "Frostfang's own vertex shader: " + vertexError;
        return nullptr;
    }
    const GLuint fs = compileOne(jade::kFragmentShader, fragment, error);
    if (fs == 0) {
        gl.DeleteShader(vs);
        return nullptr;
    }
    const GLuint program = gl.CreateProgram();
    gl.AttachShader(program, vs);
    gl.AttachShader(program, fs);
    gl.LinkProgram(program);
    gl.DeleteShader(vs);
    gl.DeleteShader(fs);
    GLint linked = 0;
    gl.GetProgramiv(program, jade::kLinkStatus, &linked);
    if (!linked) {
        GLint length = 0;
        gl.GetProgramiv(program, kInfoLogLength, &length);
        std::string log(static_cast<size_t>(std::max(length, 1)), '\0');
        gl.GetProgramInfoLog(program, length, nullptr, log.data());
        log.resize(std::strlen(log.c_str()));
        error = log.empty() ? "it does not link" : log;
        gl.DeleteProgram(program);
        return nullptr;
    }
    auto made = std::make_unique<Shader>();
    made->marks = marks;
    made->margin = margin;
    made->program = program;
    auto at = [&](const char* name) { return gl.GetUniformLocation(program, name); };
    made->target = at("ff_target");
    made->origin = at("ff_origin");
    made->across = at("ff_across");
    made->down = at("ff_down");
    made->size = at("ff_size");
    made->alpha = at("ff_alpha");
    made->ppu = at("ff_ppu");
    made->time = at("time");
    made->row0 = at("ff_row0");
    made->row1 = at("ff_row1");
    made->marginAt = at("ff_margin");
    GLint count = 0;
    gl.GetProgramiv(program, kActiveUniforms, &count);
    for (GLint i = 0; i < count; i++) {
        char name[256] = {0};
        GLsizei length = 0;
        GLint size = 0;
        GLenum type = 0;
        gl.GetActiveUniform(program, static_cast<GLuint>(i), sizeof name - 1, &length, &size, &type, name);
        std::string n(name, static_cast<size_t>(length));
        if (n.size() > 3 && n.compare(n.size() - 3, 3, "[0]") == 0) n.resize(n.size() - 3);
        if (n.rfind("ff_", 0) == 0 || n == "time" || n.find('.') != std::string::npos || n.find('[') != std::string::npos) continue;
        if (!inSubset(type)) {
            gl.DeleteProgram(program);
            error = "the uniform " + n + " is a " + typeName(type) + ", which is not in Frostfang's subset of GLSL (float, vec2, vec3, vec4, int, bool, mat2, mat3, mat4, sampler2D)";
            return nullptr;
        }
        Uniform u;
        u.name = n;
        u.location = at(n.c_str());
        u.type = type;
        u.count = size;
        made->uniforms.push_back(std::move(u));
    }
    return made;
}

Shader& shaderOf(VM& vm, Value v) {
    if (!v.isObjType(ObjType::Resource)) throw vm.runtimeError(Thrown::ClassCastException, "expected a shader");
    auto found = state().shaders.find(static_cast<const ObjResource*>(v.as.obj)->id);
    if (found == state().shaders.end()) throw vm.runtimeError(Thrown::IllegalStateException, "the shader has been disposed of");
    return *found->second;
}

MarksBuffer& bufferOf(VM& vm, Value v) {
    if (!v.isObjType(ObjType::Resource)) throw vm.runtimeError(Thrown::ClassCastException, "expected marks");
    auto found = state().buffers.find(static_cast<const ObjResource*>(v.as.obj)->id);
    if (found == state().buffers.end()) throw vm.runtimeError(Thrown::IllegalStateException, "the marks have been disposed of");
    return *found->second;
}

Value resource(VM& vm, const char* kind, int64_t id) { return Value::object(vm.alloc<ObjResource>(kind, id, &releaseLater)); }

// Six numbers of a transform, from args[first].
void matrixOf(VM& vm, Value* args, int first, double m[6]) {
    for (int i = 0; i < 6; i++) m[i] = vm.toNumber(args[first + i], "transform");
}

// From 0xAARRGGBB, as programs write colours.
void colorBytes(double argb, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a) {
    const uint64_t c = argb >= 0 && argb < 4294967296.0 ? static_cast<uint64_t>(argb) : 0;
    a = static_cast<uint8_t>(c >> 24);
    r = static_cast<uint8_t>(c >> 16);
    g = static_cast<uint8_t>(c >> 8);
    b = static_cast<uint8_t>(c);
}

// Puts a shader's own uniforms and pictures in place, its program in use.
void applyUniforms(VM& vm, Renderer& r, Shader& shader) {
    GLint unit = 0;
    for (Uniform& u : shader.uniforms) {
        if (u.type == kSampler2D) {
            Surface* picture = u.picture != 0 ? r.surface(u.picture) : nullptr;
            if (picture == nullptr) continue;
            if (unit >= static_cast<GLint>(kTextureUnits)) throw vm.runtimeError(Thrown::IllegalArgumentException, "a shader reads at most 8 pictures");
            if (u.picture == r.target()) throw vm.runtimeError(Thrown::IllegalArgumentException, "a shader cannot read the picture it draws on (" + u.name + ")");
            gl.ActiveTexture(jade::kTexture0 + static_cast<GLenum>(unit));
            glBindTexture(GL_TEXTURE_2D, picture->texture);
            gl.Uniform1i(u.location, unit);
            unit++;
            continue;
        }
        if (u.numbers.empty()) continue;
        const GLsizei count = static_cast<GLsizei>(u.numbers.size() / static_cast<size_t>(widthOf(u.type)));
        if (u.type == kIntType || u.type == kBoolType) {
            std::vector<GLint> ints(u.numbers.size());
            for (size_t i = 0; i < ints.size(); i++) ints[i] = static_cast<GLint>(u.numbers[i]);
            gl.Uniform1iv(u.location, count, ints.data());
            continue;
        }
        switch (u.type) {
            case kFloatType: gl.Uniform1fv(u.location, count, u.numbers.data()); break;
            case kFloatVec2: gl.Uniform2fv(u.location, count, u.numbers.data()); break;
            case kFloatVec3: gl.Uniform3fv(u.location, count, u.numbers.data()); break;
            case kFloatVec4: gl.Uniform4fv(u.location, count, u.numbers.data()); break;
            case kFloatMat2: gl.UniformMatrix2fv(u.location, count, GL_FALSE, u.numbers.data()); break;
            case kFloatMat3: gl.UniformMatrix3fv(u.location, count, GL_FALSE, u.numbers.data()); break;
            case kFloatMat4: gl.UniformMatrix4fv(u.location, count, GL_FALSE, u.numbers.data()); break;
            default: break;
        }
    }
}

// How what is drawn is laid over what is there: 0 over it, 1 added to it (light, glow).
void blendFor(int64_t blend) {
    if (blend == 1) gl.BlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
}
void blendBack(int64_t blend) {
    if (blend == 1) gl.BlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}

double pixelsPerUnit(const double m[6]) { return std::sqrt(std::fabs(m[0] * m[3] - m[2] * m[1])); }

void refuseInSandbox(VM& vm, const char* what) {
    if (vm.currentHost().isSandbox())
        throw vm.runtimeError(Thrown::SecurityException, std::string(what) + ": a sandbox runs no shaders of its own, which the graphics card runs beyond a sandbox's limits");
}

}  // namespace

void registerFrostfangDrawing(VM& vm, ObjClass* lib) {
    auto def = [&](const char* name, int minArgs, int maxArgs, NativeFn fn) {
        lib->statics.set(vm.intern(name), Value::object(vm.alloc<ObjNative>(std::string("frostfang.") + name, minArgs, maxArgs, fn)));
    };

    // shaderMake(marks, source): a shader of the game's own, for rectangles or (`marks` true) for
    // marks; an IllegalArgumentException with the driver's words if the card will not take it.
    def("shaderMake", 2, 2, [](VM& vm, int, Value* args) -> Value {
        refuseInSandbox(vm, "Shader");
        renderer(vm);
        const bool marks = args[0].truthy();
        std::string error;
        std::unique_ptr<Shader> made = makeShader(marks, vm.toStr(args[1], "source"), 0, error);
        if (made == nullptr) throw vm.runtimeError(Thrown::IllegalArgumentException, "the shader does not compile: " + error);
        const int64_t id = state().next++;
        state().shaders[id] = std::move(made);
        return resource(vm, "shader", id);
    });
    // marksLook(which): one of the looks marks have of their own, 0 a dot, 1 a square, 2 a picture,
    // as a shader of its own (so each Marks keeps its picture).
    def("marksLook", 1, 1, [](VM& vm, int, Value* args) -> Value {
        renderer(vm);
        const int64_t which = vm.toInt(args[0], "look");
        if (which < 0 || which > 2) throw vm.runtimeError(Thrown::IllegalArgumentException, "no such look of marks");
        std::string error;
        std::unique_ptr<Shader> made = makeShader(true, which == 0 ? kDotLook : which == 1 ? kSquareLook : kPictureLook, which == 2 ? 0.0f : 1.0f, error);
        if (made == nullptr) throw vm.runtimeError(Thrown::InternalError, "a look of marks does not compile: " + error);
        const int64_t id = state().next++;
        state().shaders[id] = std::move(made);
        return resource(vm, "shader", id);
    });
    // shaderUniforms(shader): the game's own uniforms, three values each: name, type, length (1
    // where it is not an array).
    def("shaderUniforms", 1, 1, [](VM& vm, int, Value* args) -> Value {
        Shader& shader = shaderOf(vm, args[0]);
        ObjList* list = newList(vm);
        TempRoot keep(vm, Value::object(list));
        for (const Uniform& u : shader.uniforms) {
            list->values().push_back(vm.str(u.name));
            list->values().push_back(vm.str(typeName(u.type)));
            list->values().push_back(Value::integer(u.count));
        }
        return Value::object(list);
    });
    // shaderSet(shader, index, value): the uniform at `index` in shaderUniforms' list set to a
    // number, a list of numbers (all of an array, or a vector's parts, in order), or for a sampler a
    // picture (as drawingSurface takes it), kept until set again.
    def("shaderSet", 3, 3, [](VM& vm, int, Value* args) -> Value {
        Shader& shader = shaderOf(vm, args[0]);
        const int64_t index = vm.toInt(args[1], "index");
        if (index < 0 || index >= static_cast<int64_t>(shader.uniforms.size())) throw vm.runtimeError(Thrown::IndexOutOfBoundsException, "no such uniform");
        Uniform& u = shader.uniforms[static_cast<size_t>(index)];
        if (u.type == kSampler2D) {
            u.picture = args[2].isNull() ? 0 : jade::drawingSurface(vm, args[2], false);
            return Value::null();
        }
        std::vector<float> numbers;
        if (args[2].isNumber() || args[2].kind == ValueKind::Bool) {
            numbers.push_back(args[2].kind == ValueKind::Bool ? (args[2].as.b ? 1.0f : 0.0f) : static_cast<float>(args[2].toDouble()));
        } else if (args[2].isObjType(ObjType::List)) {
            const ObjList* list = asList(args[2]);
            const size_t n = list->size();
            numbers.reserve(n);
            if (list->store() == ListStore::Floats) {
                const auto* d = reinterpret_cast<const double*>(list->pack->block.data());
                for (size_t i = 0; i < n; i++) numbers.push_back(static_cast<float>(d[i]));
            } else if (list->store() == ListStore::Ints) {
                const auto* d = reinterpret_cast<const int64_t*>(list->pack->block.data());
                for (size_t i = 0; i < n; i++) numbers.push_back(static_cast<float>(d[i]));
            } else if (!list->packed()) {
                for (const Value& v : list->values()) numbers.push_back(static_cast<float>(vm.toNumber(v, "a uniform's part")));
            } else {
                throw vm.runtimeError(Thrown::IllegalArgumentException, u.name + " is set to numbers");
            }
        } else {
            throw vm.runtimeError(Thrown::IllegalArgumentException, u.name + " is set to a number or a list of numbers");
        }
        const size_t width = static_cast<size_t>(widthOf(u.type));
        const size_t most = width * static_cast<size_t>(u.count);
        if (numbers.empty() || numbers.size() % width != 0 || numbers.size() > most)
            throw vm.runtimeError(Thrown::IllegalArgumentException, u.name + " is a " + typeName(u.type) + (u.count > 1 ? "[" + std::to_string(u.count) + "]" : std::string()) +
                                  ": " + std::to_string(width) + (u.count > 1 ? " numbers each, up to " + std::to_string(most) : " numbers") + ", not " +
                                  std::to_string(numbers.size()));
        u.numbers = std::move(numbers);
        return Value::null();
    });
    // shaderDraw(shader, x, y, w, h, time, alpha, blend, m0..m5): the shader over a rectangle, in
    // units through the transform m.
    def("shaderDraw", 14, 14, [](VM& vm, int, Value* args) -> Value {
        Renderer& r = renderer(vm);
        Shader& shader = shaderOf(vm, args[0]);
        if (shader.marks) throw vm.runtimeError(Thrown::IllegalArgumentException, "a shader made for marks draws marks");
        const double x = vm.toNumber(args[1], "x"), y = vm.toNumber(args[2], "y"), w = vm.toNumber(args[3], "w"), h = vm.toNumber(args[4], "h");
        const double time = vm.toNumber(args[5], "time"), alpha = std::clamp(vm.toNumber(args[6], "alpha"), 0.0, 1.0);
        const int64_t blend = vm.toInt(args[7], "blend");
        double m[6];
        matrixOf(vm, args, 8, m);
        if (!(w > 0) || !(h > 0) || alpha <= 0) return Value::null();
        Surface* target = r.beginOwn();
        if (target == nullptr) return Value::null();
        State& s = state();
        if (s.rectVao == 0) gl.GenVertexArrays(1, &s.rectVao);
        gl.UseProgram(shader.program);
        gl.BindVertexArray(s.rectVao);
        gl.Uniform2f(shader.target, static_cast<float>(target->width), static_cast<float>(target->height));
        gl.Uniform2f(shader.origin, static_cast<float>(m[0] * x + m[2] * y + m[4]), static_cast<float>(m[1] * x + m[3] * y + m[5]));
        gl.Uniform2f(shader.across, static_cast<float>(m[0] * w), static_cast<float>(m[1] * w));
        gl.Uniform2f(shader.down, static_cast<float>(m[2] * h), static_cast<float>(m[3] * h));
        gl.Uniform2f(shader.size, static_cast<float>(w), static_cast<float>(h));
        gl.Uniform1f(shader.alpha, static_cast<float>(alpha));
        gl.Uniform1f(shader.ppu, static_cast<float>(pixelsPerUnit(m)));
        gl.Uniform1f(shader.time, static_cast<float>(time));
        try {
            applyUniforms(vm, r, shader);
        } catch (...) {
            r.endOwn();
            throw;
        }
        blendFor(blend);
        gl.DrawArraysInstanced(jade::kTriangleStrip, 0, 4, 1);
        blendBack(blend);
        r.endOwn();
        return Value::null();
    });
    // marksMake(): a buffer on the card for marks to be drawn from.
    def("marksMake", 0, 0, [](VM& vm, int, Value*) -> Value {
        renderer(vm);
        auto made = std::make_unique<MarksBuffer>();
        gl.GenVertexArrays(1, &made->vao);
        gl.BindVertexArray(made->vao);
        gl.GenBuffers(1, &made->vbo);
        gl.BindBuffer(jade::kArrayBuffer, made->vbo);
        for (GLuint i = 0; i < 3; i++) {
            gl.EnableVertexAttribArray(i);
            gl.VertexAttribDivisor(i, 1);  // a record for each mark, not for each corner
        }
        const GLsizei stride = sizeof(Mark);
        gl.VertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(offsetof(Mark, x)));
        gl.VertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, reinterpret_cast<const void*>(offsetof(Mark, r)));
        gl.VertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(offsetof(Mark, frame)));
        gl.BindVertexArray(0);
        const int64_t id = state().next++;
        state().buffers[id] = std::move(made);
        return resource(vm, "marks", id);
    });
    // marksDraw(buffer, shader, data, count, time, alpha, blend, m0..m5): `count` marks, six numbers
    // each in `data` (a List<float>: x, y, size, angle, colour as 0xAARRGGBB, frame), sent to the
    // card and drawn with the shader, in units through the transform m.
    def("marksDraw", 13, 13, [](VM& vm, int, Value* args) -> Value {
        Renderer& r = renderer(vm);
        MarksBuffer& buffer = bufferOf(vm, args[0]);
        Shader& shader = shaderOf(vm, args[1]);
        if (!shader.marks) throw vm.runtimeError(Thrown::IllegalArgumentException, "a shader made for rectangles draws rectangles, not marks");
        if (!args[2].isObjType(ObjType::List) || asList(args[2])->store() != ListStore::Floats)
            throw vm.runtimeError(Thrown::IllegalArgumentException, "marks are kept in a List<float>");
        const ObjList* list = asList(args[2]);
        const int64_t count = vm.toInt(args[3], "count");
        if (count < 0 || static_cast<uint64_t>(count) * 6 > list->size())
            throw vm.runtimeError(Thrown::IndexOutOfBoundsException, std::to_string(count) + " marks need " + std::to_string(count * 6) + " numbers, and there are " +
                                  std::to_string(list->size()));
        const double time = vm.toNumber(args[4], "time"), alpha = std::clamp(vm.toNumber(args[5], "alpha"), 0.0, 1.0);
        const int64_t blend = vm.toInt(args[6], "blend");
        double m[6];
        matrixOf(vm, args, 7, m);
        if (count == 0 || alpha <= 0) return Value::null();
        // Doubles to the card's floats and bytes: 50,000 marks take about 0.2 ms here.
        const auto* d = reinterpret_cast<const double*>(list->pack->block.data());
        buffer.staged.resize(static_cast<size_t>(count));
        for (int64_t i = 0; i < count; i++) {
            const double* at = d + i * 6;
            Mark& k = buffer.staged[static_cast<size_t>(i)];
            k.x = static_cast<float>(at[0]);
            k.y = static_cast<float>(at[1]);
            k.size = static_cast<float>(at[2]);
            k.angle = static_cast<float>(at[3]);
            colorBytes(at[4], k.r, k.g, k.b, k.a);
            k.frame = static_cast<float>(at[5]);
        }
        Surface* target = r.beginOwn();
        if (target == nullptr) return Value::null();
        gl.UseProgram(shader.program);
        gl.BindVertexArray(buffer.vao);
        gl.BindBuffer(jade::kArrayBuffer, buffer.vbo);
        const ptrdiff_t bytes = static_cast<ptrdiff_t>(buffer.staged.size() * sizeof(Mark));
        if (bytes > buffer.room) buffer.room = std::max<ptrdiff_t>({bytes, buffer.room * 2, ptrdiff_t{64} << 10});
        // Fresh room each time: what the card may still be drawing from last frame is let go of
        // rather than waited for.
        gl.BufferData(jade::kArrayBuffer, buffer.room, nullptr, jade::kStreamDraw);
        gl.BufferSubData(jade::kArrayBuffer, 0, bytes, buffer.staged.data());
        const double ppu = pixelsPerUnit(m);
        const float row0[3] = {static_cast<float>(m[0]), static_cast<float>(m[2]), static_cast<float>(m[4])};
        const float row1[3] = {static_cast<float>(m[1]), static_cast<float>(m[3]), static_cast<float>(m[5])};
        gl.Uniform2f(shader.target, static_cast<float>(target->width), static_cast<float>(target->height));
        gl.Uniform3fv(shader.row0, 1, row0);
        gl.Uniform3fv(shader.row1, 1, row1);
        gl.Uniform1f(shader.marginAt, ppu > 0 ? static_cast<float>(shader.margin / ppu) : 0.0f);
        gl.Uniform1f(shader.alpha, static_cast<float>(alpha));
        gl.Uniform1f(shader.ppu, static_cast<float>(ppu));
        gl.Uniform1f(shader.time, static_cast<float>(time));
        try {
            applyUniforms(vm, r, shader);
        } catch (...) {
            r.endOwn();
            throw;
        }
        blendFor(blend);
        gl.DrawArraysInstanced(jade::kTriangleStrip, 0, 4, static_cast<GLsizei>(count));
        blendBack(blend);
        r.endOwn();
        return Value::null();
    });
    // spriteTransform(m0..m5): the transform the sprites that follow are drawn through.
    def("spriteTransform", 6, 6, [](VM& vm, int, Value* args) -> Value {
        matrixOf(vm, args, 0, state().m);
        return Value::null();
    });
    // sprite(picture, sx, sy, sw, sh, x, y, w, h, pivotX, pivotY, angle, tint): the part (sx, sy, sw,
    // sh) of a picture, in its pixels, drawn w by h units with its pivot (a fraction of its size
    // from its top left corner) at (x, y), turned by `angle` about it, its colours multiplied by
    // `tint` (0xAARRGGBB). A negative w or h mirrors it.
    def("sprite", 13, 13, [](VM& vm, int, Value* args) -> Value {
        Renderer& r = renderer(vm);
        const int source = jade::drawingSurface(vm, args[0], false);
        Surface* from = r.surface(source);
        const double sx = vm.toNumber(args[1], "sx"), sy = vm.toNumber(args[2], "sy"), sw = vm.toNumber(args[3], "sw"), sh = vm.toNumber(args[4], "sh");
        const double x = vm.toNumber(args[5], "x"), y = vm.toNumber(args[6], "y");
        double w = vm.toNumber(args[7], "w"), h = vm.toNumber(args[8], "h");
        const double px = vm.toNumber(args[9], "pivotX"), py = vm.toNumber(args[10], "pivotY"), angle = vm.toNumber(args[11], "angle");
        uint8_t cr, cg, cb, ca;
        colorBytes(static_cast<double>(static_cast<uint64_t>(vm.toInt(args[12], "tint")) & 0xFFFFFFFFu), cr, cg, cb, ca);
        if (from == nullptr || w == 0 || h == 0 || ca == 0) return Value::null();
        float u0 = static_cast<float>(sx / from->width), v0 = static_cast<float>(sy / from->height);
        float u1 = static_cast<float>((sx + sw) / from->width), v1 = static_cast<float>((sy + sh) / from->height);
        if (w < 0) {
            std::swap(u0, u1);
            w = -w;
        }
        if (h < 0) {
            std::swap(v0, v1);
            h = -h;
        }
        const double* m = state().m;
        const double c = std::cos(angle), s = std::sin(angle);
        // Its middle, from the pivot, turned with it.
        const double ox = (0.5 - px) * w, oy = (0.5 - py) * h;
        const double cx = x + ox * c - oy * s, cy = y + ox * s + oy * c;
        // Its two axes through the transform: their lengths stretch it, the first gives its turn.
        const double ax = m[0] * c + m[2] * s, ay = m[1] * c + m[3] * s;
        const double bx = -m[0] * s + m[2] * c, by = -m[1] * s + m[3] * c;
        const double la = std::hypot(ax, ay), lb = std::hypot(bx, by);
        if (!(la > 0) || !(lb > 0)) return Value::null();
        // Mirrored by the transform: the second axis lies the other way round from the first's.
        if (ax * by - ay * bx < 0) std::swap(v0, v1);
        r.sprite(source, u0, v0, u1, v1, static_cast<float>(m[0] * cx + m[2] * cy + m[4]), static_cast<float>(m[1] * cx + m[3] * cy + m[5]),
                 static_cast<float>(w * la / 2), static_cast<float>(h * lb / 2), static_cast<float>(ax / la), static_cast<float>(ay / la),
                 (static_cast<uint32_t>(cr) << 24) | (static_cast<uint32_t>(cg) << 16) | (static_cast<uint32_t>(cb) << 8) | ca);
        return Value::null();
    });
    // dispose(shader or marks): let go of on the card now.
    def("dispose", 1, 1, [](VM& vm, int, Value* args) -> Value {
        if (!args[0].isObjType(ObjType::Resource)) throw vm.runtimeError(Thrown::ClassCastException, "expected a shader or marks");
        renderer(vm);
        destroy(static_cast<const ObjResource*>(args[0].as.obj)->id);
        return Value::null();
    });
    // finish(): waits until the card has drawn all it has been given; for measuring a frame.
    def("finish", 0, 0, [](VM& vm, int, Value*) -> Value {
        Renderer& r = renderer(vm);
        r.flush();
        glFinish();
        return Value::null();
    });
}

}  // namespace ww
