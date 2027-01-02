// Apps/UltraAuthenticator/AuthenticatorWindow.cpp
// Author: UltraCanvas Framework / ULTRA OS

#include "AuthenticatorWindow.h"
#include "AddAccountDialog.h"
#include "BackupDialog.h"
#include "ChangePasswordDialog.h"
#include "EditAccountDialog.h"
#include "FormDialog.h"
#include "RecoverVaultDialog.h"
#include "RecoveryDialog.h"
#include "RevealSecretDialog.h"
#include "ScanAccountDialog.h"
#include "SettingsDialog.h"
#include "Theme.h"

#include "UltraCanvasClipboard.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasUtils.h"
#include "UltraCrypt/UltraCryptCore.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cmath>
#include <ctime>
#include <string>
#include <utility>

// ULTRAAUTHENTICATOR_VERSION comes from the build alone: CMake reads the first line of
// Docs/UltraAuthenticator/CHANGELOG.md (cmake/UltraCanvasVersion.cmake) and passes it as a
// compile definition. No fallback, so a build that lost it fails instead of
// showing a wrong number in the window title.
#ifndef ULTRAAUTHENTICATOR_VERSION
#error "ULTRAAUTHENTICATOR_VERSION is not defined: build through CMake, which reads it from Docs/UltraAuthenticator/CHANGELOG.md"
#endif

