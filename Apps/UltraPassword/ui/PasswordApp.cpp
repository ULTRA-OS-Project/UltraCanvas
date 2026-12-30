// Apps/UltraPassword/ui/PasswordApp.cpp
// Version: 0.5.0 - every text goes through Tr, whole sentences where they were put together from pieces
//                  the toolbar breaks into a second line where the language needs it
// Version: 0.4.0 - the open window follows a change of the look (its texts stayed on the earlier look's colours,
//                  unreadable after the Theme button); the selected row's text reads on its colour
// Version: 0.3.0 - a Theme button in the toolbar: System, Light or Dark for UltraPassword alone
// Version: 0.2.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (Theme.h)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "PasswordApp.h"

#include "CreateVaultWizard.h"
#include "EntryCard.h"
#include "EntryDialog.h"
#include "ExportDialog.h"
#include "Theme.h"
#include "core/CsvExchange.h"

#include "UltraCanvasAlert.h"
#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSplitPane.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cctype>
#include <cstdlib>
#include <filesystem>

#ifndef ULTRAPASSWORD_VERSION
#error "ULTRAPASSWORD_VERSION must come from Docs/UltraPassword/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;

namespace UltraPassword {

namespace {

constexpr const char* kGroupPrefix = "g:";
constexpr const char* kEntryPrefix = "e:";

std::string GroupNode(const std::string& groupId) { return kGroupPrefix + groupId; }
std::string EntryNode(const std::string& entryId) { return kEntryPrefix + entryId; }

bool StartsWith(const std::string& s, const char* prefix) {
    return s.rfind(prefix, 0) == 0;
}

std::string Icon(const char* name) {
    return NormalizePath(GetResourcesDir() + "media/icons/" + name);
}

std::string FileNameOf(const std::string& path) {
    return PathToUtf8(PathFromUtf8(path).filename());
}

std::string StemOf(const std::string& path) {
    return PathToUtf8(PathFromUtf8(path).stem());
}

// Where save and open dialogs start: the user's home folder, in UTF-8 like
// every path the dialogs take (on Windows a narrow getenv would answer in
// the ANSI code page).
std::string HomeDirectory() {
    if (std::string home = GetEnvUtf8("HOME"); !home.empty()) return home;
    return GetEnvUtf8("USERPROFILE");
}

std::string PasswordCount(size_t n) {
    return TrN("{n} password", "{n} passwords", static_cast<long long>(n));
}

std::string GroupCount(size_t n) {
    return TrN("{n} group", "{n} groups", static_cast<long long>(n));
}

std::string WaitMessage(uint32_t seconds) {
    return TrN("Too many wrong passwords. Try again in {n} second.",
               "Too many wrong passwords. Try again in {n} seconds.", static_cast<long long>(seconds));
}

std::string ImportedMessage(size_t passwords, const std::string& group) {
    return TrF(TrN("Imported {n} password into \"{0}\".", "Imported {n} passwords into \"{0}\".",
                   static_cast<long long>(passwords)), group);
}

// "Export failed." and, on its own line, why.
std::string Because(const std::string& what, const std::string& why) { return what + "\n" + why; }

UltraCryptSecureBuffer AdoptPassword(const std::string& typed) {
    std::string copy = typed;
    return UltraCryptSecureBuffer::AdoptString(copy);
}

} // namespace

PasswordApp::PasswordApp(UltraCanvasApplication& app, const std::string& vaultPath)
    : app_(app), vaultPath_(vaultPath) {}

PasswordApp::~PasswordApp() {
    if (tickRunning_) app_.StopTimer(tickTimer_);
    ClearClipboardIfOurs();
    vault_.Clear();
    file_.Close();
}

// ===========================================================================
// Views
// ===========================================================================
bool PasswordApp::Create() {
    WindowConfig config;
    config.title  = "UltraPassword " ULTRAPASSWORD_VERSION;
    config.width  = kWindowWidth;
    config.height = kWindowHeight;
    config.minWidth = 640;
    config.backgroundColor = Theme::PageBackground();
    window_ = CreateWindow(config);
    if (!window_) return false;
    Theme::SetFill(window_, Theme::PageBackground);

    auto start = startPage_.Build();
    startPage_.onCreate    = [this]() { BeginCreateVault(); };
    startPage_.onOpenOther = [this]() { OpenOtherVault(); };
    startPage_.onUnlock    = [this](const std::string& pw) { Unlock(pw); };
    window_->AddChild(start);

    vaultView_ = BuildVaultView();
    window_->AddChild(vaultView_);

    ResizeViews(static_cast<float>(config.width), static_cast<float>(config.height));
    window_->onWindowResize = [this](int w, int h) {
        ResizeViews(static_cast<float>(w), static_cast<float>(h));
    };

    window_->onWindowClosing = [this]() {
        if (tickRunning_) { app_.StopTimer(tickTimer_); tickRunning_ = false; }
        ClearClipboardIfOurs();
        vault_.Clear();
        file_.Close();
        app_.RequestExit();
        return true;
    };

    // Idle means no input to this window. The filter only takes the time.
    window_->InstallEventFilter(
        "upw-activity",
        [this](const UCEvent&) { NoteActivity(); return false; },
        {UCEventType::MouseDown, UCEventType::MouseUp, UCEventType::MouseMove,
         UCEventType::MouseWheel, UCEventType::KeyDown, UCEventType::KeyUp});

    // Minimising means the user has looked away. The lock itself runs on the
    // next tick, so it is not done from inside the window manager's callback.
    window_->onWindowMinimize = [this]() { if (unlocked_) lockPending_ = true; };

    if (VaultFile::Exists(vaultPath_)) {
        ShowStartPage(StartPage::Mode::Unlock);
    } else {
        ShowStartPage(StartPage::Mode::Create);
    }

    NoteActivity();
    tickTimer_ = app_.StartTimer(1000, true, [this](TimerId) { Tick(); });
    tickRunning_ = true;
    return true;
}

void PasswordApp::Show() {
    if (!window_) return;
    window_->Show();
    startPage_.FocusPassword();
}

void PasswordApp::ResizeViews(float width, float height) {
    startPage_.Resize(width, height);
    if (vaultView_) vaultView_->SetElementSize(Size2Df(width, height));
}

std::shared_ptr<UltraCanvasContainer> PasswordApp::BuildToolbar() {
    // As tall as its buttons: where the language's are too wide for one line,
    // the last ones go into a second (Lock was outside the window in Greek).
    auto bar = CreateContainer("upwToolbar", 0, 0, 0, 0);
    bar->size.height = CSSLayout::Dimension::Auto();
    Theme::SetFill(bar, Theme::CardBackground);
    bar->SetPadding(8, Theme::kPagePadding);
    bar->layout.SetFlexRow()
               .SetFlexWrap(CSSLayout::FlexWrap::Wrap)
               .SetFlexGap(Theme::kInnerGap)
               .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    bar->layoutItem.SetFlexShrink(0);

    auto add = Theme::MakeButton("upwAddEntry", Tr("New password"), 110, /*primary=*/true);
    add->onClick = [this]() { AddEntry(); };
    bar->AddChild(add);

    auto addGroup = Theme::MakeButton("upwAddGroup", Tr("New group"), 90);
    addGroup->SetTooltip(Tr("Add a group inside the selected one"));
    addGroup->onClick = [this]() { AddGroup(); };
    bar->AddChild(addGroup);

    auto rename = Theme::MakeButton("upwRenameGroup", Tr("Rename"), 70);
    rename->SetTooltip(Tr("Rename the selected group (or the vault, at the top)"));
    rename->onClick = [this]() { RenameGroup(); };
    bar->AddChild(rename);

    auto delGroup = Theme::MakeButton("upwDeleteGroup", Tr("Delete group"), 90);
    delGroup->onClick = [this]() { DeleteGroup(); };
    bar->AddChild(delGroup);

    searchInput_ = CreateTextInput("upwSearch", 0, 0, 200, Theme::kControlHeight);
    searchInput_->SetPlaceholder(Tr("Search title, website, user name"));
    Theme::StyleInput(searchInput_);
    searchInput_->onTextChanged = [this](const std::string& text) { SetSearch(text); };
    searchInput_->layoutItem.SetFlexShrink(1);
    CSSLayout::BoxConstraints searchLimits;
    searchLimits.minWidth = CSSLayout::Dimension::Px(160);
    searchInput_->boxConstraints = searchLimits;
    bar->AddChild(searchInput_);

    bar->AddStretchSpacer(1);

    auto import = Theme::MakeButton("upwImport", Tr("Import…"), 70);
    import->SetTooltip(Tr("Add passwords from a vault file or a CSV export"));
    import->onClick = [this]() { Import(); };
    bar->AddChild(import);

    auto exportBtn = Theme::MakeButton("upwExport", Tr("Export…"), 70);
    exportBtn->onClick = [this]() { Export(); };
    bar->AddChild(exportBtn);

    auto master = Theme::MakeButton("upwMaster", Tr("Master password…"), 120);
    master->onClick = [this]() { ChangeMasterPassword(); };
    bar->AddChild(master);

    // No settings window here: the program's own look - System, Light or
    // Dark, whatever the desktop shows - is behind this button.
    auto look = Theme::MakeButton("upwTheme", AppLookCaption(), 60);
    look->SetTooltip(AppLookNote());
    look->onClick = [this]() { ShowAppLookDialog(window_.get()); };
    bar->AddChild(look);

    auto lock = Theme::MakeButton("upwLock", Tr("Lock"), 60);
    lock->onClick = [this]() { Lock(Tr("Locked.")); };
    bar->AddChild(lock);
    return bar;
}

std::shared_ptr<UltraCanvasContainer> PasswordApp::BuildVaultView() {
    auto view = CreateContainer("upwVaultView", 0, 0, 0, 0);
    Theme::SetFill(view, Theme::PageBackground);
    view->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    view->AddChild(BuildToolbar());

    auto split = std::make_shared<UltraCanvasSplitPane>("upwSplit", SplitOrientation::Horizontal);
    split->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    UltraCanvasThemeFollow::Style(split, "style", [](UltraCanvasSplitPane& s, const UltraCanvasTheme&) {
        SplitPaneStyle splitStyle;
        splitStyle.splitterThickness = 6;
        splitStyle.splitterHitMargin = 3;
        splitStyle.splitterColor     = Theme::Divider();
        s.SetSplitPaneStyle(splitStyle);
    });

    // ----- left: the group tree -----
    auto treePane = split->AddPane(1.0);
    split->SetPaneFixedSize(0, kTreeWidth);
    split->SetPaneMinSize(0, 180);
    treePane->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    Theme::SetFill(treePane, Theme::Sidebar);

    tree_ = std::make_shared<UltraCanvasTreeView>("upwTree");
    tree_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    tree_->SetRowHeight(24);
    tree_->SetFontSize(Theme::SizeBody());
    tree_->SetSelectionMode(TreeSelectionMode::Single);
    UltraCanvasThemeFollow::Style(tree_, "rows", [](UltraCanvasTreeView& t, const UltraCanvasTheme&) {
        t.SetSelectionColor(Theme::RowSelected());
        t.SetSelectionTextColor(Theme::TextPrimary());
        t.SetHoverColor(Theme::RowHover());
        t.RequestRedraw();
    });
    tree_->SetShowFirstChildOnExpand(false);
    tree_->onNodeSelected  = [this](TreeNode* node) { OnTreeSelection(node); };
    tree_->onNodeExpanded  = [this](TreeNode* node) { if (node) expandedNodes_.insert(node->data.nodeId); };
    tree_->onNodeCollapsed = [this](TreeNode* node) { if (node) expandedNodes_.erase(node->data.nodeId); };
    treePane->AddChild(tree_);

    // ----- right: heading + cards -----
    auto cardsSide = split->AddPane(3.0);
    split->SetPaneMinSize(1, 360);
    cardsSide->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    cardsSide->SetPadding(Theme::kPagePadding);

    paneTitle_ = Theme::MakeLine("upwPaneTitle", "", 24, Theme::SizeTitle(), Theme::TextPrimary,
                                 FontWeight::Bold);
    paneTitle_->layoutItem.SetFlexShrink(0);
    cardsSide->AddChild(paneTitle_);
    paneSummary_ = Theme::MakeLine("upwPaneSummary", "", 20, Theme::SizeBody(), Theme::TextSecondary);
    paneSummary_->layoutItem.SetFlexShrink(0);
    cardsSide->AddChild(paneSummary_);

    cardsPane_ = CreateScrollableContainer("upwCards", 0, 0, 0, 0);
    cardsPane_->layout.SetFlexColumn()
                      .SetFlexGap(Theme::kGap)
                      .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    cardsPane_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    // Room on the right for the vertical scrollbar, so a card never runs
    // under it and the pane never needs a horizontal one.
    cardsPane_->SetPadding(4, 16, 4, 2);
    cardsPane_->SetShowHorizontalScrollbar(false);
    cardsSide->AddChild(cardsPane_);

    view->AddChild(split);

    // ----- status line -----
    statusLabel_ = Theme::MakeLine("upwStatus", "", 22, Theme::SizeSmall(), Theme::TextMuted);
    statusLabel_->SetPadding(0, Theme::kPagePadding);
    statusLabel_->layoutItem.SetFlexShrink(0);
    view->AddChild(statusLabel_);

    view->SetVisible(false);
    return view;
}

void PasswordApp::ShowStartPage(StartPage::Mode mode, const std::string& detail) {
    if (vaultView_) vaultView_->SetVisible(false);
    if (auto page = startPage_.Container()) page->SetVisible(true);
    std::string text = detail;
    if (mode == StartPage::Mode::Unlock) {
        const std::string where = TrF("Vault: {0}.", FileNameOf(vaultPath_));
        text = detail.empty() ? Tr("Enter your master password to unlock the vault.") + " " + where
                              : detail + " " + where;
    }
    startPage_.SetMode(mode, text);
    startPage_.FocusPassword();
}

void PasswordApp::ShowVaultView() {
    if (auto page = startPage_.Container()) page->SetVisible(false);
    if (vaultView_) vaultView_->SetVisible(true);
    selectedGroup_ = kRootGroupId;
    selectedEntry_.clear();
    searchText_.clear();
    if (searchInput_) searchInput_->SetText("");
    expandedNodes_ = {GroupNode(kRootGroupId)};
    RebuildTree();
    RebuildCards();
    SetStatus(Tr("Unlocked. Locks after 5 minutes without input, or when minimised."));
}

// ===========================================================================
// Vault lifecycle
// ===========================================================================
void PasswordApp::BeginCreateVault() {
    CreateVaultWizard::Show(window_.get(), [this](VaultDraft& draft) {
        CreateVault(draft.name, draft.password, draft.profile);
    });
}

void PasswordApp::CreateVault(const std::string& name, const std::string& password,
                              KdfProfile profile) {
    startPage_.SetError("");
    startPage_.SetMode(StartPage::Mode::Create, Tr("Creating the vault - deriving the key "
                                                   "from your master password…"));
    auto secret = std::make_shared<UltraCryptSecureBuffer>(AdoptPassword(password));
    RunAfterPaint([this, name, profile, secret]() {
        PasswordVault fresh;
        fresh.SetName(name);
        // Two starting groups, so the tree shows what it is for.
        fresh.AddGroup(Tr("Personal"));
        fresh.AddGroup(Tr("Work"));
        VaultResult r = file_.Create(vaultPath_, *secret, fresh, KdfParamsFor(profile));
        secret->Clear();
        if (!r) {
            ShowStartPage(StartPage::Mode::Create);
            Alert(Tr("The vault could not be created.") + "\n" + r.message);
            return;
        }
        vault_ = std::move(fresh);
        unlocked_ = true;
        throttle_.RecordSuccess();
        ShowVaultView();
        SetStatus(TrF("Vault created: {0}", vaultPath_));
    });
}

void PasswordApp::Unlock(const std::string& password) {
    const uint32_t wait = throttle_.SecondsToWait(NowSeconds());
    if (wait > 0) {
        startPage_.SetError(WaitMessage(wait));
        return;
    }
    startPage_.SetError("");
    startPage_.SetBusy(Tr("Unlocking…"));
    auto secret = std::make_shared<UltraCryptSecureBuffer>(AdoptPassword(password));
    RunAfterPaint([this, secret]() {
        PasswordVault opened;
        VaultResult r = file_.Open(vaultPath_, *secret, opened);
        secret->Clear();
        startPage_.SetBusy("");
        if (!r) {
            if (r.code == VaultError::AuthenticationFailed) throttle_.RecordFailure(NowSeconds());
            startPage_.SetError(r.message);
            startPage_.FocusPassword();
            return;
        }
        throttle_.RecordSuccess();
        vault_ = std::move(opened);
        unlocked_ = true;
        NoteActivity();
        ShowVaultView();
    });
}

void PasswordApp::OpenOtherVault() {
    FileDialogOptions opts;
    opts.SetInitialDirectory(HomeDirectory());
    opts.SetTitle(Tr("Open a password vault"))
        .AddFilter(Tr("UltraPassword vault"), kVaultExtension)
        .SetRegisterAsRecent(false)
        .SetParentWindow(window_.get());
    UltraCanvasFileLoader::OpenFileDialog(opts, [this](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        if (unlocked_) Lock("");
        vaultPath_ = path;
        ShowStartPage(StartPage::Mode::Unlock);
    });
}

void PasswordApp::Lock(const std::string& reason) {
    lockPending_ = false;
    UltraCanvasDialogManager::CloseAllDialogs();
    ClearClipboardIfOurs();
    if (tree_) tree_->SetRootNode(TreeNodeData(GroupNode(kRootGroupId), ""));
    if (cardsPane_) cardsPane_->ClearChildren();
    vault_.Clear();
    file_.Close();
    unlocked_ = false;
    ShowStartPage(StartPage::Mode::Unlock, reason);
}

bool PasswordApp::SaveVault() {
    VaultResult r = file_.Save(vault_);
    if (!r) {
        Alert(Tr("The vault could not be saved. Your last change is only in memory.") + "\n" + r.message);
        SetStatus(TrF("Save failed: {0}", r.message), true);
        return false;
    }
    return true;
}

// ===========================================================================
// Tree and cards
// ===========================================================================
void PasswordApp::RebuildTree() {
    if (!tree_) return;
    // Every row is replaced below. Without the scope the tree is measured
    // while it is empty and the view falls back to its first row, so a vault
    // scrolled halfway - after a rename, a move, an entry added - jumped back
    // to the top under the user. The scope keeps the scroll position and the
    // selected row's place on screen; the expanded rows are restored just
    // below, as before.
    TreeRebuildScope keepTheView(*tree_);
    rebuildingTree_ = true;
    TreeNodeData root(GroupNode(kRootGroupId),
                      vault_.GetName().empty() ? Tr("Vault") : vault_.GetName());
    root.leftIcon = TreeNodeIcon(Icon("folder-open.svg"), 16, 16);
    root.leftIcon.drawnInTextColor = true;   // a black outline: light in the dark look
    root.showFirstChildOnExpand = false;
    tree_->SetRootNode(root);
    AddGroupNodes(kRootGroupId, GroupNode(kRootGroupId));

    for (const std::string& id : expandedNodes_) {
        if (TreeNode* node = tree_->FindNode(id)) node->Expand();
    }
    if (TreeNode* r = tree_->GetRootNode()) r->Expand();

    const std::string selectedNode = !selectedEntry_.empty() ? EntryNode(selectedEntry_)
                                                             : GroupNode(selectedGroup_);
    if (TreeNode* node = tree_->FindNode(selectedNode)) {
        // Make sure the selection is visible: open every ancestor.
        for (TreeNode* p = node->parent; p; p = p->parent) p->Expand();
        tree_->SelectNode(node);
    }
    rebuildingTree_ = false;
    tree_->RequestRedraw();
}

void PasswordApp::AddGroupNodes(const std::string& parentGroupId, const std::string& parentNodeId) {
    for (const PasswordGroup* g : vault_.ChildGroups(parentGroupId)) {
        TreeNodeData data(GroupNode(g->id), g->name);
        data.leftIcon = TreeNodeIcon(Icon("folder.png"), 16, 16);
        data.showFirstChildOnExpand = false;
        tree_->AddNode(parentNodeId, data);
        AddGroupNodes(g->id, data.nodeId);
    }
    for (const PasswordEntry* e : vault_.EntriesIn(parentGroupId)) {
        TreeNodeData data(EntryNode(e->id), e->title);
        data.leftIcon = TreeNodeIcon(Icon("key.svg"), 14, 14);
        data.leftIcon.drawnInTextColor = true;
        const auto info = GetSignInMethodInfo(e->method);
        data.dimmed = true;   // quieter than a group; the tree's own colour, so it follows the look
        data.tooltip = info.name + " - " + SecurityLevelName(info.level);
        tree_->AddNode(parentNodeId, data);
    }
}

void PasswordApp::OnTreeSelection(TreeNode* node) {
    if (rebuildingTree_ || !node || !unlocked_) return;
    const std::string& id = node->data.nodeId;
    if (StartsWith(id, kEntryPrefix)) {
        selectedEntry_ = id.substr(2);
        if (const PasswordEntry* e = vault_.FindEntry(selectedEntry_)) selectedGroup_ = e->groupId;
    } else if (StartsWith(id, kGroupPrefix)) {
        selectedEntry_.clear();
        selectedGroup_ = id.substr(2);
    }
    if (!searchText_.empty()) {
        searchText_.clear();
        if (searchInput_) searchInput_->SetText("");
    }
    RebuildCards();
}

void PasswordApp::SetSearch(const std::string& text) {
    if (!unlocked_) return;
    searchText_ = text;
    RebuildCards();
}

void PasswordApp::RebuildCards() {
    if (!cardsPane_) return;
    cardsPane_->ClearChildren();

    EntryCardCallbacks cb;
    cb.passwordOf = [this](const std::string& entryId) -> std::string {
        const PasswordEntry* e = vault_.FindEntry(entryId);
        return e ? e->password : std::string();
    };
    cb.copyUserName = [this](const std::string& text) { CopyToClipboard(text, false); };
    cb.copyPassword = [this](const std::string& text) { CopyToClipboard(text, true); };
    cb.edit        = [this](const std::string& entryId) { EditEntry(entryId); };
    cb.remove      = [this](const std::string& entryId) { DeleteEntry(entryId); };
    cb.openWebsite = [this](const std::string& url) { OpenWebsite(url); };

    std::vector<const PasswordEntry*> shown;
    std::string title;
    std::string summary;

    if (!searchText_.empty()) {
        shown = vault_.Search(searchText_);
        title = TrF("Search: \"{0}\"", searchText_);
        summary = shown.empty() ? Tr("Nothing matches.")
                                : TrN("{n} match in the whole vault.", "{n} matches in the whole vault.",
                                      static_cast<long long>(shown.size()));
    } else if (!selectedEntry_.empty() && vault_.FindEntry(selectedEntry_)) {
        shown = {vault_.FindEntry(selectedEntry_)};
        title = shown.front()->title;
        const std::string path = vault_.GroupPath(shown.front()->groupId);
        summary = TrF("In {0}.", path.empty() ? TrF("{0} (top level)", vault_.GetName()) : path);
    } else {
        if (!vault_.GroupExists(selectedGroup_)) selectedGroup_ = kRootGroupId;
        shown = vault_.EntriesIn(selectedGroup_);
        title = selectedGroup_ == kRootGroupId ? vault_.GetName() : vault_.GroupPath(selectedGroup_);
        const size_t subgroups = vault_.ChildGroups(selectedGroup_).size();
        summary = PasswordCount(shown.size());
        if (subgroups > 0) summary += ", " + GroupCount(subgroups);
        size_t weak = 0;
        for (const PasswordEntry* e : shown)
            if (GetSignInMethodInfo(e->method).level == SecurityLevel::Weak) ++weak;
        if (weak > 0)
            summary += "  ·  " + TrN("{n} relies on a password alone", "{n} rely on a password alone",
                                     static_cast<long long>(weak));
        if (selectedGroup_ == kRootGroupId)
            summary += "  ·  " + TrN("{n} password in the vault", "{n} passwords in the vault",
                                     static_cast<long long>(vault_.EntryCount()));
    }
    paneTitle_->SetText(title);
    paneSummary_->SetText(summary);

    for (const PasswordEntry* e : shown) {
        cardsPane_->AddChild(BuildEntryCard(*e, vault_.GroupPath(e->groupId),
                                            /*highlighted=*/e->id == selectedEntry_, cb));
    }
    if (shown.empty() && searchText_.empty()) {
        auto hint = Theme::MakeLine("upwEmptyHint",
            Tr("No passwords here yet. \"New password\" adds one to this group; "
               "\"New group\" adds a group inside it."), 40, Theme::SizeBody(), Theme::TextMuted);
        hint->SetWrap(TextWrap::WrapWord);
        cardsPane_->AddChild(hint);
    }
    cardsPane_->ScrollToVertical(0);
    cardsPane_->RequestRedraw();
}

// ===========================================================================
// Entry and group actions
// ===========================================================================
void PasswordApp::AddEntry() {
    if (!unlocked_) return;
    PasswordEntry draft;
    draft.groupId = selectedGroup_;
    EntryDialog::Show(window_.get(), vault_, draft, [this](PasswordEntry& entry) {
        const std::string id = vault_.AddEntry(entry);
        if (id.empty()) { Alert(Tr("The group for this password no longer exists.")); return; }
        if (!SaveVault()) return;
        selectedGroup_ = entry.groupId;
        selectedEntry_ = id;
        expandedNodes_.insert(GroupNode(entry.groupId));
        RebuildTree();
        RebuildCards();
        SetStatus(TrF("Added \"{0}\".", entry.title));
    });
}

void PasswordApp::EditEntry(const std::string& entryId) {
    const PasswordEntry* stored = vault_.FindEntry(entryId);
    if (!stored) return;
    PasswordEntry copy = *stored;
    EntryDialog::Show(window_.get(), vault_, copy, [this](PasswordEntry& entry) {
        if (!vault_.UpdateEntry(entry)) { Alert(Tr("The password could not be updated.")); return; }
        if (!SaveVault()) return;
        selectedGroup_ = entry.groupId;
        expandedNodes_.insert(GroupNode(entry.groupId));
        RebuildTree();
        RebuildCards();
        SetStatus(TrF("Saved \"{0}\".", entry.title));
    });
    copy.Wipe();
}

void PasswordApp::DeleteEntry(const std::string& entryId) {
    const PasswordEntry* e = vault_.FindEntry(entryId);
    if (!e) return;
    const std::string title = e->title;
    UltraCanvasAlert::Confirm(TrF("Delete \"{0}\"? This cannot be undone.", title),
                              Tr("Delete password"),
                              [this, entryId, title](bool yes) {
        if (!yes || !vault_.RemoveEntry(entryId)) return;
        if (!SaveVault()) return;
        if (selectedEntry_ == entryId) selectedEntry_.clear();
        RebuildTree();
        RebuildCards();
        SetStatus(TrF("Deleted \"{0}\".", title));
    }, window_.get());
}

void PasswordApp::AddGroup() {
    if (!unlocked_) return;
    const std::string parent = selectedGroup_;
    const std::string question = parent == kRootGroupId
        ? Tr("Name of the new group, at the top level:")
        : TrF("Name of the new group, inside \"{0}\":", vault_.GroupPath(parent));
    UltraCanvasDialogManager::ShowInputDialog(
        question, Tr("New group"), "", InputType::Text,
        [this, parent](DialogResult result, const std::string& name) {
            if (result != DialogResult::OK || name.empty()) return;
            const std::string id = vault_.AddGroup(name, parent);
            if (id.empty()) { Alert(Tr("The parent group no longer exists.")); return; }
            if (!SaveVault()) return;
            expandedNodes_.insert(GroupNode(parent));
            selectedGroup_ = id;
            selectedEntry_.clear();
            RebuildTree();
            RebuildCards();
            SetStatus(TrF("Group \"{0}\" added.", name));
        },
        window_.get());
}

void PasswordApp::RenameGroup() {
    if (!unlocked_) return;
    const std::string id = selectedGroup_;
    const bool isVault = id == kRootGroupId;
    const std::string current = isVault ? vault_.GetName()
                                        : (vault_.FindGroup(id) ? vault_.FindGroup(id)->name : "");
    UltraCanvasDialogManager::ShowInputDialog(
        isVault ? Tr("New name for the vault:") : Tr("New name for the group:"),
        isVault ? Tr("Rename vault") : Tr("Rename group"), current, InputType::Text,
        [this, id, isVault](DialogResult result, const std::string& name) {
            if (result != DialogResult::OK || name.empty()) return;
            if (isVault) vault_.SetName(name);
            else if (!vault_.RenameGroup(id, name)) return;
            if (!SaveVault()) return;
            RebuildTree();
            RebuildCards();
        },
        window_.get());
}

void PasswordApp::DeleteGroup() {
    if (!unlocked_) return;
    const std::string id = selectedGroup_;
    const PasswordGroup* g = vault_.FindGroup(id);
    if (!g) {
        SetStatus(Tr("Select a group in the tree first - the vault itself cannot be deleted."), true);
        return;
    }
    // Count what goes with it, so the question says what is at stake.
    size_t entries = 0, groups = 0;
    std::vector<std::string> stack = {id};
    while (!stack.empty()) {
        const std::string current = stack.back();
        stack.pop_back();
        entries += vault_.EntriesIn(current).size();
        for (const PasswordGroup* c : vault_.ChildGroups(current)) { ++groups; stack.push_back(c->id); }
    }
    std::string inside = entries > 0 ? PasswordCount(entries) : std::string();
    if (groups > 0) inside += (inside.empty() ? "" : ", ") + GroupCount(groups);
    const std::string message = inside.empty()
        ? TrF("Delete the group \"{0}\"? This cannot be undone.", g->name)
        : TrF("Delete the group \"{0}\" and everything in it ({1})? This cannot be undone.", g->name, inside);
    const std::string name = g->name;
    const std::string parent = g->parentId;
    UltraCanvasAlert::Confirm(message, Tr("Delete group"), [this, id, name, parent](bool yes) {
        if (!yes || !vault_.RemoveGroup(id)) return;
        if (!SaveVault()) return;
        selectedGroup_ = parent;
        selectedEntry_.clear();
        RebuildTree();
        RebuildCards();
        SetStatus(TrF("Group \"{0}\" deleted.", name));
    }, window_.get());
}

// ===========================================================================
// Export / import
// ===========================================================================
void PasswordApp::Export() {
    if (!unlocked_) return;
    ExportDialog::Show(window_.get(), [this](ExportChoice choice) {
        switch (choice) {
            case ExportChoice::VaultCopy:         ExportCopy(); break;
            case ExportChoice::VaultWithPassword: ExportWithPassword(); break;
            case ExportChoice::PlainCsv:          ExportCsv(); break;
        }
    });
}

void PasswordApp::ExportCopy() {
    FileDialogOptions opts;
    opts.SetInitialDirectory(HomeDirectory());
    opts.SetTitle(Tr("Export the vault"))
        .SetDefaultFileName(TrF("{0} export", vault_.GetName()) + "." + kVaultExtension)
        .AddFilter(Tr("UltraPassword vault"), kVaultExtension)
        .SetRegisterAsRecent(false)
        .SetParentWindow(window_.get());
    UltraCanvasFileLoader::SaveFileDialog(opts, [this](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty() || !unlocked_) return;
        VaultResult r = file_.ExportCopy(path, vault_);
        if (!r) { Alert(Because(Tr("Export failed."), r.message)); return; }
        SetStatus(TrF("Exported to {0} - it opens with your master password.", path));
    });
}

