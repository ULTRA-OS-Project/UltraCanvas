// Apps/UltraFiler/UltraFilerPropertiesDialogs.cpp
// "Extras > Attributes" and "Extras > Access" windows of the filer context
// menu. Attributes is read-only: one detail grid for a single entry, a
// summary plus a scrollable per-item list for a multi selection. Access edits
// permissions: the POSIX Owner / Group / Others x Read / Write / Execute
// matrix (special bits like setuid are preserved), reduced to a single
// "Read-only" switch on Windows, where only the write bits map onto the
// filesystem attribute.
// Version: 1.2.1 - the corners are the theme's
// Version: 1.2.0 - both windows are in the user's language throughout - titles, labels, sizes and
//                  dates; the label column and the check boxes are as wide as their words
// Version: 1.1.1 - the buttons name every state's colour: a disabled one is not a light grey block in dark
// Version: 1.1.0 - the colours are the theme's (UltraFilerLook.h)
// Version: 1.0.3 - the texts the wrapping tool 1.1.0 finds (the page kit's buttons, dropdown items, dialog buttons, tree nodes) go through Tr
// Version: 1.0.2 - the interface strings go through Tr (UltraLocalisation)
// Version: 1.0.1 - Read-only works on a name outside the Windows code page
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

#include "UltraFilerPropertiesDialogs.h"
#include "UltraFilerLook.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasFileLock.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasShellLink.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace UltraCanvas {

namespace {

    constexpr float kFontSize = 9.0f;   // matches the main window's UI font

    // The one open window of each kind. Reopening replaces it: the content
    // describes one specific selection.
    std::shared_ptr<UltraCanvasWindow> g_attributesWindow;
    std::shared_ptr<UltraCanvasWindow> g_accessWindow;
    // Keeps the Access page's checkboxes (and the Apply capture) alive.
    struct AccessState;
    std::shared_ptr<AccessState> g_accessState;

    std::string FormatTime(std::time_t t) {
        return t == 0 ? std::string("-") : UltraLocalisation::FormatDateTime(t);
    }

    std::shared_ptr<UltraCanvasLabel> MakeLabel(const std::string& id,
                                                const std::string& text,
                                                float fontSize = kFontSize) {
        auto l = std::make_shared<UltraCanvasLabel>(id, 0, 0, 0, 20);
        l->SetText(text);
        l->SetFontSize(fontSize);
        l->SetTextColor(Look().ink);
        l->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        l->size.width  = CSSLayout::Dimension::Auto();
        l->size.height = CSSLayout::Dimension::Auto();
        return l;
    }

    std::shared_ptr<UltraCanvasButton> MakeButton(const std::string& id,
                                                  const std::string& label,
                                                  int width,
                                                  std::function<void()> onClick) {
        auto b = std::make_shared<UltraCanvasButton>(id, 0, 0, width, 28, label);
        b->SetFontSize(kFontSize);
        b->SetColors(Look().button, Look().hover, Look().pressed, Look().panel);
        b->SetTextColors(Look().ink, Look().ink, Look().ink, Look().inkFaint);
        b->SetBorder(1.0f, Look().border);
        // As wide as its caption in the user's language, never narrower than
        // `width`.
        b->size.width = CSSLayout::Dimension::Auto();
        CSSLayout::BoxConstraints limits =
                b->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.minWidth = CSSLayout::Dimension::Px(static_cast<float>(width));
        b->boxConstraints = limits;
        if (onClick) b->SetOnClick(std::move(onClick));
        b->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        return b;
    }

    // "Label:   value" row of the detail grid, whose label column is as wide
    // as the longest label in the user's language.
    void AddDetailRow(const std::shared_ptr<UltraCanvasContainer>& grid,
                      const std::string& id,
                      const std::string& label,
                      const std::string& value) {
        auto name = MakeLabel(id + "-l", label);
        name->SetTextColor(Look().inkMuted);
        name->SetAlignment(TextAlignment::Right, VerticalAlignment::Middle);
        name->size.height = CSSLayout::Dimension::Px(20);

        auto val = MakeLabel(id + "-v", value);
        val->SetAlignment(TextAlignment::Left, VerticalAlignment::Middle);
        val->size.height = CSSLayout::Dimension::Px(20);
        // A long path is cut off at the window's edge, not a reason to widen
        // the column.
        CSSLayout::BoxConstraints limits =
                val->boxConstraints.value_or(CSSLayout::BoxConstraints{});
        limits.minWidth = CSSLayout::Dimension::Px(0);
        val->boxConstraints = limits;
        AddFormRow(grid, name, val);
    }