namespace UltraCanvas {
namespace Authenticator {

namespace {

// "123456" reads better as "123 456" at a glance, which is how every
// authenticator shows it and how people read it aloud while typing.
std::string GroupCode(const std::string& code) {
    if (code.size() == 6) return code.substr(0, 3) + " " + code.substr(3);
    if (code.size() == 8) return code.substr(0, 4) + " " + code.substr(4);
    return code;
}

// The placeholder must occupy the same width as a real code, or every card
// jumps sideways the moment the first refresh lands.
std::string CodePlaceholder(uint32_t digits) {
    return GroupCode(std::string(digits, '-'));
}

// What a hidden code looks like: one bullet per digit, grouped like the code.
// Built by hand because the bullet is three bytes in UTF-8 and GroupCode
// counts bytes.
std::string CodeMask(uint32_t digits) {
    const std::string bullet = "\xE2\x80\xA2";   // U+2022
    std::string out;
    const uint32_t groupAt = (digits == 8) ? 4 : 3;
    for (uint32_t i = 0; i < digits; ++i) {
        if (i == groupAt && (digits == 6 || digits == 8)) out += " ";
        out += bullet;
    }
    return out;
}

// A code is short-lived, but a copy of it is still wiped rather than left in
// freed memory, like every other secret-adjacent string in the app.
void WipeString(std::string& s) {
    if (!s.empty()) UltraCrypt_SecureZero(&s[0], s.size());
    s.clear();
}

int64_t NowUnix() {
    return static_cast<int64_t>(std::time(nullptr));
}

// Why the window locked by itself. A hand-edited settings file can hold a time
// that is no whole number of minutes.
std::string IdleReason(uint32_t seconds) {
    if (seconds < 60 || seconds % 60 != 0) return Tr("Locked because there was no input.");
    return TrN("Locked after {n} minute without input.", "Locked after {n} minutes without input.", seconds / 60);
}

// The second line of a card: the account name, plus the details worth knowing
// at a glance. SHA-1 is the default every service uses, so naming it on every
// card would be noise; anything else is unusual enough to show.
std::string SubtitleFor(const Otp::Parameters& params) {
    std::string text = params.accountName;
    if (params.type == Otp::Type::Hotp) {
        text += "  ·  " + TrF("counter {0}", params.counter);
    }
    if (params.algorithm != Otp::Algorithm::SHA1) {
        text += "  ·  " + std::string(Otp::AlgorithmName(params.algorithm));
    }
    if (params.digits != Otp::kDefaultDigits) {
        text += "  ·  " + TrN("{n} digit", "{n} digits", params.digits);
    }
    return text;
}

// The letter on a card's monogram: the first character of the service's
// name, upper-cased when it is a Latin letter. Whole UTF-8 sequences, so a
// name in Thai or Cyrillic shows its own first letter rather than a broken
// byte.
std::string MonogramText(const std::string& name) {
    if (name.empty()) return "?";
    const unsigned char lead = static_cast<unsigned char>(name[0]);
    size_t length = 1;
    if      ((lead & 0xE0) == 0xC0) length = 2;
    else if ((lead & 0xF0) == 0xE0) length = 3;
    else if ((lead & 0xF8) == 0xF0) length = 4;
    if (length > name.size()) return "?";
    std::string letter = name.substr(0, length);
    if (length == 1 && lead >= 'a' && lead <= 'z') {
        letter[0] = static_cast<char>(lead - 'a' + 'A');
    }
    return letter;
}

std::string CopyTooltip(bool isHotp, int64_t clearedAfter) {
    return isHotp ? TrF("Copy the last code made with \"{0}\"", Tr("Next code"))
                  : TrF("Copy the code (cleared from the clipboard after {0} s)", clearedAfter);
}

// An element that takes the room its row leaves, and gives way first.
void TakeTheRest(const std::shared_ptr<UltraCanvasUIElement>& e) {
    CSSLayout::BoxConstraints limits = e->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    limits.minWidth = CSSLayout::Dimension::Px(0);
    e->boxConstraints = limits;
    e->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
}

std::string DisplayName(const Otp::Parameters& params) {
    if (params.issuer.empty()) return params.accountName;
    return params.issuer + " — " + params.accountName;
}

} // namespace

AuthenticatorWindow::AuthenticatorWindow(UltraCanvasApplication& app,
                                         AccountStore& store,
                                         const Preferences& preferences,
                                         const std::string& preferencesPath)
    : app_(app), store_(store), prefs_(preferences), prefsPath_(preferencesPath) {}

AuthenticatorWindow::~AuthenticatorWindow() {
    if (timerRunning_) {
        app_.StopTimer(refreshTimer_);
        timerRunning_ = false;
    }
    // Usually a no-op (closing the window already did it). No status line to
    // report on by now: the window may be gone.
    statusLabel_.reset();
    ClearClipboardIfOurs();
    if (window_) {
        window_->onWindowClosing = nullptr;
        window_->onWindowMinimize = nullptr;
        window_->UnInstallWindowEventFilter("auth-activity");
    }
}

template <class Dialog>
void AuthenticatorWindow::ShowTracked(const std::shared_ptr<Dialog>& dialog) {
    ++modalDepth_;
    auto previous = dialog->onResult;
    dialog->onResult = [this, alive = std::weak_ptr<bool>(alive_), previous](DialogResult result) {
        if (!alive.expired()) {
            if (modalDepth_ > 0) --modalDepth_;
            // Time spent in the dialog was not idleness, even though none of
            // its input reached this window's filter.
            NoteActivity();
        }
        if (previous) previous(result);   // the dialog's own
    };
    dialog->ShowModal(window_.get());
}

bool AuthenticatorWindow::Create() {
    WindowConfig cfg;
    cfg.title     = "UltraAuthenticator " ULTRAAUTHENTICATOR_VERSION;
    cfg.width     = kWindowWidth;
    cfg.height    = kWindowHeight;
    cfg.x         = 140;
    cfg.y         = 140;
    cfg.resizable = false;
    cfg.type      = WindowType::Standard;

    window_ = CreateWindow(cfg);
    if (!window_) return false;

    Theme::SetFill(window_, Theme::PageBackground);

    window_->onWindowClosing = [this]() {
        // Drop the decrypted vault on close rather than waiting for process
        // teardown: the seeds should not outlive the window that needed them.
        if (timerRunning_) {
            app_.StopTimer(refreshTimer_);
            timerRunning_ = false;
        }
        // A code copied a moment ago does not outlive the app either.
        ClearClipboardIfOurs();
        store_.Close();
        app_.RequestExit();
        return true;
    };

    // Idle means no input *to this window*. Anything the user does here —
    // clicks, keys, even moving the pointer — resets the clock. The filter
    // never consumes; it only takes the time.
    window_->InstallEventFilter(
        "auth-activity",
        [this](const UCEvent&) { NoteActivity(); return false; },
        {UCEventType::MouseDown, UCEventType::MouseUp, UCEventType::MouseMove,
         UCEventType::MouseWheel, UCEventType::KeyDown, UCEventType::KeyUp});

    // Minimising is a signal that the user has stopped looking; lock now so
    // that nothing is on the cards when the window comes back.
    window_->onWindowMinimize = [this]() {
        if (prefs_.lockOnMinimize && modalDepth_ == 0) Lock(Tr("Locked because the window was minimised."));
    };
    // No onWindowRestore handler on purpose: the lock screen is put up by the
    // next Tick() once IsMinimized() is false again. Showing it from inside
    // the restore notification centred it on where the window *had* been
    // before the window manager finished putting it back.

    // The window is a column - band, actions, cards, status line - and each of
    // the first two a row: no element has a fixed place beside another one,
    // so a text that is longer in the person's language makes room for itself.
    const float margin = static_cast<float>(Theme::kMargin);
    window_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    // --- band: who this is, and the two things findable without reading ----
    auto band = Form::Row("auth-band", 12);
    band->layout.SetFlexWrap(CSSLayout::FlexWrap::NoWrap);
    band->size.height = CSSLayout::Dimension::Px(kBandHeight);
    band->SetPadding(0, margin);
    Theme::SetFill(band, Theme::CardBackground);
    UltraCanvasThemeFollow::Style(band, "rule", [](UltraCanvasContainer& c, const UltraCanvasTheme&) {
        c.SetBorderBottom(1.0f, Theme::Divider());
    });
    window_->AddChild(band);

    constexpr long kLogoSize = 40;
    auto logo = std::make_shared<UltraCanvasImageElement>("auth-logo", 0, 0, kLogoSize, kLogoSize);
    logo->LoadFromFile(
        NormalizePath(GetResourcesDir() + "media/appicon/UltraAuthenticator.png"));
    logo->SetFitMode(ImageFitMode::Contain);
    logo->layoutItem.SetFlexShrink(0);
    band->AddChild(logo);

    auto names = Form::Column("auth-names", 1);
    TakeTheRest(names);
    names->AddChild(Form::Title("auth-title", "UltraAuthenticator"));
    summaryLabel_ = Form::Caption("auth-summary", "");
    names->AddChild(summaryLabel_);
    band->AddChild(names);

    auto bandButtons = Form::Row("auth-band-buttons");
    bandButtons->layout.SetFlexWrap(CSSLayout::FlexWrap::NoWrap);
    band->AddChild(bandButtons);

    // Recovery from a forgotten master password, beside the settings: it is
    // set up once, like them, and matters on the day the password is gone.
    auto recoveryBtn = Form::Button("auth-recovery", Tr("Recovery"), 0);
    Theme::StyleButton(recoveryBtn, &Theme::GhostButton);
    recoveryBtn->SetTooltip(Tr("A way back in when the master password is forgotten"));
    recoveryBtn->onClick = [this]() { OpenRecoveryDialog(); };
    bandButtons->AddChild(recoveryBtn);

    auto settingsBtn = std::make_shared<UltraCanvasButton>(
        "auth-settings", 0, 0, Theme::kIconButton + 4, Theme::kButtonHeight);
    Theme::StyleIconButton(settingsBtn, "settings", Tr("Settings"));
    settingsBtn->layoutItem.SetFlexShrink(0);
    settingsBtn->onClick = [this]() { OpenSettingsDialog(); };
    bandButtons->AddChild(settingsBtn);

    // Lock sits alone at the far right: it is the one action that should be
    // findable without reading, when someone is leaving the desk.
    auto lockBtn = Form::Button("auth-lock", Tr("Lock"), Theme::kButtonLock);
    Theme::StyleSecondary(lockBtn, "lock");
    lockBtn->SetTooltip(Tr("Lock now: the master password is needed to show codes again"));
    lockBtn->onClick = [this]() { Lock(Tr("Locked by request.")); };
    bandButtons->AddChild(lockBtn);

    // --- actions -------------------------------------------------------------
    // Adding an account at the left, scanning first: it is how an account is
    // normally added, and typing a 32-character key is the fallback, not the
    // default. Things that act on the vault rather than on one account sit at
    // the right, quieter (no frame until the pointer is over them) - in a
    // second line where a language's words are too long for one.
    auto adding = Form::Row("auth-adding");
    auto scanBtn = Form::Button("auth-scan", Tr("Scan QR code"), Theme::kButtonScan);
    Theme::StylePrimary(scanBtn, "scan");
    scanBtn->onClick = [this]() { OpenScanAccountDialog(); };
    adding->AddChild(scanBtn);

    auto addBtn = Form::Button("auth-add", Tr("Enter key"), Theme::kButtonEnterKey);
    Theme::StyleSecondary(addBtn, "key");
    addBtn->SetTooltip(Tr("Type the setup key a service shows instead of its QR code"));
    addBtn->onClick = [this]() { OpenAddAccountDialog(); };
    adding->AddChild(addBtn);

    auto vault = Form::Row("auth-vault");
    auto pwBtn = Form::Button("auth-pw", Tr("Password…"), Theme::kButtonPassword);
    Theme::StyleButton(pwBtn, &Theme::GhostButton, "password");
    pwBtn->SetTooltip(Tr("Change master password"));
    pwBtn->onClick = [this]() { OpenChangePasswordDialog(); };
    vault->AddChild(pwBtn);

    auto backupBtn = Form::Button("auth-backup", Tr("Back up…"), Theme::kButtonBackup);
    Theme::StyleButton(backupBtn, &Theme::GhostButton, "backup");
    backupBtn->SetTooltip(Tr("Save every account to an encrypted backup file"));
    backupBtn->onClick = [this]() { OpenBackupDialog(); };
    vault->AddChild(backupBtn);

    auto restoreBtn = Form::Button("auth-restore", Tr("Restore…"), Theme::kButtonRestore);
    Theme::StyleButton(restoreBtn, &Theme::GhostButton, "restore");
    restoreBtn->SetTooltip(Tr("Add the accounts from a backup file"));
    restoreBtn->onClick = [this]() { OpenRestoreDialog(); };
    vault->AddChild(restoreBtn);

    auto actions = Form::Ends("auth-actions", adding, vault);
    actions->SetMargin(18, margin, 18, margin);
    window_->AddChild(actions);

    // --- the cards -------------------------------------------------------------
    // The list scrolls, so the account count is not capped by window height.
    listContainer_ = CreateScrollableContainer("auth-list", 0, 0, 0, 0);
    {
        // The cards are laid out to the list's width less the vertical bar;
        // a horizontal bar would only ever be a pixel of rounding.
        ContainerStyle style = listContainer_->GetContainerStyle();
        style.autoShowHorizontalScrollbar = false;
        listContainer_->SetContainerStyle(style);
    }
    listContainer_->SetMargin(0, margin, 8, margin);
    {
        CSSLayout::BoxConstraints limits;
        limits.minHeight = CSSLayout::Dimension::Px(0);
        listContainer_->boxConstraints = limits;
    }
    listContainer_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    window_->AddChild(listContainer_);

    // --- status line, at the foot --------------------------------------------
    auto footer = Form::Column("auth-footer", 0);
    {
        CSSLayout::BoxConstraints limits;
        limits.minHeight = CSSLayout::Dimension::Px(kFooterHeight);
        footer->boxConstraints = limits;
    }
    footer->SetPadding(7, margin);
    Theme::SetFill(footer, Theme::CardBackground);
    UltraCanvasThemeFollow::Style(footer, "rule", [](UltraCanvasContainer& c, const UltraCanvasTheme&) {
        c.SetBorderTop(1.0f, Theme::Divider());
    });
    window_->AddChild(footer);

    // More than one line where it has to be: a message with a file's path.
    statusLabel_ = Form::Text("auth-status", "", Theme::kSizeSecondary, Theme::TextMuted);
    statusLabel_->SetWrap(TextWrap::WrapWordChar);
    footer->AddChild(statusLabel_);

    // The empty state: a heading and one line on how to begin, centred in
    // the list where the cards will be.
    emptyBox_ = Form::Column("auth-empty-box", 6);
    emptyBox_->SetMargin(96, 0, 0, 0);
    auto emptyLabel = Form::Text("auth-empty", Tr("No accounts yet"), Theme::kSizeHeading, Theme::TextPrimary, FontWeight::Bold);
    emptyLabel->SetAlignment(TextAlignment::Center);
    emptyBox_->AddChild(emptyLabel);
    auto emptyHint = Form::Text("auth-empty-hint",
                                TrF("Use \"{0}\" or \"{1}\" above to add your first one.", Tr("Scan QR code"), Tr("Enter key")),
                                Theme::kSizeBody, Theme::TextSecondary);
    emptyHint->SetAlignment(TextAlignment::Center);
    emptyBox_->AddChild(emptyHint);
    listContainer_->AddChild(emptyBox_);

    if (store_.IsLocked()) {
        // Launched over an existing vault that has not been opened yet: the
        // window comes up locked and Show() puts the lock screen over it, so
        // the first unlock is the same throttled path as every later one.
        // Nothing about the accounts is rendered before the password.
        locked_ = true;
        lockMessage_ = Tr("Enter your master password to unlock your accounts.");
        ShowEmptyState(false);
        SetSummary(Tr("Locked"));
        SetStatus(Tr("Locked."));
    } else {
        RebuildRows();
    }
    NoteActivity();

    // One periodic timer drives every row and the auto-lock. 1 Hz is the
    // coarsest rate that still makes the countdown look live.
    refreshTimer_ = app_.StartTimer(1000, true, [this](TimerId) { Tick(); });
    timerRunning_ = true;

    return true;
}

void AuthenticatorWindow::Show() {
    if (window_) window_->Show();
    if (locked_ && !lockDialog_) ShowLockScreen();
}

void AuthenticatorWindow::SetStatus(const std::string& text, bool isError) {
    if (!statusLabel_) return;
    statusLabel_->SetText(text);
    Theme::SetInk(statusLabel_, isError ? Theme::Danger : Theme::TextMuted);
}

void AuthenticatorWindow::SetSummary(const std::string& text) {
    if (summaryLabel_) summaryLabel_->SetText(text);
}

void AuthenticatorWindow::ShowEmptyState(bool show) {
    if (emptyBox_) emptyBox_->SetVisible(show);
}

void AuthenticatorWindow::NoteActivity() {
    lastActivity_ = NowUnix();
}

// ---------------------------------------------------------------------------
// The clock
// ---------------------------------------------------------------------------

void AuthenticatorWindow::Tick() {
    const int64_t now = NowUnix();

    // Before anything else, locked or not: the clipboard's 30 seconds run on
    // wall time, whatever the window is doing.
    if (clipboardClearAt_ != 0 && now >= clipboardClearAt_) ClearClipboardIfOurs();

    if (locked_) {
        if (lockDialog_) {
            lockDialog_->Tick();
        } else if (window_ && !window_->IsMinimized()) {
            // Wait one extra tick after a restore. The window manager can
            // park a window it is un-iconifying at a temporary position for
            // a few hundred milliseconds before moving it back; a dialog
            // centred during that moment lands wherever the parent was
            // parked, clamped to the screen edge.
            if (++ticksSinceRestore_ >= 2) ShowLockScreen();
        } else {
            ticksSinceRestore_ = 0;
        }
        return;
    }

    // No auto-lock while a dialog is open; see ShowTracked.
    if (modalDepth_ == 0) {
        if (prefs_.lockOnMinimize && window_ && window_->IsMinimized()) {
            // Belt and braces for a platform that never delivers the minimise
            // event: the state is polled as well.
            Lock(Tr("Locked because the window was minimised."));
            return;
        }
        if (prefs_.idleLockSeconds > 0 &&
            now - lastActivity_ >= static_cast<int64_t>(prefs_.idleLockSeconds)) {
            Lock(IdleReason(prefs_.idleLockSeconds));
            return;
        }
    }

    RefreshCodes();
    RefreshCopyButtons(now);
}

// ---------------------------------------------------------------------------
// Locking
// ---------------------------------------------------------------------------

void AuthenticatorWindow::Lock(const std::string& reason) {
    if (locked_) return;
    locked_      = true;
    lockMessage_ = reason + " " + Tr("Enter your master password to show the codes again.");

    // Order: take the codes off the screen, then drop the vault. Nothing on a
    // card survives the first step, and nothing in memory survives the second.
    ClearRows();
    ClearClipboardIfOurs();
    ShowEmptyState(false);
    SetSummary(Tr("Locked"));
    SetStatus(Tr("Locked."));
    store_.Lock();

    ticksSinceRestore_ = 0;
    if (window_ && !window_->IsMinimized()) ShowLockScreen();
}

void AuthenticatorWindow::ShowLockScreen() {
    if (lockDialog_) return;

    auto dialog = std::make_shared<LockScreenDialog>();
    lockDialog_ = dialog;

    dialog->onQueryWait = [this]() {
        return store_.SecondsUntilUnlockAllowed(NowUnix());
    };
    dialog->onUnlock = [this](const std::string& password) -> std::string {
        UltraCryptSecureBuffer pw(password.data(), password.size());
        StoreResult unlocked = store_.Unlock(pw, NowUnix());
        if (!unlocked) return unlocked.message;
        return std::string();
    };
    dialog->onQuit = [this]() {
        ClearClipboardIfOurs();
        store_.Close();
        app_.RequestExit();
    };
    dialog->onForgot = [this]() { OpenRecoverVaultDialog(); };
    dialog->onResult = [this, alive = std::weak_ptr<bool>(alive_)](DialogResult result) {
        if (alive.expired()) return;
        lockDialog_.reset();
        if (result != DialogResult::OK) return;   // quit; the app is exiting
        locked_ = false;
        lockMessage_.clear();
        NoteActivity();
        SetStatus("");
        RebuildRows();
    };

    dialog->CreateLockScreenDialog(lockMessage_);
    dialog->ShowModal(window_.get());
}

// ---------------------------------------------------------------------------
// Rows
// ---------------------------------------------------------------------------

void AuthenticatorWindow::ClearRows() {
    if (!listContainer_) return;
    for (Row& row : rows_) {
        // Removing the card takes its children with it; the card is the only
        // thing the container knows about.
        if (row.card) listContainer_->RemoveChild(row.card);
        WipeString(row.hotpCode);
    }
    rows_.clear();
}

void AuthenticatorWindow::RebuildRows() {
    if (!window_ || !listContainer_) return;
    ClearRows();

    std::vector<Account> accounts;
    StoreResult listed = store_.List(accounts);
    if (!listed) {
        SetStatus(listed.message, true);
        ShowEmptyState(false);
        return;
    }

    ShowEmptyState(accounts.empty());
    SetSummary(accounts.empty() ? Tr("No accounts yet")
                                : TrN("{n} account", "{n} accounts", static_cast<long long>(accounts.size())));

    const long cardWidth = kWindowWidth - 2 * Theme::kMargin - 22;  // scrollbar

    for (size_t i = 0; i < accounts.size(); ++i) {
        const Account& account = accounts[i];
        const long y = static_cast<long>(i) *
                       (Theme::kCardHeight + Theme::kCardGap);
        const std::string id = "row" + std::to_string(i);

        Row row;
        row.key    = account.key;
        row.params = account.params;
        row.isHotp = (account.params.type == Otp::Type::Hotp);

        row.card = std::make_shared<UltraCanvasContainer>(
            id + "-card", 0, y, cardWidth, Theme::kCardHeight);
        Theme::ApplyCard(row.card);
        DisableScrollbars(row.card);
        // A row: the monogram, the names over the code, the icon buttons, and
        // the ring (or "Next code") at the right end.
        row.card->layout.SetFlexRow().SetFlexGap(14).SetFlexAlignItems(CSSLayout::AlignItems::Center);
        // The ring's box is wider than the ring it draws (see Theme::kRingBox);
        // this puts the visible ring a card padding in from the right edge.
        row.card->SetPadding(0, row.isHotp ? static_cast<float>(Theme::kCardPadding) : 5.0f,
                             0, static_cast<float>(Theme::kCardPadding));
        listContainer_->AddChild(row.card);

        // --- identity -----------------------------------------------------
        const std::string issuerText = account.params.issuer.empty()
                                           ? account.params.accountName
                                           : account.params.issuer;
        row.monogram = std::make_shared<UltraCanvasBadge>(
            id + "-mono", 0, 0, Theme::kMonogramSize, Theme::kMonogramSize);
        row.monogram->layoutItem.SetFlexShrink(0);
        {
            BadgeStyle style = row.monogram->GetStyle();
            style.height     = static_cast<float>(Theme::kMonogramSize);
            style.minWidth   = static_cast<float>(Theme::kMonogramSize);
            style.paddingH   = 0.0f;
            style.fontSize   = 16.0f;
            style.fontFamily = Theme::kUiFont;
            row.monogram->SetStyle(style);
        }
        UltraCanvasThemeFollow::Style(row.monogram, "look",
            [issuerText](UltraCanvasBadge& mono, const UltraCanvasTheme&) {
                const Theme::MonogramLook look = Theme::MonogramLookFor(issuerText);
                BadgeStyle style  = mono.GetStyle();
                style.textColor   = look.ink;
                style.borderColor = look.border;
                style.borderWidth = look.borderWidth;
                mono.SetStyle(style);
                mono.SetColor(look.fill);
            });
        row.monogram->SetText(MonogramText(issuerText));
        row.card->AddChild(row.monogram);

        auto texts = Form::Column(id + "-texts", 0);
        TakeTheRest(texts);
        row.card->AddChild(texts);

        row.issuerLabel = std::make_shared<UltraCanvasLabel>(id + "-issuer", 0, 0, 0, 0, issuerText);
        row.issuerLabel->SetFont(Theme::kUiFont, Theme::kSizeBody,
                                 FontWeight::Bold);
        Theme::SetInk(row.issuerLabel, Theme::TextPrimary);
        texts->AddChild(row.issuerLabel);

        row.accountLabel = std::make_shared<UltraCanvasLabel>(id + "-account", 0, 0, 0, 0, SubtitleFor(account.params));
        row.accountLabel->SetFont(Theme::kUiFont, Theme::kSizeSecondary);
        Theme::SetInk(row.accountLabel, Theme::TextSecondary);
        texts->AddChild(row.accountLabel);

        // --- code ---------------------------------------------------------
        // The code, its copy button right after it - wherever the text ends in
        // the monospaced face the platform gave us - and a word on it.
        auto codeRow = Form::Row(id + "-code-row", 6);
        codeRow->layout.SetFlexWrap(CSSLayout::FlexWrap::NoWrap);
        codeRow->SetMargin(4, 0, 0, 0);
        texts->AddChild(codeRow);

        row.codeLabel = std::make_shared<UltraCanvasLabel>(id + "-code", 0, 0, 0, 0, CodePlaceholder(account.params.digits));
        row.codeLabel->SetFont(Theme::kCodeFont, Theme::kSizeCode,
                               FontWeight::Bold);
        row.codeLabel->layoutItem.SetFlexShrink(0);
        Theme::SetInk(row.codeLabel, Theme::CodeText);
        if (prefs_.hideCodes) {
            // A label with a click handler reports the hand cursor, which is
            // the affordance: the mask is something to click.
            const std::string key = account.key;
            row.codeLabel->onClick = [this, key]() { RevealRow(key); };
            row.codeLabel->SetTooltip(Tr("Click to show the code"));
        }
        codeRow->AddChild(row.codeLabel);

        const auto iconButton = [&id](const char* suffix) {
            auto button = std::make_shared<UltraCanvasButton>(id + suffix, 0, 0, Theme::kIconButton, Theme::kIconButton);
            button->layoutItem.SetFlexShrink(0);
            return button;
        };
        const std::string key = account.key;

        row.copyButton = iconButton("-copy");
        Theme::StyleIconButton(row.copyButton, "copy", CopyTooltip(row.isHotp, kClipboardSeconds));
        row.copyButton->onClick = [this, key]() { CopyCode(key); };
        codeRow->AddChild(row.copyButton);

        // As wide as the room up to the icon buttons, in two lines where that
        // is not enough.
        row.countdownLabel = Form::Text(id + "-left", "", Theme::kSizeSecondary, Theme::TextMuted, FontWeight::Bold);
        TakeTheRest(row.countdownLabel);
        codeRow->AddChild(row.countdownLabel);

        // --- actions ------------------------------------------------------
        // Icon buttons, the same on every card. The tooltip names each one.
        auto actions = Form::Row(id + "-actions", 4);
        actions->layout.SetFlexWrap(CSSLayout::FlexWrap::NoWrap);
        row.card->AddChild(actions);

        row.editButton = iconButton("-edit");
        Theme::StyleIconButton(row.editButton, "edit", Tr("Edit name and settings"));
        row.editButton->onClick = [this, key]() { OpenEditAccountDialog(key); };
        actions->AddChild(row.editButton);

        row.revealButton = iconButton("-reveal");
        Theme::StyleIconButton(row.revealButton, "show",
                               Tr("Show the setup key, to add this account elsewhere"));
        row.revealButton->onClick = [this, key]() { OpenRevealSecretDialog(key); };
        actions->AddChild(row.revealButton);

        row.removeButton = iconButton("-del");
        Theme::StyleIconButton(row.removeButton, "delete", Tr("Remove this account"),
                               /*danger=*/true);
        row.removeButton->onClick = [this, key]() { RemoveAccount(key); };
        actions->AddChild(row.removeButton);

        if (row.isHotp) {
            // A counter-based code is only produced on demand: generating one
            // spends it, so it must be an explicit action, never a timer tick.
            row.actionButton = Form::Button(id + "-next", Tr("Next code"), Theme::kButtonNext);
            Theme::StyleSecondary(row.actionButton, "next");
            row.actionButton->SetTooltip(
                Tr("Make the next code. Each one counts: the service expects them in order"));
            row.actionButton->onClick = [this, key]() { AdvanceHotpRow(key); };
            row.card->AddChild(row.actionButton);
        } else {
            // The ring empties as the time step runs out, with the seconds
            // left in its centre — the number is the real signal, the colour
            // and the arc the glanceable one. A display, not a control:
            // disabled, or a click on it would set its value. Its box keeps
            // its place on the card while the ring is hidden, and carries the
            // gauge's own lower padding, so the ring stands in the middle.
            auto ringBox = Form::Row(id + "-ring-box", 0);
            ringBox->layout.SetFlexWrap(CSSLayout::FlexWrap::NoWrap);
            ringBox->size.width  = CSSLayout::Dimension::Px(Theme::kRingBox);
            ringBox->size.height = CSSLayout::Dimension::Px(Theme::kRingBox);
            ringBox->SetMargin(0, 0, 10, 0);
            row.card->AddChild(ringBox);

            row.countdownRing = std::make_shared<UltraCanvasGaugeDiagramElement>(
                id + "-ring", 0, 0, Theme::kRingBox, Theme::kRingBox);
            row.countdownRing->layoutItem.SetFlexShrink(0);
            row.countdownRing->SetMode(GaugeMode::CircularRing);
            row.countdownRing->SetMinValue(0.0);
            row.countdownRing->SetMaxValue(static_cast<double>(account.params.periodSeconds));
            row.countdownRing->SetValue(0.0);
            row.countdownRing->SetDecimalPlaces(0);
            row.countdownRing->SetRingThickness(4.0f);
            // The ring's own colour and its number's are the countdown's,
            // set with every tick (RefreshCodes).
            UltraCanvasThemeFollow::Style(row.countdownRing, "track",
                [](UltraCanvasGaugeDiagramElement& ring, const UltraCanvasTheme&) {
                    ring.SetTrackColor(Theme::CountdownTrack());
                    ring.SetGaugeColor(Theme::CountdownCalm());
                    ring.SetTextColor(Theme::TextPrimary());
                });
            row.countdownRing->SetDisabled(true);
            row.countdownRing->SetVisible(false);   // until the first code lands
            ringBox->AddChild(row.countdownRing);
        }

        rows_.push_back(std::move(row));
    }

    RefreshCodes();
}

void AuthenticatorWindow::RefreshCodes() {
    if (!store_.IsOpen()) return;

    const int64_t now = NowUnix();
    for (Row& row : rows_) {
        const bool hidden = prefs_.hideCodes && now >= row.revealedUntil;

        if (row.isHotp) {
            // Nothing to tick: an HOTP code changes only when "Next code" is
            // pressed, and showing one until then would imply it is still
            // valid. In hidden mode the code shown by that press is masked
            // again once its reveal window closes.
            if (hidden && row.revealedUntil != 0) {
                row.revealedUntil = 0;
                if (row.codeLabel) row.codeLabel->SetText(CodeMask(row.params.digits));
                if (row.countdownLabel) row.countdownLabel->SetText("");
            } else if (hidden && row.codeLabel &&
                       row.codeLabel->GetText() == CodePlaceholder(row.params.digits)) {
                row.codeLabel->SetText(CodeMask(row.params.digits));
            }
            continue;
        }

        if (hidden) {
            // Not even generated: a hidden code costs no decryption.
            if (row.codeLabel) row.codeLabel->SetText(CodeMask(row.params.digits));
            if (row.countdownRing) row.countdownRing->SetVisible(false);
            if (row.countdownLabel) {
                row.countdownLabel->SetText(Tr("click to show"));
                Theme::SetInk(row.countdownLabel, Theme::TextMuted);
            }
            continue;
        }

        std::string code;
        uint32_t remaining = 0;
        StoreResult generated = store_.GenerateTotp(row.key, now, code, remaining);
        if (!generated) {
            if (row.codeLabel) {
                row.codeLabel->SetText(CodePlaceholder(row.params.digits));
            }
            if (row.countdownLabel) row.countdownLabel->SetText("");
            if (row.countdownRing) row.countdownRing->SetVisible(false);
            SetStatus(generated.message, true);
            continue;
        }
        if (row.codeLabel) row.codeLabel->SetText(GroupCode(code));
        if (row.countdownLabel) row.countdownLabel->SetText("");
        if (row.countdownRing) {
            const Color color = Theme::CountdownColor(remaining);
            row.countdownRing->SetValue(static_cast<double>(remaining));
            row.countdownRing->SetGaugeColor(color);
            row.countdownRing->SetTextColor(color);
            row.countdownRing->SetTooltip(TrN("{n} second until the next code",
                                              "{n} seconds until the next code", remaining));
            row.countdownRing->SetVisible(true);
        }
    }
}

void AuthenticatorWindow::RevealRow(const std::string& key) {
    if (!prefs_.hideCodes) return;
    for (Row& row : rows_) {
        if (row.key != key) continue;
        // A hidden HOTP card has nothing to reveal: its code exists only once
        // "Next code" produces it, and that press shows it (AdvanceHotpRow).
        // Clicking the mask must not spend a counter, so it does nothing.
        if (row.isHotp) return;
        row.revealedUntil = NowUnix() + kRevealSeconds;
    }
    RefreshCodes();
}

void AuthenticatorWindow::AdvanceHotpRow(const std::string& key) {
    std::string code;
    StoreResult advanced = store_.AdvanceHotp(key, code);
    if (!advanced) {
        SetStatus(advanced.message, true);
        return;
    }
    const int64_t now = NowUnix();
    for (Row& row : rows_) {
        if (row.key != key) continue;
        if (row.codeLabel) row.codeLabel->SetText(GroupCode(code));
        // Kept so the copy button can copy this code - even once hidden mode
        // has masked it again - without spending another counter.
        WipeString(row.hotpCode);
        row.hotpCode = code;
        if (row.countdownLabel) {
            row.countdownLabel->SetText(Tr("used once"));
            Theme::SetInk(row.countdownLabel, Theme::TextMuted);
        }
        // The stored counter has moved on; keep the subtitle honest.
        row.params.counter += 1;
        if (row.accountLabel) {
            row.accountLabel->SetText(SubtitleFor(row.params));
        }
        // In hidden mode the freshly produced code is on screen for the same
        // window a click would give, then masked again.
        row.revealedUntil = prefs_.hideCodes ? now + kRevealSeconds : 0;
    }
    SetStatus("");
}

// ---------------------------------------------------------------------------
// Copying
// ---------------------------------------------------------------------------

void AuthenticatorWindow::CopyCode(const std::string& key) {
    Row* row = nullptr;
    for (Row& r : rows_) {
        if (r.key == key) { row = &r; break; }
    }
    if (!row || !store_.IsOpen()) return;

    std::string code;
    uint32_t remaining = 0;
    if (row->isHotp) {
        // Copying never spends a counter: it copies the code "Next code"
        // produced, and there is nothing to copy until it has been pressed.
        if (row->hotpCode.empty()) {
            SetStatus(TrF("Press \"{0}\" first: a counter-based code is only made when it is needed.",
                          Tr("Next code")), true);
            return;
        }
        code = row->hotpCode;
    } else {
        // Generated now, not read off the card, so the copy is current even
        // in hidden-codes mode, where the card shows only dots.
        StoreResult generated = store_.GenerateTotp(row->key, NowUnix(), code, remaining);
        if (!generated) {
            SetStatus(generated.message, true);
            return;
        }
    }

    // Marked secret, so a clipboard history that honours the platform's
    // marker (KDE's Klipper, Windows' Win+V, macOS' managers, UltraClipboard)
    // does not keep it. The timed clear below only empties the clipboard; it
    // cannot reach into a history that ignored the marker.
    if (!SetClipboardText(code, ClipboardHint::Secret)) {
        WipeString(code);
        SetStatus(Tr("The clipboard is not available."), true);
        return;
    }
    WipeString(clipboardCode_);
    clipboardCode_   = code;
    clipboardClearAt_ = NowUnix() + kClipboardSeconds;
    WipeString(code);

    const std::string name = row->params.issuer.empty() ? row->params.accountName
                                                        : row->params.issuer;
    SetStatus(row->isHotp
                  ? TrF("{0}: code copied. The clipboard is cleared in {1} s.", name, kClipboardSeconds)
                  : TrF("{0}: code copied, valid for {1} s more. The clipboard is cleared in {2} s.",
                        name, remaining, kClipboardSeconds));

    // The button says it worked: a tick for a moment, then the copy icon.
    for (Row& r : rows_) {
        if (!r.copyButton) continue;
        const bool thisOne = (&r == row);
        r.copiedUntil = thisOne ? NowUnix() + kCopiedSeconds : 0;
        r.copyButton->SetIcon(Theme::IconPath(thisOne ? "copied" : "copy"));
        r.copyButton->SetTooltip(thisOne ? Tr("Copied") : CopyTooltip(r.isHotp, kClipboardSeconds));
    }
}

void AuthenticatorWindow::RefreshCopyButtons(int64_t now) {
    for (Row& row : rows_) {
        if (row.copiedUntil == 0 || now < row.copiedUntil || !row.copyButton) continue;
        row.copiedUntil = 0;
        row.copyButton->SetIcon(Theme::IconPath("copy"));
        row.copyButton->SetTooltip(CopyTooltip(row.isHotp, kClipboardSeconds));
    }
}

void AuthenticatorWindow::ClearClipboardIfOurs() {
    if (clipboardCode_.empty()) { clipboardClearAt_ = 0; return; }
    // Only our own code is taken back. Anything copied since - a password,
    // a paragraph - belongs to the user and stays.
    std::string current;
    if (GetClipboardText(current) && current == clipboardCode_) {
        SetClipboardText("");
        if (!locked_) SetStatus(Tr("Clipboard cleared."));
    }
    WipeString(current);
    WipeString(clipboardCode_);
    clipboardClearAt_ = 0;
}

// ---------------------------------------------------------------------------
// Dialogs
// ---------------------------------------------------------------------------

void AuthenticatorWindow::RemoveAccount(const std::string& key) {
    // Deleting an account destroys a second factor, so it is confirmed rather
    // than done on a single click.
    ++modalDepth_;
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Remove \"{0}\"?\n\n"
            "You will not be able to sign in with this account's codes again "
            "unless you still have its setup key or recovery codes.", key),
        Tr("Remove account"),
        [this, key, alive = std::weak_ptr<bool>(alive_)](bool confirmed) {
            if (alive.expired()) return;
            if (modalDepth_ > 0) --modalDepth_;
            NoteActivity();
            if (!confirmed) return;
            StoreResult removed = store_.Remove(key);
            if (!removed) {
                SetStatus(removed.message, true);
                return;
            }
            SetStatus("");
            RebuildRows();
        },
        window_.get());
}

