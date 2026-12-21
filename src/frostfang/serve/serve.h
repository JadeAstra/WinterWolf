// A game served to browsers (plans/browser-plan.html, part W1): `ff serve game.ww` runs the game in
// a process of its own for each browser (or one for all, where the game takes its viewers), with no
// window. What it would draw goes to the browser as OpenGL's calls, recorded (recorder.cpp); the
// browser's keys, pointer, controllers and size come back; its sound goes as its clips and what it
// asks of them. In ff.exe alone, in a part of its own (.wwr) that no built program keeps.
//
// The served process is ff running the game as ever, with FF_SERVED in its environment ("port
// token"): Jade's window system is then remote.cpp's, whose windows are the browsers' canvases, and
// OpenGL is the recorder's. Its link is one TCP connection to the server (lib/Frostfang/Serve.ww) on
// this machine, which passes each viewer's messages to and from that viewer's WebSocket.
//
// On the link, each message is: u32 length (of what follows), u32 viewer (0: none, or every one),
// u8 kind, then what the kind has; all little-endian. The page's WebSocket messages are the same
// from the kind on (the server adds and takes off the length and the viewer).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ww::frostfang::serve {

// From the game to the server (and on to the page).
enum ToPage : uint8_t {
    kAuth = 0,      // the token the server gave, first, alone (viewer 0)
    kFrame = 1,     // u32 frame number, then the frame's calls (Op); the page says kDrawn once drawn
    kAudio = 2,     // the game's sound: SoundOps, one after another (remote.cpp, SoundPages)
    kControl = 3,   // UTF-8 text, a line of JSON: {"title":..}, {"cursor":n}, {"pointer":n}, {"fullscreen":b},
                    // or the game's own word to its page (Viewer.backToLobby, Viewer.touchButtons): {"lobby":true},
                    // {"touch":[{"label":..,"key":..}]}
    kShared = 4,    // (viewer 0) the game takes its viewers: send every browser to this process; one byte, 1: one viewer can play alone
};

// The game's sound as the page plays it (kAudio): each clip once, then what the game asks of it. A
// time is f64 seconds, the game's; a voice is u32 its place, u32 its generation (mixer.h).
enum SoundOp : uint8_t {
    kSoundClip = 1,       // u32 clip, u8 channels, u32 rate, f64 frames, u8 form (SoundForm), u32 bytes to come
    kSoundClipBytes = 2,  // u32 clip, u32 at (a multiple of 8,192), u32 n, n bytes
    kSoundForget = 3,     // u32 clip: let go of
    kSoundPlay = 10,      // time, voice, u32 clip, u8 bus, f32 volume, pan, pitch, u8 1 loop | 2 paused | 4 placed,
                          // f64 loop start, loop end (frames; end -1, the clip's end), f32 x, y, z, near, far,
                          // f64 seconds into the clip it is now (a page come later)
    kSoundVolume = 11,    // time, voice, f32 volume, f32 seconds to it, u8 stop there
    kSoundPan = 12,       // time, voice, f32
    kSoundPitch = 13,     // time, voice, f32
    kSoundPlace = 14,     // time, voice, f32 x, y, z
    kSoundRange = 15,     // time, voice, f32 near, far
    kSoundPause = 16,     // time, voice, u8 paused
    kSoundStop = 17,      // time, voice
    kSoundBusMake = 20,   // time, u8 bus, u8 parent
    kSoundBusVolume = 21, // time, u8 bus, f32 volume, f32 seconds to it
    kSoundBusPause = 22,  // time, u8 bus, u8 paused
    kSoundListener = 23,  // time, f32 x, y, z, and the unit vector to its right
    kSoundListenerOwn = 24,  // as kSoundListener, this page's own: kSoundListener heard no more by it
    kSoundBusHeard = 25,     // time, u8 bus, f32 how loud this page hears it, over its volume (a player's own)
};
enum SoundForm : uint8_t {
    kSoundSamples = 0,  // 16-bit, interleaved
    kSoundOgg = 1,      // Ogg Vorbis, as the game read it
};

// From the page (through the server) to the game.
enum ToGame : uint8_t {
    kJoin = 1,      // a viewer: i32 width, i32 height (device pixels), f64 scale, f64 frames a second
    kLeft = 2,      // the viewer has gone
    kInput = 3,     // one event (Input)
    kDrawn = 4,     // u32 frame number: drawn and shown
    kPads = 5,      // u8 count, then each: u8 place, u8 connected, u8 name length, name, u32 buttons, 6 x f32 axes
    kPageError = 6, // UTF-8 text: what the page could not do (a shader its WebGL2 refused)
};