    // The attribute flags, spelled out ("D" alone says little in a dialog).
    std::string DescribeFlags(const FilerEntry& e) {
        std::string flags;
        auto add = [&flags](const std::string& f) {
            if (!flags.empty()) flags += ", ";
            flags += f;
        };
        if (e.isDirectory) add(Tr("Directory"));
        if (e.isSymlink)   add(Tr("Symbolic link"));
        if (e.isReadOnly)  add(Tr("Read-only"));
        if (e.isHidden)    add(Tr("Hidden"));
        if (e.isArchive)   add(TrC("file attribute", "Archive"));
        return flags.empty() ? "-" : flags;
    }

    std::string DescribeSize(const FilerEntry& e) {
        if (e.isDirectory) return "-";
        std::string s = UltraLocalisation::FormatFileSize(e.size);
        if (e.size >= 1024)
            s += " (" + TrN("{n} byte", "{n} bytes", static_cast<long long>(e.size)) + ")";
        return s;
    }

    std::shared_ptr<UltraCanvasWindow> MakeDialogWindow(
            UltraCanvasWindowBase* parent, const std::string& title,
            int width, int height) {
        WindowConfig wc;
        wc.title = title;
        wc.width = width;
        wc.height = height;
        wc.resizable = true;
        wc.type = WindowType::Dialog;
        wc.parentWindow = parent;
        auto window = CreateWindow(wc);
        if (!window || !window->IsCreated()) return nullptr;

        window->layout.SetFlexColumn()
                      .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        window->SetBackgroundColor(Look().ground);
        // Escape closes, matching the framework's dialog convention.
        window->SetEventCallback([](const UCEvent& event) {
            if (event.type == UCEventType::KeyUp &&
                event.virtualKey == UCKeys::Escape) {
                if (auto tw = event.targetWindow.lock())
                    static_cast<UltraCanvasWindow*>(tw.get())->Close();
                return true;
            }
            return false;
        });
        return window;
    }

    // Content area (grows) + bottom bar with a Close button.
    std::shared_ptr<UltraCanvasContainer> AddDialogFrame(
            const std::shared_ptr<UltraCanvasWindow>& window,
            const std::string& idPrefix) {
        auto content = std::make_shared<UltraCanvasContainer>(idPrefix + "-content");
        content->layout.SetFlexColumn().SetFlexGap(6)
                       .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        content->SetPadding(14, 16, 10, 16);
        content->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                           .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        window->AddChild(content);

        auto bottom = std::make_shared<UltraCanvasContainer>(idPrefix + "-bottom");
        bottom->layout.SetFlexRow().SetFlexGap(8)
                      .SetFlexJustifyContent(CSSLayout::JustifyContent::FlexEnd)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Center);
        bottom->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                          .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
        bottom->SetPadding(8, 12, 8, 12);
        bottom->SetBorderTop(1, Look().line);
        UltraCanvasWindow* raw = window.get();
        bottom->AddChild(MakeButton(idPrefix + "-close", Tr("Close"), 90,
                [raw]() { raw->Close(); }));
        window->AddChild(bottom);

        return content;
    }

    // ===== ACCESS (permissions) =====

    struct AccessState {
        std::vector<FilerEntry> entries;
        std::function<void()> onApplied;
        std::shared_ptr<UltraCanvasLabel> status;
#ifdef _WIN32
        std::shared_ptr<UltraCanvasCheckbox> readOnlyBox;
#else
        // [owner, group, others] x [read, write, execute]
        std::shared_ptr<UltraCanvasCheckbox> boxes[3][3];
#endif
    };

#ifndef _WIN32
    constexpr fs::perms kPermMatrix[3][3] = {
        {fs::perms::owner_read,  fs::perms::owner_write,  fs::perms::owner_exec},
        {fs::perms::group_read,  fs::perms::group_write,  fs::perms::group_exec},
        {fs::perms::others_read, fs::perms::others_write, fs::perms::others_exec},
    };
    // Whose permission a row is.
    std::string PermissionRowLabel(int row) {
        switch (row) {
            case 0:  return TrC("file permissions", "Owner");
            case 1:  return TrC("file permissions", "Group");
            default: return TrC("file permissions", "Others");
        }
    }

    // What a column permits.
    std::string PermissionColumnLabel(int column) {
        switch (column) {
            case 0:  return TrC("file permissions", "Read");
            case 1:  return TrC("file permissions", "Write");
            default: return TrC("file permissions", "Execute");
        }
    }