void AuthenticatorWindow::OpenAddAccountDialog() {
    auto dialog = std::make_shared<AddAccountDialog>();
    dialog->onAccept = [this](const std::string& uri) -> std::string {
        std::string key;
        StoreResult added = store_.AddFromUri(uri, key);
        if (!added) return added.message;
        RebuildRows();
        SetStatus(TrF("Added \"{0}\".", key));
        return std::string();
    };
    dialog->CreateAddAccountDialog();
    ShowTracked(dialog);
}

void AuthenticatorWindow::OpenScanAccountDialog() {
    auto dialog = std::make_shared<ScanAccountDialog>(app_);
    // Deliberately the same handler as manual entry: a scanned URI gets no
    // shortcut past the parser that typed keys go through.
    dialog->onScanned = [this](const std::string& uri) -> std::string {
        std::string key;
        StoreResult added = store_.AddFromUri(uri, key);
        if (!added) return added.message;
        RebuildRows();
        SetStatus(TrF("Added \"{0}\".", key));
        return std::string();
    };
    dialog->CreateScanAccountDialog();
    ShowTracked(dialog);
}

void AuthenticatorWindow::OpenSettingsDialog() {
    auto dialog = std::make_shared<SettingsDialog>();
    dialog->onSave = [this](const Preferences& edited) { ApplyPreferences(edited); };
    dialog->CreateSettingsDialog(prefs_);
    ShowTracked(dialog);
}

