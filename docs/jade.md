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

**Long work for a window** that has to be done on the main thread, as making and laying out a page of a thousand
paragraphs has, is done in turns, so that the window can be used meanwhile:

```ww
val opening = InTurns.start { makeThePage() }        // a Job of what it gives
opening.then { tabs.replace(0, it) }
```

A turn is 8 ms. Between two of them come the window's events and its drawing, and all else the program does. A turn ends
where the work says it may, `InTurns.breathe()`, however many calls deep, in functions that are not marked `suspend` too;
Jade's laying out and its HTML parser say so at each element, and a program's own long loops should. Elsewhere `breathe()`
does nothing, and costs next to nothing. In a function given to a sort the turn goes on until after it. What a turn leaves
half done may be met by the rest of the program, so the work should be on what nothing else has yet: a component that is in
no window, laid out by `layout(width, height)` for the place it is to have, which is then shown at once. An error it does
not catch is the job's; `opening.cancel(interrupt = true)` ends it where it is.

Work on something that is in a window already is told of its turns, `true` as each begins and `false` as it ends, so that the
rest of the program has the old thing until the new one is whole. `DocView.take` then shows, in place of what a view has, what
was made and laid out on another:

```ww
InTurns.start(turns = { now = it ? next : shown }) { fill(next) }.then { view.take(next.view) }
```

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
Being a `FocusTarget` makes it take the keyboard (while its `takesFocus()` says so), a `CursorProvider` gives it its own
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
its kind and place, clicks it (in the middle of what shows of it: one
scrolled out of view cannot be clicked), types, presses keys, lists what a window holds, and saves the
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
| `drawEach(picture, xs, ys, w, h, parts, partsAcross, partsDown)` | one at every place of two lists, in one call: tens of thousands of markers or sprites in a few milliseconds; with `parts`, a part of a sheet at each |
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
function given last. A `Label` takes as much room as its text; with `isCut` it may be given less, and the text is then cut
short with "…": for a line that says something of any length, which would else make all above it wider than the window.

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
| `tabs("One" to a, "Two" to b)`, `split(first, second)`, `scroll(child)` | a row of tabs too long for its width scrolls, by the wheel or two arrows at its end, keeps the tab in front in sight, and lists them all from a third arrow |
| `barChart(values, labels)`, `lineChart(series)`, `pieChart(values)`, `treemap(root)` | |
| `codeView(source, lang)` | a text area with code coloured: `"winterwolf"`, `"python"`, `"javascript"`, `"kotlin"`, `"snippy"`, `"css"` |
| `largeTextView(file)`, `hexView(source, editable)` | a file of any size, as lines and as bytes |
| `mapView(points)` | a map to move round in and edit |
| `mathView(formula)`, `mathBlock(lines) { line, text -> }` | mathematics, shown, and written line by line |
| `svgView(markup)` | an SVG picture, its text there to be picked and copied |
| `Component(SheetView(rows, columns))`, `Component(FormulaBar())` | a spreadsheet's grid, and the line that edits its cells' formulas |
| `grid { }` | rows and cells, described above |

`Dialogs` has the dialogs that ask for text, a choice, an image or a form (the file dialogs are in `Chrome.ww`); `screen(content, menuBar)` puts
menus above a window's content. `examples/launcher.ww` shows a view of every kind in one window, and
`examples/dialog_showcase.ww` every dialog.

### Code

`CodeView` is a `TextArea` whose text is coloured as code. An edit colours again only the lines it
reaches, so a key typed in a file of 5,000 lines takes about 2 ms. `CodeHighlighter.toHtml(source,
lang)` gives the same colours as HTML, and `tokenize` the pieces.

A language is a few lines of data (a `.lang` file), so a user can add one:
`CodeHighlighter.ensureLangFolder()` makes the folder `.jade/lang` in the user's own, with an example
that says what can be written, and `CodeHighlighter.loadLangFolder()` reads what is there. A program
adds its own with `CodeHighlighter.register(CodeHighlighter.parse(text)!!)`.

### Files of any size

`largeTextView(file)` shows a text file by lines, reading only those in view. Where its lines start is
found off the main thread (3 GB a second from a file already in memory), and until that is done the view
shows what it has. A `LargeTextView` made by itself shows nothing before `startIndexing()`, unless it was
made with `eager = true`, which finds them all first. It keeps its file open until `close()`. `scrollToLine`, `showHit` and `highlightQuery` are for a program that
searches. `HexView(source, editable)` shows any `ByteSource`, a file through `PagedFile(file)` or
`Bytes`; what is typed is kept apart until `changedBytes()` is written.

### A map

```ww
import Jade.*

val map = MapView([MapPoint(120, 80, "Rivertown", ["biome" to "forest"]), MapPoint(260, 140, "Harrow", color = Color(0xCC2020))])
map.shapes = [MapShape([0, 300, 300, 0], [0, 0, 200, 200], fill = Color(0xE4EEDC), label = "Winterhal")]
map.editable = true
map.onPointMoved = { point -> println("${point.label} is now at ${point.x}, ${point.y}") }
Window(Component(map), "A map", 700, 500).show()
```

