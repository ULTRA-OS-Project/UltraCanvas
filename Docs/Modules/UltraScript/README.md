# UltraScript - scripting inside an application

<!-- doc-check: std::function<void(const std::string&)> ShowLine; -->

**Status:** the first part of [the specification](../../Research/UltraScriptSpecification.md):
the Modern syntax, its executor, the standard library, the objects an
application shows a script and the dictionary of them. ArtCreator is the
first application with it ([`Docs/ArtCreator/Scripting.md`](../../ArtCreator/Scripting.md)).
A recorder writes scripts of what a person does. Not yet: the Natural and
Classic syntax, scripts that reach another application, and a script editor
all applications share.
**Version:** 1.1.0
**Last Modified:** 2026-12-23

An application describes its objects - their properties and commands, typed -
and runs scripts on them. A script can do what the application offers and
nothing else: there is no way from the language to files, the network, other
programs or native code.

- Headers: `UltraCanvas/include/UltraScript/`
- Implementation: `UltraCanvas/core/UltraScript/`, part of the shared core
- Test: `Tests/UltraScriptTest.cpp`; in an application, `Tests/ArtCreatorScriptTest.cpp`

| Header | |
|---|---|
| `UltraScriptValue.h` | `UltraScriptValue`, the types, `UltraScriptResult` |
| `UltraScriptParser.h` | text to `UltraScriptProgram` |
| `UltraScriptObject.h` | `IUltraScriptable`, `UltraScriptClassOf<T>`, `UltraScriptEnvironment`, the dictionary |
| `UltraScriptExecutor.h` | `UltraScriptExecutor`, `UltraScriptLimits` |
| `UltraScriptRecorder.h` | `UltraScriptRecorder`: what a person does, as a script |

## Giving an application scripts

A class of objects is described once:

```cpp
#include "UltraScript/UltraScriptExecutor.h"
using namespace UltraCanvas;

struct LampObject : IUltraScriptable {
    bool lit = false;
    std::string GetScriptName() const override { return "Desk lamp"; }
    const UltraScriptClass& GetScriptClass() const override { return Class(); }

    static const UltraScriptClassOf<LampObject>& Class() {
        static const auto lamp = [] {
            UltraScriptClassOf<LampObject> c("Lamp", "A lamp of the room.");
            c.Property("on", UltraScriptType::Boolean, "Whether it is lit.",
                       [](LampObject& l, UltraScriptCall&) { return UltraScriptValue(l.lit); },
                       [](LampObject& l, const UltraScriptValue& v, UltraScriptCall&) { l.lit = v.Boolean(); });
            c.Command("toggle", "Lights it, or puts it out.", {}, UltraScriptType::Void,
                      [](LampObject& l, UltraScriptCall&) { l.lit = !l.lit; return UltraScriptValue(); });
            return c;
        }();
        return lamp;
    }
};
```

Then an environment names what a script starts out with, and an executor
runs scripts in it:

```cpp
UltraScriptEnvironment names;
names.SetGlobal("lamp", UltraScriptValue(std::shared_ptr<IUltraScriptable>(std::make_shared<LampObject>())), "The desk lamp.");
names.AddClass(LampObject::Class());

UltraScriptExecutor executor(names);
executor.onLog = [](const std::string& line) { ShowLine(line); };
const UltraScriptResult result = executor.Execute("lamp.toggle(); lamp.on");
if (!result.success) ShowLine(result.ErrorText());      // "Line 1: ..."
```

- Values are checked and converted by the declared types before a setter or a
  command sees them, and a misspelt name is answered with the nearest one.
- An object says what is wrong with `call.Fail("...")`. Nothing throws.
- `names.DictionaryText()` is the reference to show, `DictionaryXml("App")`
  the specification's dictionary. Both come from the descriptions above.
- An object a script holds may outlive what it stands for. Let it find its
  thing again or say that it is gone; ArtCreator's objects do both.
- Make a script one undo step, and take it back when it fails:
  `VectorHistory::BeginGroup` / `EndGroup` / `CancelGroup` do that for a
  drawing.

## Recording what a person does

`UltraScriptRecorder` makes a script of steps. The application says what each
action came to, in statements about its objects; the recorder names them,
says one thing for several objects in a loop, sets a page or a selection only
when it is another one, and takes steps out and back in with Undo and Redo.

