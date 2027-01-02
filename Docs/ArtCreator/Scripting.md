# Scripts in ArtCreator

A script draws and changes things in the drawing shown: a ring of dots, a
page of labels, every red line made thicker. Scripts are written in
UltraScript, the scripting language of the UltraCanvas applications
([`Docs/Modules/UltraScript/README.md`](../Modules/UltraScript/README.md)),
which reads like JavaScript - or like English sentences: see
[The three syntaxes](#the-three-syntaxes).

- **Script > Script Editor** opens a window to write and run one. *Run* or
  F5 runs it, what it writes with `log()` stands below it, an error names
  its line, marks it and puts the caret there. *Reference* lists every word a script
  can use. The list at the right chooses the syntax. What is in the editor is kept between starts; *Save* writes it to
  a file (`.ultrascript`).
- **Script > Run Script...** runs a script from a file without the editor.
- **Script > Record Script** writes one for you: see
  [Recording a script](#recording-a-script).

## What a script does to the drawing

- **It is one undo step.** *Edit > Undo Run Script* takes all of it back, on
  every page it changed, and the pages it added or moved with it.
- **One that fails leaves nothing behind.** The drawing, its pages, the
  selection and the unsaved-changes mark are as they were before it.
- **It ends.** A script is stopped after 30 seconds, and after 200,000 new
  shapes; ArtCreator does not respond to the mouse while one runs.
- **It reaches the drawing, and other applications you have allowed**: no
  files, no network. A script from a stranger can spoil the drawing shown,
  which Undo repairs. One that names another application is worth reading
  before you say Yes: see [Other applications](#other-applications).

## Recording a script

*Script > Record Script*, do something to the drawing with the mouse, the
panels and the menus, then *Script > Stop Recording* - or the button at the
left of the status bar, where the steps are counted while you record. The
script opens in the Script Editor, to be looked at, changed, saved and run.

- **What changed is recorded, not the mouse.** A rectangle drawn, moved and
  filled is a rectangle made, a `move` and a colour. Moved twice, it says one
  move; undone, it says nothing. That goes for pages as well: a new page
  undone is not in the script.
- **What was selected when you started is `selected`.** Select three shapes,
  record how you align and colour them, and the script does the same to
  whatever is selected when you run it. A shape you click on later is spoken
  of by its name, `document.shape("el_4")`; give it a better one with
  `shape.name = "sign"` first.
- **It draws the same whatever the panels show**: it begins with
  `document.plainStyle = true` and says each colour and line itself. Take
  that line and the colours out, and it draws with the panels' settings.
- **What scripts have no word for is noted**: `// Not recorded: Contour`.
  These are contours and bevels, blends and moulds drawn by hand, pictures
  put on the page, fills with a pattern or a picture, transparency that runs
  across a shape, words in a style of their own, the page's size, a page
  deleted or renamed, and what was done before the recording and undone while
  it ran.
- It records the drawing shown when you started, on all its pages. Another
  tab is left out; closing the drawing ends the recording, closing the window
  drops it. No script runs while one is recorded.

## Examples

```js
// Twelve dots in a ring, grouped and selected.
const ring = [];
for (let angle = 0; angle < 360; angle += 30) {
    const a = radians(angle);
    const dot = document.circle(mm(105) + mm(50) * cos(a), mm(148) + mm(50) * sin(a), mm(10));
    dot.fill = hsl(angle, 80, 55);
    ring.append(dot);
}
document.selection = [document.group(ring)];
```

```js
// Every shape without a fill gets a pale one.
let changed = 0;
for (shape in document.shapes) {
    if (shape.fillKind == "none") {
        shape.fill = "#EEF3FF";
        changed++;
    }
}
log("Filled " + changed + " shapes");
```

```js
// The selected shapes side by side, 5 mm apart, their tops in line.
let x = null;
let top = 0;
for (shape in document.selection) {
    if (x == null) { x = shape.x; top = shape.y; }
    shape.moveTo(x, top);
    x += shape.width + mm(5);
}
```

```js
// A sunset: a gradient behind a circle with a soft shadow.
const sky = document.rectangle(0, 0, document.width, document.height);
sky.line = null;
sky.linearGradient(point(0, 0), point(0, document.height), ["#1B2A6B", [0.7, "#F08A4B"], [1, "#FFE3A1"]]);
sky.toBack();
const sun = document.circle(document.width / 2, document.height * 0.7, mm(25));
sun.fill = "#FFD75E";
sun.line = null;
sun.shadow(0, 6, 12, 0.4);
```

## The three syntaxes

The list at the right of the Script Editor says how scripts are written.
Choose another, and the script in the editor is written in it; it does the
same as before. A recorded script comes in the one you chose, and a script
from a file runs in whichever it is written in.

| | |
|---|---|
| **Modern** | reads like JavaScript: the examples above |
| **Natural** | English sentences, as in AppleScript, each with the object it speaks of |
| **Classic** | the same sentences, those about one object together in a `tell` |

The ring of dots in Natural:

```applescript
-- Twelve dots in a ring, grouped and selected.
set ring to {}
repeat with angle from 0 to 330 by 30
    set a to radians(angle)
    set dot to make circle at 105 mm + 50 mm * cos(a), 148 mm + 50 mm * sin(a), 10 mm in document
    set fill of dot to hsl(angle, 80, 55)
    append dot to ring
end repeat
set selection of document to {group(ring) of document}
```

And a sign in Classic:

```applescript
tell document
    set plate to make rectangle at 40, 40, 200, 80, 12
    tell plate
        set fill to "#1B2A6B"
        set line to null
        set name to "Plate"
    end tell
    set words to make text "Open" at 90, 92, 40
    set fill of words to "white"
    bring words to front
    repeat with one in shapes
        if kind of one is "text" then move one by 0, 5 mm
    end repeat
end tell
```

- **Values**: `set n to 5`, `width of x` or `x's width`, `line width` for
  `lineWidth`, `{1, 2, 3}` for a list, `"a" & 1` to join texts, `10 mm`.
- **Objects**: `shape "Plate" of document`, `item 2 of shapes` (the first is
  1), `first shape`, `last shape`, `every shape of document`. `set` and a
  command to every one of them go to each.
- **Commands**: `move x by 10, 5`, `move x to 0, 0`, `rotate x by 45 about
  point(0, 0)`, `scale x by 2`, `delete x`, `bring x to front`, `make circle
  at 100, 100, 50`. A command without such words is written as in Modern:
  `linearGradient(p, q, {"red", "blue"}) of x`.
- **Deciding and repeating**: `if ... then ... else ... end if`, `is`, `is
  not`, `is greater than`, `contains`, `starts with`; `repeat 5 times`,
  `repeat with i from 1 to 5`, `repeat with s in shapes`, `repeat while`,
  `exit repeat`, `next repeat`, all closed with `end repeat`.
- **In a `tell`** the words of the object told come first: `width` is its
  width. `it` is the object itself, `my width` the script's own variable.
- **Functions**: `on ring(n) ... end ring`. What one sets is its own, unless
  it says `global total`.
- **Comments** begin with `--` or `#`. A line is a statement; `¬` at its end
  goes on in the next.
- A name that is a word of the language is written `|end|`.

*Reference* shows every word in the syntax chosen.

## Other applications

A script can control the other UltraCanvas applications on your computer:
open a file, choose from a menu, fill in a dialog and press its buttons.

```javascript
// The picture made smaller in UltraPaint.
const paint = application("UltraPaint");
paint.open("/home/me/photo.png");
paint.window().choose("Image", "Scale Image...");
const dialog = paint.window("Scale Image");
dialog.field("Width").value = 800;
dialog.button("Scale").click();
```

- **You are asked first.** The other application asks, once, whether
  ArtCreator may control it. *Script > Script Permissions* lists what you have
  allowed and takes it back. One that is not running is started, after asking
  you.
- Buttons, fields and menu entries go by the text you see. `window()` is the
  window or dialog in front, `window("Scale Image")` the one of that title.
  *Reference* lists what an application, a window and an element can do. In
  another language of the application they have other names; their ids -
  `element.id` - are the same in all.
- A dialog of the operating system, like the one to choose a file, cannot be
  filled in. Use `open(path)`.
- Undo in ArtCreator takes back what the script did to the drawing. What it
  did in another application is undone there.

It works the other way round as well: a script that runs in another
application finds `application("ArtCreator").document` with everything below,
and works on the drawing of the window you used last. That is one undo step,
and taken back when the script fails.

In the browser and on phones there is no other application to reach.

## The objects

Lengths are in points, 72 to the inch; `mm(10)`, `cm(1)`, `inch(1)` and
`px(16)` are lengths in other units. `x` goes to the right from the left edge
of the page, `y` down from its top. A property marked *r* can only be read.

**`document`** - the drawing shown

| Property | |
|---|---|
| `name` *r*, `modified` *r* | the name on its tab; whether it has unsaved changes |
| `width` *r*, `height` *r* | of the page shown |
| `pageCount` *r*, `pageNumber` | the first page is 1; set, it shows another |
| `layers` *r*, `activeLayer` | the layer at the back first; new shapes go on the active one |
| `shapes` *r* | the shapes of the page on all its layers, the one at the back first; a group is one shape |
| `selection` | a list of shapes |
| `plainStyle` | `true`: what the script draws from there on has a black line 1 point wide, no fill and black upright letters, whatever the panels show |

| Command | |
|---|---|
| `rectangle(x, y, width, height, cornerRadius)` | the radius may be left out |
| `circle(centerX, centerY, radius)`, `ellipse(centerX, centerY, radiusX, radiusY)` | |
| `line(x1, y1, x2, y2)`, `polyline(points)`, `polygon(points)` | points are `[[x, y], [x, y], ...]` |
| `path(data)` | SVG path data: `"M 10 10 L 50 10 L 30 40 Z"` |
| `text(text, x, y, size)` | `y` is what its first line stands on; the size may be left out |
| `shape(name)`, `findShape(name)` | the shape of that name; without one, `shape` ends the script and `findShape` is `null` |
| `layer(name)`, `newLayer(name)` | |
| `group(shapes)`, `selectAll()`, `clearSelection()` | |

A new shape goes on the active layer, in the colours and with the line the
panels show (or plain, with `plainStyle`), and is what the command returns:
`document.circle(50, 50, 20).fill = "red"`.

**A shape**

| Property | |
|---|---|
| `name` | its name, one of its kind on the page and saved with the drawing |
| `kind` *r*, `layer` *r* | `"rectangle"`, `"ellipse"`, `"path"`, `"text"`, `"picture"`, `"group"` ...; the layer it is on |
| `x`, `y`, `width`, `height`, `centerX`, `centerY`, `bounds` *r* | without the thickness of its line; `paintBounds` *r* has the line in it, as the option bar's fields. A text is as wide as its letters are drawn, so `t.centerX = 300` puts its middle there. Its height is that of a line of its font, the same for every word, with the capitals in the middle: `t.centerY = 200` centres them there, and names side by side stay on one line |
| `rotation` | in degrees, anticlockwise |
| `fill`, `line` | a colour, or `null` for none; `fillKind` *r* tells a gradient or a pattern |
| `lineWidth`, `opacity`, `visible`, `selected` | the opacity goes from 0 to 1 |
| `dash` | `"solid"`, `"dotted"`, `"dashed"`, `"dash-dot"`, `"long-dashes"` |
| `startArrow`, `endArrow`, `arrowSize` | `"none"`, `"triangle"`, `"open"`, `"circle"`, `"square"`, `"diamond"`, `"bar"` ... as in the option bar; the size is 1 as a rule |
| `lineProfile`, `brush` | `"even"`, `"taper-to-end"`, `"taper-from-start"`, `"taper-both"`, `"bulge"`; `"none"`, `"dots"`, `"dashes"`, `"hearts"` |
| `feather` | how far its edges fade out, in points; 0 for sharp ones |
| `cornerRadius` | of a rectangle |
| `data` | of a path: its SVG path data, as before it was moved, turned or scaled |
| `text`, `fontFamily`, `fontSize`, `bold`, `italic`, `underline` | of a text; `"\n"` in it begins a new line |
| `align`, `letterSpacing`, `lineSpacing` | of a text: `"left"`, `"center"`, `"right"`; points between letters; heights of a letter from line to line |
| `shapes` *r* | of a group |

| Command | |
|---|---|
| `move(dx, dy)`, `moveTo(x, y)`, `resize(width, height)` | |
| `scale(factor, factorY, about)`, `rotate(degrees, about)`, `skew(degrees)` | about its middle; `scale` and `rotate` take another point |
| `linearGradient(from, to, colors)`, `radialGradient(center, edge, colors)` | a fill of two or more colours between two points of the page; `colors` is a list of colours, or of `[position, color]` with the position from 0 to 1 |
| `shadow(dx, dy, blur, darkness, color, kind)`, `removeShadow()` | all but the first two may be left out; the kind is `"wall"`, `"floor"` or `"glow"` |
| `duplicate(dx, dy)`, `delete()` | |
| `toFront()`, `toBack()`, `forward()`, `backward()`, `moveToLayer(layer)` | |
| `ungroup()`, `convertToPath()` | |

Of a group, `fill`, `line` and `lineWidth` are set for every shape in it and
read from its first.

**A layer** has `name`, `visible`, `locked`, `shapes` *r* and `shapeCount`
*r*. Locked keeps the mouse away, not a script.

**`app`** runs the commands of the menus on the selection, by their ids:

```js
document.selectAll();
app.run("align.left");
app.run("combine.add");
```

`app.commands()` lists the ids, `app.isEnabled(id)` and `app.isChecked(id)`
ask about one. The commands that open a window, reach a file, delete a page
or undo are refused, with the reason.

## Colours

`"red"`, `"#FF8800"`, `rgb(255, 136, 0)`, `rgb(255, 136, 0, 128)` with an
alpha of 0 to 255, `hsl(32, 100, 50)`.