void AuthenticatorWindow::ApplyPreferences(const Preferences& edited) {
    const bool hideChanged = (edited.hideCodes != prefs_.hideCodes);
    prefs_ = edited;
    if (!prefs_.Save(prefsPath_)) {
        SetStatus(TrF("The settings apply until you quit, but they could not be saved to {0}", prefsPath_), true);
    } else {
        SetStatus(Tr("Settings saved."));
    }
    // The card click handlers exist only in hidden mode, so a change of that
    // setting is a rebuild, not a refresh.
    if (hideChanged) {
        RebuildRows();
    } else {
        RefreshCodes();
    }
}

void AuthenticatorWindow::OpenBackupDialog() {
    auto dialog = std::make_shared<BackupDialog>(BackupDialog::Mode::Export);
    dialog->onConfirm = [this](const std::string& master,
                               const std::string& passphrase) -> std::string {
        // Check this here, not only in ExportAll. The authoritative refusal
        // lives with the data, but it fires after the file picker — so relying
        // on it alone would make the user choose a save location, watch the
        // dialog close, and then find the rejection in the status line with
        // the fields gone.
        if (master == passphrase) {
            return Tr("The backup passphrase must be different from your master password.");
        }

        // Copy what the handler needs before the dialog wipes its widgets;
        // the file picker is asynchronous and returns after this call.
        auto masterCopy = std::make_shared<UltraCryptSecureBuffer>(
            master.data(), master.size());
        auto passCopy = std::make_shared<UltraCryptSecureBuffer>(
            passphrase.data(), passphrase.size());

        FileDialogOptions opts;
        opts.title = Tr("Save account backup");
        opts.defaultFileName = "accounts.ucaexport";
        opts.AddFilter(Tr("UltraAuthenticator backup"), "ucaexport");
        opts.parentWindow = window_.get();

        // The picker is a dialog too, as far as the auto-lock is concerned.
        ++modalDepth_;
        UltraCanvasFileLoader::SaveFileDialog(
            opts, [this, masterCopy, passCopy, alive = std::weak_ptr<bool>(alive_)](
                      DialogResult result, const std::string& path) {
                if (alive.expired()) return;   // the two copies wipe themselves
                if (modalDepth_ > 0) --modalDepth_;
                NoteActivity();
                if (result != DialogResult::OK || path.empty()) {
                    masterCopy->Clear();
                    passCopy->Clear();
                    return;
                }
                size_t count = 0;
                StoreResult exported =
                    store_.ExportAll(*masterCopy, *passCopy, path, count);
                masterCopy->Clear();
                passCopy->Clear();
                if (!exported) {
                    SetStatus(exported.message, true);
                    return;
                }
                SetStatus(TrF(TrN("Backed up {n} account to {0}", "Backed up {n} accounts to {0}",
                                  static_cast<long long>(count)), path));
            });
        // The picker decides the outcome, so nothing to report here. Errors
        // from the export itself land in the status line above.
        return std::string();
    };
    dialog->CreateBackupDialog();
    ShowTracked(dialog);
}