Places are in any measure, y downwards. A drag moves the map and the wheel zooms it; the pointer on a
marker, a line or a region names it. With `editable`, markers, the corners of the chosen region and the
region itself are dragged, a border two regions share moving in both, and the Draw button traces a new
one (`onShapeCreated`). The program is told what was done and keeps the data: it gives the map new
`points` and `shapes`, which leave it where it was being looked at.

### Mathematics

`mathView("a/b + sqrt(x_1^2)")` sets a formula as a book does: fractions stacked, powers raised, roots
and brackets as tall as what they hold. It is written as for a calculator, not in LaTeX: `+ - * /`, `^`,
`_`, comparisons, calls, `sqrt(...)`, rows in square brackets (`[[1, 2], [3, 4]]`) and Greek letters by
name. What is no formula, or not one yet, is shown as its text.

`MathTypeset.parse(text)` gives a formula taken apart, for a program that writes it another way.
`MathBlock` holds lines of them, each edited where it stands. The program works them out: it is told of
each edit (`onEdit`, and `onLinesChanged` for a line put in or taken out) and answers with
`setResults(results, wrong, wrongNames)`, which puts a value after each line and marks in red what is
wrong with one.

### SVG pictures and icons

```ww
import Jade.*

val markup = "<svg viewBox='0 0 200 100'><circle cx='50' cy='50' r='40' fill='var(--accent)'/><text x='100' y='55'>alpha</text></svg>"
val view = svgView(markup)                          // a widget; a click or a drag picks text, Ctrl+C copies it
val icon = Svg.render(markup, 48, 24)               // an Image
val picture = Svg.parse(markup)!!                   // read once, for drawing often, at any size
println(picture.width, picture.height)              // 200.0 100.0
picture.draw(icon.canvas(), 48, 24, {"--accent": "crimson"})
```

What is drawn: shapes, paths, text and its `<tspan>`s, gradients, markers, `<use>` and `<symbol>`, clip
paths, pictures inside as `data:`, one `<svg>` in another, and a `<style>` sheet. Not masks, filters,
patterns, text along a path or animation; and no file or address that a picture names is read.
`var(--fg)` and the like are what the program gives, or `Svg.defaults`. An `SvgView` is as tall as its
picture at the width it has, up to the picture's own size.

`ToolbarIcons` has icons for buttons in any colour, drawn sharp at any size: `newDoc`, `open`, `save`
(with a cross, for what is not saved yet), `saveClean`, `table`, `image`, `math`, `script`, `chart`, `hex`
and `toc`. `ToolbarIcons.render(markup, color, size, badge)` draws any other SVG that is in
`currentColor`. (An image is so many pixels: ask for one of `size` times the window's scale.)

### Pictures

```ww
import Jade.*

val photo = Image.load("photo.jpg")
val inPage = imageView("photo.jpg", width = 320, base = FilePath("pages"))   // in a document, sized by its handles
val viewer = PictureViewer(PictureInfo("photo.jpg", photo, "JPEG", 482110, 1))
val editor = PictureEditor(PictureEdit(photo))
viewer.onEdit = { Window(editor.component, "photo.jpg", 1200, 800).show() }
editor.onSave = { result, separate -> viewer.show(PictureInfo("photo.png", result.picture, "PNG", 0, 1)) }
Window(viewer.component, "photo.jpg", 900, 700).show()
```

A `DrawnView(draw, over, live)` is a widget the program draws itself, on a canvas of its size, with
another widget laid over all of it: a game's world under its buttons. It is drawn again when it is
told it has changed (`owner.invalidate()`) or, `live`, each frame while it is shown.

An `ImageView` shows a picture named by a path, a `file:` or a `data:` address (not one on the web), or
one given to it: an `Image`, an `Animation`, which plays, or an `SvgPicture`. With one of `width` and
`height` the other follows; `fitToWidth` keeps it inside its column; `alt` is written where it cannot be
shown, and `loadError` says why. `onResize` hears the size its user pulled it to, `onActivate` a double
click.

A `PictureCanvas` is a picture to look at: the wheel, `+` and `-` zoom it, a drag pans it, `0` fits it,
`1` shows it at its own size; from twice its size its pixels are squares, and clear ones show a
chequerboard. An animation is stopped and started by Space, `,` and `.` stepping through its frames.
`PictureViewer` puts buttons and a line about the picture round one; a button is there once the program
has given what it does (`onStep`, `onCopy`, `onSaveAs`, `onEdit`).

`PictureEditor` draws, erases, fills, crops, turns, sizes and adjusts; its lines, arrows, boxes, ellipses
and texts stay markup, to be moved and changed later; Select lifts a part to be moved, sized and turned.
It has layers, and an animation's frames below. Each tool shows exactly what it will do before the click.
`onSave` is given an `EditResult`: the picture, and, where there is more to keep than one plain layer,
`layers` and `layersText`, from which `PictureEdit.read(layersText, layers)` goes on where it was left.

`PictureEdit` is the editor's work with no window, for a program that marks up or changes pictures itself:

```ww
import Jade.*

val edit = PictureEdit(Image.load("map.png"))
edit.addShape(MarkShape(MarkKind.arrow, [PicturePoint(20.0, 20.0), PicturePoint(180.0, 90.0)], Color.red, 4.0))
edit.crop(Rect(0, 0, 400, 300))
edit.undo()                                         // one step each; what a step changed is kept, not the whole picture
edit.flattened().save("marked.png")
```

A tool of a program's own over a `PictureCanvas` is a `PictureTool`: it hears the pointer in the
picture's own pixels, and shows what it would do as a `PicturePatch`, a part of the picture as it would
look. A widget that shows something moving is a `Timed`, woken by `Jade.wakeAt(time, it)`.

### Pictures among words

A text can have pictures among its words, each one character of it (U+FFFC) for which the text's model keeps
a tag: `model.setText("Take \u{FFFC} and go", ["<img src='key.png' height='14'>"])`, or
`model.insertObject(tag)` at the caret. Deleting, undoing and copying take the tag along; text that is typed or
pasted never brings one of its own. What a tag stands for is the program's to say, as an `InlineObjects`: a
picture's own `size(tag)`, `paint(...)`, its file's `data(tag)` for the clipboard, and which tag a pasted one
gets (`adopt`, `separate` for Paste Special, and `picture` for one from another program).

```ww
import Jade.*

val key = Image(20, 10, Color(0xC09020))
class Pictures : InlineObjects {
  override fun size(tag : string) : Size? => Size(key.width, key.height)
  override fun paint(canvas : Canvas, tag : string, x : int, y : int, w : int, h : int) { canvas.draw(key, x, y, w, h) }
}
val field = TextField(SharedTextModel())
field.inlineObjects = Pictures()
field.model.setText("Take \u{FFFC} and go", ["<img src='key.png' height='14'>"])
Window(Component(field), "A field", 300, 60).show()
```

It shows as big as its tag's `width` and `height` say (one alone, in the picture's shape), else at its own size,
and in a `TextField` or a `TextArea` no taller than the line. Without an `InlineObjects` it is a grey box.

