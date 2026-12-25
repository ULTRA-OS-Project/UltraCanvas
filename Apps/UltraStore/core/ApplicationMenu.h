// Apps/UltraStore/core/ApplicationMenu.h
// The installed apps in the desktop's application menu, on Linux and the
// BSDs: a freedesktop desktop entry per app in $XDG_DATA_HOME/applications,
// so the app is found, started, pinned and offered under "Open with" like
// any other program. Per app:
//   <root>/apps/<id>/launch            what the entry starts: a script with the
//                                      app's runtime layer (PlanLaunch) on its
//                                      library path, rewritten with an update
//   <root>/apps/<id>/<name>.desktop    the entry as the store last wrote it
//   <root>/apps/<id>/<name>.png|svg    its icon
//   <data home>/applications/<name>.desktop   the entry the desktop reads
// The entry is the one the package brings (share/applications/ beside the
// app's entry point or above it) with the program, the icon and the working
// folder made this machine's; without one it is made from the catalog.
//
// An entry the person changed or deleted is theirs: it differs from the
// store's copy and no update touches it. Another program's entry of the same
// name is neither overwritten nor hidden: the app's is then <id>.desktop.
//
// Only the store's own folder has a menu (<data home>/UltraStore): a store
// under another root (--root, a test's) writes nothing outside it. Windows and
// macOS have none here: Available() is false and nothing is written.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "Catalog.h"
#include "PackageInstaller.h"
#include "UltraStoreTypes.h"

#include <string>
#include <string_view>
#include <vector>

namespace UltraStore {

class ApplicationMenu {
public:
    explicit ApplicationMenu(const std::string& rootUtf8);

    bool Available() const { return !applications_.empty(); }
    // <data home>/applications, UTF-8; "" when not Available().
    const std::string& Folder() const { return applications_; }

    // Writes the app's launcher and entry, or brings them up to date.
    // `installed` is the registry, for the runtime layer; `component` the app
    // in the catalog, or nullptr. The error's message is what could not be
    // written and why. Succeeds without doing anything when not Available().
    Result<void> Put(const InstalledRecord& app, const std::vector<InstalledRecord>& installed,
                     const Component* component) const;

    // The file name of the app's entry ("UltraMail.desktop"), "" when the
    // store never made one.
    std::string EntryName(std::string_view id) const;

    // Takes the entry `name` (EntryName, asked before the app's folder went)
    // out of the menu when it starts this app, the person's changes included.
    void Remove(std::string_view id, const std::string& name) const;

private:
    std::string AppFolder(std::string_view id) const;
    void Refresh() const;

    std::string root_;
    std::string applications_;
};

} // namespace UltraStore
