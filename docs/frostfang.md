# Games: Frostfang

`import Frostfang.*` is a library for games: the game calls it, and keeps its own state
in its own objects. Its plan is `plans/jadegate-plan.html` (parts E0 to E7, then JadeGate on
it); what is here is part E1, the frame. `examples/dodge.ww` is a small game made on it.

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
- While the window is not in front the game pauses (`pauseWhenUnfocused`); while paused,
  `whilePaused` runs each frame in place of the steps (a menu).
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

## Assets

`Assets` loads the program's resources by name (the folder `resources` beside the main file,
packed into what `ww build` makes): `bytes`, `text`, `json`, `image` (pixels to read) and
`picture` (on the graphics card, to draw often), each loaded once and kept. `names(under)` lists
them. While the game runs from its source, files changed are read again when its window comes
back to the front (`reloadChanged()`), so a picture edited in another program shows at once.

## Controllers

`input.pads` is built on `Gamepads`, which a program may read itself. `Gamepads.read()` gives a
`PadReading` for each of 8 places, plugged in or not: `connected`, `name`,
`isDown(PadButton.south)` and `axis(PadAxis.leftX)` (sticks -1 to 1, up negative; triggers 0 to
1). Buttons are named by where they are (`south` is A on an Xbox pad, cross on a PlayStation one),
the d-pad as `up`, `down`, `left` and `right`. `Gamepads.rumble(place, low, high, duration)` shakes
one that can (`canRumble`). On Windows they are XInput's; on Linux the event devices
(`/dev/input/event*`) that are pads, which the user's account must be able to read (most desktops
let the person at the machine).

## In a sandbox

A game runs in a sandbox as anywhere, on the sandbox's screen and clock: no controllers are
read (every place empty), the window is never full screen, and the settings are in the
sandbox's own files.
