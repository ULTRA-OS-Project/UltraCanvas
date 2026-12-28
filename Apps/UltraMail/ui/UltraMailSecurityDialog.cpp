// Apps/UltraMail/ui/UltraMailSecurityDialog.cpp
// Version: 0.4.0 - every text goes through Tr; captions as wide as their widest word
// Version: 0.3.0 - the colours follow a change of the look
// Version: 0.2.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraMailSecurityDialog.h"

#include "UltraMailTheme.h"

#include "UltraCanvasModalDialog.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSegmentedControl.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

using namespace UltraCanvas;

namespace UltraMail {

namespace {

constexpr float kLabelWidth = 110.0f;
constexpr float kPadding    = 20.0f;

std::shared_ptr<UltraCanvasContainer> Row(const std::string& id, const std::string& text,
                                          const std::shared_ptr<UltraCanvasContainer>& column,
                                          Theme::Captions& captions) {
    auto row = CreateContainer(id, 0, 0, 0, Theme::kControlHeight);
    row->layout.SetFlexRow()
               .SetFlexGap(Theme::kInnerGap)
               .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    auto label = Theme::MakeLine(id + "Lbl", text, Theme::kControlHeight, Theme::SizeBody(),
                                 Theme::TextSecondary);
    row->AddChild(label);
    captions.push_back(label);
    column->AddChild(row);
    row->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    return row;
}

std::shared_ptr<UltraCanvasLabel> Note(const std::string& id, const std::string& text) {
    auto note = Theme::MakeLine(id, text, Theme::kControlHeight, Theme::SizeBody(), Theme::TextSecondary);
    note->SetWrap(TextWrap::WrapWord);
    return note;
}

} // namespace

std::string SecurityDialog::Describe(const AccountSecurity& security, bool hasCertificate) {
    std::string what = Tr("Off");
    if (!security.method.empty() && (security.sign || security.encrypt))
        what = security.method + ": " +
               (security.sign && security.encrypt ? Tr("signed, encrypted")
                : security.encrypt ? Tr("encrypted") : Tr("signed"));
    if (hasCertificate) what += " \xC2\xB7 " + Tr("S/MIME certificate");
    return what;
}

void SecurityDialog::Show(UltraCanvasWindowBase* parent, Options options) {
    const bool hasIntro = !options.intro.empty();
    DialogConfig config;
    config.title      = Tr("Mail security");
    config.width      = 560;
    config.height     = 256 + (hasIntro ? 40 : 0);
    config.dialogType = DialogType::Custom;
    config.buttons    = DialogButtons::NoButtons;

    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    auto* dlg = dialog.get();   // the dialog owns its children; no shared_ptr in their callbacks
    dialog->layout.SetFlexColumn()
                  .SetFlexGap(Theme::kGap)
                  .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(kPadding);
    Theme::SetFill(dialog, Theme::CardBackground);

    auto content = CreateContainer("secForm", 0, 0, 0, 0);
    content->layout.SetFlexColumn()
                   .SetFlexGap(8)
                   .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    Theme::Captions captions;
    // Rows whose field is a text of its own, which may take several lines.
    std::vector<std::pair<std::shared_ptr<UltraCanvasContainer>, std::shared_ptr<UltraCanvasLabel>>> wrapped;
    auto header = Theme::MakeDialogHeader(
        "secHeader", "lock", Tr("Mail security"),
        TrF("How {0} signs and encrypts mail, and how its new messages start - "
            "each one can still be changed as it is written.", options.email),
        32.0f);
    content->AddChild(header);
    std::shared_ptr<UltraCanvasLabel> intro;
    if (hasIntro) {
        intro = Note("secIntro", options.intro);
        content->AddChild(intro);
        intro->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    }

    // What the method chooser offers is kept in step with the keys: S/MIME
    // once there is a certificate, OpenPGP once there is a secret key.
    struct State {
        bool hasCertificate = false;
        bool hasPgpKey = false;
        std::vector<std::string> methods;   // the segments after "Off"
        UltraCanvasSegmentedControl* method = nullptr;
        UltraCanvasCheckbox* sign = nullptr;
        UltraCanvasCheckbox* encrypt = nullptr;
    };
    auto state = std::make_shared<State>();
    state->hasCertificate = !options.smimeSummary.empty();
    state->hasPgpKey = !options.openPgpKeys.empty();
    if (options.smimeBuilt) state->methods.push_back("S/MIME");
    if (options.openPgpBuilt) state->methods.push_back("OpenPGP");
    auto sync = [state]() {
        if (!state->method) return;
        for (size_t i = 0; i < state->methods.size(); ++i) {
            const bool usable = state->methods[i] == "S/MIME" ? state->hasCertificate : state->hasPgpKey;
            state->method->SetSegmentEnabled(static_cast<int>(i) + 1, usable);
            if (!usable && state->method->GetSelectedIndex() == static_cast<int>(i) + 1)
                state->method->SetSelectedIndex(0);
        }
        const bool on = state->method->GetSelectedIndex() > 0;
        if (state->sign) state->sign->SetDisabled(!on);
        if (state->encrypt) state->encrypt->SetDisabled(!on);
    };

    // S/MIME: the certificate, Import... and Remove (at once).
    {
        auto row = Row("secSmime", "S/MIME", content, captions);
        if (!options.smimeBuilt) {
            auto note = Note("secSmimeNone", Tr("Not built into this UltraMail (its UltraCrypt has no OpenSSL 3)"));
            row->AddChild(note);
            note->layoutItem.SetFlexGrow(1);
        } else {
            auto summary = Theme::MakeLine("secSmimeSummary",
                                           options.smimeSummary.empty() ? Tr("No certificate")
                                                                        : options.smimeSummary,
                                           Theme::kControlHeight, Theme::SizeBody(), Theme::TextPrimary);
            summary->SetTooltip(options.smimeSummary.empty()
                ? Tr("Import your S/MIME certificate (a .p12 or .pfx file) to sign mail and to read "
                         "mail encrypted to you")
                : options.smimeSummary);
            row->AddChild(summary);
            summary->layoutItem.SetFlexGrow(1);
            UltraCanvasLabel* summaryLabel = summary.get();
            auto removeBtn = CreateButton("secSmimeRemove", 0, 0, 90, Theme::kControlHeight, Tr("Remove"));
            Theme::FitToLabel(removeBtn, 90);
            Theme::StyleSecondary(removeBtn);
            removeBtn->SetVisible(state->hasCertificate);
            UltraCanvasButton* removeRaw = removeBtn.get();
            auto shown = [state, summaryLabel, removeRaw, sync](const std::string& now) {
                summaryLabel->SetText(now.empty() ? Tr("No certificate") : now);
                summaryLabel->SetTooltip(now);
                removeRaw->SetVisible(!now.empty());
                state->hasCertificate = !now.empty();
                sync();
            };
            auto importBtn = CreateButton("secSmimeImport", 0, 0, 110, Theme::kControlHeight,
                                          Tr("Import\xE2\x80\xA6"));
            Theme::FitToLabel(importBtn, 110);
            Theme::StyleSecondary(importBtn);
            Theme::SetButtonIcon(importBtn, "lock");
            auto onImport = options.onImportSmime;
            importBtn->onClick = [dlg, onImport, shown]() {
                if (onImport) onImport(dlg, shown);
            };
            auto onRemove = options.onRemoveSmime;
            removeBtn->onClick = [onRemove, shown]() { shown(onRemove ? onRemove() : std::string()); };
            row->AddChild(importBtn);
            row->AddChild(removeBtn);
        }
    }

    // OpenPGP: the key to sign with.
    std::shared_ptr<UltraCanvasDropdown> keyBox;
    {
        auto row = Row("secPgp", Tr("OpenPGP key"), content, captions);
        if (!options.openPgpBuilt) {
            auto note = Note("secPgpNone", Tr("Not available: GnuPG is not installed, or this UltraMail is built "
                                              "without it"));
            row->AddChild(note);
            wrapped.push_back({ row, note });
            note->layoutItem.SetFlexGrow(1);
        } else if (options.openPgpKeys.empty()) {
            auto note = Note("secPgpNoKey", TrF("No secret key in your GnuPG keyring - make one with "
                                                "gpg --quick-generate-key {0}", options.email));
            row->AddChild(note);
            wrapped.push_back({ row, note });
            note->layoutItem.SetFlexGrow(1);
        } else {
            keyBox = CreateDropdown("secPgpKey", 0, 0, 0, Theme::kControlHeight);
            Theme::StyleDropdown(keyBox);
            keyBox->AddItem(TrF("The key for {0}", options.email), "");
            int selected = 0;
            for (size_t i = 0; i < options.openPgpKeys.size(); ++i) {
                keyBox->AddItem(options.openPgpKeys[i].second, options.openPgpKeys[i].first);
                if (options.openPgpKeys[i].first == options.current.openPgpKey) selected = static_cast<int>(i) + 1;
            }
            keyBox->SetSelectedIndex(selected, /*runNotifications=*/false);
            keyBox->SetTooltip(Tr("The secret key messages from this account are signed with; GnuPG asks for "
                               "its passphrase itself"));
            row->AddChild(keyBox);
            keyBox->layoutItem.SetFlexGrow(1);
        }
    }

    // How new messages start.
    if (!state->methods.empty()) {
        auto row = Row("secDefault", Tr("New messages"), content, captions);
        auto method = CreateSegmentedControl("secMethod", 0, 0, 90.0f * (state->methods.size() + 1),
                                             Theme::kControlHeight);
        Theme::StyleSegmented(method);
        method->AddSegment(Tr("Off"));
        int chosen = 0;
        for (size_t i = 0; i < state->methods.size(); ++i) {
            method->AddSegment(state->methods[i]);
            if (state->methods[i] == options.current.method) chosen = static_cast<int>(i) + 1;
        }
        Theme::FitToLabel(method, 90.0f * (state->methods.size() + 1));
        method->SetSelectedIndex(chosen);
        method->SetTooltip(Tr("How a new message, reply or forward from this account starts out"));
        row->AddChild(method);
        state->method = method.get();
        auto box = [&row](const std::string& id, const std::string& text, bool checked, const std::string& tip) {
            auto b = std::make_shared<UltraCanvasCheckbox>(id, 0, 0, 90.0f, Theme::kControlHeight, text);
            b->SetFontSize(Theme::SizeBody());
            Theme::FitToLabel(b, 90);
            b->SetChecked(checked);
            b->SetTooltip(tip);
            row->AddChild(b);
            return b;
        };
        auto signBox = box("secSign", Tr("Sign"), options.current.sign,
                           Tr("Signed: the recipient can check that it is from you and unchanged"));
        auto encryptBox = box("secEncrypt", Tr("Encrypt"), options.current.encrypt,
                              Tr("Encrypted: only the recipients (and you) can read it; every recipient needs a "
                                 "certificate or key, and a message to one without is not sent until it is "
                                 "changed"));
        state->sign = signBox.get();
        state->encrypt = encryptBox.get();
        method->onSegmentSelected = [sync](int) { sync(); };
        sync();
    } else {
        auto row = Row("secDefault", Tr("New messages"), content, captions);
        auto note = Note("secDefaultNone", Tr("Neither S/MIME nor OpenPGP is available in this UltraMail"));
        row->AddChild(note);
        wrapped.push_back({ row, note });
        note->layoutItem.SetFlexGrow(1);
    }

    dialog->AddChild(content);
    // Wide enough for the row that starts a new message, tall enough for the
    // texts, whatever the language.
    const float captionWidth = Theme::FitCaptions(captions, kLabelWidth);
    float width = static_cast<float>(config.width);
    if (state->method && state->sign && state->encrypt)
        width = std::max(width, 2 * kPadding + captionWidth + 3 * Theme::kInnerGap
                                + std::max(90.0f * (state->methods.size() + 1), Theme::NaturalWidth(*state->method))
                                + std::max(90.0f, Theme::NaturalWidth(*state->sign))
                                + std::max(90.0f, Theme::NaturalWidth(*state->encrypt)) + 2.0f);
    const float formWidth = width - 2 * kPadding;
    float more = Theme::FitDialogHeader(header, formWidth) + Theme::FitWrapped(intro, formWidth, 36.0f);
    for (const auto& [row, note] : wrapped) {
        const float lines = Theme::FitWrapped(note, formWidth - captionWidth - Theme::kInnerGap, Theme::kControlHeight, /*inRow=*/true);
        row->SetElementSize(Size2Df(0, Theme::kControlHeight + lines));
        more += lines;
    }
    dialog->SetWindowSize(static_cast<int>(std::ceil(width)), config.height + static_cast<int>(std::ceil(more)));
    content->layoutItem.SetFlexGrow(1);

    auto buttonRow = CreateContainer("secButtons", 0, 0, 0, Theme::kToolbarHeight);
    buttonRow->layout.SetFlexRow()
                     .SetFlexGap(Theme::kInnerGap)
                     .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    buttonRow->AddStretchSpacer(1);
    auto cancelBtn = CreateButton("secCancel", 0, 0, 90, Theme::kControlHeight, options.cancelLabel);
    Theme::FitToLabel(cancelBtn, 90);
    Theme::StyleSecondary(cancelBtn);
    cancelBtn->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttonRow->AddChild(cancelBtn);
    auto saveBtn = CreateButton("secSave", 0, 0, 100, Theme::kControlHeight, Tr("Save"));
    Theme::FitToLabel(saveBtn, 100);
    Theme::StylePrimary(saveBtn);
    Theme::SetButtonIcon(saveBtn, "check");
    saveBtn->onClick = [dlg]() { dlg->CloseDialog(DialogResult::OK); };
    buttonRow->AddChild(saveBtn);
    dialog->AddChild(buttonRow);

    auto onSave = options.onSave;
    auto onClosed = options.onClosed;
    AccountSecurity start = options.current;
    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [state, keyBox, onSave, onClosed, start](DialogResult result) {
            struct AtEnd {
                std::function<void()> run;
                ~AtEnd() { if (run) run(); }
            } atEnd{ onClosed };
            if (result != DialogResult::OK || !onSave) return;
            AccountSecurity chosen = start;
            if (state->method) {
                const int index = state->method->GetSelectedIndex();
                chosen.method = index > 0 ? state->methods[static_cast<size_t>(index) - 1] : std::string();
                if (state->sign) chosen.sign = state->sign->IsChecked();
                if (state->encrypt) chosen.encrypt = state->encrypt->IsChecked();
                if (!chosen.method.empty() && !chosen.sign && !chosen.encrypt) chosen.method.clear();
            }
            if (keyBox) {
                const DropdownItem* item = keyBox->GetSelectedItem();
                chosen.openPgpKey = item ? item->value : std::string();
            }
            onSave(chosen);
        },
        parent);
}

} // namespace UltraMail