void PasswordApp::ExportWithPassword() {
    UltraCanvasDialogManager::ShowInputDialog(
        TrF("Password for the exported file (at least {0} characters):",
            std::to_string(kMinMasterPasswordLength)),
        Tr("Export password"), "", InputType::Password,
        [this](DialogResult result, const std::string& first) {
            if (result != DialogResult::OK) return;
            if (first.size() < kMinMasterPasswordLength) {
                Alert(TrF("The export password needs at least {0} characters.",
                          std::to_string(kMinMasterPasswordLength)));
                return;
            }
            auto secret = std::make_shared<UltraCryptSecureBuffer>(AdoptPassword(first));
            UltraCanvasDialogManager::ShowInputDialog(
                Tr("Type the export password again:"), Tr("Export password"), "", InputType::Password,
                [this, secret](DialogResult again, const std::string& second) {
                    if (again != DialogResult::OK) { secret->Clear(); return; }
                    if (!UltraCrypt_ConstantTimeEquals(secret->Data(), secret->GetSize(),
                                                       second.data(), second.size())) {
                        secret->Clear();
                        Alert(Tr("The two passwords are not the same. Nothing was exported."));
                        return;
                    }
                    FileDialogOptions opts;
                    opts.SetInitialDirectory(HomeDirectory());
    opts.SetTitle(Tr("Export the vault"))
                        .SetDefaultFileName(TrF("{0} shared", vault_.GetName()) + "." + kVaultExtension)
                        .AddFilter(Tr("UltraPassword vault"), kVaultExtension)
                        .SetRegisterAsRecent(false)
                        .SetParentWindow(window_.get());
                    UltraCanvasFileLoader::SaveFileDialog(opts,
                        [this, secret](DialogResult result, const std::string& path) {
                            if (result != DialogResult::OK || path.empty() || !unlocked_) {
                                secret->Clear();
                                return;
                            }
                            UltraCryptKdfParams cost;
                            cost.iterations = file_.GetKdfIterations();
                            cost.memoryKiB  = file_.GetKdfMemoryKiB();
                            SetStatus(Tr("Exporting - deriving the export key…"));
                            RunAfterPaint([this, secret, path, cost]() {
                                VaultResult r = VaultFile::ExportWithPassword(path, *secret, vault_, cost);
                                secret->Clear();
                                if (!r) { Alert(Because(Tr("Export failed."), r.message)); return; }
                                SetStatus(TrF("Exported to {0} under its own password.", path));
                            });
                        });
                },
                window_.get());
        },
        window_.get());
}

