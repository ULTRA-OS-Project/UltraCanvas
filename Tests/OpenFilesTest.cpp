// Tests/OpenFilesTest.cpp
// The files the system hands an application itself - on macOS a file opened
// from Finder or dropped on the icon in the Dock, on a phone one another app
// opens with it (UltraCanvasApplicationBase::DeliverOpenFiles) - in an
// application that listens for later starts (UltraCanvasSingleInstance):
//
//   - they arrive as a later start's files do, in ListenOpen's handler and as
//     the request Listen's handler gets, also those that came before it;
//   - without the instance lock too, as they come from the system;
//   - not in an application with a handler of its own for them;
//   - not after Close(), which leaves them for the next handler.
//
// Headless: the application is never initialized, its posted work is run
// here. The bus and the lock are private (a temporary folder).
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSingleInstance.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

using namespace UltraCanvas;
namespace fs = std::filesystem;
using Paths = std::vector<std::string>;

static int failures = 0;

static void Check(bool good, const char* what) {
    std::printf("  %s  %s\n", good ? "PASS" : "FAIL", what);
    std::fflush(stdout);
    if (!good) ++failures;
}

namespace {
class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
};
const char* const kAppId = "org.ultraos.openfilestest";
const char* const kName = "OpenFilesTest";
} // namespace

int main() {
    std::error_code ec;
    const fs::path root = fs::temp_directory_path() / "ultracanvas-openfiles-test";
    fs::remove_all(root, ec);
    fs::create_directories(root / "run", ec);
    fs::permissions(root / "run", fs::perms::owner_all, ec);
#ifndef _WIN32
    ::setenv("XDG_RUNTIME_DIR", PathToUtf8(root / "run").c_str(), 1);
    ::setenv("XDG_DATA_HOME", PathToUtf8(root / "data").c_str(), 1);
#endif
    // As the system names them: whole paths, UTF-8.
    const std::string first = PathToUtf8(root / PathFromUtf8("Übersicht 1.txt"));
    const std::string second = PathToUtf8(root / PathFromUtf8("bild ö.png"));
    const std::string third = PathToUtf8(root / "c.txt");

    TestApplication app;
    std::printf("ListenOpen\n");
    {
        UltraCanvasSingleInstance instance(kAppId, kName);
        instance.SetScriptable(false);
        instance.Claim(JSONValue::MakeObject(), PathToUtf8(root));
        Paths opened;
        int calls = 0;
        UltraCanvasApplicationBase::DeliverOpenFiles({first, second});
        app.ProcessPostedTasks();
        Check(opened.empty() && !app.HasOpenFilesHandler(), "files that come before it listens wait");
        instance.ListenOpen([&](const Paths& paths) {
            opened = paths;
            ++calls;
        });
        app.ProcessPostedTasks();
        Check(calls == 1 && opened == Paths({first, second}), "and arrive together once it does, whole and in UTF-8");
        UltraCanvasApplicationBase::DeliverOpenFiles({third});
        app.ProcessPostedTasks();
        Check(calls == 2 && opened == Paths({third}), "a file while it runs arrives at once");
        instance.Close();
        UltraCanvasApplicationBase::DeliverOpenFiles({first});
        app.ProcessPostedTasks();
        Check(calls == 2 && !app.HasOpenFilesHandler(), "none after Close");
    }

    std::printf("Listen\n");
    {
        UltraCanvasSingleInstance instance(kAppId, kName);   // no Claim: no lock
        instance.SetScriptable(false);
        Paths asked;
        instance.Listen([&](const JSONValue& request) { asked = UltraCanvasSingleInstance::RequestPaths(request); });
        app.ProcessPostedTasks();
        Check(asked == Paths({first}), "a handler of its own gets them as a request, without the lock too");
        instance.Close();
    }

    std::printf("An application with its own handler\n");
    {
        Paths own, listened;
        app.SetOpenFilesHandler([&](const Paths& paths) { own = paths; });
        UltraCanvasSingleInstance instance(kAppId, kName);
        instance.SetScriptable(false);
        instance.ListenOpen([&](const Paths& paths) { listened = paths; });
        UltraCanvasApplicationBase::DeliverOpenFiles({second});
        app.ProcessPostedTasks();
        Check(own == Paths({second}) && listened.empty(), "keeps getting the files itself");
        instance.Close();
        Check(app.HasOpenFilesHandler(), "also after Close");
        app.SetOpenFilesHandler(nullptr);
    }

    fs::remove_all(root, ec);
    std::printf(failures ? "%d check(s) failed\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}