### Sheets and formulas

`SheetView(rows, columns)` is a spreadsheet's grid: letters and numbers round it, cells chosen with the mouse
and the keys, edited where they stand, copied, pasted, filled and moved. It holds what is shown and works
nothing out: each edit goes to `onEdits`, and the program answers by putting cells back.

```ww
import Jade.*

val prices = SheetView(rows = 6, columns = 3)
prices.update {
  prices.put(0, 0, SheetCell("Item", header = true))
  prices.put(0, 1, SheetCell("Price", header = true))
  prices.put(1, 0, "Rope")
  prices.put(1, 1, SheetCell("12", align = SheetAlign.right))
  prices.put(2, 1, SheetCell("12", source = "=sum(B2:B2)", align = SheetAlign.right))
}
prices.onEdits = { edits -> for (e in edits) { prices.put(e.cell.row, e.cell.column, e.text) } }
prices.fitColumns = true
Window(Component(prices), "Prices", 400, 220).show()
```

A cell is a `SheetCell`: its text, the `source` an edit shows in place of it (`"=sum(B2:B2)"` behind
`"12"`), colours, bold, italic, underline, alignment, a heading's look, `readOnly` (worked out, nobody types
in it), `locked` (a tab in its corner; the user unlocks it), a thicker border, an `error` told to
`onErrorHover`, words drawn as code, text a search looks in, and the pictures among its words. A plain
string is a cell of no more than its text. An edit keeps the cell's look and drops its error.

How it looks is `theme` (a `SheetTheme`, with a dark one). `wrap` breaks long text onto more lines, the rows
growing; `fitColumns` makes each column as wide as what is in it (at least 42, at most 336) and
`stretchColumns` spreads the columns over the width it is given. `merges` joins cells into one,
`hiddenRows` hides rows, `findText` marks the cells that hold it, `frozenRows` and `frozenColumns` keep
the first ones in place (the rows over a page that scrolls, the columns over the sheet's own sideways
movement), `conflicts` and `marks` outline cells, `linked` outlines what is chosen in blue, and `label`
goes in the corner. With `headersAlways` false the letters and numbers show only while the pointer is
over it or it is `active`, and its corners are rounded.

The keys move as in any spreadsheet: arrows, with Shift to stretch and Ctrl to the end, Home and End,
pages, Tab and Enter; what is typed starts an edit over the cell, F2 or a double press opens it to be
changed. Enter, Tab and the arrows of a value typed over keep it and move on, Escape gives it up, and a
cell left as it was is not written. Ctrl with a press adds cells, columns or rows to what is chosen.
Delete empties what is chosen, in one call of `onEdits`. A column's or row's header, F2 on it, edits the
rule the program keeps for that line (`onDefaultEdit`). Each change of the current cell is told to
`onSelectionChange`, the end of a drag to `onSelectionDone`.

A formula is edited with its references in colour and the cells they name outlined in the same colour,
also while its cell is merely chosen. Where a reference can go (after `=`, an operator, a bracket or a
comma), a press on a cell puts its name in, a drag a range, and the arrows point at the cell beside it,
Shift stretching it; another press points again in place of the last, a key typed ends it.
`insertReference` puts in one the program pointed at elsewhere (a cell of another sheet), and then
`onPointArrow` has the arrows. `completer` completes names as they are typed, Ctrl+Space shows all.

