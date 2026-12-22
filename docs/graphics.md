# Graphics: colours, fonts, text and images

Every program can draw, with no import and no window: colours and shapes, fonts and text,
and images in memory, saved as PNG, JPEG, GIF, BMP or WebP. WinterWolf reads font files, measures text and draws it with
code of its own. The system is asked for one thing only: which font files are installed.
Everything else comes out of the files, so the same font file gives the same numbers and the
same pixels on every machine. Jade draws windows with the same types.

```ww
val font = Font("Segoe UI", 14, bold = true)
val image = Image(font.width("Hello") + 20, font.lineHeight + 20, Color.white)
val canvas = image.canvas()
canvas.font = font
canvas.color = Color(0x2F81F7)
canvas.drawString("Hello", 10, 10 + font.ascent)
canvas.fillOval(4, 4, 8, 8)
image.save("hello.png")
```

`examples\text_page.ww` draws a page in several fonts and sizes and saves it as a PNG.

## Colours and shapes

**`Color`** is a value type of four bytes, `red`, `green`, `blue` and `alpha`, kept in place
with no allocation and compared by its parts:

| | |
| --- | --- |
| `Color(red, green, blue, alpha = 255)` | parts from 0 to 255; outside that an `IllegalArgumentException` |
| `Color(0xRRGGBB)`, `Color(0xAARRGGBB, hasAlpha = true)` | one number |
| `Color(0.5, 0.25, 1.0)` | parts from 0.0 to 1.0 |
| `argb` | the colour as one number, `0xAARRGGBB` |
| `brighter()`, `darker()`, `withAlpha(a)` | |
| `Color.white`, `black`, `red`, `green`, `blue`, `yellow`, `cyan`, `magenta`, `orange`, `pink`, `gray`, `lightGray`, `darkGray`, `clear` | |
| `Color.decode("#RRGGBB")`, `Color.getHSBColor(h, s, b)`, `Color.HSBtoRGB`, `Color.RGBtoHSB` | |

