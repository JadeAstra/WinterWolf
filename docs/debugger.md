# The debugger

ww has a debugger: breakpoints, stepping over, into and out of functions, the stack of each
stopped thread, and the values of its locals and what they hold. An editor drives it through the
Debug Adapter Protocol, the one VS Code and most other editors speak: `ww dap` is the adapter,
and `editors/vscode` is a small VS Code extension that starts it. It was made for games
(WinterWerewolf part E1, `plans/jadegate-plan.html`), and works for any program.

## In VS Code

The extension in `editors/vscode` needs no building. Copy the folder into VS Code's extensions
folder, `%USERPROFILE%\.vscode\extensions\winterwolf` on Windows or
`~/.vscode/extensions/winterwolf` on Linux, and start VS Code again. If ww is not on the
PATH, set `winterwolf.path` in the settings to the full path of ww.exe.

Then, with a `.ww` file open, F5 runs it under the debugger. A click left of a line's number
puts a breakpoint there. Where the program stops, the Variables pane shows the frame's locals,
`this` among them in a method, each list, map, set or object opening to show what it holds.
The Call Stack pane shows each stopped thread's frames. Hovering over a name, or typing it in the
Debug Console, shows its value. F10 steps over a line, F11 into the call on it, Shift+F11 out of
the function, F5 goes on, and the pause button stops the program wherever it is.

A `launch.json` says more. Each field but `program` may be left out:

```json
{
  "type": "ww",
  "request": "launch",
  "name": "Dodge",
  "program": "${workspaceFolder}/examples/dodge.ww",
  "args": ["--level", "2"],
  "cwd": "${workspaceFolder}",
  "env": { "DODGE_LEVEL": "2" },
  "stopOnEntry": false
}
```

`args` are what the program gets as `Program.arguments`. `cwd` is the folder it runs in, by
default the program's own. `env` sets environment variables for it (null unsets one).
`stopOnEntry` stops it at its first line. `ww` names the ww to run
the program on, by default the one running the adapter. The program's output and errors show
in the Debug Console.

## What it shows, and what it does not

- **Locals** are the names in scope where the frame is stopped: parameters, `val`s and `var`s,
  a loop's name. `this` in a method opens to its fields. Evaluating takes a local's name,
  `this.field`, or a name of `this` alone, followed by `.field` as often as wanted
  (`ship.pos.x`). Calls and operators are not evaluated.
- **Values** are shown as `toString` gives them, at most 400 characters. A list shows its first
  500 items when opened.
- **Steps** go from line to line of the program's own files. The standard library's own code
  is passed through: a step into `println` goes on to the program's next line, and a step into
  `list.map { ... }` stops in the lambda. Library files written in WinterWolf, such as
  WinterWerewolf and Jade, can be stepped into and given breakpoints like the program's own.
- **Threads** each stop on their own. When one stops, the others stop as they reach their next
  instruction: in a game, the frame waits.
- **Speed.** A program under the debugger runs without native code and checks each
  instruction, several times slower than it runs otherwise. Its own files are compiled again
  each time it starts, so that their locals can be found. A game's frames may come slower, but
  its clock still steps at its rate (`StepClock`): it only draws less often.

## How it works

`ww dap` is written in WinterWolf (`lib/Debugger/DebugAdapter.ww`). For a launch, it starts the
program as

```
ww debug --connect <socket> <program> [args...]
```

and listens at the Unix domain socket `<socket>`, in a folder of its own made for it. `ww debug`
connects to it, takes the breakpoints, and starts the program when told to. The program's side is
C++ (`src/debug.cpp`). Only under `ww debug` does each instruction go first through
`VM::debugStep`, which compares a mark kept for that instruction (the start of a line, a
breakpoint) with what is wanted at the moment, then goes on to the instruction itself. A
program run any other way has nothing of this in its path.

The two sides speak a protocol of their own, one JSON object a line, set out at the top of
`src/debug.h`. Commands carry an `"id"`, which the answer carries back. Events (`stopped`,
`exited`) have none. The adapter turns the editor's requests into these commands, and these
events into the editor's.
