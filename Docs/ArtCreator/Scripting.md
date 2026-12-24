# Scripts in ArtCreator

A script draws and changes things in the drawing shown: a ring of dots, a
page of labels, every red line made thicker. Scripts are written in
UltraScript, the scripting language of the UltraCanvas applications
([`Docs/Modules/UltraScript/README.md`](../Modules/UltraScript/README.md)),
which reads like JavaScript.

- **Script > Script Editor** opens a window to write and run one. *Run* or
  F5 runs it, what it writes with `log()` stands below it, an error names
  its line, marks it and puts the caret there. *Reference* lists every word a script
  can use. What is in the editor is kept between starts; *Save* writes it to
  a file (`.ultrascript`).
- **Script > Run Script...** runs a script from a file without the editor.

## What a script does to the drawing

- **It is one undo step.** *Edit > Undo Run Script* takes all of it back. A
  script that changes several pages is one step on each of them, as every
  page has its own undo history. A page it adds or moves stays, as when the
  Page menu does it.
- **One that fails leaves nothing behind.** The drawing, its pages, the
  selection and the unsaved-changes mark are as they were before it.
- **It ends.** A script is stopped after 30 seconds, and after 200,000 new
  shapes; ArtCreator does not respond to the mouse while one runs.
- **It reaches the drawing and nothing else**: no files, no other programs,
  no network. A script from a stranger can spoil the drawing shown, which
  Undo repairs.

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
panels show, and is what the command returns:
`document.circle(50, 50, 20).fill = "red"`.

**A shape**

| Property | |
|---|---|
| `name` | its name, one of its kind on the page and saved with the drawing |
| `kind` *r*, `layer` *r* | `"rectangle"`, `"ellipse"`, `"path"`, `"text"`, `"picture"`, `"group"` ...; the layer it is on |
| `x`, `y`, `width`, `height`, `centerX`, `centerY`, `bounds` *r* | without the thickness of its line; `paintBounds` *r* has the line in it, as the option bar's fields |
| `rotation` | in degrees, anticlockwise |
| `fill`, `line` | a colour, or `null` for none; `fillKind` *r* tells a gradient or a pattern |
| `lineWidth`, `opacity`, `visible`, `selected` | the opacity goes from 0 to 1 |
| `cornerRadius` | of a rectangle |
| `text`, `fontFamily`, `fontSize`, `bold`, `italic` | of a text |
| `shapes` *r* | of a group |

| Command | |
|---|---|
| `move(dx, dy)`, `moveTo(x, y)`, `resize(width, height)` | |
| `scale(factor, factorY)`, `rotate(degrees, about)`, `skew(degrees)` | about its middle; `rotate` takes another point |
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
ask about one. The commands that open a window, reach a file or undo are
refused, with the reason.

## Colours

`"red"`, `"#FF8800"`, `rgb(255, 136, 0)`, `rgb(255, 136, 0, 128)` with an
alpha of 0 to 255, `hsl(32, 100, 50)`.