`Point(x, y)`, `Size(width, height)` and `Insets(top, left, bottom, right)` are value types
too, as is **`Rect(x, y, width, height)`**: `location`, `size`, `minX`, `maxX`, `centerX` and the
rest, `isEmpty`, `contains`, `intersects`, `intersection`, `union`, and the mutating
`translate`, `grow`, `setBounds`, `setLocation` and `setSize`, which change the one they are
called on where it is kept. A `Rect`, an `Oval(x, y, width, height)`, an `Arc(x, y, width,
height, start, extent, kind)` (Java's `Arc2D`: `ArcKind.open`, `chord` or `pie`) and a
`Line(x1, y1, x2, y2)` are each a `Shape`, which a canvas draws and fills:
`canvas.fill(Oval(...))`. As Java's shapes, each has `bounds` (a `Rect` of whole units) and
`contains(x, y)`, with Java's answers, which is how a chart finds what the pointer is over.

## The canvas

A **`Canvas`** draws: `image.canvas()` in memory, and in Jade a window's or a surface's on the
graphics card, with the same calls and the same meanings (they are listed under "The canvas"
in Jade's section). Straight lines and rectangles sit on pixel edges and are sharp; curves and
slanted lines have smoothed edges, whose pixels add up to the shape's area.

`image.canvasAt(width, height, scale)` draws an image that stands for `width` by `height`
units at `scale` pixels to the unit, as a dense screen does: what is drawn lands on whole
pixels, and text is drawn at the screen's own size.

## Images

An **`Image`** is `width` by `height` pixels in memory, each a `Color`. Its canvas draws on
the processor, on any thread, so a worker can draw a thumbnail.

| | |
| --- | --- |
| `Image(width, height, color = Color.clear)` | an image of one colour |
| `Image.load(path \| bytes)`, `save(path)`, `encode(format)`, `toPng()` | PNG, JPEG, GIF, BMP and WebP files, read and written: the format from what the bytes are, and for `save` from the name's extension |
| `Image.of(width, height, bytes)` | from bytes, four to a pixel: red, green, blue, alpha, top row first |
| `image[x, y]`, `image[x, y] = color`, `get`, `set` | one pixel; outside the image an `IndexOutOfBoundsException` |
| `getOrNull(x, y)` | a pixel, or null outside |
| `pixels` | all of them as a `Grid<Color>`, to read: the image's own, with no copy |
| `editPixels { pixels -> }` | all of them to change, in the block |
| `put(part, x, y)` | another image's pixels in place of its own there, just as they are, see-through ones too; what falls outside is left out |
| `canvas()`, `canvasAt(width, height, scale)` | something to draw on it with |
| `crop(x, y, w, h)`, `copy()`, `==`, `inkBox(background)`, `size` | `inkBox` is the `Rect` outside which every pixel is the background |

Anything that can give an `Image` (`ToImage`, as a `Surface` does) can be drawn on one. PNG is
read in every kind the format has (grey, palette, colour, with or without alpha, 1 to 16 bits,
interlaced) and written compressed; an image comes back from its file exactly.

## Fonts

| | |
| --- | --- |
| `Fonts.families()` | every installed family's name |
| `Fonts.has(family)` | whether one is installed |
| `Fonts.find(family, weight = 400, italic = false)` | the typeface of a family nearest to a style, or `null` |
| `Fonts.typefaces(family = null)` | the typefaces of a family, or all of them |
| `Fonts.fallback(character, weight = 400, italic = false)` | a typeface that has a character |
| `Fonts.load(path, index = 0)` | a font from a file that is not installed, or from `bytes` |
| `Fonts.count(path)` | how many fonts a file holds (a `.ttc` holds several) |

A family is asked for by name, in any case. `"SansSerif"`, `"Serif"` and `"Monospaced"` (and
Java's `"Dialog"`, `Font.dialog` and the like) are the system's own font of each kind, and
several names separated by commas mean the first that is installed. Weights are 100 to 900:
400 is regular, 700 bold. The nearest the family has is chosen, a lighter one for a light
weight and a heavier one for a bold. `"Segoe UI Semibold"`, the name such a font has in
programs that know only four styles, finds it too.

A `Typeface` is one font of a family: `family`, `style`, `fullName`, `weight`, `stretch`,
`isItalic`, `isMonospace`, `isSymbol`, `isVariable`, `hasCubicOutlines`, `hasColor`,
`glyphCount`, `unitsPerEm`, `path`, `index`, `axes`, `has(character)`, `glyph(character)`,
`advance(glyph, weight?)`, `outline(glyph, weight?)` and `font(size, ...)`, a `Font`.

What is read: TrueType and OpenType files and collections (`.ttf`, `.otf`, `.ttc`); both
kinds of outline, the quadratic curves of `.ttf` fonts and the cubic ones of `.otf` fonts,
which are a small program for each glyph; and variable fonts of both kinds, where one file
holds every weight and each glyph's outline and width are worked out for the weight asked for.

## A font at a size

```ww
Font("Consolas", 13)                          // by family
Font("Segoe UI", 12, bold = true, italic = true)
Font("Bahnschrift", 20, weight = 350)         // any weight, where the font has it
Font(Fonts.load("my.ttf"), 16)                // a typeface of your own
font.copy(size = 18, bold = false)            // another, with some options changed
```

A `Font` is a family and a size with its options, the same at every scale: a canvas draws it
at its own. A family that is not installed gives the system's sans-serif font (`family` says
which was used). A style the family lacks is made up: a bold by thickening, an italic by
slanting. A variable font with a cut for each size (an "optical size") is set to the one for
the size.

| | |
| --- | --- |
| `ascent`, `descent`, `leading`, `lineHeight` | the line: above the baseline, below it, between lines, and all three |
| `xHeight`, `capHeight` | the height of a small letter and of a capital |
| `width(text)`, `width(c)` | by the rule below |
| `offsets(text)` | the room the text before each character takes, and that of all of it |
| `breakLines(text, width)` | the lines a paragraph breaks into |
| `width(text, scale)`, `offsets(text, scale)`, `ascent(scale)`, `descent(scale)`, `leading(scale)`, `lineHeight(scale)` | the same in a dense screen's pixels |
| `typefaceFor(character)` | the typeface a character is drawn from |
| `name`, `size`, `isBold`, `isItalic`, `family`, `fontName`, `typeface`, `weight` | what was asked for, and what it turned out to be |

**Every script is drawn as it is written.** A line's letters are first *shaped*: the font says
which of its glyphs stand for them side by side (Arabic's joined forms, the conjuncts of the
Indic scripts, `ffi` in one where the font has it, a family emoji of several characters), which
pairs stand nearer than their widths say ("AV": kerning), and where marks stand on their
letters. Hebrew, Arabic and the others written so run from the right, and a line of both
directions is put in order by Unicode's rules (UAX #9), by its first letter that has a
direction. It is all WinterWolf's own code, and gives the glyphs and places the rest of the
world's programs give (`tests/text_shape.ww`).

**Measuring and drawing go by one rule.** A glyph's width is what the font gives it, scaled to
the size and rounded to a whole pixel. A line's width is the sum of its glyphs', and each is
drawn where the widths before it add up to. So `width("abc")` is exactly where `"abc"` ends when
drawn. A part of a line may be wider or narrower alone than in the line, so for places inside a
line ask for the line's own: `offsets(text)`, or a `LineLayout`.

**A line laid out** is a `LineLayout(text, font)`: where its characters are, which way it runs,
and what a caret, a selection and a click need.

```ww
val line = LineLayout("price: מחיר 12", font)
canvas.drawString(line, x, y)
line.caretX(4)                    // where a caret before the 4th character stands
line.spans(3, 9)                  // where those characters are: several pieces in mixed text
line.indexAt(event.x - x)         // the place in the text nearest to a click
line.beside(4, right = true)      // where the right arrow goes: past a letter with its marks in one step
line.stops                        // every place a caret may stand
```

`direction` says which way it runs where its first letter should not decide
(`LineLayout.directionOf(paragraph)` for each line of a paragraph), `tabWidth` how much room a
tab takes, `objectWidth` how much is left for a picture that stands among the letters as U+FFFC
(`objectWidths` for each its own, in the order they are read),
and `scale` is as below. `glyphs` lists the glyphs for a program that draws or writes text itself.
`canvas.drawString(line, x, y, from, to)` draws only some of its characters, where they stand in
the whole: that is how a line is drawn in several colours with its letters still joined.

**On a dense screen** the rule is kept in the screen's own pixels, given the scale:
`font.width(text, scale = 2)`. At 2x a character may be 13 pixels wide, which is 6.5 of the
layout's units, and a line of them stays as tight as the font means it to be. At a scale of 2
a font of 12 measures exactly as one of 24.

**A character the font lacks is taken from a font that has it**: Chinese in a line of Segoe
UI comes from the system's Chinese font, an emoji from its emoji font, each measured and
drawn by the same rule. One that no installed font has is drawn as the font's "missing" box.

**Hinting** is a rule of WinterWolf's own, not the programs fonts carry: the baseline, the height
of small letters and the height of capitals are put on pixel edges, so the flat tops and
bottoms of letters are sharp at small sizes. Nothing is moved sideways, which is why widths
do not depend on it.

**Colour emoji** are drawn in their own colours, in both formats Windows' emoji font has
(flat layers, and the newer one with gradients) and in the picture formats other systems'
emoji fonts use (`CBDT`, `sbix`), whose pictures are scaled to the size.

Measuring may be done from threads and inside a parallel section.
