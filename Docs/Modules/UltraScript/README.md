# UltraScript - scripting inside an application

<!-- doc-check: std::function<void(const std::string&)> ShowLine; -->

**Status:** the first part of [the specification](../../Research/UltraScriptSpecification.md):
the Modern, Natural and Classic syntaxes, their executor, the standard library, the objects an
application shows a script and the dictionary of them. ArtCreator is the
first application with it ([`Docs/ArtCreator/Scripting.md`](../../ArtCreator/Scripting.md)).
A recorder writes scripts of what a person does. A script controls other
applications, too, once their user has allowed it. The window to write and run
scripts in is [`UltraCanvasScriptWindow`](../../UltraCanvas/UltraCanvasScriptWindow.md).
**Version:** 1.4.0
**Last Modified:** 2026-12-29

An application describes its objects - their properties and commands, typed -
and runs scripts on them. A script can do what the application offers and
nothing else: there is no way from the language to files, the network or
native code, and to other applications only through
[`application()`](#other-applications).

- Headers: `UltraCanvas/include/UltraScript/`
- Implementation: `UltraCanvas/core/UltraScript/`, part of the shared core
- Test: `Tests/UltraScriptTest.cpp`, `Tests/UltraScriptSyntaxTest.cpp`, `Tests/UltraScriptExchangeTest.cpp`; across applications, `Tests/UltraScriptApplicationsTest.cpp`; in an application, `Tests/ArtCreatorScriptTest.cpp`

| Header | |
|---|---|
| `UltraScriptValue.h` | `UltraScriptValue`, the types, `UltraScriptResult` |
| `UltraScriptParser.h` | text in any of the three syntaxes to `UltraScriptProgram`; which syntax a text is in |
| `UltraScriptWriter.h` | `UltraScriptWriter`: a program as text, in any of the three |
| `UltraScriptObject.h` | `IUltraScriptable`, `UltraScriptClassOf<T>`, `UltraScriptEnvironment`, the dictionary |
| `UltraScriptExecutor.h` | `UltraScriptExecutor`, `UltraScriptLimits` |
| `UltraScriptRecorder.h` | `UltraScriptRecorder`: what a person does, as a script |
| `UltraScriptApplications.h` | `UltraScriptApplications`: `application()` in a script, and what an application gives the scripts of others |
| `UltraScriptInterface.h` | the windows, elements and menus of any application, as objects |
| `UltraScriptExchange.h` | objects of one program in a script of another, as JSON; no transport |
| `UltraCanvasScriptWindow.h` | the Script Editor an application opens, and the list of permissions |
| `UltraCanvasScriptBridge.h` | the transport: UltraMessage, with the permission. Not in the core library |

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

## Three syntaxes

| `UltraScriptSyntax` | |
|---|---|
| `Modern` | reads like JavaScript: [The language](#the-language) |
| `Natural` | English sentences like AppleScript's, each naming its object |
| `Classic` | the same sentences, grouped in `tell` blocks |

All three come to one kind of program and one executor. Natural and Classic
are read by the same reader; they differ in how the writer writes them.

```cpp
#include "UltraScript/UltraScriptExecutor.h"
#include "UltraScript/UltraScriptWriter.h"

using namespace UltraCanvas;

void InAnySyntax(const std::string& script, const UltraScriptEnvironment& names) {
    // Which one it is, its lines tell; for an empty script, the second value.
    const UltraScriptSyntax syntax = UltraScriptParser::SyntaxOf(script, UltraScriptSyntax::Modern);
    UltraScriptExecutor(names).Execute(script, syntax);

    // The same script in another, its comments and blank lines with it.
    const UltraScriptWritten natural = UltraScriptWriter::Translate(script, syntax, UltraScriptSyntax::Natural, names);
    if (!natural.success) ShowLine("Line " + std::to_string(natural.errorLine) + ": " + natural.errorMessage);
    else ShowLine(natural.text);
}
```

A command says how sentences are made of it, right behind its description:

- `c.Command("move", ...).Spoken("by")`: *move sun by 10, 5*. `moveTo` needs
  nothing: *move sun to 0, 0*; nor do `toFront` (*bring sun to front*),
  `convertToPath` (*convert sun to path*) and `moveToLayer` with a `Layer`
  (*move sun to layer "Back"*).
- `c.Command("circle", ...).Making("at")`: *make circle at 100, 100, 50 in
  document*. With a text first: *make text "Hello" at 10, 20*.
- A parameter called `to`, `by`, `at`, `with`, `from`, `about`, `around`,
  `into`, `onto`, `using`, `through` or `for` is written with its name:
  *rotate sun by 45 about point(0, 0)*.

These words are for the writer and the reference (`DictionaryText(syntax)`).
The reader takes any of them, and `move(10, 5) of sun` as well.

In Natural and Classic only the objects a script meets decide what a word
means - `clear selection of document` is `clearSelection()` when the document
has that. So the writer needs the environment the script runs in, and says
with the line when something has no words in the other syntax.

## Other applications

```js
const paint = application("UltraPaint");
paint.window().choose("Image", "Scale Image...");
const dialog = paint.window("Scale Image");
dialog.field("Width").value = 800;
dialog.button("Scale").click();
```

```applescript
tell application "UltraPaint"
    tell window "Scale Image"
        set value of field "Width" to 800
        click button "Scale"
    end tell
end tell
```

**Every application can be controlled** that runs one copy per user
(`ultracanvas_single_instance()` in CMake,
[`UltraCanvasSingleInstance`](../../UltraCanvas/UltraCanvasSingleInstance.md)):
nothing has to be written for it. A script finds in it

| | |
|---|---|
| the application | `name`, `windows`, `window(title)`, `activate()`, `open(path)` |
| a window | `title`, `open`, `elements`, `element(name)`, `button(name)`, `checkbox(name)`, `field(name)`, `dropdown(name)`, `slider(name)`, `showTab(title)`, `choose(menu, entry)`, `entries(menu)`, `activate()`, `close()` |
| an element | `name`, `id`, `kind`, `value`, `on`, `choices`, `enabled`, `visible`, `bounds`, `elements`, `click()` |

- Elements go by the name a screen reader says, which is their text, by the
  label in front of a field, or by their identifier; menu entries by their label or command id. The
  second of each is the same in every language of the application. An icon
  button without a text needs `SetAccessibleName()` - for blind people as
  much as for scripts.
- It is what a person could do: what is hidden, switched off or behind an open
  dialog is refused, and a password can be filled in but not read. Dialogs of
  the operating system - a file dialog - are not reached; `open(path)` opens a
  file instead.
- A click does its work once the script goes on, so a dialog it opens is
  there for the next line.
- `SetScriptable(false)` before `Listen()` keeps scripts out of an
  application.

**It asks first.** The first time, the application to be controlled asks its
user, in a window of its own, whether the other one may. The answer *Yes* is
kept by the message broker for that program file; *No* is not, so the next
script asks again. ArtCreator lists what has been allowed, with a button to
take it back (*Script > Script Permissions*), and so does
`ultramsg permissions`.

### An application that runs scripts

`application()` is added to the environment, and before the script the
applications it names are made ready: started, with the user's leave, and
asked.

```cpp
#include "UltraScript/UltraScriptApplications.h"
#include "UltraScript/UltraScriptExecutor.h"

using namespace UltraCanvas;

void RunWithOthers(const std::string& script) {
    UltraScriptApplications::Prepare(UltraScriptApplications::NamedIn(script),
        [](const std::string& waitingFor) { ShowLine(waitingFor); },
        [script](const std::string& refusal) {                  // on the UI thread; at once when nothing is named
            if (!refusal.empty()) { ShowLine(refusal); return; }
            UltraScriptEnvironment names;                       // ... and the application's own
            UltraScriptApplications others("Lamps");
            others.AddTo(names);
            UltraScriptResult result = UltraScriptExecutor(names).Execute(script);
            others.End(result);                                 // before its own work is kept
            if (!result.success) ShowLine(result.ErrorText());
        });
}
```

`Prepare` finds names written out, `application("X")`; one put together while
the script runs works only when that application is running and has allowed it
before. `End` tells the others whether the script succeeded, and makes it fail
when one of them has gone meanwhile.

### An application with objects of its own

What its scripts find, scripts of others find too, once it says so:

```cpp
#include "UltraScript/UltraScriptApplications.h"

using namespace UltraCanvas;

void ServeOthers() {
    UltraScriptApplications::SetVisitor([](UltraScriptVisit& visit) {
        visit.names->SetGlobal("lamp", UltraScriptValue(std::shared_ptr<IUltraScriptable>(std::make_shared<LampObject>())), "The desk lamp.");
        visit.begin = [] { return std::string(); };             // the first use of it; a reason refuses
        visit.end = [](bool keep) { ShowLine(keep ? "kept" : "taken back"); };
    });
}
```

Its globals become properties of the application, its functions commands, and
what a global called `app` can do is said of the application itself. Between
`begin` and `end` the application does nothing else: its window waits for the
script's next line as for one of its own, so a script is one undo step there
too, and one that fails leaves nothing behind. For that reason its windows
and menus cannot be used in the same script after that - before it, they can.

An application that is a program without a window, or has its own way to ask,
starts `UltraCanvasScriptBridge` itself on its UltraMessage endpoint.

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

The same in Natural:

```applescript
set total to 0
repeat with i from 1 to 10
    set total to total + i
end repeat
on twice(x)
    return x * 2
end twice
set list to {3, 1, 2}
append twice(total) to list
log "sum " & total & ", sorted " & sort(list)
```

- A line is a statement; `¬` at its end goes on in the next. Comments are
  `--`, `#` and `(* ... *)`.
- `item 1 of list` is the first. `every`, `first`, `last`, `items 2 through 4
  of`, `number of ... of` and `character 2 of` are there too.
- `set` and a command go to every object of a list.
- Inside a `tell` a word is looked for in the object told, the innermost
  first, then in the script. `it` is that object, `my x` the script's own `x`.
- What a function sets is its own, unless it says `global x`.
- The language's words are the same in capitals: `If ... Then`. Names are
  not. A name that is such a word is written `|end|`.
- `try`, `considering` and `whose` are not part of it.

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
- Other applications answer `script.*` verbs about objects they have handed
  out, not `ui.*` verbs about paths (specification §17.3 says why). Recording
  across applications, `on message` handlers and schedules are not there.
- Colours are written `#RRGGBB`, or `#RRGGBBAA` when they are not solid.