```cpp
#include "UltraScript/UltraScriptRecorder.h"

using namespace UltraCanvas;

std::string RecordedExample() {
    UltraScriptRecorder recorder;
    // How a script finds an object it did not make.
    recorder.onReach = [](const std::string& key) {
        return UltraScriptRecorder::Reach{ "document.shape(" + UltraScriptRecorder::Text(key) + ")", "shape" };
    };

    UltraScriptRecorder::Step draw("Rectangle");                // the label Undo shows
    draw.Make("el_7", "rectangle", "document.rectangle(10, 10, 50, 30)");
    recorder.Add(draw);

    UltraScriptRecorder::Step paint("Fill Colour");
    paint.Edit({ "el_7", "el_2" }, { ".fill = " + UltraScriptRecorder::Colour(Color(255, 0, 0)) });
    recorder.Add(paint);

    recorder.TakeBack();        // Undo
    recorder.BringBack();       // Redo
    return recorder.Script();
    // const rectangle1 = document.rectangle(10, 10, 50, 30);
    // for (shape in [rectangle1, document.shape("el_2")]) shape.fill = "#FF0000";
}
```

- An object goes by a key of the application's; inside a statement write
  `Object(key)` or `Objects(keys)`, never a name.
- `Step::Need` says what must be set for the statements after it - the page,
  the selection -, `Step::Leave` what the ones before left it at.
- What cannot be said: `Step::Note` for a comment, or an `onReach` that
  returns nothing. The person sees it in the script instead of missing it.
- For a drawing, `VectorHistory::BeforeLastStep` and `AfterLastStep` are what
  to compare; ArtCreator does (`Apps/ArtCreator/ArtCreatorScriptRecorder.cpp`).
- Tell the person that they are being recorded for as long as they are, and
  show them the script before it is used.

## Limits

`UltraScriptExecutor::limits`: 30 seconds, 200 functions deep, 8 MB for one
text, 10,000 lines of `log()`. The script runs on the calling thread;
`onKeepRunning` is asked now and then and stops it with `false`.

## The language

```js
let total = 0;                          // let, const, var
for (i in range(1, 11)) total += i;     // also: for (;;), while, break, continue
function twice(x) { return x * 2; }
const list = [3, 1, 2];
list.append(twice(total));              // the same as append(list, twice(total))
log("sum " + total + ", sorted " + list.sort());
```

- A semicolon ends a statement, and so does a new line. A line that begins
  with `(` or `[` is a statement of its own; one that begins with `.` goes on
  from the line above.
- Lists and texts count from 0.
- `let` and `const` belong to their block, `var` to its function. A variable
  set without any of them belongs to the whole script.
- `==` compares values: `1 == 1.0`, `"1" != 1`, `[1, 2] == [1, 2]`.
- The result of a script is what it returns, or its last statement when that
  is a value.

| | |
|---|---|
| Text | `length`, `uppercase`, `lowercase`, `trim`, `substring`, `replace`, `startsWith`, `endsWith`, `split`, `contains`, `indexOf` |
| Numbers | `abs`, `round`, `floor`, `ceil`, `min`, `max`, `sqrt`, `pow`, `sin`, `cos`, `tan`, `atan2`, `radians`, `degrees`, `random`, `pi` |
| Lists | `range`, `count`, `first`, `last`, `item`, `append`, `insert`, `removeItem`, `reverse`, `sort`, `slice`, `join`, `contains`, `indexOf` |
| Colours and places | `rgb`, `hsl`, `color`, `point`, `rect` |
| Other | `log`, `typeOf`, `toString`, `toInt`, `toReal`, `toBool` |

## Where it differs from the specification

- The environment and the executor are objects, one per run if need be, not
  static classes; a class is described once (`UltraScriptClassOf`) instead of
  each object registering its properties.
- `delay` and `beep` are left out: a script runs on the user interface's
  thread.
- The dictionary's XML has no `code` attributes (Apple's four-letter codes)
  and lists the names a script starts out with as `<global>`.
- The recorder writes what an action came to, told by the application after
  it, instead of events caught on their way to the elements: a script of
  clicks would only fit the window it was recorded in.
- Colours are written `#RRGGBB`, or `#RRGGBBAA` when they are not solid.
