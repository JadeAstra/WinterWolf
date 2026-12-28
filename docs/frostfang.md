# Games: Frostfang

`import Frostfang.*` is a library for games: the game calls it, and keeps its own state
in its own objects. Its plan is `plans/jadegate-plan.html` (parts E0 to E7, then JadeGate on
it); what is here is parts E1 (the frame), E2 (drawing for games), E3 (physics) and E6 (sound), and W1
of `plans/browser-plan.html` (played in a browser). `examples/dodge.ww`, `examples/drift.ww`,
`examples/chess.ww` and `examples/topple.ww` are small games made on it.

**Frostfang comes with ff.exe** (`ff` on Linux), not ww.exe: most programs are not games, and ww
carries none of it (`plans/frostfang-plan.html`). ff.exe is all of ww.exe with Frostfang added, and
takes the same commands: `ff dodge.ww`, `ff build dodge.ww --exe`, `ff test`, `ff dap`. Under ww.exe,
`import Frostfang` says where it is. A game built with `ff build` keeps only the parts of
Frostfang it uses; a program built with ff.exe that names none of it is as small as one built with
ww.exe.

```ww
import Jade.*
import Frostfang.*

val game = Game("Ship", 1280, 720)
val move = game.input.stick("move", Binding.wasd + Binding.leftStick)
val fire = game.input.action("fire", [Binding.key(KeyCode.space), Binding.pad(PadButton.south)])
var x = 640.0
var lastX = x

game.run(step = {
  lastX = x
  x += move.x * 300 * game.clock.stepSeconds
  if (fire.wasPressed) { shoot() }
}, draw = { canvas, blend ->
  canvas.fillOval(lastX + (x - lastX) * blend - 10, 600, 20, 20)
})
```

## The frame

A `Game` opens a window (or takes one: `window =`), then runs frame after frame on the event
loop. Each frame runs the steps that are due, then draws once:

- **Steps** are fixed: `stepsPerSecond` (60) of game time each second, whatever the screen's rate,
  counted in whole nanoseconds so that they never drift. A slow frame runs several steps, at most
  `clock.maxStepsPerFrame` (8); time past that is dropped (`clock.dropped`), so a game held up
  for a second does not race to catch up. `clock.timeScale` slows or speeds game time;
  `game.paused` stops it.
- **Drawing** is once a frame, given `blend`, how far it is from the last step to the next (0 to
  1): a thing drawn between where it was and where it is moves smoothly on a 144 Hz screen.
- **Pacing**: on Windows `present()` waits for the screen; on Wayland the game waits itself
  (`Native.waitUntil`). `maxFrameRate` caps it below the screen's rate.
- **Full screen**: `game.fullscreen`, and F11 or Alt+Enter while `fullscreenKeys` is on. It is
  kept in the settings.
- While the window is not in front the game pauses (`pauseWhenUnfocused`), and its sound with it
  (`pauseSound`); while paused, `whilePaused` runs each frame in place of the steps (a menu).
- `framesPerSecond`, `stepsPerSecondNow`, `stepMillis` and `drawMillis` are counted each second.
- `quit()` ends it: `onQuit` runs, the settings are saved if they changed, the window closes.
  Closing the window asks `onCloseRequest` first.

## Input

`game.input` is what the keyboard, mouse and controllers are doing, asked for as they are now.
It is read once a step: a key pressed is `wasPressed` for the next step alone, however many frames
are drawn; a tap between two steps is still seen, down for one step. Focus lost lets go of
everything.

- `input.keys.isDown(KeyCode.w)`, `wasPressed`, `wasReleased`; keys by place, so WASD stays WASD on
  a French keyboard; `typed` for text.
- `input.mouse`: `x`, `y`, `dx`, `dy`, wheel, buttons.
- `input.pads`, 8 places (`input.pad`, the first plugged in): buttons by place (`PadButton.south`
  is A or cross), sticks with a round dead zone (`deadZone`, 0.2), triggers, `rumble(low, high,
  seconds)`. XInput on Windows, the event devices on Linux (`Gamepads`, below).

## Actions and binding again

A game asks for actions, never keys, so that the player can bind them as they like:

- `input.action(name, bindings)`: an `Action` with `isDown`, `wasPressed`, `wasReleased` and
  `value` (0 to 1: a stick half pushed is 0.5). A `Binding` is a key, a mouse button, a pad button,
  or a direction of a pad's axis; as text `key:w`, `mouse:left`, `pad:south`, `padAxis:leftX+`.
- `input.stick(name, bindings)`: four actions (`name.left`, `.right`, `.up`, `.down`) from every
  fourth binding, with `x`, `y` and `magnitude` at most 1. `Binding.wasd`, `arrows`, `dpad`,
  `leftStick` and `rightStick` are the usual four.
- `input.listen { binding -> ... }` takes the next key, button or push of a stick as a binding
  (Escape gives null); nothing sets an action off meanwhile, and the press that bound it does not
  set it off either. The game puts it in `action.bindings`; `action.reset()` puts back its own.
