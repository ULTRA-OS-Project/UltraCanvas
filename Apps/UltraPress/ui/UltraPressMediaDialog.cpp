// Apps/UltraPress/ui/UltraPressMediaDialog.cpp
// See UltraPressMediaDialog.h.
// Version: 0.10.1 - the corners are the theme's
// Version: 0.10.0 - every picture, drawing and 3D model can be added; what browsers do not show becomes a PNG or JPEG
// Version: 0.9.0 - every text of the dialog goes through Tr (UltraLocalisation)
// Version: 0.8.0 - the theme's colours, light or dark
// Version: 0.7.1 - a picture's pixels in the row; Remove unused
// Version: 0.6.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraPressMediaDialog.h"
#include "UltraPressTheme.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSpacer.h"
#include "UltraCanvasTheme.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include "UltraPressMedia.h"

#include <memory>
#include <thread>
#include <vector>

using namespace UltraCanvas;

namespace UltraPress {

namespace {

// Every colour is the theme's (UltraPressTheme.h): the dialog, its labels
// and buttons follow it; the rows and tiles, built on every refill, read it.
const char* kFont = "Ubuntu";

// A muted note, or the error colour when `error`.
void Note(const std::shared_ptr<UltraCanvasLabel>& label, bool error) {
    if (error) {
        label->SetFollowTheme(false);
        label->SetTextColor(UltraCanvasTheme::Current().roles.danger);
    } else {
        FollowTheme(label, LabelVariant::Muted);
    }
}

// Everything the rows and buttons need to reach, owned by their callbacks
// for as long as the dialog lives. The dialog itself is a raw pointer: it
// owns the widgets, so a shared_ptr here would be a cycle.
struct State {
    std::string siteDir;
    const Site* site = nullptr;
    bool pick = false;
    std::function<void(const std::string&)> onPicked;
    std::function<void()> onChanged;
    std::vector<MediaFile> files;
    int selected = -1;
    UltraCanvasModalDialog* dlg = nullptr;
    std::weak_ptr<UltraCanvasModalDialog> open;   // none once the dialog has closed
    std::shared_ptr<UltraCanvasContainer> list;
    std::shared_ptr<UltraCanvasLabel> status;
    std::shared_ptr<UltraCanvasButton> removeBtn, pruneBtn, chooseBtn;
};

std::shared_ptr<UltraCanvasButton> PlainButton(const std::string& id, const std::string& text, float width, bool primary) {
    auto button = CreateButton(id, 0, 0, width, 32, text);
    button->SetFont(kFont, 14, primary ? FontWeight::Bold : FontWeight::Normal);
    button->SetBorder(primary ? 0 : 1, Colors::Transparent);
    FollowTheme(button, primary ? ButtonVariant::Primary : ButtonVariant::Standard);
    button->SetElementSize(CSSLayout::Dimension::Px(width), CSSLayout::Dimension::Px(32));
    button->layoutItem.SetFlexShrink(0);
    button->SetMouseCursor(UCMouseCursor::Hand);
    return button;
}

void Refill(const std::shared_ptr<State>& st) {
    const ThemeRoles& roles = UltraCanvasTheme::Current().roles;
    st->files = ListMedia(st->siteDir, st->site);
    if (st->selected >= static_cast<int>(st->files.size())) st->selected = -1;
    st->list->ClearChildren();
    if (st->files.empty()) {
        auto empty = CreateLabel("MediaEmpty", Tr("No files yet. Add file\xE2\x80\xA6 copies a picture or a download into the site's media folder."));
        empty->SetFont(kFont, 14);
        FollowTheme(empty, LabelVariant::Muted);
        empty->SetWrap(TextWrap::WrapWord);
        empty->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Auto());
        st->list->AddChild(empty);
    }
    for (size_t i = 0; i < st->files.size(); ++i) {
        const MediaFile& file = st->files[i];
        const bool active = static_cast<int>(i) == st->selected;
        auto row = CreateContainer("MediaRow" + std::to_string(i), 0, 0, 0, 64);
        row->layout.SetFlexRow().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        row->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Px(64));
        row->layoutItem.SetFlexShrink(0);
        row->SetBackgroundColor(active ? roles.accentSoft : roles.well);
        row->SetBorderRadius(6);
        row->SetPadding(4, 6);
        if (file.kind == "image") {
            auto thumb = CreateImageFromFile("MediaThumb" + std::to_string(i), 0, 0, 76, 56, st->siteDir + "/" + file.path);
            thumb->SetFitMode(ImageFitMode::Contain);
            thumb->SetElementSize(CSSLayout::Dimension::Px(76), CSSLayout::Dimension::Px(56));
            thumb->layoutItem.SetFlexShrink(0);
            row->AddChild(thumb);
        } else {
            auto tile = CreateContainer("MediaTile" + std::to_string(i), 0, 0, 76, 56);
            tile->SetElementSize(CSSLayout::Dimension::Px(76), CSSLayout::Dimension::Px(56));
            tile->layoutItem.SetFlexShrink(0);
            tile->SetBackgroundColor(roles.raised);
            tile->SetBorderRadius(6);
            tile->layout.SetFlexRow().SetFlexJustifyContent(CSSLayout::JustifyContent::Center)
                .SetFlexAlignItems(CSSLayout::AlignItems::Center);
            const size_t dot = file.name.rfind('.');
            auto ext = CreateLabel("MediaExt" + std::to_string(i), dot == std::string::npos ? file.kind : file.name.substr(dot + 1));
            ext->SetFont(kFont, 12, FontWeight::Bold);
            FollowTheme(ext, LabelVariant::Muted);
            tile->AddChild(ext);
            row->AddChild(tile);
        }
        // The row's text is a button, so the row is picked by a click on
        // its text - the one element here that has a click.
        const std::string uses = file.usedBy == 0 ? Tr("unused") : TrF("used {0}\xC3\x97", file.usedBy);
        const std::string pixels = file.width > 0 ? std::to_string(file.width) + " \xC3\x97 " + std::to_string(file.height) + ", " : "";
        auto button = CreateButton("MediaPick" + std::to_string(i), 0, 0, 0, 56,
                                   file.path + "\n" + file.kind + ", " + pixels + HumanSize(file.size) + ", " + uses);
        button->SetFont(kFont, 13, active ? FontWeight::Bold : FontWeight::Normal);
        button->SetBorder(0, Colors::Transparent);
        FollowTheme(button, ButtonVariant::Ghost);
        button->SetTextAlign(TextAlignment::Left);
        button->SetPadding(0, 6);
        button->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Px(56));
        button->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        button->SetMouseCursor(UCMouseCursor::Hand);
        const int index = static_cast<int>(i);
        button->onClick = [st, index]() {
            st->selected = index;
            Refill(st);
        };
        row->AddChild(button);
        st->list->AddChild(row);
    }
    const bool any = st->selected >= 0;
    st->removeBtn->SetDisabled(!any || st->files[static_cast<size_t>(st->selected)].usedBy > 0);
    bool anyUnused = false;
    for (const MediaFile& file : st->files) anyUnused = anyUnused || file.usedBy == 0;
    st->pruneBtn->SetDisabled(!anyUnused);
    if (st->chooseBtn) st->chooseBtn->SetDisabled(!any);
    if (any) {
        const MediaFile& file = st->files[static_cast<size_t>(st->selected)];
        Note(st->status, false);
        st->status->SetText(file.usedBy > 0 ? LocalisationDetail::Substitute(
                                                 TrN("{0} is used {n} time; a used file cannot be removed",
                                                     "{0} is used {n} times; a used file cannot be removed", file.usedBy),
                                                 {file.path})
                                           : file.path);
    } else {
        st->status->SetText(TrN("{n} file in media/", "{n} files in media/", static_cast<long long>(st->files.size())));
    }
}