void PasswordApp::ExportCsv() {
    UltraCanvasAlert::Confirm(
        Tr("A CSV file is NOT encrypted. Every password in it can be read by anyone and "
           "any program that gets the file. Use it only to import into another password "
           "manager, and delete it afterwards.") + "\n\n" + Tr("Export as plain CSV anyway?"),
        Tr("Export as plain CSV"),
        [this](bool yes) {
            if (!yes) return;
            FileDialogOptions opts;
            opts.SetInitialDirectory(HomeDirectory());
    opts.SetTitle(Tr("Export as plain CSV"))
                .SetDefaultFileName(TrF("{0} export", vault_.GetName()) + ".csv")
                .AddFilter(Tr("CSV file"), "csv")
                .SetRegisterAsRecent(false)
                .SetParentWindow(window_.get());
            UltraCanvasFileLoader::SaveFileDialog(opts, [this](DialogResult result, const std::string& path) {
                if (result != DialogResult::OK || path.empty() || !unlocked_) return;
                std::string error;
                if (!WriteCsvFile(path, vault_, error)) { Alert(error); return; }
                SetStatus(TrF("Plain CSV written to {0} - delete it when you are done.", path));
            });
        },
        window_.get());
}

void PasswordApp::Import() {
    if (!unlocked_) return;
    FileDialogOptions opts;
    opts.SetInitialDirectory(HomeDirectory());
    opts.SetTitle(Tr("Import passwords"))
        .AddFilter(Tr("UltraPassword vault or CSV"), std::vector<std::string>{kVaultExtension, "csv"})
        .AddFilter(Tr("UltraPassword vault"), kVaultExtension)
        .AddFilter(Tr("CSV from a browser or password manager"), "csv")
        .SetRegisterAsRecent(false)
        .SetParentWindow(window_.get());
    UltraCanvasFileLoader::OpenFileDialog(opts, [this](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty() || !unlocked_) return;
        std::string ext = PathToUtf8(PathFromUtf8(path).extension());
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".csv") ImportCsvFile(path);
        else ImportVaultFile(path);
    });
}