#endif

    void ApplyAccess(AccessState* st) {
        size_t applied = 0;
        std::string firstError;
        for (const FilerEntry& e : st->entries) {
            std::error_code ec;
            // The entry's path is UTF-8. Handed over as a plain string,
            // Windows read it in the ANSI code page, and a Thai, CJK or emoji
            // name failed with "no such file".
            const fs::path path = PathFromUtf8(e.path);
#ifdef _WIN32
            // Windows maps the write bits onto FILE_ATTRIBUTE_READONLY.
            if (st->readOnlyBox && st->readOnlyBox->IsChecked())
                fs::permissions(path, fs::perms::owner_write | fs::perms::group_write |
                                      fs::perms::others_write,
                                fs::perm_options::remove, ec);
            else
                fs::permissions(path, fs::perms::owner_write,
                                fs::perm_options::add, ec);
#else
            const fs::perms current = fs::status(path, ec).permissions();
            if (!ec) {
                fs::perms rwx = fs::perms::none;
                for (int r = 0; r < 3; ++r)
                    for (int c = 0; c < 3; ++c)
                        if (st->boxes[r][c] && st->boxes[r][c]->IsChecked())
                            rwx |= kPermMatrix[r][c];
                // Keep the special bits (setuid / setgid / sticky) untouched.
                constexpr fs::perms kAllRwx =
                        fs::perms::owner_all | fs::perms::group_all | fs::perms::others_all;
                fs::permissions(path, (current & ~kAllRwx) | rwx,
                                fs::perm_options::replace, ec);
            }
#endif
            if (ec) {
                if (firstError.empty())
                    firstError = e.name + ": " + ec.message();
            } else {
                ++applied;
            }
        }

        if (st->status) {
            std::string text = TrN("Applied to {n} item.", "Applied to {n} items.", applied);
            if (!firstError.empty()) text = TrF("Error: {0}", firstError);
            st->status->SetText(text);
            st->status->RequestRedraw();
        }
        if (applied > 0 && st->onApplied) st->onApplied();
    }

} // namespace

// ===== ATTRIBUTES =====