void AuthenticatorWindow::OpenRestoreDialog() {
    auto dialog = std::make_shared<BackupDialog>(BackupDialog::Mode::Import);
    dialog->onConfirm = [this](const std::string&,
                               const std::string& passphrase) -> std::string {
        auto passCopy = std::make_shared<UltraCryptSecureBuffer>(
            passphrase.data(), passphrase.size());

        FileDialogOptions opts;
        opts.title = Tr("Open account backup");
        opts.AddFilter(Tr("UltraAuthenticator backup"), "ucaexport");
        opts.parentWindow = window_.get();

        ++modalDepth_;
        UltraCanvasFileLoader::OpenFileDialog(
            opts, [this, passCopy, alive = std::weak_ptr<bool>(alive_)](
                      DialogResult result, const std::string& path) {
                if (alive.expired()) return;   // the copy wipes itself
                if (modalDepth_ > 0) --modalDepth_;
                NoteActivity();
                if (result != DialogResult::OK || path.empty()) {
                    passCopy->Clear();
                    return;
                }
                AccountStore::ImportSummary summary;
                StoreResult imported =
                    store_.ImportAll(*passCopy, path, summary);
                passCopy->Clear();
                if (!imported) {
                    SetStatus(imported.message, true);
                    return;
                }
                RebuildRows();

                // Report every category. "Restored 38" while silently dropping
                // two would be indistinguishable from restoring all forty.
                std::string message = TrN("Restored {n} account.", "Restored {n} accounts.",
                                          static_cast<long long>(summary.added));
                if (summary.skippedExisting > 0) {
                    message += " " + TrN("{n} was here already and stays as it is.",
                                         "{n} were here already and stay as they are.",
                                         static_cast<long long>(summary.skippedExisting));
                }
                if (summary.rejected > 0) {
                    message += " " + TrN("{n} could not be read.", "{n} could not be read.",
                                         static_cast<long long>(summary.rejected));
                }
                SetStatus(message, summary.rejected > 0);
            });
        return std::string();
    };
    dialog->CreateBackupDialog();
    ShowTracked(dialog);
}