- `binding.label(input)` is its name for a menu, the layout's letter where the key has been
  pressed ("A" for Q's place on a French keyboard).
- The bindings that differ from the game's own are kept in the settings when the game ends, and
  taken again when the next run makes the same actions.

## Settings

`game.settings` is a `Settings`: values by name (`settings["volume"] = 0.5`, `number("volume")`,
`bool`, `text`), kept as JSON in the user's settings folder: `%APPDATA%\<program>\settings.json`
on Windows, `$XDG_CONFIG_HOME/<program>` (else `~/.config/<program>`) elsewhere. It is written
whole beside the old file and moved over it; a file that cannot be read is set aside as
`settings.unreadable.json` (`problem` says why). `Settings(file)` keeps them elsewhere, and
`Settings()` nowhere (tests).

## Drawing for games

A game draws in `draw` on the canvas it is given, with the canvas's own shapes, text and pictures
as any Jade program does, and with what part E2 adds: a camera, sprites, marks by the ten thousand
and shaders of its own. They are drawn by the graphics card among the canvas's own calls, in the
order drawn.

```ww
val camera = Camera2D()
val stars = Marks()                                     // dots, unless told otherwise
for (i in 0..<50000) { stars.add(rnd() * 8000, rnd() * 8000, 2.0, Color.white) }
val ship = Sprite(Assets.picture("ship.png"), pivotX = 0.4)

game.run(step = {
  camera.follow(x, y, 3.0, game.clock.stepSeconds)
}, draw = { canvas, blend ->
  val view = View2D(canvas, camera, time = game.clock.time)
  view.shade(sky, camera.x - 4000, camera.y - 4000, 8000, 8000)
  view.marks(stars)
  view.sprite(ship, x, y, angle = heading)
  view.inWorld { c -> c.drawString("home", 0, 0) }      // the canvas's own, in the world's units
  canvas.drawString("score $score", 12, 24)             // and on the screen, as ever
})
```

**`View2D(canvas, camera, time)`** is made each frame: what is drawn through it is in the world's
units and lands where the camera shows it. Without a camera it draws in the canvas's own units, for
what stays on the screen. `visible` is the box of the world it shows, for leaving out what cannot be
seen. Sprites, marks and shaders are drawn on a window's canvas or a `Surface`'s, on the graphics
card; an `Image`'s canvas, in memory, has none of them.

**`Camera2D`** looks at the point (`x`, `y`) of the world, `zoom` times as large as on the screen,
turned by `angle`. `follow(x, y, rate, seconds)` eases towards a point, the same however often it
is called; `zoomAt(factor, sx, sy, width, height)` zooms keeping the point under the pointer where
it is; `pan(dx, dy)` moves with a drag; `toWorld` and `toScreen` convert points for a view of a
size.

**`Sprite(picture, ...)`** is an `Image` or a `Surface`, or a part of one given in its pixels, drawn
`width` by `height` units (its pixels unless given), turned about its pivot (a fraction of its size
from its top left corner, the middle unless given). `view.sprite(sprite, x, y, angle, scale, tint,
alpha, flipX, flipY)` draws one; sprites go to the card in batches with the canvas's own shapes.
`SpriteSheet(picture, frameWidth, frameHeight)` cuts a picture into frames, `sheet[i]` going round
and `sheet.at(seconds, perSecond)` for an animation. A part of a picture is read only within
itself, so the frames of a sheet never show their neighbours at their edges.

**`Marks`** are many small squares drawn in one call: stars, sparks, bullets, the dots of a map.
Each is `size` units a side at (`x`, `y`), turned by `angle`, in its own colour, with a `frame`.
They look like a round dot (`Marks()`), a square (`MarkLook.square`), a picture or one frame of a
sheet tinted by the mark's colour (`Marks(picture = sheet, columns = 4, rows = 2)`), or a shader of
the game's own (`Marks(shader = Shader(source, forMarks = true))`). `add`, `clear`, `setPosition`,
`move` and the rest change them; `data` holds them, six numbers to a mark (x, y, size, angle,
colour as 0xAARRGGBB, frame), for a game that moves all of them each frame. `blend = Blend.add`
adds their light together, for glows and exhaust; `alpha` makes all of them see-through.

**`GraphicsCard.finish()`** waits until the card has drawn all it has been given, for measuring
how long drawing takes.

On intel's GeForce RTX 3060, 50,000 marks moved by the game and drawn over a shader filling 1920 by
1080 take 5.8 ms a frame, 4.8 of them the game moving the marks (part E2's gate; a frame at 60 a
second is 16.7 ms).

## Shaders

A shader says what colour each pixel of a rectangle (`view.shade(shader, x, y, w, h, alpha,
blend)`) or of each mark is, worked out by the graphics card. It is written in a subset of GLSL
3.30, kept narrow so that it can be turned into another card's language when Frostfang draws on
one (the plan's question 5). The game writes `vec4 shade()`, giving the colour of one pixel, not
multiplied by its alpha, and declares the uniforms it sets:

```ww
val glow = Shader("""
  uniform vec3 tint;
  uniform vec3 suns[8];
  vec4 shade() {
    float d = length(uv - 0.5) * 2.0;
    return vec4(tint, (1.0 - d) * (0.8 + 0.2 * sin(time * 3.0)));
  }
""")
glow["tint"] = Color(0xFFCC66)
glow["suns"] = sunsAsNumbers       // a List<float>, three numbers a sun
```

What `shade()` is given:

| name | what it is |
|---|---|
| `uv` | where in the rectangle or mark: (0, 0) at its top left corner, (1, 1) at the opposite one |
| `local` | the same in units |
| `size` | its size in units |
| `pixel` | the pixel drawn, from the top left corner of the picture drawn on |
| `pixelsPerUnit` | how many pixels a unit is across, here |
| `time` | seconds, as the view gives it |
| `color`, `frame` | the mark's own (marks only) |
| `straight(c)` | a colour read from a picture with `texture()`, which keeps colours multiplied by their alpha, as it is |

A uniform is set by name with `shader[name] = value`: a number or a bool; a `Color` (a `vec3` takes
its red, green and blue, a `vec4` its alpha too, each from 0 to 1); a list of numbers or of Colors
for an array or a matrix (a matrix by columns, as GLSL's); an `Image` or a `Surface` for a
`sampler2D` (at most 8 a shader). What is set stays until it is set again. `uniforms` lists them
and `typeOf(name)` gives one's type; a uniform declared and never used is left out by the card's
driver, and setting it is an error that says so.

**The subset.** Everything of GLSL 3.30's fragment shaders but what follows, which Frostfang refuses
with the line it is on before the card sees the shader:

- the preprocessor (`#define`, `#if` and the rest);
- declarations of inputs and outputs (`in`, `out` outside a function's parameters, `layout`,
  `flat` and the other ways of passing values), of precision (`highp` and its kind) and of structs;
- `switch`;
- unsigned and double types, matrices that are not square, samplers other than `sampler2D`;
  uniforms of `ivec` and `bvec` types (ints and bools are kept to single values and arrays of them);
- names starting `gl_` (`pixel` stands for `gl_FragCoord.xy`) or `ff_` (Frostfang's own), and
  names with `__` in them;
- these functions: `texelFetch` and the forms of `texture` with a level, offset, projection or
  gradient (`texture` and `textureSize` are in), `inverse`, `outerProduct`, `matrixCompMult`, `modf`,
  `frexp`, `ldexp`, `fma`, `roundEven`, the bit functions (`floatBitsToInt`, `bitCount` and their
  kind) and the packing ones (`packUnorm2x16` and their kind), `interpolateAt...` and `noise1` to
  `noise4`.

What is left is the arithmetic of floats, ints, bools and their vectors, square matrices, arrays,
functions of the shader's own, `if`, `for`, `while`, `do`, `break`, `continue`, `return` and
`discard`, and GLSL's other functions (`sin`, `mix`, `smoothstep`, `length`, `dFdx`, `fwidth`...).
(A program with a `discard` anywhere in it can have every pixel of its triangles coloured, those too that something
nearer hides: the card cannot tell beforehand. Without one, what is hidden costs next to nothing.)
The driver checks the rest and its words come back in the error.

A sandbox makes no shaders: the card runs them beyond a sandbox's limits. It draws sprites and
marks with their own looks, on its own pictures.

## Drawing in 3D

The first part of Frostfang's 3D: pictures drawn by the graphics card with Vulkan, shown in a window
that Jade draws with OpenGL.

```ww
val view = View3D(800, 600)
view.draw(Color(0x18222E)) { frame -> frame.triangles(program, 3) }
canvas.draw(view, 0, 0)                                 // among the canvas's own calls, in the order drawn
```

**`View3D(width, height, scale, samples)`** is a `Surface`: a canvas draws it, a sprite or a shader is made of
it, `toImage()` reads it. `draw(background) { frame -> ... }` draws it anew, one at a time, and what a
canvas drew from it before keeps what it showed then. `View3D.fitting(canvas, old)` gives one of a
canvas's size, the old one while that has not changed. With `samples` (1, 2, 4 or 8; `view.samples` is how
many the card gave) each pixel is asked in so many places what covers it: edges are smooth, and what is
thinner than a pixel is seen.

**`frame.triangles(program, corners, instances)`** draws triangles of so many corners, three each, all
of it so many times over, with a program that says where the corners are and what colour the pixels
are ([below](#programs-for-the-graphics-card)). What is nearer hides what is farther off, whichever is drawn first.
For what is seen through, `Program3D(source, hides = false)` is itself hidden but hides nothing: drawn
after all else, the farthest first.

**`Camera3D(x, y, z)`** is where a picture is seen from: a place, `yaw` and `pitch` in radians,
`fieldOfView` from top to bottom, `near`, or `lookAt(x, y, z)`. `x` is to the right, `y` up and `z` toward
who looks. `camera.matrix(view.aspect)` is the `mat4` a `corner()` multiplies its places by; with
`fromEye = true` the places are told from the eye, which keeps them exact far from the world's middle.

**What the card works out itself.** Within `draw`, programs may work and buffers be written between
triangles, in the order told; only `read` may not. `frame.depth(buffer)` puts how near each pixel is in a buffer,
a float each: of a pixel's many samples the least near, so that nothing behind it shows
(on a card without that the first of them: `GraphicsCard3D.leastDepths` says which, and `FF_3D_DEPTH=first`
asks for the first). `frame.trianglesFrom(program, counts, at)` and `compute.runFrom(counts, at)` take how many
corners and times, or groups, from a buffer: so the card finds what is to be seen, leaves out what is behind
something, and draws the rest, and the program never hears how many there were.
`trianglesFrom` reads four uints: the corners, the times, and two that must be 0. What they say is not checked, as
only the card knows it: a last two that are not 0, or a count far too large, may stop the card and not only the
program. So hold each count to what the buffer drawn from has room for, as `examples/meadow_field.ww` does.

`GraphicsCard3D.timed("grass") { ... }` has the card time what it is told in it; `GraphicsCard3D.times` gives
the milliseconds of each name, and of whole pictures as `"all"`, some frames on. It stays empty on a card
whose clock has fewer than 64 bits, as many of those built into Intel's processors.

`examples/meadow.ww` is a meadow to walk and fly in, a blade for every blade of grass, from the feet to
the horizon; `bench/meadow.ww` times it.

`examples/land.ww` is that grass on a world's ground, with its rivers, lakes, stones, trees, bushes
and flowers: a place on a planet as large as the Earth, all of it worked out from a number by
`examples/world`. Workers make the ground in pieces, finer the nearer they are (`land_maker.ww`), and
`land_ground.ww` puts them on the card, which finds those in the picture; `land_things.ww` does so with
what stands and lies on it: a stone in five shapes, the coarsest that is right to half a pixel, flowers and
other small plants in two or three, the simpler the farther off. The leaves of trees and
bushes are solid, none cut out of flat pieces: the card grows them for each picture out of a few hundred
sprays a crown, fewer and larger ones the farther off, so that a crown stays as thick (`land_leaves.ww`).
Trunks, branches and twigs it makes too, each length with as many sides and bends as are to be seen, twigs
finer than a pixel fewer and thicker (`land_wood.ww`): so a tree never changes as a whole. What
has something before it is left out, ground, trees and leaves alike: a picture is drawn in two turns, what
was to be seen in the last one, and then what the first turn leaves open (`land_hidden.ww`). What is in the
picture is made first and finest, what is behind one only roughly until one turns
to it. The first start takes a minute or more to make it all, on up to eight cores (a third of what there is),
and some 4 GB of memory with eight; it is kept for the next, with the world's map of rain and rivers and how
high the ground is, so that there is land after half a second then. `bench/land.ww` times it, in a wood as well.

Vulkan and OpenGL share the picture on the card and wait for one another there, so that nothing is
copied. Where the card's driver cannot do that, each picture goes through memory:
`GraphicsCard3D.copiedBecause` says why, null where they are shared, and `FF_3D_SHARE=0` asks for it.
`FF_3D_TRACE=1` tells on the error output each step of starting the card and making a picture, as it begins.
`GraphicsCard3D.name` and `vulkan` say what draws. It needs a card with Vulkan 1.3 and its driver,
nothing else installed; `GraphicsCard3D.missing` says why where there is none, and the rest of
Frostfang does without. A sandbox draws no 3D, nor, yet, a game served to browsers.

For widgets over it, a `DrawnView` (Jade): what the program draws, with a widget laid over it.

### Programs for the graphics card

What the card runs in 3D is written in the language [shaders](#shaders) are written in, GLSL without
its preprocessor, and more of it: whole numbers without a sign, structs, buffers, and work done for
many things at once. Frostfang compiles it itself, to what Vulkan takes, so a program is read the
same way on every machine, and what is wrong in one is said with its line.

A **`Program3D(source)`** draws. Its `corner()` gives where each corner is, and its `shade()` the
colour of each pixel, not multiplied by its alpha:

```ww
val blades = Program3D("""
  struct Blade { vec3 root; float height; };
  readonly buffer Blade blades[];
  uniform mat4 view;
  varying float up;

  vec4 corner() {
    Blade b = blades[instance];
    up = float(vertex / 2);
    vec3 at = b.root + vec3(0.02 * float(vertex % 2), b.height * up, 0);
    return view * vec4(at, 1);
  }
  vec4 shade() { return vec4(0.1, 0.3 + 0.4 * up, 0.1, 1); }
""")
blades["blades"] = buffer
blades["view"] = numbers                                // 16 of them, column by column
view.draw(Color.black) { it.triangles(blades, 3, instances = 10000) }
```

Where a corner is, is told as Vulkan has it: `x` from -1 at the left to 1 at the right, `y` from -1 at
the top to 1 at the bottom, and `z` how near it is: 1 at the nearest that is seen, and less and less to 0 for what
is endlessly far, all divided by `w` (`Camera3D.matrix` sees to it). A **`varying`** hands a value on from the corners to
the pixels between them, each a mix of its triangle's three by how near they are; `flat varying` hands
on its first corner's as it is, and whole numbers must.

A **`Compute3D(source)`** works. Its `work()` is done for each of many items, all at once, reading and
writing buffers. The items come in groups, whose size the program says and which may share variables;
`run(across, down, deep)` says how many groups:

```ww
val double = Compute3D("""
  layout(local_size_x = 64) in;
  buffer float values[];
  void work() { if (item.x < values.length()) values[item.x] *= 2.0; }
""")
double["values"] = buffer
double.run(16)                                          // 16 groups of 64: 1024 items
```

What each is given:

| name | in | what it is |
|---|---|---|
| `vertex` | `corner()` | an `int`: which corner, from 0 |
| `instance` | `corner()` | an `int`: which time over, from 0 |
| `pixel` | `shade()` | a `vec2`: the pixel's middle, from the picture's top left corner |
| `depth` | `shade()` | a `float`: how near it is, 0 to 1, as `corner()` gave it |
| `front` | `shade()` | a `bool`: whether its triangle's corners go round counter-clockwise as seen |
| `item` | `work()` | a `uvec3`: which item, of all of them |
| `group` | `work()` | a `uvec3`: which group |
| `itemInGroup`, `indexInGroup` | `work()` | a `uvec3`: which of its group; the same as one `uint` |

**Uniforms and buffers** are set by name, `program[name] = value`, and stay until they are set again. A
uniform is a number, a bool, a vector, a square matrix or an array of them, set to numbers, bools and
Colors as a shader's; together they take up to 128 bytes, and what is more goes in a buffer. A buffer
is a **`Buffer3D`**, memory of the card's: `Buffer3D(size)`, all nought, or `Buffer3D.of(bytes)`;
`write(at, bytes)`, and `read(at, count)`, which waits for the card. A program has up to 16. It is
declared `buffer Blade blades[];` (as many as there is room for: `blades.length()`), or with a size, or
as one thing; `readonly` or `writeonly` where that is all it does. Only `work()` writes in buffers.

Everything told to the card is done in the order it is told, whatever it is: what is put in a buffer,
a program's work, a picture. Only `read` waits; a run of work costs the program next to nothing.

**How a buffer's bytes lie.** Each number is 4 bytes, the low byte first; a `vec2` begins on a multiple of
8 bytes, a `vec3` or a `vec4` on one of 16, and a number may follow a `vec3` in its last 4. An array's
values, a matrix's columns and a struct begin as the largest of their parts do, and take up a whole
number of that: a `vec3` in an array takes 16 bytes. (It is GLSL's `std430`.) `program.bytesOf("blades")`
gives how many each takes and `program.offsetOf("blades", "height")` where a part begins.

**The language**, where it is more than a shader's, or not the same:

- `uint` and its vectors; bits taken, put and counted (`bitfieldExtract`, `bitCount`, `findMSB`), packed
  (`packUnorm4x8`, `packHalf2x16`) and read as another kind (`floatBitsToUint`); `inverse`,
  `outerProduct`, `matrixCompMult`, `fma`, `roundEven`;
- structs, arrays of arrays, and functions used before they are written. A function does not come back to
  itself: a card cannot;
- `asin`, `acos` and `atan` are as near as the card makes them, which may be 0.0005 off;
- in `work()`: `shared` variables, `barrier()`, `memoryBarrier()`, and `atomicAdd`, `Min`, `Max`, `And`,
  `Or`, `Xor`, `Exchange` and `CompSwap` on an `int` or a `uint` in a buffer or `shared`;
- what GLSL leaves open has an answer: a variable not given a value begins at nought (but not a `shared`
  one); a shift is by its count's last five bits; `a % b` has `a`'s sign, as in WinterWolf; what is
  outside a buffer reads as nought or something else of the buffer's, and is written nowhere;
- a type does not come by itself where something would be lost: an `int` becomes a `uint` or a `float`,
  a `uint` a `float`, and nothing else does; `int(x)` and its like say so;
- no pictures yet (`sampler2D`, `texture()`), and no `switch`, `double` or matrix that is not square.

`examples/triangle.ww` draws a triangle; `examples/swarm.ww` moves and draws two hundred thousand birds.

All of a program is checked, also what nothing uses. Making one takes a few thousandths of a second and
the card's driver its own time besides, so programs are made once and kept.

## Assets

`Assets` loads the program's resources by name (the folder `resources` beside the main file,
packed into what `ww build` makes): `bytes`, `text`, `json`, `image` (pixels to read) and
`picture` (on the graphics card, to draw often), each loaded once and kept. `names(under)` lists
them. While the game runs from its source, files changed are read again when its window comes
back to the front (`reloadChanged()`), so a picture edited in another program shows at once.

## Sound

`import Frostfang.Sound.*` plays sounds and music, mixed on a thread of their own, through the
sound card (WASAPI on Windows; PulseAudio on Linux, which PipeWire also serves). A game loads a
`Sound` and plays it; each playing of it is a `Voice`, changed while it plays.

```ww
import Frostfang.Sound.*

val coin = Sound.asset("coin.wav")                // decoded once and kept
val song = Sound.music("theme.ogg")               // read as it plays
song.play(loop = true, bus = Bus.music)

val v = coin.play(volume = 0.8, pan = -0.5, pitch = 1.2)
v.fadeOut(0.3)

Listener.place(ship.x, ship.y)                    // heard from here
val hum = engineSound.playAt(orb.x, orb.y, loop = true, near = 60, far = 700)
```

**Sounds.** `Sound.load(bytes)` reads WAV (8, 16, 24 and 32-bit samples, 32 and 64-bit floating,
the extensible kind too) and Ogg Vorbis, with a decoder of Frostfang's own that gives the same
samples as Xiph's within the last bit. `Sound.asset(name)` and `Sound.music(name)` load the program's
resources (Assets); an Ogg sound 20 seconds or longer, or one loaded as music, is decoded as it
plays rather than all at once (`streamed`), so a long piece costs little memory. `Sound.ofSamples`
makes one from numbers, and `samples()` gives them back. A sound has one or two channels, at any
rate; the mixer reads it at the card's.

**Voices.** `play(volume, pan, pitch, loop, bus, paused)` gives a `Voice`: `volume`, `pan` (-1 left
to 1 right) and `pitch` (2 an octave up, read between samples) may be set while it plays, and change
smoothly over the mixer's next block, so without a click. `fadeTo(volume, seconds)`,
`fadeOut(seconds)` (then it stops), `pause()`, `resume()`, `stop()`; `isPlaying`, `isPaused` and
`position` (seconds into the sound). A looping Ogg sound loops where its comments say
(`LOOPSTART`, with `LOOPLENGTH` or `LOOPEND`, in frames, as many games' tools write them), from its
start to its end otherwise. 256 voices play at once; past that `play` gives a voice already ended.

**Buses.** Every voice plays through a `Bus`: `Bus.effects` unless told, `Bus.music`, or a bus of
the game's own (`Bus("menu", Bus.music)`). Each has its `volume`, `fadeTo`, `pause` and `resume`,
which reach every voice on it and on the buses under it; `Bus.master` is all of them, so a game's
menu can pause the world's sounds and keep its own.

**Placed in the world.** `playAt(x, y, z, ..., near, far)` plays a sound at a place, heard from the
`Listener`: at full volume within `near`, fading to nothing at `far`, and from the side it is on
(wholly from one side only beyond `near`, so a sound close by is heard from both).
`Listener.place(x, y, angle)` puts the listener at a place in a 2D game, its right along `angle`
(0: along x); `place3D` gives a 3D game's place and the listener's right. `moveTo` moves a voice.
A game served to browsers can give each browser a place of its own to hear from:
`viewer.listener.place(x, y)` (and `place3D`) is heard by that viewer's page alone, each player
hearing the world from their own ship; where the game is not served, it places the one `Listener`.
`viewer.listener.volume(bus, level)` is how loud that viewer hears a bus, over the bus's own volume
(`Bus.master` for all of it): a player's own sound settings, 1 as the game has it, 0 nothing. Served,
each page hears its own levels; not served, they are the one listener's.

**Made of numbers.** `Synth` makes samples for a game with no sound files: `tone(frequency, seconds,
Wave.square, ...)` with a rise, a fall and a slide, `noise(seconds, smooth)`, `silence` to add notes
into (`add`, at a time and a side), and `note(semitones)` for the frequency of a note. Drift and
Dodge (`examples/`) make all their sound so, music too, as they start.

**The card.** `Audio.start()` opens it (playing does, the first time). `Audio.mode` is `"device"`,
`"silent"` (no card, or none that works: mixed at a card's pace all the same; the default card is
looked for again every few seconds, and a card plugged in or chosen is taken up while playing), or
`"offline"`. `Audio.device` names the card, `Audio.rate` its rate, `Audio.voices` the voices playing,
`Audio.load` and `Audio.peakLoad` the part of each block's time spent mixing it (64 voices, pitched
and placed, take about 0.6% of one core). `Audio.offline()`, before anything plays, mixes only when
`Audio.render(frames)` asks, and gives the samples, for tests. With `FF_MUTE=1` in the environment the card
is opened and every block mixed as ever, and the card given silence: a game run by a test, unheard.

A game in a sandbox plays its sounds as anywhere, on a bus no one hears.

## Physics

`import Frostfang.Physics.*` is bodies of convex shapes that fall, push, slide, stack and bounce in a
plane. It needs no window, so a server can run it too. `examples/topple.ww` is a small game on it.

```ww
val world = World2D(gravityY = 9.8)                    // y grows downwards, as on the screen
world.body(BodyKind.fixed, 0, 10).add(Convex2D.box(40, 1))
val crate = world.body(x = 0, y = 0)
crate.add(Convex2D.box(1, 1), density = 1, friction = 0.6, bounce = 0.1)

// In each of the game's steps:
world.step(game.clock.stepSeconds)
for (hit in world.hits) { if (hit.speed > 3) { thud.playAt(hit.x, hit.y) } }
// Drawn between where it was the step before and where it is:
val at = crate.between(blend)                          // at.x, at.y, at.angle
```

Lengths are the game's own; `World2D(unit = 50)` says a metre is 50 of them, as what counts as slow,
touching or a hard hit goes by it. Angles are in radians and turn from x towards y.

**Outlines** (`Convex2D`) are `circle(radius)`, `box(width, height)`, `capsule(x0, y0, x1, y1, radius)`
and `hull(points)`, the smallest convex shape around the points; a box and a hull
take a `radius` that rounds their corners. Each may be placed off its body's middle. `area`,
`centerX`, `centerY` and `inertia` are exact. A body with several outlines, one `add` each, is one
rigid thing, and need not be convex.

**Bodies** (`Body2D`) are `free`, moved by all that acts on them; `driven`, moved by their own velocity
alone (a lift); or `fixed` (the ground), and `become` changes which. They have `x`, `y`, `angle`,
`vx`, `vy` and `spin`, a `mass` from their outlines or `setMass`, `gravity` (how much of the world's
they feel), `drag`, `turnDrag`, and `turns = false` for one that stays upright. `force` and `torque`
act for the next step, `impulse` and `turnImpulse` at once. `place` puts a body somewhere, `enable(false)`
takes it out of the world for a while. `tag` holds what of the game's it is.

What has been still for half a second rests: it costs next to nothing until something moves it
(`awake`, `wake()`, `rests = false`).

**Joints**: `world.join(a, b, x, y)` welds two bodies at a point; with `turning = true` it is a hinge.
`world.part(joint)` lets go; `joint.push` says how hard it is pulled, for one that breaks.

**What touches**: after each step `world.begun` and `world.ended` are the contacts that began and ended
in it, `world.hits` those that met at `hitSpeed` or more, with where and how fast. `body.contacts` is
what a body is near now (`touching`, the points, the way from one to the other, `push`).

**What pushes on what**: `shape.filter(category, mask, group)`. Two shapes meet where each one's
`mask` has the other's `category`; of the same `group`, always where it is above 0 and never where it is
below. A shape added with `solid = false` only says what it touches. A shape with `asks = true` is asked
about in each step, `world.passes = { a, b -> ... }`: a door that lets its owner through.

**Questions**: `world.cast(outline, x, y, angle, dx, dy)` moves an outline along and gives what it meets
first and how far on; `ray` the same for a point; `overlapping`, `inBox` and `at(x, y)` what is there.

However fast they are, bodies do not go through what is fixed or through each other: the middle of one
never enters another (what is pressed hard between two others may still be squeezed out past one). A
world is not changed from within its own step (from `passes`): that is an
`IllegalStateException`; what was seen is acted on after it.

## Controllers

`input.pads` is built on `Gamepads`, which a program may read itself. `Gamepads.read()` gives a
`PadReading` for each of 8 places, plugged in or not: `connected`, `name`,
`isDown(PadButton.south)` and `axis(PadAxis.leftX)` (sticks -1 to 1, up negative; triggers 0 to
1). Buttons are named by where they are (`south` is A on an Xbox pad, cross on a PlayStation one),
the d-pad as `up`, `down`, `left` and `right`. `Gamepads.rumble(place, low, high, duration)` shakes
one that can (`canRumble`). On Windows they are XInput's; on Linux the event devices
(`/dev/input/event*`) that are pads, which the user's account must be able to read (most desktops
let the person at the machine).

## In a browser

`ff serve game.ww` serves the game to browsers: it prints the address
(`http://127.0.0.1:8080/` unless `--port` and `--host` say otherwise), and each browser that opens
it plays. The game runs on the machine that serves it, with no window of its own: what it draws is
sent to the page as OpenGL's calls, which the browser's WebGL2 makes, and the page sends back its
keys, pointer, controllers and size. The game's sounds go to the page once each, and then only
what the game asks of them (play, volume, balance, pitch, place, fade, pause, stop, the buses and
the listener), which the page plays by WebAudio as ff's own mixer would; it starts with the page's
first click or key, as browsers want. Nothing in the game changes for it.

```
ff serve examples/sudoku.ww                   each browser plays a game of its own
ff serve examples/drift.ww                    a lobby: begin a game alone or with others, or join one
ff serve examples/chess.ww --port 9000        a lobby: two play each game, the rest watch
ff serve examples/chess.ww --host 0.0.0.0     to the other machines on the network, by HTTPS
ff serve examples/chess.ww --host 0.0.0.0 --port 8443 --certificate server.example.net.crt --key server.example.net.key
ff serve games/ --host 0.0.0.0 --port 443 --certificate ... --key ...   a site: each name.ww at /name
```

Served on any address but `127.0.0.1`, it is HTTPS, with a certificate ff makes the first time
and keeps in its settings folder (`ff/serve` in the user's settings), for the machine's name and
addresses: the browser asks once whether to trust it. `--plain` serves plain HTTP there, on purpose.
On the internet, `--certificate` and `--key` give one browsers trust (a chain and its key, in PEM, as
Let's Encrypt gives them; `tools/acme/staging-run.ww --production` gets one), read as it starts.
`--games` is the most games run at once, 16 unless said: a browser that would start one more is
told to try again later.

Given a folder, it serves a site: each `name.ww` in it at `/name` (names of a to z, digits, `-` and
`_`), each started as its first browser comes and with its own `--games`, and at `/` the folder's
`index.html`, or a page linking to each game, titled with the folder's name. A game copied into the
folder is served from then on, without a restart.

A game is started anew for each browser unless it says it takes several:

```ww
val game = Game("Chess", 1100, 760)
game.served { viewer -> seats.add(viewer) }     // the first as run() begins, the rest as they come
game.left { viewer -> seats.remove(viewer) }    // a page closed, or its connection lost
game.run(step = { for (v in game.viewers) { look(v.input) } },
         drawFor = { canvas, blend, viewer -> drawBoard(canvas, viewer) })
```

Each `Viewer` has a `number`, a `window` (its page's canvas, at its size) and `input` of its own;
the first's are the game's `window` and `input`. `drawFor` draws each viewer's own picture (black's
board turned); a viewer whose page has not yet drawn the frames before is skipped that frame
(`viewer.ready`), so that one slow page holds up no one else, and the game keeps its own time.
Not served, the game's window is the one viewer, and `drawFor` draws it. `game.isServed` (and
`ServedToBrowsers.active`) says whether the program is served.

A game that takes several browsers has a lobby: its page first shows the multiplayer games being
played, each with how many are in it, to join one, and buttons to begin a single-player game (a
game of the browser's own, which no one else joins and which ends as it leaves) or a multiplayer
game (which others join from the lobby). A multiplayer game with no one in it stays in the lobby
for a while, then ends; the game should wait while no one plays (Drift pauses). Unless said, at
most 10 single-player and 10 multiplayer games run at once (`--single-games`, `--shared-games`),
10 browsers in one (`--players`), and an empty one is kept 10 minutes (`--empty-minutes`, which
may be a part of one); all within `--games`. A browser refused a game (no room, the game full or
ended) is taken back to the lobby, told why. A game that no one can play alone (chess, with no one
to play against) says `game.served(alone = false) { viewer -> ... }`: its lobby has no single-player
button, and only games that others can join. ff serve learns whether a game takes several by
starting it once, as it is first asked for, and again when its file has changed.

A game can send one viewer's page back to the lobby (`viewer.backToLobby()`: a "Leave game" in its
menu), which leaves the game as a closed page would, and can ask for buttons that the page shows once
it is touched, on a phone or a tablet but never with only a mouse:

```ww
game.served { viewer -> viewer.touchButtons([TouchButton("Fire", KeyCode.space)]) }
```

Each is shown at the bottom right and holds its key down while pressed, with a finger of its own, so
that one finger steers on the canvas (a touch there is the left button) as another fires. Both are
false, and do nothing, where the game is not served.

Two fingers on the canvas pinch: the page turns them into the wheel, a notch up for each 15% they
come apart and down for each 15% they come together, so a game that zooms by the wheel zooms by a
pinch with nothing more. The pointer stays where the first finger was (moved between the fingers, a
game that steers by the pointer would turn as one pinched), and that finger is let go of as the
second comes; no finger is the pointer again until all are lifted.

What a served game cannot do: read back what it drew (`readPixels` gives zeros there), open the
system's dialogs, tray icons or notifications, or give each viewer controllers of its own (every
page's controllers come together, in the places of `Gamepads` one after another). A browser that
comes late sees pictures kept on the graphics card from before it came only once the game draws
them again.

## In a sandbox

A game runs in a sandbox as anywhere, on the sandbox's screen and clock: no controllers are
read (every place empty), the window is never full screen, and the settings are in the
sandbox's own files. It makes no shaders of its own, its sounds play on a bus no one hears
(above), and it is never served to browsers.