void UltraFilerPropertiesDialogs::ShowAttributes(
        UltraCanvasWindowBase* parent, const std::vector<FilerEntry>& entries) {
    if (entries.empty()) return;
    if (g_attributesWindow) {
        g_attributesWindow->Close();   // stale content: an older selection
        g_attributesWindow.reset();
    }

    const bool single = entries.size() == 1;
    // A shortcut has up to five more rows to show (what it starts, and how).
    const bool shortcut = single && entries.front().isShortcut;
    // Whether another program is holding the file, and which - the answer to
    // a copy or a rename that fails with "the file is open in another
    // program". Asked here rather than carried on the entry: naming the
    // holder is expensive (a Restart Manager session on Windows), which is
    // affordable for the one file a dialog is open on and not for a listing.
    // The file display marks the state; this dialog says who. Probed before
    // the window so its one extra row is part of the height.
    FileLockInfo lock;
    if (single && !entries.front().isDirectory && FileLockProbeAvailable())
        lock = ProbeFileLock(entries.front().path, true);
    const int height = single ? ((shortcut ? 400 : 280) + (lock.InUse() ? 26 : 0))
                              : 380;
    auto window = MakeDialogWindow(parent, Tr("Attributes") + " - UltraFiler", 460, height);
    if (!window) return;
    auto content = AddDialogFrame(window, "ufl-attr");

    auto details = CreateFormGrid("ufl-attr-details", 6.0f, 8.0f);
    content->AddChild(details);
    if (single) {
        const FilerEntry& e = entries.front();
        AddDetailRow(details, "ufl-attr-name", Tr("Name:"), e.name);
        AddDetailRow(details, "ufl-attr-type", Tr("Type:"), e.typeName);
        AddDetailRow(details, "ufl-attr-loc", Tr("Location:"),
                PathToUtf8(PathFromUtf8(e.path).parent_path()));
        AddDetailRow(details, "ufl-attr-size", Tr("Size:"), DescribeSize(e));
        if (e.compressedSize > 0) {
            AddDetailRow(details, "ufl-attr-csize", Tr("Compressed:"),
                    UltraLocalisation::FormatFileSize(e.compressedSize));
        }
        AddDetailRow(details, "ufl-attr-created", Tr("Created:"),
                FormatTime(e.createdTime));
        AddDetailRow(details, "ufl-attr-modified", Tr("Modified:"),
                FormatTime(e.modifiedTime));
        AddDetailRow(details, "ufl-attr-flags", Tr("Attributes:"),
                DescribeFlags(e));
        if (!e.info.empty() && !e.isShortcut)
            AddDetailRow(details, "ufl-attr-info", Tr("Info:"), e.info);
        if (lock.InUse()) {
            AddDetailRow(details, "ufl-attr-inuse", Tr("In use:"),
                    FileLockText(lock));
        }
        // A shortcut: what it starts, and how. Read here rather than carried
        // on the entry — the file display only needs the target, and this is
        // the one place the rest of the link is shown.
        UCShellLink link;
        if (e.isShortcut && ReadShellLink(e.path, link)) {
            if (!link.targetPath.empty())
                AddDetailRow(details, "ufl-attr-target", Tr("Target:"),
                        link.targetPath);
            if (!link.arguments.empty())
                AddDetailRow(details, "ufl-attr-args", Tr("Arguments:"),
                        link.arguments);
            if (!link.workingDirectory.empty())
                AddDetailRow(details, "ufl-attr-workdir", Tr("Start in:"),
                        link.workingDirectory);
            if (!link.description.empty())
                AddDetailRow(details, "ufl-attr-comment", Tr("Comment:"),
                        link.description);
            // Where the target is on THIS machine, when that is not simply
            // the Windows path above — the answer that says whether the
            // shortcut still works here.
            AddDetailRow(details, "ufl-attr-resolved", Tr("Points to:"),
                    link.hostTargetPath.empty()
                            ? Tr("not found on this system")
                            : link.hostTargetPath);
        }
    } else {
        size_t files = 0, folders = 0;
        uint64_t bytes = 0;
        for (const FilerEntry& e : entries) {
            if (e.isDirectory) ++folders;
            else { ++files; bytes += e.size; }
        }
        const std::string counts =
                TrN("{n} item", "{n} items", static_cast<long long>(entries.size())) + " (" +
                TrN("{n} file", "{n} files", static_cast<long long>(files)) + ", " +
                TrN("{n} folder", "{n} folders", static_cast<long long>(folders)) + ")";
        AddDetailRow(details, "ufl-attr-items", Tr("Selection:"), counts);
        AddDetailRow(details, "ufl-attr-size", Tr("Total size:"),
                TrF("{0} (files only)", UltraLocalisation::FormatFileSize(bytes)));

        // The per-item list scrolls; the detail rows above stay put.
        auto list = std::make_shared<UltraCanvasContainer>("ufl-attr-list");
        list->layout.SetFlexColumn().SetFlexGap(2)
                    .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        list->SetPadding(4, 6, 4, 6);
        list->SetBackgroundColor(Look().panel);
        list->layoutItem.SetFlexGrow(1).SetFlexShrink(1)
                        .SetAlignSelf(CSSLayout::AlignSelf::Stretch);

        constexpr size_t kMaxListed = 500;
        for (size_t i = 0; i < entries.size() && i < kMaxListed; ++i) {
            const FilerEntry& e = entries[i];
            std::string line = e.name + "  -  " + e.typeName;
            if (!e.isDirectory) line += ", " + UltraLocalisation::FormatFileSize(e.size);
            if (!e.attributes.empty()) line += "  [" + e.attributes + "]";
            auto item = MakeLabel("ufl-attr-item-" + std::to_string(i), line);
            item->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
            item->size.height = CSSLayout::Dimension::Px(18);
            list->AddChild(item);
        }
        if (entries.size() > kMaxListed) {
            list->AddChild(MakeLabel("ufl-attr-item-more", "... " +
                    TrN("and {n} more", "and {n} more",
                        static_cast<long long>(entries.size() - kMaxListed))));
        }
        content->AddChild(list);
    }

    window->onWindowClosed = []() { g_attributesWindow.reset(); };
    g_attributesWindow = window;
    window->Show();
}

// ===== ACCESS =====