Copying writes tab-separated text, quoted where it must be; pasting tiles it over what is chosen, repeating
it in part at the edges, each formula moved by `shiftFormula` as far as its own cell moved. With `onFill`,
a handle at the corner of what is chosen fills down or across as far as it is drawn, as do Ctrl+D and
Ctrl+R. With `onMove`, cells picked up by their border are moved, or copied with Ctrl, and a cut's paste
is the same move, once; `onMoveIn` takes cells cut in another sheet. Merged and locked cells refuse a move
and say why to `onRefused`. Escape puts down what is being dragged.

Column and row borders in the headers are dragged to size them, a double press fits a column; the program
is told on release (`onColumnResize`, `onRowResize`) and gives saved sizes back with `setSizes`. A sheet
wider than its place moves sideways by Shift with the wheel, a sideways swipe, or the bar under it, and
follows the current cell. A column of `listColumns` has a list of values (`listFor`) that opens under the
cell. The right button's menu offers what the program has hooks for: merging, locking, inserting and
removing lines, sorting, filtering, validating, freezing, regenerating. Pictures among a cell's words
(`inlineObjects`, `insertObject`) grow its row, or shrink to fit one whose height was set, and leave the
words their room.

`FormulaBar` is the line above a sheet that edits the current cell's source, as Snips has it: the cell's
name at the left (`setTarget`), the source with its references coloured, a part of its own for a cell's
`#`-formatting (`split`, a `FormulaSplit`), what a cell inherits shown greyed until it is changed, and a
`...` button for a larger editor (`onExpand`). It points at cells as the sheet does while it has the keys
(`isPointing`, `insertReference`), shows the caret of the same text edited in its cell
(`showMirrorCaret`), and tells `onInput`, `onCommit` and `onCancel`. `CellRefs` names cells and ranges
(`nameOf`, `cellOf`, `columnName`) and finds the references in a formula with their colours.

### HTML and CSS

The pieces Jade's documents are made from, for a program that reads or changes pages:

```ww
import Jade.*

val page = Html.parse("<style>.note { color: teal }</style><ul><li class=note>One<li>Two & three</ul>")
println(Html.write(page.elements("ul")[0]))         // <ul><li class="note">One</li><li>Two &amp; three</li></ul>
val sheet = DocTheme.stylesheet(Html.write(page))
println(sheet.computed(CssElement("li", classes = ["note"]))["color"])      // teal
```

`Html` reads as a browser does what is left open, crossed or half written, and knows where in the
source each piece was. `Html.page` reads a whole page as a browser has it, its `<html>`, `<head>` and `<body>` made
where they are left out. `Css` gives an element's style: selectors by weight, `!important`, `@media`,
`var()`, what is handed down. `CssValues` reads what a style says: lengths and `calc()`, margins,
borders, gradients, shadows, the tracks of a grid. `CssCounters` numbers sections as `counter-increment`
asks. `Css.selectors` reads a selector to ask elements of a program's own (`CssSubject`: what an element is, what it is in
and beside), `:is()`, `:where()`, `:has()` and states such as `:checked` among them; in a style sheet the rules that only a
live page can answer (`:has()`, `:empty`, `:checked` and the like) are left out. `Css.holds` says whether a media query holds.
`DocTheme.color` reads a colour as CSS writes it. `computed` takes, besides, what a browser gives an
element before any rule (`defaults`), over what it takes from its parent and under every rule.

A page shown, styled by nothing but its CSS, as a browser shows it:

```ww
val view = HtmlView("<h1>Notes</h1><p>See <a href='#two'>the second</a>.</p>", "h1 { color: teal } a:hover { color: red }")
view.onLinkClick = { href -> println("go to $href") }
Window(Component(view), "A page", 480, 360).show()
```