void PasswordApp::ImportVaultFile(const std::string& path) {
    UltraCanvasDialogManager::ShowInputDialog(
        TrF("Password of \"{0}\":", FileNameOf(path)), Tr("Import vault"), "", InputType::Password,
        [this, path](DialogResult result, const std::string& typed) {
            if (result != DialogResult::OK || typed.empty()) return;
            auto secret = std::make_shared<UltraCryptSecureBuffer>(AdoptPassword(typed));
            SetStatus(TrF("Opening {0}…", FileNameOf(path)));
            RunAfterPaint([this, path, secret]() {
                PasswordVault other;
                VaultResult r = VaultFile::ReadFile(path, *secret, other);
                secret->Clear();
                if (!r) { Alert(Because(Tr("Import failed."), r.message)); SetStatus(""); return; }
                const std::string name = TrF("Imported - {0}", other.GetName().empty() ? StemOf(path)
                                                                                      : other.GetName());
                const std::string group = vault_.ImportFrom(other, name);
                if (group.empty() || !SaveVault()) return;
                selectedGroup_ = group;
                selectedEntry_.clear();
                expandedNodes_.insert(GroupNode(group));
                RebuildTree();
                RebuildCards();
                SetStatus(ImportedMessage(other.EntryCount(), name));
            });
        },
        window_.get());
}