void UltraFilerPropertiesDialogs::ShowAccess(
        UltraCanvasWindowBase* parent, const std::vector<FilerEntry>& entries,
        std::function<void()> onApplied) {
    if (entries.empty()) return;
    if (g_accessWindow) {
        g_accessWindow->Close();
        g_accessWindow.reset();
        g_accessState.reset();
    }

#ifdef _WIN32
    const int height = 200;
#else
    const int height = 260;
#endif
    auto window = MakeDialogWindow(parent, Tr("Access") + " - UltraFiler", 440, height);
    if (!window) return;
    auto content = AddDialogFrame(window, "ufl-acc");

    auto state = std::make_shared<AccessState>();
    state->entries = entries;
    state->onApplied = std::move(onApplied);

    const FilerEntry& first = entries.front();
    const std::string caption = entries.size() == 1
            ? TrF("Permissions of \"{0}\":", first.name)
            : LocalisationDetail::Substitute(
                      TrN("Permissions of {n} item (shown: \"{0}\"):",
                          "Permissions of {n} items (shown: \"{0}\"):",
                          static_cast<long long>(entries.size())), {first.name});
    content->AddChild(MakeLabel("ufl-acc-caption", caption));

#ifdef _WIN32
    state->readOnlyBox = UltraCanvasCheckbox::CreateCheckbox(
            "ufl-acc-readonly", -1, -1, 200, 22, Tr("Read-only"), first.isReadOnly);
    state->readOnlyBox->SetFontSize(kFontSize);
    state->readOnlyBox->size.width  = CSSLayout::Dimension::Px(200);
    state->readOnlyBox->size.height = CSSLayout::Dimension::Px(22);
    state->readOnlyBox->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    content->AddChild(state->readOnlyBox);
#else
    std::error_code ec;
    const fs::perms current = fs::status(PathFromUtf8(first.path), ec).permissions();

    // One column for whose permission it is and one per permission, each as
    // wide as its longest caption in the user's language.
    auto matrix = std::make_shared<UltraCanvasContainer>("ufl-acc-matrix", 0, 0, 0, 0);
    matrix->layout.SetGrid();
    matrix->layout.SetGridColumns(std::vector<CSSLayout::GridTrackSize>(4));
    matrix->layout.SetGridGap(4.0f, 16.0f);
    matrix->layout.SetGridAlignItems(CSSLayout::AlignItems::Center);
    matrix->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                      .SetAlignSelf(CSSLayout::AlignSelf::Start);
    DisableScrollbars(matrix);
    for (int r = 0; r < 3; ++r) {
        auto name = MakeLabel("ufl-acc-lbl-" + std::to_string(r), PermissionRowLabel(r));
        name->SetTextColor(Look().inkMuted);
        matrix->AddChild(name);

        for (int c = 0; c < 3; ++c) {
            const bool checked =
                    !ec && (current & kPermMatrix[r][c]) != fs::perms::none;
            auto box = UltraCanvasCheckbox::CreateCheckbox(
                    "ufl-acc-" + std::to_string(r) + std::to_string(c),
                    -1, -1, -1, 22, PermissionColumnLabel(c), checked);
            box->SetFontSize(kFontSize);
            box->size.width  = CSSLayout::Dimension::Auto();
            box->size.height = CSSLayout::Dimension::Px(22);
            state->boxes[r][c] = box;
            matrix->AddChild(box);
        }
    }
    content->AddChild(matrix);
#endif

    auto buttonRow = std::make_shared<UltraCanvasContainer>("ufl-acc-buttons");
    buttonRow->layout.SetFlexRow().SetFlexGap(8)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    buttonRow->layoutItem.SetFlexGrow(0).SetFlexShrink(0)
                         .SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    buttonRow->size.height = CSSLayout::Dimension::Px(34);
    AccessState* raw = state.get();
    buttonRow->AddChild(MakeButton("ufl-acc-apply", Tr("Apply"), 90,
            [raw]() { ApplyAccess(raw); }));
    content->AddChild(buttonRow);

    state->status = MakeLabel("ufl-acc-status", "");
    state->status->SetTextColor(Look().inkMuted);
    content->AddChild(state->status);

    window->onWindowClosed = []() {
        g_accessWindow.reset();
        g_accessState.reset();
    };
    g_accessState = state;
    g_accessWindow = window;
    window->Show();
}

} // namespace UltraCanvas
