# UltraCanvasScriptWindow

The Script Editor of an application with scripts
([UltraScript](../Modules/UltraScript/README.md)): a script to type, open,
save and run, what it writes with `log()` below it, the reference of
everything it can say in a window beside, and a list that writes the script in
another of the three syntaxes. An error marks its line and puts the caret
there. What is in the editor is kept between starts.

```cpp
#include "UltraCanvasScriptWindow.h"
```

ArtCreator opens it with *Script > Script Editor*.

## Example

The window knows neither the application's objects nor how a script is run:
both are handed to it.

<!-- doc-check: UltraCanvasWindow* window; std::shared_ptr<UltraCanvasScriptWindow> scriptWindow; UltraScriptEnvironment MakeNames(); -->
```cpp
#include "UltraCanvasScriptWindow.h"
#include "UltraCanvasSettingsFolder.h"
#include "UltraScript/UltraScriptExecutor.h"

UltraCanvasScriptWindowOptions options;
options.translate = [](const std::string& script, UltraScriptSyntax from, UltraScriptSyntax to) {
    return UltraScriptWriter::Translate(script, from, to, MakeNames());
};
options.reference = [](UltraScriptSyntax syntax) { return MakeNames().DictionaryText(syntax); };
options.firstScript = "lamp.toggle();\n";
options.draftFile = UltraCanvasSettingsFolder() / "Lamps" / "draft.ultrascript";

scriptWindow = std::make_shared<UltraCanvasScriptWindow>(std::move(options));
scriptWindow->onRun = [](const std::string& script, const auto& log, const auto& progress, const auto& done) {
    const UltraScriptEnvironment names = MakeNames();
    UltraScriptExecutor executor(names);
    executor.onLog = log;
    done(executor.Execute(script, UltraScriptParser::SyntaxOf(script)));
};
scriptWindow->onWindowClosed = [&]() {
    scriptWindow->SaveDraft();
    scriptWindow.reset();
};
scriptWindow->Create();
scriptWindow->SetTransientParent(window);
scriptWindow->CenterOnParent(window);
scriptWindow->Show();
```

## Options

| `UltraCanvasScriptWindowOptions` | |
|---|---|
| `translate(script, from, to)` | The script in another syntax. Without it the list only says which one the script is in. |
| `reference(syntax)` | What *Reference* shows. |
| `firstScript` | What the editor shows the first time, written in Modern: something to press Run on. |
| `draftFile` | The application's own file for what is in the editor. Empty: nothing is kept. |
| `folder` | Where *Open* and *Save As* begin. |
| `syntax`, `onSyntaxChosen(syntax)` | The syntax chosen last, and a new choice for the application's settings. |

## API

| Call | Meaning |
|---|---|
| `onRun(script, log, progress, done)` | Runs the script. `log` takes each line it writes, `progress` what is waited for, `done` the result; all on the UI thread. `done` may come later, from a script that waits for other applications or runs on a thread: its lines then show as they come. After the window is closed the three do nothing. |
| `onStop()` | Asks the script at work to end; its result still comes with `done`. When it is set, *Run* reads *Stop* for as long as a script is at work. |
| `Run()`, `IsRunning()` | What the button and F5 do. |
| `SetScript(script)`, `GetScript()`, `GetOutput()` | The two texts. |
| `OpenFile(path)` | Shows a script file, after asking when the one in the editor has unsaved changes. |
| `ReadScript(path, script, error)` | A script file's text (static). False for one that cannot be read or is no text. |
| `ChooseScript(parent, folder, onChosen)` | Asks for a script file without the editor (static). |
| `ChooseSyntax(syntax)`, `GetSyntax()` | As the list does. A script with an error stays as it is, and the output says why. |
| `TakeRecorded(script)` | A script just recorded, in Modern. |
| `SaveDraft()` | Keeps what is in the editor; `Run` does it as well. |

`UltraCanvasScriptPermissionsWindow` lists which application may control which
with its scripts, with a button to take each back
([Other applications](../Modules/UltraScript/README.md#other-applications)).

## Texts

The texts of both windows are in the standard catalogue
(`media/locale/<lang>/Standard.json`), so every application has them
translated. What UltraScript itself says is English, like its words.
