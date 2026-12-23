// Apps/UltraDesktop/ui/UltraDesktopProgramNumbers.h
// The number a program shows on its taskbar button - its unread messages -
// and which program a number belongs to. Two sources:
//   - what the program puts on its icon for a panel
//     (UltraCanvasLauncherCounts, by desktop entry: "ChatCube.desktop");
//   - the desktop notice it publishes (UltraCanvasDesktopShell::PublishNotice,
//     by the name it published under: "ChatCube", "UltraMail").
// A program is known by its window (class, instance), its desktop entry
// (file, StartupWMClass=, program) or both; each name is compared bare - in
// lower case, without a folder, ".desktop" or ".exe".
// No window system here, so the test (Tests/UltraDesktopAppCategoriesTest)
// runs it without a desktop.
// Version: 0.2.0 - NoticeIsProgramNumber by the notice's kind, not by a list of names
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasDesktopEntry.h"
#include "UltraCanvasDesktopShell.h"

#include <map>
#include <string>
#include <vector>

namespace UltraDesktop {

// A name as it is compared: lower case, without a folder (when `isPath`),
// ".desktop" or ".exe". "/usr/share/applications/ChatCube.desktop" ->
// "chatcube"; "C:\\Programs\\ChatCube.exe" -> "chatcube" on Windows.
std::string BareProgramName(const std::string& raw, bool isPath);

// The names a program goes by, bare, each once: the window's class and
// instance, the entry's StartupWMClass=, its file and its program.
std::vector<std::string> ProgramNames(const UltraCanvas::DesktopWindowInfo* window,
                                      const UltraCanvas::UCDesktopEntry* entry);

// Whether a desktop notice is a program's own number: what its publisher
// says (DesktopNotice::kind). A total of other programs' counts -
// UltraNotifications' unread notifications - is not: those programs show
// their own numbers on their buttons, and the info panel's bell shows it.
bool NoticeIsProgramNumber(const UltraCanvas::DesktopNotice& notice);

// The notices that are programs' numbers, above 0, by the bare name they
// were published under.
std::map<std::string, int> ProgramNotices(const std::vector<UltraCanvas::DesktopNotice>& notices);

// The program's number from both sources, the larger; 0 for none.
// `launcherCounts` is by desktop entry id (UltraCanvasLauncherCounts::Counts),
// `fromWindow` what CountFor said for its window (0 without one).
int ProgramNumber(const std::vector<std::string>& names, const std::map<std::string, int>& launcherCounts,
                  int fromWindow, const std::map<std::string, int>& notices);

} // namespace UltraDesktop
