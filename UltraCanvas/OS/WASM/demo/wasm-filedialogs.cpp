// OS/WASM/demo/wasm-filedialogs.cpp
// The file dialogs in a browser, for filedialogs.mjs to drive. Two buttons
// go through UltraCanvasFileLoader exactly as an application's Open and
// Save do (OS/WASM/UltraCanvasWASMFileLoader.h):
//
//   Save   SaveFileDialog for a text file (the browser's prompt asks the
//          name), then the file written under the path it answers. The
//          browser downloads it. Console: "filedialogs: saved <path>".
//   Open   OpenFileDialog (the browser's file picker), the picked copy read,
//          then written back with a line added. The browser downloads that
//          write too. Console: "filedialogs: opened <path> <n> bytes".
//
// Cancel in either prints "filedialogs: cancelled <Save|Open>".
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework
#include "UltraCanvasApplication.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasModalDialog.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>

using namespace UltraCanvas;

namespace {

    FileDialogOptions TextFileOptions(UltraCanvasWindowBase* window) {
        FileDialogOptions opts;
        opts.SetDefaultFileName("notes.txt")
            .AddFilter("Text", std::vector<std::string>{ "txt" })
            .SetParentWindow(window);
        return opts;
    }

    bool WriteText(const std::string& path, const std::string& text) {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out << text;
        return static_cast<bool>(out);
    }

} // namespace

int main(int, char* argv[]) {
    // Static, as every page: Run() never returns in the browser.
    static UltraCanvasApplication app;
    if (!app.Initialize(argv[0])) {
        return 1;
    }
    // As the applications built as pages: the browser's own prompt asks the
    // name to save under.
    UltraCanvasDialogManager::SetUseNativeDialogs(true);

    WindowConfig cfg;
    cfg.title = "UltraCanvas file dialogs";
    cfg.width = 400;
    cfg.height = 200;
    auto window = CreateWindow(cfg);
    if (!window) {
        return 1;
    }
    UltraCanvasWindowBase* base = window.get();

    // Save at (20, 20), Open at (20, 100): filedialogs.mjs clicks there.
    auto save = CreateButton("SaveButton", 20, 20, 160, 60, Tr("Save"));
    save->onClick = [base]() {
        UltraCanvasFileLoader::SaveFileDialog(TextFileOptions(base),
            [](DialogResult result, const std::string& path) {
                if (result != DialogResult::OK) {
                    std::cout << "filedialogs: cancelled Save" << std::endl;
                    return;
                }
                if (!WriteText(path, "Written by the file dialogs page.\n")) {
                    std::cout << "filedialogs: could not write " << path << std::endl;
                    return;
                }
                std::cout << "filedialogs: saved " << path << std::endl;
            });
    };
    window->AddChild(save);

    auto open = CreateButton("OpenButton", 20, 100, 160, 60, Tr("Open"));
    open->onClick = [base]() {
        UltraCanvasFileLoader::OpenFileDialog(TextFileOptions(base),
            [](DialogResult result, const std::string& path) {
                if (result != DialogResult::OK) {
                    std::cout << "filedialogs: cancelled Open" << std::endl;
                    return;
                }
                std::ifstream in(path, std::ios::binary);
                const std::string text((std::istreambuf_iterator<char>(in)),
                                       std::istreambuf_iterator<char>());
                std::cout << "filedialogs: opened " << path << " " << text.size() << " bytes" << std::endl;
                // Saved back where it came from: Save on a picked file.
                WriteText(path, text + "Opened and saved again.\n");
            });
    };
    window->AddChild(open);

    window->Show();
    app.Run();
    return 0;
}
