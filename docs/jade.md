# Windows and widgets: Jade

`import Jade.*` gives a program windows. **Jade is WinterWolf's GUI library**, a port of JadeUI with
the same names (the plan is in `docs\gui-plan.html`): a native layer, which opens windows, reports
what the keyboard and the pointer do and draws, and on top of it widgets laid out by a grid: labels,
buttons, text fields and areas, check boxes and radio buttons, sliders, lists, tables, trees, combo
boxes, tabs, splits, charts and dialogs. [The widgets](#the-widgets) lists what makes them;
the rest of this page describes the grid, the first widgets and the native layer. Everything is
described by the comment above it in `lib/Jade` (`ww lib` writes the files out).

Everything is drawn by Jade itself, with OpenGL: there are no controls of the system's.
Text comes from WinterWolf's own text engine ([graphics](graphics.md)), so it measures and looks the
same wherever the same font file is. On Windows, and on Linux under Wayland (KDE Plasma and GNOME),
with OpenGL 3.3 or later.

```ww
import Jade.*

var count = 0
val counter = label("Pressed 0 times")

val root = grid {
  insets = Insets(12, 12, 12, 12)
  hgap = 8
  row {
    cell(label("Counter:"))
    cell(counter, fill = Fill.horizontal, weightX = 1.0)
    cell(button("+1") {
      count += 1
      counter.content.text = "Pressed $count times"
    })
  }
}

Window(root, "Counter", 360, 80).show()
```

There is no loop to write. A program with a window showing goes on until its windows are
closed: the window's events come through the same event loop as `EventLoop`'s tasks and
timers (see "Doing several things at once"). Windows and drawing belong to the main thread;
a thread or a worker hands its result over with `EventLoop.post`.

`examples\widgets.ww` is a window of labels and buttons. `examples\window.ww` draws
on a bare window and echoes the events it receives, and `examples\bounce.ww` animates
fifty thousand balls on one.

**Units.** Everything a program gives and gets is in layout units: the pixels of an
ordinary screen. On a dense screen a window has a scale (1.5, 2) and draws that many of
the screen's pixels to the unit; edges still fall on pixel edges and text is drawn at the
screen's own size. A program's numbers do not change.

## Components and the grid

A widget is a **`Component`** wrapping a **content**. The content knows how large it wants
to be, paints itself and hears of events; the component adds what every widget has. These
functions make the ones there are:

| | |
| --- | --- |
| `label(text)` | one line of text |
| `wrappedLabel(text)` | text that goes on to more lines at the width it is given |
| `button(text) { ... }` | does what the block says when pressed and let go on it; lit while the pointer is over it |
| `iconButton(image) { ... }` | a button showing an `Image` |
| `toolbarSeparator()` | the thin rule between groups of buttons |
| `grid { ... }` | a grid holding others |

A component has `id`, `visible`, `enabled`, `tooltip`, `background`, `foreground`, `bounds`
(where its container placed it, a `Rect`) and `size`, and sizes that can be set over what its
content asks for. The setting calls return the component, so they chain:
`button("OK").withId("ok").foreground(Color.blue).preferredSize(Size(80, 28))`.
`content` is the content itself, where a widget's own settings are: `counter.content.text`.

**The grid** is the one layout, a `GridPane` (JadeUI's `Grid`: the name `Grid` is the
standard library's grid of values). In `grid { }`, `row { }` starts a row and `cell(component,
...)` puts a component in its next free column:

| | |
| --- | --- |
| `fill` | `Fill.none`, `horizontal`, `vertical`, `both`: whether the component takes all the room its cell has |
| `anchor` | where it sits when it does not: `Anchor.center`, `north`, `east`, `southwest`, ... |
| `weightX`, `weightY` | a share of the room left over when the grid is larger than it asks for |
| `rowSpan`, `colSpan` | how many rows and columns the cell covers |

A column is as wide as the widest thing in it would like, a row as high as its highest.
Room to spare goes to the columns and rows with a weight, in proportion; with too little,
each gives up what it can down to its least. `insets`, `hgap` and `vgap` are the room
around the cells and between them. Outside a block, `grid.content.add(component, row, col,
...)` and `remove(component)` do the same by number. Nothing is placed by hand, so a window
of widgets follows the window's size by itself.

**A window** is `Window(root, title, initialWidth = 900, initialHeight = 640)`, opened with
`show()`. After those, by name: `onClose = { }`, `onFilesDropped = { files -> }`, `icons`,
`exitOnClose`, and for a window that belongs to another `owner`, `dialog`, `sizeToContent`,
`centerOnOwner`, `resizable`, `focus` and `keyFilter`. It has `title`, `root` (which can be
replaced), `size`, `close()`, `toFront()`, `fitToContent()` and `requestRepaint()`. A window with no
owner ends the program when it is closed; one with an owner does not.

The window decides what the keyboard and the pointer mean. A press belongs to the widget
under it, which then gets the drag and the release wherever the pointer goes. The keyboard
belongs to the last widget pressed that takes keys, and Tab moves it on. Ctrl with a letter
is a command, by the letter the keyboard's layout gives the key.

`Palette` holds the theme's colours (`Palette.ink`, `surface`, `border`, `accent`, ...) and
`Palette.dark = true` turns every window dark: a colour written `Palette.bg(0xECECEC)` is
that grey by day and its counterpart by night.

**A widget of your own** is a class with what a `Content` has: its owner, its sizes, how it
paints, and what it does with events:

```ww
class Swatch(val color : Color) : Content {
  override var owner : Component? = null
  override fun sizes() => Sizes(Size(16, 16), Size(48, 24), Size(1000, 1000))   // least, liked, most
  override fun paint(canvas : Canvas) {
    canvas.color = color
    canvas.fillRoundRect(0, 0, canvas.width - 1, canvas.height - 1, 6, 6)
  }
  override fun onEvent(event : Event) {
    if event is Event.Click { println("pressed at ${event.x}, ${event.y}") }
  }
}

cell(Component(Swatch(Color.orange)))
```

`paint` gets a canvas of the component's own size (the canvas is described below). A
content's `owner` is the component it is in, set when the component is made, and
`owner!!.paintStyle` says what it paints in: a foreground, a background, whether the widget
is enabled, worked out from what the component was handed and its own (the canvas carries no
style). Events are `Event.Click`, `Drag`, `Release`, `Hover`, `Wheel`, `Context` (the
other button), `KeyPress`, `KeyType` and `Shortcut`, with positions from the widget's own
corner. A content that changes says so with `owner.invalidate()`, or `invalidateLayout()`
if its size may have changed too. A component keeps a picture of itself and is not painted
again until it is invalidated.
Being a `FocusTarget` makes it take the keyboard, a `CursorProvider` gives it its own
pointer, and there are a few more such interfaces in `lib\Jade\Types.ww`.

**Input methods.** Chinese, Japanese, Korean and other text made of several keys to a character
shows in the field itself while it is composed, underlined, the part the method offers a choice
for underlined thicker, and the list to choose from opens beside it. Every widget with text in it
does this: fields, areas, an editable combo box, a table's cell. A click, a key the method did not
take, or the window losing the keyboard keeps what is there as typed, one step to undo; given up
in the method, the text is again as it was. The composed part is in the model's `text` meanwhile
and listeners hear of it, so a program that acts at each change can ask `model.composing` (the
part, or null). A content of a program's own that edits a `SharedTextModel` has it by being a
`TextEditable`; as a `TextComposer` it says where the text goes and where its caret is. In a bare
`NativeWindow`, set `composeAt` to where the caret is and show what comes as `RawInput.Compose`;
with it null (the default) Windows shows the text in a small window of its own, and Linux
composes nothing. On Linux it needs a desktop that speaks text-input-v3 (GNOME, KDE, Sway).
A game served to a browser has none yet.

**Without a window.** A tree of components can be laid out, painted and sent events with
nothing on the screen, which is how it is tested:

```ww
val ops = root.record(300, 100)                  // what it would draw, as a list of DrawOp
ops.any { it is DrawOp.Text and it.text == "OK" }
root.click(280, 20)                              // a press and a release at a point
root.renderToImage(300, 100).save("root.png")    // or its picture

Jade.windowOpener = HiddenWindowOpener()         // windows that are never shown
window.show()
window.handle.send(RawInput.PointerDown(280, 20, PointerButton.left, Modifiers.none))
window.handle.snapshot()                         // the window's picture, as an Image
```

**Driving a program.** A `Driver` (`lib\Jade\Drive.ww`) does that for a whole program, as a
user would: its windows are hidden, and it finds a component by the text it shows, its id, or
its kind and place, clicks it, types, presses keys, lists what a window holds, and saves the
window's picture. `ww drive` runs any program under one, its steps in a file or after `-e`:

```
ww drive examples/sudoku.ww -e 'click "Raw"; show; click "Get a Hint"; picture hint.png'
```

Each step is written out with what it found; one that cannot be done says why and ends the
program with exit code 1. `show` lists the components, each as a step can name it
(`Button[1] "Get a Hint" at 178,400 77x28`). A program's own widget is listed with the text
its content gives as a `Described`; Jade's widgets need not say. A test can make a `Driver()`
itself and call `click`, `type`, `key`, `show` and `step` on it (tests/jade_drive.ww).

## A bare window: NativeWindow

Under the widgets is a window with nothing in it but what the program draws, which a
program can use directly: for a game, a plot, anything that is all its own drawing.

`NativeWindow(title = "", width = 900, height = 640, resizable = true, dialog = false,
owner = null)` makes one, not yet shown. The size is of what can be drawn on. An `owner` is
a window this one belongs to and stays in front of.

| | |
| --- | --- |
| `show()`, `hide()`, `close()`, `toFront()`, `requestAttention()` | |
| `isOpen`, `isVisible`, `isFocused` | |
| `title`, `width`, `height`, `size`, `scale`, `setSize(w, h)` | |
| `position`, `setPosition(x, y)` | where it is on the screen, in the screen's pixels |
| `setLimits(minWidth, minHeight, maxWidth, maxHeight)`, `resizable` | how far it can be dragged; 0 is no limit |
| `setIcon(picture)` | for the title bar and the task bar; a built program's own icon is used otherwise |
| `cursor` | a `CursorKind`: `default`, `text`, `hand`, `move`, `crosshair`, `resizeH`, `resizeV`, `resizeNwse`, `resizeNesw` |
| `cursorMode` | `CursorMode.normal`, `hidden`, or `locked` (hidden and held, its movements reported without end) |
| `canvas()` | something to draw on the window's picture with |
| `present()` | shows what has been drawn |
| `snapshot()` | the window's picture as an `Image`, whether or not it is showing |

**A window keeps its picture.** The program draws when something changes, as much or as
little as has changed, and calls `present()`. When the system wants the picture again (the
window was covered and is not any more) the window shows it by itself. At a change of size
the picture keeps what it showed, with any new part clear, and the program hears of the new
size (`onResize`) and draws again. A program that animates draws from `onResize` as well as
from its timer, so that the window is filled at every size it passes through while an edge
is dragged.

What happens to a window arrives through functions the program sets:

| | |
| --- | --- |
| `onInput = { event -> }` | a `RawInput`: see below |
| `onResize = { width, height -> }` | it has another size: draw it again and `present()` |
| `onScaleChanged = { scale -> }` | it is now on a screen of another density |
| `onCloseRequest = { }` | the user asked for it to close. With no function set, it closes |
| `onFilesDropped = { paths, x, y -> }` | |

An error raised inside one of these is not lost in the system's code: it is reported and
ends the program like any other.

**Raw input** is what the keyboard and the pointer did, with nothing decided: which widget
a press belongs to and what a double click is are for the toolkit to work out.

| | |
| --- | --- |
| `RawInput.PointerDown(x, y, button, mods)`, `PointerUp(x, y, button, mods)` | `button` is a `PointerButton`: `left`, `right`, `middle`, `back`, `forward` |
| `RawInput.PointerMove(x, y, dx, dy, buttons, mods)` | `buttons`: the ones held, as a set |
| `RawInput.Wheel(x, y, dx, dy, mods)` | one click of a wheel is 1.0; up and left are positive |
| `RawInput.KeyDown(key, mods, repeat, letter)`, `KeyUp(key, mods, letter)` | |
| `RawInput.Text(text)` | what was typed, after the keyboard's layout |
| `RawInput.Hover(inside)`, `RawInput.Focus(focused)` | the pointer came or went; the window has the keyboard or lost it |

A key is a `KeyCode`, named for where the key is and not for what the layout prints on it
(`KeyCode.a` ... `z`, `digit0` ... `digit9`, `f1` ... `f25`, `enter`, `escape`, `space`,
`left`, `pageUp`, `numpad0`, `shiftLeft`, and the rest): the same key on every keyboard,
which is what a game wants. `letter` is what the key types in the layout in use, in upper
case, which is what a shortcut wants: Ctrl+Z is the key whose letter is `"Z"`. `mods` is a
`Modifiers` with `shift`, `ctrl`, `alt`, `meta`, and `shortcut` for the key commands go with.

`Native` has what belongs to no window: `Native.clipboardText` (read and set),
`Native.doubleClickTime`, `Native.screenScale`, `Native.nanoTime()`, and
`Native.isAvailable` and `Native.problem()` for a machine with no OpenGL to draw with.

**The clipboard.** Besides its text, the clipboard holds data of other kinds, each by its MIME
type: `Native.clipboardTypes` says which it holds now, `Native.readClipboard(type)` gives one's
bytes (or null), and `Native.writeClipboard({[ClipboardType.text]: ..., [ClipboardType.png]:
...})` puts several there at once, in place of what it held. `ClipboardType` names the four
every system has: `text` (UTF-8), `html` (a fragment), `png` and `bmp` (a whole file); any other
type is kept and given as it is (`"text/rtf"`). On Windows these are `CF_UNICODETEXT`, `CF_HTML`
(its header put on and taken off), the "PNG" format and `CF_DIB` (its file header put on and
taken off); on Wayland the MIME types themselves. A sandbox has a clipboard of its own, as does a
program that calls `Native.useOwnClipboard()` (for tests).

Copy and paste in Jade's widgets go through `Jade.clipboard`, which holds a `StyledText`: the
text, its colour runs, and its pictures. Once a window is shown it is the system's
(`SystemClipboard`): a copy puts the plain text there, styled text as HTML as well
(`styled.toHtml()`, which word processors and browsers take), and a picture alone as PNG and
BMP; a paste of the program's own copy gets it back whole, and another program's gets the colours
and pictures of its HTML (`StyledText.fromHtml(html)`) and its picture.

**The tray.** A `TrayIcon` is an icon in the system's tray, with a tooltip, a menu for a right
click and notifications shown from it:

```ww
val icon = TrayIcon(Image.load("bell.png"), "Snips", [
  MenuItem("Open") { window.show() },
  CheckItem("Reminders", true) { on -> remindersOn = on },
  Separator,
  MenuItem("Quit") { exit(0) },
]) { window.show() }                                   // a click on the icon
icon.notify("Reminder", "Call the bank") { window.show() }   // run when the notification is clicked
```

On Windows it is in the notification area, and its notifications are balloons, which Windows 10
and 11 show as toasts. On Linux it is a StatusNotifierItem with a `com.canonical.dbusmenu` menu,
which KDE shows, and GNOME with its AppIndicator extension; its notifications are the desktop's
(`org.freedesktop.Notifications`), shown on any desktop, tray or not. `picture`, `tooltip` and
`menu` can be set again; the picture is fitted to the size the system shows it at. Where the
system cannot show the icon, `isShown` is false and `problem` says why, and the program goes on
as before. The program keeps running while an icon is open; `close()` takes it away. Where
windows are not shown (a `HiddenWindowOpener`), the icon is not shown either, and in a sandbox it
is kept on the sandbox's screen (`SandboxDisplay.trayIcons`, `notifications`). There a test does
what the user would: `icon.click()`, `icon.choose("Recent/notes.txt")`, `notification.click()`.

**Full screen.** (Game controllers are Frostfang's, which comes with ff.exe:
`docs/frostfang.md`.) A window's
`fullscreen` covers its screen without a frame and puts it back as it was; `refreshRate` is its
screen's rate, and `presentWaits` whether `present()` waits for the screen (on Windows it does;
on Wayland a program paces itself, with `Native.waitUntil(nanos)`). A game need not use these
itself: Frostfang does (`docs/frostfang.md`). A sandbox shows no window full screen.

**File dialogs.** `Jade.fileDialog.open(title, filters) { path -> }`, `save(title,
suggestedName, filters) { }` and `chooseDirectory(title) { }` return at once and give the path
chosen, or null, to the lambda later. Before any window, and with hidden windows, the file
dialog cancels everything; a window on the screen puts the system's in place
(`SystemFileDialog`: Windows' own dialogs, shown on a thread of their own while the program
goes on, in front of the window in front, opening in `startDir` where that is a folder).
`ScriptedFileDialog` answers from a list and keeps what it was asked, for tests. Linux has no
system dialog yet.

## The canvas

`window.canvas()`, `surface.canvas()` and `image.canvas()` give a canvas: the standard
library's `Canvas` (see "Graphics"), one set of calls for all three. A window's and a surface's
draw on the graphics card, an image's in memory. Its operations are the ones of JadeUI's
canvas, with the meanings they have in Java:

| | |
| --- | --- |
| `color`, `font`, `lineWidth` | a `Color`, a `Font` and how thick outlines and lines are (1 unit to begin with, as Java's `BasicStroke(w)`), for what is drawn next |
| `fillRect(x, y, w, h)` | covers `w` by `h` units |
| `drawRect(x, y, w, h)` | an outline one unit thick, covering `w + 1` by `h + 1`; a wider one spreads around that, its larger half to the right and below |
| `fillRoundRect`, `drawRoundRect(x, y, w, h, arcW, arcH)` | corners rounded by an arc that wide and high |
| `fillOval`, `drawOval(x, y, w, h)` | the oval that fits the box |
| `drawLine(x1, y1, x2, y2)` | both ends covered |
| `drawPolyline`, `drawPolygon`, `fillPolygon(xs, ys, n = xs.size)` | through the points of two lists; wide lines join round, each pixel covered once |
| `fillArc`, `drawArc(x, y, w, h, startAngle, arcAngle)` | a slice of the oval, or the curve of its outline, as Java's: degrees, 0 at three o'clock, counter-clockwise |
| `drawString(text, x, y)` | its left end at `x`, the baseline at `y`; returns the width |
| `drawString(line, x, y, from, to)` | a `LineLayout`, or the characters of a text from one up to another, where they stand in the whole |
| `draw(picture, x, y)`, `draw(picture, x, y, w, h, alpha = 1.0)` | an `Image` or a `Surface`, at its size or scaled, as see-through as `alpha` |
| `drawPart(picture, sx, sy, sw, sh, x, y, w, h)` | a part of one, given in its own pixels |
| `draw(shape)`, `fill(shape)` | a `Rect`, an `Oval`, an `Arc` or a `Line` |
| `clearRect(x, y, w, h)` | makes pixels clear again |
| `measure(text, font = this.font)` | a `TextMetrics`: `width`, `ascent`, `descent`, `height` |
| `sub(x, y, width, height)` | a canvas for a part: its (0, 0) is at (x, y), and nothing it draws lands outside |
| `clipped(x, y, w, h)` | the same corner, drawing only inside that rectangle |
| `width`, `height`, `visibleBounds`, `deviceScaleX` | |

Straight lines and rectangles sit on pixel edges and are sharp; curves and slanted lines
have smoothed edges. A see-through colour (`Color(255, 0, 0, 128)`) lies over what is there.

A **`Surface(width, height, scale = 1)`** is a picture on the graphics card that is drawn
on and drawn from: what a widget keeps of itself so as not to draw it again, and heavy
drawing off the screen. `canvas()`, `toImage()`, `save(path)`, `upload(image)`,
`Surface.of(image)`, `size`, `dispose()`. One that nothing refers to any more is given back by
the collector.

An `Image` drawn on a window or a surface is copied to the graphics card the first time and
kept there; after that only the part of it that has changed is sent again, and nothing while
it has not changed.

## The graphics types

JadeUI's API uses a handful of Java's types. Jade takes the standard library's in their
place (see "Graphics"), with WinterWolf's names where they read better. A program ported from
JadeUI changes these, and each old name is a compile error saying what to write:

| JadeUI | Jade |
| --- | --- |
| `Dimension(w, h)` | `Size(w, h)`, a value type |
| `Rectangle(x, y, w, h)` | `Rect(x, y, w, h)`, a value type |
| `BufferedImage`, `getRGB`, `setRGB` | `Image`: `image[x, y]` is a `Color`, `image[x, y] = color` |
| `canvas.drawImage(...)` | `canvas.draw(picture, ...)` |
| `Font(name, Font.BOLD, 14)`, `deriveFont(...)` | `Font(name, 14, bold = true)`, `font.copy(size = ...)` |
| `FontMetrics(font).stringWidth(text)` | `font.width(text)`, and `font.ascent`, `lineHeight` |
| `color.rgb` | `color.argb` |
| `canvas.style`, `sub(..., style)` | `owner!!.paintStyle`, `sub(...)` |
| `Grid` (the layout) | `GridPane`; `grid { }` is unchanged |

## The widgets

Each is made by a function that gives a `Component`, to put in a cell; what happens goes to the
function given last.

```ww
import Jade.*

val status = Label("nothing yet")
val root = grid {
  hgap = 8
  vgap = 6
  row {
    cell(label("Name:"))
    cell(textField("wolf"), fill = Fill.horizontal, weightX = 1.0)
  }
  row {
    cell(checkBox("Remember", checked = true) { on -> status.text = "remember: $on" })
    cell(comboBox(["small", "large"]) { i -> status.text = "size $i" })
  }
  row {
    cell(slider(0.5) { v -> status.text = "volume $v" })
    cell(button("OK") { status.text = "done" })
  }
  row { cell(Component(status)) }
}
Window(root, "Settings", 420, 220).show()
```

| | |
| --- | --- |
| `label(text)`, `wrappedLabel(text)` | text, on one line or wrapped |
| `button(text) { }`, `iconButton(image) { }`, `toggle(checked) { on -> }` | |
| `textField(text)`, `textArea(text)` | one line or many; two given one `SharedTextModel` show the same text |
| `checkBox(label, checked) { on -> }`, `radioButton(label, value, group)` | |
| `slider(value) { v -> }`, `spinner(value, min, max, step) { v -> }`, `progressBar(value)` | |
| `listBox(items, selected) { i -> }`, `comboBox(items, selected, editable) { i -> }` | |
| `table(columns, rows, editable) { row -> }` (`onEdit` is told of a cell changed), `tree(roots) { node -> }` | |
| `tabs("One" to a, "Two" to b)`, `split(first, second)`, `scroll(child)` | |
| `barChart(values, labels)`, `lineChart(series)`, `pieChart(values)`, `treemap(root)` | |
| `grid { }` | rows and cells, described above |

`Dialogs` has the dialogs that ask for text, a choice, an image or a form (the file dialogs are in `Chrome.ww`); `screen(content, menuBar)` puts
menus above a window's content. `examples/launcher.ww` shows nearly all of it in one window, and
`examples/dialog_showcase.ww` every dialog.
