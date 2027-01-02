# UltraCanvasAppExtension

Features added to an application by source files the application does not
know. It is what another **edition** of an application is made of: the same
sources, plus some of its own kept in another repository.

Two parts:

- `UltraCanvasAppExtensions<Interface>` — the list of features registered for
  one application, filled before `main()` runs;
- `ULTRACANVAS_EXTRA_DIRS` — a CMake variable that builds folders outside this
  repository with it.

A build with neither is unchanged: the lists are empty.

## A feature

The application publishes an interface of its own, every call of which does
nothing by default, and calls the registered features at the place each call
is about:

```cpp
#include "UltraCanvasAppExtension.h"
#include "UltraCanvasMenu.h"

// MyAppExtension.h
class MyAppExtension {
public:
    virtual ~MyAppExtension() = default;
    // The File menu is being built: `items` go above "Quit".
    virtual void ExtendFileMenu(std::vector<MenuItemData>& items) { (void)items; }
};

// where MyApp builds that menu
void AddExtensionItems(UltraCanvasMenu& menu) {
    std::vector<MenuItemData> items;
    for (const auto& extension : UltraCanvasAppExtensions<MyAppExtension>::All())
        extension->ExtendFileMenu(items);
    for (const MenuItemData& item : items) menu.AddItem(item);
}

// BatchExport.cpp, which MyApp does not know
class BatchExport : public MyAppExtension {
    void ExtendFileMenu(std::vector<MenuItemData>& items) override {
        items.push_back(MenuItemData::Action("Export all...", []() { /* ... */ }));
    }
};

static UltraCanvasAppExtensions<MyAppExtension>::Registration<BatchExport> registration;
```

The feature's file must be compiled into the program itself. In a static
library the linker leaves out an object nothing refers to, and the
registration with it.

The feature is made before `main()`: its constructor cannot use the
application, a window or `Tr` yet. One object serves every window of the
program, so what belongs to a window is kept per window.

| Call | Meaning |
|---|---|
| `UltraCanvasAppExtensions<Interface>::All()` | The registered features: a file's in the order it registers them, the files' in the order they are linked. |
| `UltraCanvasAppExtensions<Interface>::Registration<Feature>` | A static object of this type, at namespace scope, registers a `Feature` made with its default constructor. |

## Where the applications can be extended

| Application | Interface | Calls | What the feature works with |
|---|---|---|---|
| UltraPaint | `UltraPaintExtension` | `OnWindowBuilt`: the menu bar | `GetMenuBar`, `GetActiveDocument`, `GetHostWindow` |
| ArtCreator | `ArtCreatorExtension` | `RegisterCommands`, `ExtendDefaultMenus`: commands for the menus, toolbars and shortcuts | `GetActiveDocument`, `GetSelection`, `GetHistory`, `GetHostWindow` |
| UltraOffice | `UltraOfficeExtension` | `ExtendFileMenu` | `GetActiveHost`; the window itself is the dialogs' parent |
| UltraFiler | `UltraFilerExtension` | `ExtendFileMenu`: the context menu of files and folders; `ExtendExtrasMenu`: its Extras, which are there with nothing selected as well; `OnWindowBuilt`; `OnFilerCreated`: each folder display, to hand it a display type (`SetHostView`); `OnViewChosen`: the user chose another display type | the `FilerEntry` list it is given, `VisibleFiler`, `OpenFolders`, `GetHostWindow` |
| ChatCube | `ChatCubeExtension` | `ExtendFeatureMenu` (the + menu), `ExtendMessageMenu` | the ids and the message it is given with the `UltraIM_*` calls, `GetHostWindow` |

Many features need no interface at all, because the framework has a registry
for them: a file format (`UltraCanvasFileLoader`), a messenger network
(UltraIM), an AI provider (UltraAI).

A new call is added to an interface when a feature needs it: with an empty
default, at the one place in the application it is about, and nothing in it
that names the feature.

## Building folders outside this repository

```bash
cmake -S UltraCanvas -B build -DULTRACANVAS_EXTRA_DIRS="/path/to/MyEdition"
```

Each folder's `CMakeLists.txt` is added at the end of this repository's, so it
sees every target and every variable: it can link `${ULTRACANVAS_LIBRARY}`, or
read the sources, include folders, libraries and definitions off a finished
application target and make its own program from them. UltraCanvas stays the
top-level project, which its build files rely on.

A library found in an application's own folder rather than in the top-level
file is known only there. Configure with
`-DCMAKE_FIND_PACKAGE_TARGETS_GLOBAL=ON` when a program is made from such an
application (ChatCube).