void PasswordApp::ImportCsvFile(const std::string& path) {
    const std::string name = TrF("Imported - {0}", StemOf(path));
    const std::string group = vault_.AddGroup(name, kRootGroupId);
    std::string error;
    const int added = ReadCsvFile(path, vault_, group, error);
    if (added < 0) {
        vault_.RemoveGroup(group);
        Alert(Because(Tr("Import failed."), error));
        return;
    }
    if (!SaveVault()) return;
    selectedGroup_ = group;
    selectedEntry_.clear();
    expandedNodes_.insert(GroupNode(group));
    RebuildTree();
    RebuildCards();
    SetStatus(ImportedMessage(static_cast<size_t>(added), name) + " " +
              Tr("Consider deleting the CSV file now."));
}

void PasswordApp::ChangeMasterPassword() {
    if (!unlocked_) return;
    UltraCanvasDialogManager::ShowInputDialog(
        TrF("New master password (at least {0} characters):", std::to_string(kMinMasterPasswordLength)),
        Tr("Change master password"), "", InputType::Password,
        [this](DialogResult result, const std::string& first) {
            if (result != DialogResult::OK) return;
            if (first.size() < kMinMasterPasswordLength) {
                Alert(TrF("The master password needs at least {0} characters.",
                          std::to_string(kMinMasterPasswordLength)));
                return;
            }
            auto secret = std::make_shared<UltraCryptSecureBuffer>(AdoptPassword(first));
            UltraCanvasDialogManager::ShowInputDialog(
                Tr("Type the new master password again:"), Tr("Change master password"), "",
                InputType::Password,
                [this, secret](DialogResult again, const std::string& second) {
                    if (again != DialogResult::OK) { secret->Clear(); return; }
                    if (!UltraCrypt_ConstantTimeEquals(secret->Data(), secret->GetSize(),
                                                       second.data(), second.size())) {
                        secret->Clear();
                        Alert(Tr("The two passwords are not the same. The master password "
                                 "was not changed."));
                        return;
                    }
                    SetStatus(Tr("Re-encrypting the vault with the new password…"));
                    RunAfterPaint([this, secret]() {
                        VaultResult r = file_.ChangePassword(*secret, vault_);
                        secret->Clear();
                        if (!r) { Alert(Tr("The master password was not changed.") + "\n" + r.message); return; }
                        SetStatus(Tr("Master password changed. Exports made earlier still open "
                                  "with the old one."));
                    });
                },
                window_.get());
        },
        window_.get());
}