// The chosen file brought into the folder and selected: as it is, or - for a
// type browsers do not show - as a picture made of it, on a worker thread: a
// large 3D model takes seconds.
void AddFile(const std::shared_ptr<State>& st, const std::string& path, bool asPicture) {
    const auto added = [](const std::shared_ptr<State>& st, bool ok, const std::string& mediaPath, const std::string& error) {
        if (!ok) {
            Note(st->status, true);
            st->status->SetText(error);
            return;
        }
        Refill(st);
        for (size_t i = 0; i < st->files.size(); ++i) {
            if (st->files[i].path == mediaPath) st->selected = static_cast<int>(i);
        }
        Refill(st);
        if (st->onChanged) st->onChanged();
    };
    if (!asPicture) {
        std::string mediaPath, error;
        const bool ok = ImportMedia(st->siteDir, path, mediaPath, error);
        added(st, ok, mediaPath, error);
        return;
    }
    Note(st->status, false);
    st->status->SetText(TrF("Loading {0}…", PathToUtf8(PathFromUtf8(path).filename())));
    std::thread([siteDir = st->siteDir, path, added, weak = std::weak_ptr<State>(st)]() {
        std::string mediaPath, error;
        const bool ok = ImportPicture(siteDir, path, mediaPath, error);
        if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
            app->PostToUIThread([=]() {
                const auto st = weak.lock();
                if (st && !st->open.expired()) added(st, ok, mediaPath, error);
            });
        }
    }).detach();
}

} // namespace