`HtmlView` lays its page out at the width it is given: blocks top to bottom, the margins between them
collapsing as CSS has them, and the words in lines, broken where a word no longer fits, a space between
two words as wide as the text it is written in has it. Where an element begins or ends with no space beside it is no
place to break by itself, so `<b>magic</b>, and` keeps its comma with the word; there a line may break after a dash, a `?` or
an ellipsis, before a long dash, beside an emoji or a character of Chinese, Japanese or Korean (never before
what closes or after what opens), at a `<wbr>`, and either side of a picture or an inline block. The least
width of a column or a flex item holds such joined words whole; joined ones wider than a whole line are
wrapped where they join. Lines have `text-align`,
`text-indent`, `line-height`, `white-space`, `letter-spacing` and `word-spacing`. Inline elements keep
their backgrounds, borders and padding round their words; lines under, through and over text, shadows,
emphasis marks and ruby are drawn; list items have their markers, numbered from `<ol start>` and an
item's `value`, and `::before` and `::after` their content, with counters that begin again in a list in a
list. A box draws its shadow, background, gradient, borders (rounded, dashed, dotted, double and carved)
and outline. `:hover` holds for every element the pointer is in, and a link lights up whole; a click on a
link (or on a block link's padding) calls `onLinkClick` with its `href`, and the pointer over one is a
hand. `onElementClick` is told the element of every click first, and stops the link by giving `true`. `viewportWidth` is the width `@media` asks about, the window's; `targetId` the element `:target`
holds for, and `view.aim(id)` makes it another, laying out again only what that changes (false where a rule reaches
further than the target and what is in it, by `+`, `~`, `:not()` or `:is()`: the view is then to be made
anew, by `show`; `DocView.aim` is the same for a page of blocks); `ancestors` the elements round the view in its page, which its root matches and takes its style
through. `view.styleBy(sheet, viewportWidth)` takes another sheet where the page stands, its own as a window of
another width reads it: only what the rules that differ hold for is styled and laid out again. It is false, with nothing
done, where a page made anew is needed (`show`): the rest of the rules are not the same, a rule that differs counts or
changes what `<html>` or `<body>` hands down (a color, a font), or a length is said by the window's width (`10vw`). A view can be given a tree already read and a sheet already read, `HtmlView(tree, sheet)`, as the
views of one page share theirs, and a tree whose root is an `Html.fragment` lays its children out as if
in what is round it. `topOf(id, width)` is where an element begins, and `rectOf(element, width)` where
its box is; `seenAt(element, width)` is where it is seen, with what is round it scrolled, `roomIn` the room within its
borders, `styleOf` what it is styled as. `inlineObjects` gives the page its pictures, each known by its `<img>` tag (see
"Pictures among words"); without them an `<img>` is an empty box. `show(tree, sheet)` shows another page, or the same one
styled otherwise, in the view's place, how far its boxes are scrolled kept.

Its boxes are laid out as a browser lays them out, the sums of flex, grid and tables among them:

- **Floats** and `clear`, text flowing round them; **inline blocks**, on the line by their baselines.
- **Flex**: rows and columns, wrapping (rows only), growing and shrinking between `min-` and `max-width`,
  `gap`, `order`, auto margins, and every `justify-content`, `align-items`, `align-self` and `align-content`.
- **Grid**: tracks in px, %, `fr`, `minmax()`, `min-content`, `max-content`, `fit-content()` and `repeat()`
  with `auto-fit` and `auto-fill`; items placed by line, by area or in turn, `dense` too; subgrids.
- **Tables**: as wide as their content asks or as they say, `colspan` and `rowspan`, captions, shared borders
  (`border-collapse`), `table-layout: fixed`; `display: table-cell` with no table round it has one made.
- **Positions**: `relative`, `absolute`, `fixed` and `sticky`, by `top`, `right`, `bottom`, `left` and `inset`.
- `overflow` clips, at rounded corners too; `z-index`; `opacity`; `filter: blur()` and `backdrop-filter:
  blur()`; `visibility`; `aspect-ratio`; `calc()`, `min()`, `max()` and `clamp()` in any length.

A page its host scrolls says how far in `scrollTop`, so that sticky and fixed boxes keep their places in the
window, whose height is `viewportHeight`. With `showCoordinates` a table under the pointer shows the letters
of its columns and the numbers of its rows.

**Changing a page.** A page kept as a tree can be changed while it is shown: change the tree, and say which node
is no longer as it was. Only what that changes is laid out again, and the rest is moved where it has to be, so a
word changed in a page of a thousand paragraphs is shown within a frame:

```ww
text.text = "New words"
view.changed(text, HtmlChange.words)          // a text's words
list.children.add(item)
view.changed(list, HtmlChange.children)       // what is in an element
link.attributes["class"] = "seen"
view.changed(link)                            // anything about it
```

**Editing its words.** With `editable` the words of the page can be edited where they are, as a text field's are: a
caret, a selection across blocks, undo, the clipboard, an input method, the menu of the other button. `onEdit` is
told the page's HTML after each change, all of what the view was given, as edited:

```ww
view.editable = true
view.onEdit = { html -> save(html) }
```

Typing changes the page's texts and never its elements: a paragraph emptied stays, a selection over several blocks
taken out leaves the blocks, and Backspace at the start of one goes to the end of the one before it without joining
them. Enter makes a line only where the page keeps line breaks (`<pre>`). A link is still followed by a click; Shift
and a click selects in it. `model` is the text of the page as a `SharedTextModel`, its blocks parted by line breaks
and its cells by tabs; `caretAt(offset)` and `offsetAt(x, y)` say where each of its places is, and `selectedText()`
gives the selection. `onEscape` and `enterFromEdge` hand the caret to and from what is round the view. An element
with no words in it can't be typed in.

**Its source.** With `showsSource`, holding Ctrl over the page shows the block under the pointer (a paragraph, a list
item, a cell) as its HTML, in a box over it. With `onSourceEdit` set as well a click on that box makes it a small
editor: Enter or a click elsewhere hands the element and its new HTML to `onSourceEdit`, for the program to put in
its page, and Escape does not. `elementAt(x, y)` is the element at a point.

**Its fields.** `<input>`, `<textarea>`, `<select>` and `<button>` are used as in a browser: typed in, ticked, dragged, chosen
from. A label presses the field it is of, radio buttons of one name take turns, Tab goes from field to field and out at the
last, a button of type `reset` puts its form back, a disabled field or button is dimmed, and `disabled`, `readonly`,
`maxlength`, `min`, `max`, `step` and `placeholder` hold. The page's rules style them, `:checked`, `:disabled`, `:enabled`, `:focus`, `:required`, `:read-only`,
`:placeholder-shown` and `::placeholder` among those.

```ww
view.onField = { field, what -> println(what, field.id, view.valueOf(field)) }
```

`onField` is told of what the user does: `"input"` with each change, `"change"` once it is done with (a slider let go of, a
text box left or Enter pressed in it). `valueOf(field)` is what it holds, `isTicked(field)` whether it is ticked and
`chosenIn(list)` the options chosen; `setValue`, `tick` and `choose` put something in, and `onField` is not told of that.
`onFieldPress` is told of a button pressed. **The page's elements stay as they are:** what is typed is in the view, and a program
that wants it in the page writes it there. A field nothing was put in follows its element's starting value.

Not as a browser: dates, times and the like are plain text boxes, a color shows and has nothing to pick another with, a
`file` button does nothing yet, a slider's own parts can't be styled, `:invalid` and `:indeterminate` hold for nothing, and
a form is sent nowhere.

A box with `overflow: auto` or `scroll` that is lower than what is in it scrolls up and down, by the wheel and by a bar of its
own; `scrollTo(element, y)` scrolls it and `scrollOf(element)` says how far it is.

Not as a browser: nothing scrolls sideways (what is too wide for a box that scrolls is cut off), a flex column does
not wrap, `columns`, `display: contents`, `transform` and `position: sticky` by anything but `top` are passed
over, an absolutely placed box is not dimmed by the opacity of an element it is not placed in, and sizes are
in whole pixels, so that words in a column of a third of a page can wrap a word earlier or later.

**Pages whose scripts run.** `HtmlView` never runs a script. `WebView`, in the library `Jade.Web`, is an `HtmlView` that does,
with Lykos (docs/lykos.md), a JavaScript-like language. `import Jade.*` alone brings neither.

```ww
import Jade.*
import Jade.Web.*

class Program : PageProgram() {
  override fun output(line : string) { println("console: " + line) }
  override fun navigate(url : string) { println("it would go to " + url) }
}
val file = FilePath("pages/index.html")
val view = WebView(file.readText(), network = PageNetwork(PageNetwork.folder(file.parent!!)), file = file.name, program = Program())
view.onLinkClick = { href -> println("go to " + href) }
Window(Component(view), "A page", 640, 480).show()
view.start()
```

- **Always in a sandbox.** The scripts run in a safe VM of the page's own, and the only network they have is a sandbox's
  simulated one, `PageNetwork`; so do the page's own pictures, style sheets and scripts. Nothing of the computer is reached,
  and there is no way to ask for more. A program gives that network hosts of its own with
  `network.sandbox.network.host(name, port) { peer -> ... }`.
- **The page's own files** are at `http://page.test/`. `PageNetwork.folder(path)` gives those of a folder and below it:
  each is copied into the sandbox when it is first asked for by name (64 MB at most, 256 MB in all). What is not there is a
  404. A script changes no file.
- **Its document** has nodes, `innerHTML`, `querySelector`, `classList`, `style`, `dataset`, events in their three phases,
  `MutationObserver`, `IntersectionObserver` and `ResizeObserver`, `getBoundingClientRect`, `getComputedStyle`, scrolling
  and the rest. `getComputedStyle` gives colors as `rgb(1, 2, 3)`, and `display`, `position`, `visibility`, `opacity`, `color`,
  `background-color`, `float` and `z-index` also where no rule sets them. What a script changes is drawn with the next frame, a thousand changes with one layout, and only what they
  touch is laid out again. A form has its fields by name and by number (`form.address`, `form.elements[0]`), and a name that
  several radio buttons share gives the group, whose `value` is that of the one chosen.
- **The window never waits for a script.** Calls into the page are made one after another on a thread beside it. A press
  goes to the page's listeners first, and the link is followed or the box ticked once none of them has prevented it. While
  a script is busy the pointer's moves are made one, but never past a press: each event finds `:hover` and `:active` as they
  were when it happened. A call
  that takes longer than its `limits` allow (10 seconds) is ended, the program told by `PageProgram.error`, and so is one
  that takes too much memory. `stop()` ends the page at once.
- **Consoles.** `PageProgram.said(message, script)` is told each console line and each uncaught error, with its level and
  line, and the `<script>` it is of. Unless it is overridden, the text goes to `output` or `error`.
- **Module scripts** run after the others, in order. What one may import is what `PageProgram.imports(words)` gives for it: a
  `PageImports` of files' texts and of the program's own functions. They import nothing from the network.
- **What a page can do to the program** is what `PageProgram` has: `navigate`, `open`, `alert`, `confirm`, `prompt`, `print`,
  its console. Each does nothing until it is overridden: a page opens nothing by itself.
- The whole page is read before its first script runs. There are no `<iframe>`s, shadow trees or
  `<canvas>`, and form fields other than `<button>` are not drawn as such. A table's rows are where the page has them: no
  `<tbody>` is put round those that have none.

`RunningPage` is the same without the view: a page's scripts and its tree (`PageTree`), for a program that shows the page its
own way. It tells its `PageStage` what changed and asks it where things are. Its `given` are functions of the program's that
the page's scripts may call; one that reads or changes what is shown does so in `onWindow { }`, as a script's call may come on
another thread. All that `PageStage` and `PageProgram` are told and asked is on the window's thread. A `PagePointer` tells it what the pointer and the keys do, as a browser would: `move`, `press`,
`release`, `key`, each with the element there.

Markdown is shown as the page it stands for:

```ww
Window(markdownView("# Notes\n\n- some **bold** words\n- and [a link](https://example.org)"), "Notes", 480, 360).show()
```

`Markdown.toHtml(text)` gives the HTML alone. It reads headings (`#`), paragraphs, fenced code, quotes, lists with
bullets or numbers and lists in lists, tables, rules, and in a line `**bold**`, `*italic*`, `~~struck~~`, `` `code` ``,
links and pictures. HTML in the text is shown as it is written, never taken for elements. Not read: headings
underlined with `===`, code by indenting, links defined elsewhere, footnotes. `markdownCss` is what a view is styled
by where no other CSS is given.

### Prose written where it is read

`ProseView` is an editor of rich text: paragraphs, headings, lists, links, code and pictures, shown as they will be
read and typed into there. It takes and gives HTML, and what it did not change it gives back as it was:

```ww
import Jade.*

val view = ProseView("<h2>Notes</h2><p>Some <b>bold</b> words and <a href='#two'>a link</a>.</p><ul><li>one</li></ul>")
view.onChange = { println(view.toHtml()) }
Window(scroll(Component(view)), "Notes", 480, 360).show()
```

The keys are a word processor's. Enter begins a paragraph or a list's next item, Shift+Enter a line in it, Tab puts in
`tabWidth` spaces that a browser keeps; what is typed goes on in the style of the letter before it. A double click takes
a word and a third press the paragraph, and a drag then goes on by those. Undo takes back a run of typing, or one
change of any other kind, with the caret and the selection as they were; the last 200 steps are kept. The menu of the
other button has the clipboard, normal text, headings 1 to 3 and the two lists. With `editable = false` it can only be
read, selected and copied.

A program does the same over the selection with `toggleBold()`, `toggleItalic()`, `toggleUnderline()`, `toggleCode()`,
`setColor(color)` and `setLink(url)`, and to the paragraphs it touches with `setHeading(level)`, `toggleList(ordered)`
and `setAlign(align)`. `insertText` and `insertObject(tag)` put in at the caret; `caretParaStyle()` tells what the
caret's paragraph is. `edit { prose -> ... }` makes any changes to the document as one step to undo. The document is
`view.prose`, a `ProseDoc`, and may be changed by itself too: the view shows it. One view shows a document at a time,
as it takes the document's `onEdit` for itself. An element that stands on lines of its own in a page, a `<div>`, a
`<section>`, a table's row, begins a paragraph and ends one, and words beside it are a paragraph.

- **Its look** is a style sheet, `ProseView(html, css)`: rules are laid out as `HtmlView` lays them out. Without one it
  is `proseCss()`, which can be made for another font and for a dark page, `proseCss(font, ProsePalette.dark)`.
  `ancestors` are the elements round it in its page, and `counterStart` where the sheet's counters stand as it begins.
- **Links**: a click puts the caret in one and calls `onLinkClick`; with Ctrl, or a double click, `onLinkActivate` is
  called to follow it. The pointer is a hand over one only while Ctrl is held.
- **Pictures among the words** are drawn by `inlineObjects` (see above). A click selects one, a double click calls
  `onObjectActivate`, and dragging a corner makes it larger or smaller in its shape, written to its tag's `width` and
  `height`. `picturesChanged()` says that one has become another.
- **Looking for a text**: `highlightQuery` marks each place it is at, `countMatches` counts them, and `replaceAll` puts
  another text there in the style that was.
- **A line's source**: while Ctrl is held the line under the pointer is shown as its HTML, in a box over it. A click
  makes that box an editor: Enter or a click elsewhere puts the line back as it now is, Escape leaves it. After Enter the
  caret is where it was in the box, on that side of a tag, so that typing goes on in bold or out of it.
- **In a page of other blocks**, `onExit(edge, x)` is asked where an arrow key would take the caret out, `onMergeBack`
  at Backspace before the first letter, and `caretToTop(x)`, `caretToBottom(x)` put the caret in from outside.
  `htmlSplitAt(offset)`, `appendProse` and `deleteRange` part and join the text of two.

What an edit did not touch is not laid out again: in a text of 2,000 paragraphs a letter typed is shown in 2 ms, where the
whole of it takes 2 seconds the first time.

### Documents of prose and blocks

`DocView` shows a document whose text is prose with other things between its paragraphs: tables, pictures, drawings,
maths, maps, anything that is a component. All of it is laid out as one page, so text flows round a block that floats and
the caret goes from one item to the next:

```ww
import Jade.*

val sheet = SheetView(4, 3)
val view = DocView([
  DocItem(ProseView("<h2>Costs</h2><p>The table below has them.</p>")),
  DocItem(Component(sheet), "<table></table>"),
  DocItem(ProseView("<p>And some words after it.</p>")),
])
view.onChange = { println(view.toHtml()) }
Window(scroll(Component(view)), "Costs", 640, 480).show()
```

A `DocItem` is prose, or a component with the source it is saved as. `toHtml()` is the prose as it now reads and each
block's `source`, which the program keeps up to date. A component that knows its height at a width (`HeightForWidth`) is
given the width it stands in; another is as wide and high as it would like to be, and no wider than there is room.

**The keys.** Up, down, left and right go from a paragraph into the block after it and out at its other end, keeping
how far across the caret is. A block with no use for the keyboard is selected whole, as is one whose strip in the left
margin is pressed: Enter works in it, where it can be, and Backspace takes it out. Escape goes on from a block to the
text below it. Backspace at the start of prose joins it to the prose before, and selects a block that is there. A
drag, or Shift with the arrows, selects over several items, which are then copied, cut, typed over or given a style
together. `undo()` and `redo()` go over the text and the blocks alike, a run of typing at a time.

**Moving blocks.** A block is dragged by its strip to between two others, or into prose, which then parts there; a line
shows where. The menu of the other button has the block's own entries, then Move Up, Move Down, Duplicate, Delete and Insert
Paragraph Below; `blockMenu` adds the program's. With `readOnly` it is only read, selected and copied.

**Its page.** Without one of the program's, the items stand one below another, in the CSS of `pageStyle`, each block's box
as its `style` says: `"float: right; width: 40%"`, `"position: sticky; top: 0"`, `"height: 80vh"`. The prose has the style
sheet that the view was made with, `DocView(items, css, dark)`, or `restyle` gives. A program with a page of its own sets
`page`, and says for each item which `element` of it it stands for:

```ww
val body = Html.parse("<body><nav></nav><main><i></i></main></body>")
menu.element = body.elements("nav")[0]
text.element = body.elements("i")[0]
view.page = DocPage(body, Css.parse("body { display: grid; grid-template-columns: 200px 1fr } nav { position: sticky; top: 0 }"))
```

A block is laid out in its element's box; prose has its paragraphs in the place of its element. What else is in the page is
shown as `HtmlView` shows it. `view.changed(node)` says that the page has changed, as `HtmlView.changed` does, and
`ownsBox` leaves the drawing of an element's background and border to the block. An `HtmlView` there is one box with its
element: the margins of its first and last children go through it to the page, as `<div><p>` has them in a browser.

- **A program with a model of its own** is asked in place of the view: `onRequestDelete`, `onRequestMove`,
  `onRequestMoveInto`, `onRequestDuplicate`, `onRequestMergeBack`, `onRequestDeleteSpan`, `onUndo` and `onRedo`. It changes
  its model and gives the items anew with `setItems`.
- **Another element for one item**, where the page stays as it is round it: `view.put(old, new)` puts it in the other's
  place, and `setItems` then gives the items again, that one with its new `element`. All else stays laid out, where another
  `DocPage` would be laid out whole. False where the page does not have the old one.
- **Another style sheet**: `stylePageBy(sheet, viewportWidth)` styles the page as `HtmlView.styleBy` does, and what is at
  the window's top stays there; its blocks take the sheet by `HtmlView.styleBy` and `ProseView.styleBy`. `onViewportWidth`
  tells the width, and `sheet.sameAt(old, new)` whether an `@media` asks for another sheet at all.
- **Told of**: `onChange` after every change; or `onTyped` where it was by typing, with `onTypingEnd` when that run ends;
  `onActivate` when another item is worked in; `onScroll` and `onViewportWidth`.
- **Blocks on the clipboard** are the program's: `onBlockCopy`, `onBlockCut` and `onBlockPaste` say whether it took them.
- **Brought into view**: `revealBlock(index)`, and `revealAnchor(id)` for a heading or any element with that id, below what
  the page keeps at the window's top.
- **In the margin** a plus between two blocks calls `onInsertAt`, where that is set. A block that is `resizable` has a grip at
  its corner while it is selected; `onResize` is told the width asked for.

A window made narrower keeps the text that was at its top. While its edge is dragged, a page more than eight times as tall
as the window is laid out for the new width where it is seen, with as much again above and below; the rest follows in steps
of about 10 ms once the edge has rested for 0.15 s, and where the page is scrolled to before that, it is laid out before it
is shown. Until then `bounds` of what is out of sight are those of the width before. A picture or a record of the page
(`Component.record`, `paintInto`, a PDF) is always of all of it. Only what is in the window is drawn, and only what a change
touches laid out again: in a document of 100,000 pixels, 85,000 words and 30 blocks, a letter typed is shown in 16 ms. That
document takes up to two seconds to lay out the first time, which can be done in turns before it is shown (`InTurns`, above):
on a second `DocView`, whose items, page and layout `view.take(second)` then puts in place of the view's own. It is as far
scrolled as it was; its steps to undo go, and `second` is done with.

### Windows laid out by a file

With `Jade.overrideRoot = FilePath("layouts")` set before the windows are made, a grid named
`grid("login") { ... }` is laid out by `layouts/login.ovr`, if there is one, in place of the program:

```xml
<view id="login" insets="8" hgap="6">
  <row><cell><ref id="name" prefw="200"/></cell><cell><ref id="ok"/></cell></row>
  <row><cell colspan="2" anchor="w"><label>As on your card</label></cell></row>
</view>
```

A line `export` in the folder's `commands` file writes one for every named grid when the program is next
started, saying what the code does, to begin from; `check` notes in each what is wrong with it. A file
that cannot be read changes nothing.