void AuthenticatorWindow::OpenEditAccountDialog(const std::string& key) {
    // Seed the form from what is on screen rather than re-reading the vault:
    // the row already holds the parameters, and re-reading would decrypt an
    // entry for no reason.
    const Otp::Parameters* current = nullptr;
    for (const Row& row : rows_) {
        if (row.key == key) { current = &row.params; break; }
    }
    if (!current) {
        SetStatus(Tr("That account is no longer in the list."), true);
        return;
    }

    auto dialog = std::make_shared<EditAccountDialog>();
    dialog->onAccept = [this, key](const Otp::Parameters& edited) -> std::string {
        std::string newKey;
        StoreResult updated = store_.Update(key, edited, newKey);
        if (!updated) return updated.message;
        RebuildRows();
        SetStatus(newKey == key ? TrF("Saved \"{0}\".", newKey) : TrF("Renamed to \"{0}\".", newKey));
        return std::string();
    };
    dialog->CreateEditAccountDialog(*current);
    ShowTracked(dialog);
}

void AuthenticatorWindow::OpenRevealSecretDialog(const std::string& key) {
    const Otp::Parameters* current = nullptr;
    for (const Row& row : rows_) {
        if (row.key == key) { current = &row.params; break; }
    }
    if (!current) {
        SetStatus(Tr("That account is no longer in the list."), true);
        return;
    }

    auto dialog = std::make_shared<RevealSecretDialog>();
    dialog->onReveal = [this, key](const std::string& password,
                                   std::string& outUri) -> std::string {
        // AccountStore::Reveal is the gate: it re-derives the vault key from
        // this password before it will hand anything back.
        UltraCryptSecureBuffer pw(password.data(), password.size());
        UltraCryptSecureBuffer uri;
        StoreResult revealed = store_.Reveal(key, pw, uri);
        if (!revealed) return revealed.message;
        outUri.assign(reinterpret_cast<const char*>(uri.Data()), uri.GetSize());
        return std::string();
    };
    dialog->CreateRevealSecretDialog(DisplayName(*current));
    ShowTracked(dialog);
}