void PasswordApp::CopyToClipboard(const std::string& text, bool isPassword) {
    if (text.empty()) return;
    // A password goes out marked secret, so no clipboard history keeps it -
    // the desktop's included. The 30-second clear only empties the clipboard;
    // a history that had recorded it would keep it.
    if (!SetClipboardText(text, isPassword ? ClipboardHint::Secret : ClipboardHint::Normal)) {
        SetStatus(Tr("The clipboard is not available."), true);
        return;
    }
    if (isPassword) {
        WipeString(clipboardText_);
        clipboardText_ = text;
        clipboardClearAt_ = NowSeconds() + kClipboardSeconds;
        SetStatus(TrN("Password copied. The clipboard is cleared in {n} second.",
                      "Password copied. The clipboard is cleared in {n} seconds.", kClipboardSeconds));
    } else {
        SetStatus(Tr("User name copied."));
    }
}

void PasswordApp::OpenWebsite(const std::string& url) {
    std::string target = url;
    if (target.find("://") == std::string::npos) target = "https://" + target;
    OpenURL(target);
}

// ===========================================================================
// Housekeeping
// ===========================================================================
void PasswordApp::Tick() {
    const int64_t now = NowSeconds();
    if (clipboardClearAt_ != 0 && now >= clipboardClearAt_) ClearClipboardIfOurs();

    if (!unlocked_) {
        // Keep the lock screen's countdown honest after repeated failures.
        const uint32_t wait = throttle_.SecondsToWait(now);
        if (wait > 0) {
            startPage_.SetError(WaitMessage(wait));
            showingWait_ = true;
        } else if (showingWait_) {
            startPage_.SetError("");
            showingWait_ = false;
        }
        return;
    }
    if (lockPending_ && UltraCanvasDialogManager::GetActiveDialogCount() == 0) {
        Lock(Tr("Locked because the window was minimised."));
        return;
    }
    // A dialog that is open is not idleness: do not lock under a half-filled form.
    if (UltraCanvasDialogManager::GetActiveDialogCount() > 0) return;
    if (now - lastActivity_ >= kAutoLockSeconds)
        Lock(Tr("Locked after 5 minutes without input."));
}

void PasswordApp::NoteActivity() {
    lastActivity_ = NowSeconds();
}

void PasswordApp::ClearClipboardIfOurs() {
    if (clipboardText_.empty()) { clipboardClearAt_ = 0; return; }
    std::string current;
    if (GetClipboardText(current) && current == clipboardText_) {
        SetClipboardText("");
        if (unlocked_) SetStatus(Tr("Clipboard cleared."));
    }
    WipeString(current);
    WipeString(clipboardText_);
    clipboardClearAt_ = 0;
}

void PasswordApp::SetStatus(const std::string& text, bool isError) {
    if (!statusLabel_) return;
    statusLabel_->SetText(text);
    Theme::SetInk(statusLabel_, isError ? Theme::Danger : Theme::TextMuted);
}

void PasswordApp::Alert(const std::string& message, bool isError) {
    if (isError) UltraCanvasAlert::Error(message, "UltraPassword", nullptr, window_.get());
    else UltraCanvasAlert::Info(message, "UltraPassword", nullptr, window_.get());
}

void PasswordApp::RunAfterPaint(std::function<void()> work) {
    // Long enough for the event loop to repaint the busy state first.
    app_.StartTimer(60, false, [work](TimerId) { work(); });
}

} // namespace UltraPassword