// An event's kind, the first byte of a kInput message, and what follows it.
enum Input : uint8_t {
    kMove = 1,      // i32 x, i32 y, u8 buttons, u8 modifiers
    kDown = 2,      // i32 x, i32 y, u8 button, u8 buttons, u8 modifiers
    kUp = 3,        // likewise
    kLeave = 4,     //
    kWheel = 5,     // i32 x, i32 y, f32 dx, f32 dy (notches; up and left positive), u8 modifiers
    kKeyDown = 6,   // u8 key (Jade's Key), u32 letter, u8 modifiers, u8 repeat
    kKeyUp = 7,     // likewise
    kText = 8,      // u16 length, UTF-8
    kFocus = 9,     // u8 on
    kResize = 10,   // i32 width, i32 height, f64 scale
    kState = 11,    // u8 state (Jade's kFullscreen and the rest)
    kRate = 12,     // f64 the frames a second the page's screen shows, as it finds it (or as it changes)
};

// The calls in a frame: u8 op, then its numbers. Objects are the game's numbers for them, which the
// page keeps its own WebGL2 objects under. Pixels and buffers come tightly packed (rows of
// width x bytes a pixel, nothing between). A picture's pixels: u32 their length (0, none), u32 how
// many runs, then each run: u32 zeros left out, u32 bytes, the bytes (recorder.cpp, pixelsOut).
enum Op : uint8_t {
    opShader = 1,        // u32 id, u32 type, u32 length, source (GLSL 3.30: the page makes it GLSL ES 3.00)
    opProgram = 2,       // u32 id, u32 n, n x u32 shader: made, attached, linked
    opUniformName = 3,   // u32 program, i32 location, u32 length, name
    opUseProgram = 4,    // u32 id
    opUniform = 5,       // i32 location, u8 kind (UniformKind), u32 count, then count x width numbers (f32 or i32)
    opVaoCreate = 6,     // u32 id
    opVaoBind = 7,       // u32 id
    opBufferCreate = 8,  // u32 id
    opBufferBind = 9,    // u32 target, u32 id
    opBufferContent = 10,// u32 id, u32 length, bytes: what the buffer holds (bound to ARRAY_BUFFER for it, then back)
    opAttribEnable = 11, // u32 index
    opAttribPointer = 12,// u32 index, i32 size, u32 type, u8 normalized, i32 stride, u32 offset
    opAttribDivisor = 13,// u32 index, u32 divisor
    opDrawInstanced = 14,// u32 mode, i32 first, i32 count, i32 instances
    opActiveTexture = 15,// u32 unit (GL_TEXTURE0 + n)
    opFbCreate = 16,     // u32 id
    opFbBind = 17,       // u32 target, u32 id
    opFbTexture = 18,    // u32 target, u32 attachment, u32 texture target, u32 texture, i32 level
    opDelete = 19,       // u8 kind (0 framebuffer, 1 buffer, 2 vertex array, 3 program, 4 shader, 5 texture), u32 id
    opBlit = 20,         // 8 x i32, u32 mask, u32 filter
    opBlendFunc = 21,    // 4 x u32
    opTexImage = 23,     // u32 target, i32 level, i32 internal format, i32 width, i32 height, u32 format, u32 type, pixels (below)
    opTexSubImage = 24,  // u32 target, i32 level, i32 x, i32 y, i32 width, i32 height, u32 format, u32 type, pixels
    opTexBind = 25,      // u32 target, u32 id
    opTexParam = 26,     // u32 target, u32 name, i32 value
    opTexCreate = 27,    // u32 id
    opEnable = 28,       // u32 capability
    opDisable = 29,      // u32 capability
    opClearColor = 30,   // 4 x f32
    opClear = 31,        // u32 mask
    opViewport = 32,     // 4 x i32
    opScissor = 33,      // 4 x i32
    opColorMask = 34,    // 4 x u8
    opBufferChange = 35, // u32 id, u32 length, u32 FNV-1a of the bytes it makes, then steps until that length is made, each
                         // a varint (LEB128) count << 1 | what: 0, that many bytes, sent; 1, a varint offset, that many
                         // bytes of what the page holds, from there (recorder.cpp, sendBuffer)
    opPresent = 40,      // the frame's end: what framebuffer 0 holds is shown
};

enum UniformKind : uint8_t { u1i = 0, u1f, u2f, u1fv, u2fv, u3fv, u4fv, u1iv, uMat2, uMat3, uMat4 };

// The recorder (recorder.cpp): OpenGL as jade::gl, every call kept for the viewers that see it.
// Calls that change what the card holds (pictures, programs, buffers' bindings, state) go to every
// viewer; drawing goes to the viewer whose window is being drawn (drawFor), or to every one when
// what is drawn on is no window's (a picture of the game's own, which every viewer then has). A
// buffer's bytes go to a viewer only when a draw of theirs needs them, and a viewer who comes late
// is first sent all the card holds (catchUp), but for what was drawn on pictures before they came.
void installRecorder();
void recorderAddViewer(int viewer);
void recorderRemoveViewer(int viewer);
// Where the draws that follow go: a viewer, or 0 for every one.
void recorderDrawFor(int viewer);
// What the viewer's page is to do since the last frame was taken, ended with opPresent: a kFrame's
// contents, `number` first.
std::string recorderTakeFrame(int viewer, uint32_t number);

// Started by Platform::get when FF_SERVED is set (remote.cpp).
bool servedHere();

}  // namespace ww::frostfang::serve