void AuthenticatorWindow::OpenRecoveryDialog() {
    auto dialog = std::make_shared<RecoveryDialog>(store_);
    dialog->onChanged = [this](const std::string& text) { SetStatus(text); };
    dialog->CreateRecoveryDialog();
    ShowTracked(dialog);
}

void AuthenticatorWindow::OpenRecoverVaultDialog() {
    auto dialog = std::make_shared<RecoverVaultDialog>(store_, []() { return NowUnix(); });
    // The lock screen is under this dialog: when the vault opens, it closes
    // as if the password had been typed.
    std::weak_ptr<LockScreenDialog> lock = lockDialog_;
    dialog->onRecovered = [this, lock]() {
        if (auto screen = lock.lock()) screen->CompleteUnlock();
        SetStatus(Tr("Recovered, with the new master password. Turn Recovery on again."));
    };
    dialog->onResult = [this, alive = std::weak_ptr<bool>(alive_)](DialogResult) {
        if (!alive.expired()) recoverDialog_.reset();
    };
    dialog->CreateRecoverVaultDialog();
    recoverDialog_ = dialog;
    if (lockDialog_) dialog->ShowModal(lockDialog_.get());
    else dialog->ShowModal(window_.get());
}

void AuthenticatorWindow::OpenChangePasswordDialog() {
    auto dialog = std::make_shared<ChangePasswordDialog>();
    dialog->onAccept = [this](const std::string& current,
                              const std::string& next) -> std::string {
        UltraCryptSecureBuffer currentPw(current.data(), current.size());
        UltraCryptSecureBuffer nextPw(next.data(), next.size());
        StoreResult changed = store_.ChangePassword(currentPw, nextPw);
        if (!changed) return changed.message;
        SetStatus(Tr("Master password changed."));
        return std::string();
    };
    dialog->CreateChangePasswordDialog();
    ShowTracked(dialog);
}

} // namespace Authenticator
} // namespace UltraCanvas