void ShowMediaLibrary(UltraCanvasWindowBase* parent, const std::string& siteDirectory, const Site& site, bool pick,
                      std::function<void(const std::string& mediaPath)> onPicked, std::function<void()> onChanged,
                      const std::string& preselect) {
    DialogConfig config;
    config.title = pick ? Tr("Choose a picture") : Tr("Media library");
    config.width = 640;
    config.height = 560;
    config.dialogType = DialogType::Custom;
    config.buttons = DialogButtons::NoButtons;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);

    auto st = std::make_shared<State>();
    st->siteDir = siteDirectory;
    st->site = &site;
    st->pick = pick;
    st->onPicked = std::move(onPicked);
    st->onChanged = std::move(onChanged);
    st->dlg = dialog.get();
    st->open = dialog;

    dialog->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(16);
    dialog->SetFollowTheme(true);   // the panel surface, the footer's buttons

    auto heading = CreateLabel("MediaHeading", Tr("The site's media folder: pictures for the blocks, files for the downloads."));
    heading->SetFont(kFont, 13);
    FollowTheme(heading, LabelVariant::Muted);
    heading->SetWrap(TextWrap::WrapWord);
    heading->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Auto());
    dialog->AddChild(heading);

    st->list = CreateScrollableContainer("MediaList", 0, 0, 0, 0, true, false);
    st->list->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    st->list->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(200));
    st->list->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Auto());
    dialog->AddChild(st->list);

    st->status = CreateLabel("MediaStatus", "");
    st->status->SetFont(kFont, 13);
    Note(st->status, false);
    st->status->SetWrap(TextWrap::WrapWord);
    st->status->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Px(36));
    st->status->layoutItem.SetFlexShrink(0);
    dialog->AddChild(st->status);

    auto buttons = CreateContainer("MediaButtons", 0, 0, 0, 36);
    buttons->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    buttons->SetElementSize(CSSLayout::Dimension::Pct(100), CSSLayout::Dimension::Px(36));
    buttons->layoutItem.SetFlexShrink(0);
    auto addBtn = PlainButton("MediaAdd", Tr("Add file\xE2\x80\xA6"), 110, false);
    st->removeBtn = PlainButton("MediaRemove", Tr("Remove"), 90, false);
    st->pruneBtn = PlainButton("MediaPrune", Tr("Remove unused"), 150, false);
    buttons->AddChild(addBtn);
    buttons->AddChild(st->removeBtn);
    buttons->AddChild(st->pruneBtn);
    buttons->AddStretchSpacer(1);
    auto closeBtn = PlainButton("MediaClose", pick ? Tr("Cancel") : Tr("Close"), 90, false);
    buttons->AddChild(closeBtn);
    if (pick) {
        st->chooseBtn = PlainButton("MediaChoose", Tr("Choose"), 110, true);
        buttons->AddChild(st->chooseBtn);
    }
    dialog->AddChild(buttons);

    addBtn->onClick = [st, parent]() {
        FileDialogOptions opts;
        opts.SetTitle(Tr("Add to the media folder")).SetRegisterAsRecent(false).SetParentWindow(parent);
        UltraCanvasFileLoader::AddPictureLoadTypes(opts);
        opts.AddFilter(Tr("All files"), std::vector<std::string>{"*"});
        UltraCanvasFileLoader::OpenFileDialog(opts, [st](DialogResult result, const std::string& path) {
            if (result != DialogResult::OK) return;
            const bool picture = UltraCanvasFileLoader::CanLoadPicture(path);
            if (st->pick || !picture || ShownByBrowsers(path) || MediaKind(path) == "document") {
                AddFile(st, path, st->pick && picture);   // a document - a PDF - is for the downloads
            } else {
                UltraCanvasDialogManager::ShowQuestion(
                    TrF("Browsers do not show {0} in a page. Make a picture of it for the pages? With No it is added as it is, for a download.",
                        PathToUtf8(PathFromUtf8(path).filename())),
                    Tr("Add to the media folder"),
                    [st, path](DialogResult answer) {
                        if (answer == DialogResult::Yes || answer == DialogResult::No) AddFile(st, path, answer == DialogResult::Yes);
                    },
                    st->dlg);
            }
        });
    };
    st->removeBtn->onClick = [st]() {
        if (st->selected < 0) return;
        std::string error;
        if (!RemoveMedia(st->siteDir, st->files[static_cast<size_t>(st->selected)].path, error, st->site)) {
            Note(st->status, true);
            st->status->SetText(error);
            return;
        }
        st->selected = -1;
        Refill(st);
        if (st->onChanged) st->onChanged();
    };
    st->pruneBtn->onClick = [st]() {
        std::vector<std::string> removed, errors;
        PruneMedia(st->siteDir, *st->site, removed, errors);
        st->selected = -1;
        Refill(st);
        Note(st->status, !errors.empty());
        st->status->SetText(TrN("{n} unused file removed", "{n} unused files removed", static_cast<long long>(removed.size())) +
                            (errors.empty() ? "" : "; " + errors.front()));
        if (!removed.empty() && st->onChanged) st->onChanged();
    };
    closeBtn->onClick = [st]() { st->dlg->CloseDialog(DialogResult::Cancel); };
    if (st->chooseBtn) {
        st->chooseBtn->onClick = [st]() {
            if (st->selected < 0) return;
            const std::string path = st->files[static_cast<size_t>(st->selected)].path;
            st->dlg->CloseDialog(DialogResult::OK);
            if (st->onPicked) st->onPicked(path);
        };
    }

    Refill(st);
    for (size_t i = 0; i < st->files.size(); ++i) {
        if (!preselect.empty() && st->files[i].path == preselect) st->selected = static_cast<int>(i);
    }
    if (st->selected >= 0) Refill(st);
    UltraCanvasDialogManager::ShowDialog(dialog, nullptr, parent);
}

} // namespace UltraPress
