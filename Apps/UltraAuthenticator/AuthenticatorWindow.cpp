// Apps/UltraAuthenticator/AuthenticatorWindow.cpp
// Version: 0.5.0 - the colours follow the look (Theme.h)
// Version: 0.4.0
// Author: UltraCanvas Framework / ULTRA OS

#include "AuthenticatorWindow.h"
#include "AddAccountDialog.h"
#include "BackupDialog.h"
#include "ChangePasswordDialog.h"
#include "EditAccountDialog.h"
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

std::string MinutesText(uint32_t seconds) {
    if (seconds % 60 == 0 && seconds >= 60) {
        const uint32_t minutes = seconds / 60;
        return std::to_string(minutes) + (minutes == 1 ? " minute" : " minutes");
    }
    return std::to_string(seconds) + " seconds";
}

// The second line of a card: the account name, plus the details worth knowing
// at a glance. SHA-1 is the default every service uses, so naming it on every
// card would be noise; anything else is unusual enough to show.
std::string SubtitleFor(const Otp::Parameters& params) {
    std::string text = params.accountName;
    if (params.type == Otp::Type::Hotp) {
        text += "  ·  counter " + std::to_string(params.counter);
    }
    if (params.algorithm != Otp::Algorithm::SHA1) {
        text += "  ·  " + std::string(Otp::AlgorithmName(params.algorithm));
    }
    if (params.digits != Otp::kDefaultDigits) {
        text += "  ·  " + std::to_string(params.digits) + " digits";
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

// The gap between a code and its copy button.
constexpr long kAfterCodeGap = 8;

// What a code of `digits` digits is expected to take, grouped (one more
// character than digits) at the code font's advance - where the copy button
// goes until the label can measure its own text.
long CodeWidthEstimate(uint32_t digits) {
    return static_cast<long>(digits + 1) * Theme::kCodeCharWidth;
}

std::string CopyTooltip(bool isHotp) {
    return isHotp ? "Copy the last code made with \"Next code\""
                  : "Copy the code (cleared from the clipboard after 30 seconds)";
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
}

template <class Dialog>
void AuthenticatorWindow::ShowTracked(const std::shared_ptr<Dialog>& dialog) {
    ++modalDepth_;
    auto previous = dialog->onResult;
    dialog->onResult = [this, previous](DialogResult result) {
        if (modalDepth_ > 0) --modalDepth_;
        // Time spent in the dialog was not idleness, even though none of its
        // input reached this window's filter.
        NoteActivity();
        if (previous) previous(result);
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
        if (prefs_.lockOnMinimize && modalDepth_ == 0) Lock("The window was minimised.");
    };
    // No onWindowRestore handler on purpose: the lock screen is put up by the
    // next Tick() once IsMinimized() is false again. Showing it from inside
    // the restore notification centred it on where the window *had* been
    // before the window manager finished putting it back.

    const long margin = Theme::kMargin;
    const long width  = kWindowWidth - 2 * margin;

    // --- band: who this is, and the two things findable without reading ----
    auto band = std::make_shared<UltraCanvasContainer>(
        "auth-band", 0, 0, kWindowWidth, kBandHeight);
    Theme::SetFill(band, Theme::CardBackground);
    UltraCanvasThemeFollow::Style(band, "rule", [](UltraCanvasContainer& c, const UltraCanvasTheme&) {
        c.SetBorderBottom(1.0f, Theme::Divider());
    });
    window_->AddChild(band);

    constexpr long kLogoSize = 40;
    auto logo = std::make_shared<UltraCanvasImageElement>(
        "auth-logo", margin, (kBandHeight - kLogoSize) / 2, kLogoSize, kLogoSize);
    logo->LoadFromFile(
        NormalizePath(GetResourcesDir() + "media/appicon/UltraAuthenticator.png"));
    logo->SetFitMode(ImageFitMode::Contain);
    band->AddChild(logo);

    const long textX = margin + kLogoSize + 12;
    auto title = std::make_shared<UltraCanvasLabel>(
        "auth-title", textX, 14, 320, 26, "UltraAuthenticator");
    title->SetFont(Theme::kUiFont, Theme::kSizeTitle, FontWeight::Bold);
    Theme::SetInk(title, Theme::TextPrimary);
    band->AddChild(title);

    summaryLabel_ = std::make_shared<UltraCanvasLabel>(
        "auth-summary", textX, 40, 320, 18, "");
    summaryLabel_->SetFont(Theme::kUiFont, Theme::kSizeSecondary);
    Theme::SetInk(summaryLabel_, Theme::TextSecondary);
    band->AddChild(summaryLabel_);

    // Lock sits alone at the far right: it is the one action that should be
    // findable without reading, when someone is leaving the desk.
    const long bandButtonY = (kBandHeight - Theme::kButtonHeight) / 2;
    auto lockBtn = std::make_shared<UltraCanvasButton>(
        "auth-lock", kWindowWidth - margin - Theme::kButtonLock, bandButtonY,
        Theme::kButtonLock, Theme::kButtonHeight);
    lockBtn->SetText("Lock");
    Theme::StyleSecondary(lockBtn, "lock");
    lockBtn->SetTooltip("Lock now: the master password is needed to show codes again");
    lockBtn->onClick = [this]() { Lock("Locked by request."); };
    band->AddChild(lockBtn);

    auto settingsBtn = std::make_shared<UltraCanvasButton>(
        "auth-settings",
        kWindowWidth - margin - Theme::kButtonLock - Theme::kButtonGap - Theme::kIconButton - 4,
        bandButtonY, Theme::kIconButton + 4, Theme::kButtonHeight);
    Theme::StyleIconButton(settingsBtn, "settings", "Settings");
    settingsBtn->onClick = [this]() { OpenSettingsDialog(); };
    band->AddChild(settingsBtn);

    // Recovery from a forgotten master password, beside the settings: it is
    // set up once, like them, and matters on the day the password is gone.
    constexpr long kRecoveryWidth = 110;
    auto recoveryBtn = std::make_shared<UltraCanvasButton>(
        "auth-recovery",
        kWindowWidth - margin - Theme::kButtonLock - 2 * Theme::kButtonGap - Theme::kIconButton - 4 - kRecoveryWidth,
        bandButtonY, kRecoveryWidth, Theme::kButtonHeight);
    recoveryBtn->SetText(Tr("Recovery"));
    Theme::StyleButton(recoveryBtn, &Theme::GhostButton);
    recoveryBtn->SetTooltip(Tr("A way back in when the master password is forgotten"));
    recoveryBtn->onClick = [this]() { OpenRecoveryDialog(); };
    band->AddChild(recoveryBtn);

    // --- actions -------------------------------------------------------------
    // Adding an account at the left, scanning first: it is how an account is
    // normally added, and typing a 32-character key is the fallback, not the
    // default. Things that act on the vault rather than on one account sit at
    // the right, quieter (no frame until the pointer is over them).
    const long actionY = kBandHeight + 18;
    auto scanBtn = std::make_shared<UltraCanvasButton>(
        "auth-scan", margin, actionY, Theme::kButtonScan, Theme::kButtonHeight);
    scanBtn->SetText("Scan QR code");
    Theme::StylePrimary(scanBtn, "scan");
    scanBtn->onClick = [this]() { OpenScanAccountDialog(); };
    window_->AddChild(scanBtn);

    auto addBtn = std::make_shared<UltraCanvasButton>(
        "auth-add", margin + Theme::kButtonScan + Theme::kButtonGap, actionY,
        Theme::kButtonEnterKey, Theme::kButtonHeight);
    addBtn->SetText("Enter key");
    Theme::StyleSecondary(addBtn, "key");
    addBtn->SetTooltip("Type the setup key a service shows instead of its QR code");
    addBtn->onClick = [this]() { OpenAddAccountDialog(); };
    window_->AddChild(addBtn);

    // Laid out from the right edge inwards. Each wide enough for its whole
    // label — the button clips rather than shrinking its text, and "Change
    // master p..." reads as a truncated menu item.
    long vx = kWindowWidth - margin - Theme::kButtonRestore;
    auto restoreBtn = std::make_shared<UltraCanvasButton>(
        "auth-restore", vx, actionY, Theme::kButtonRestore, Theme::kButtonHeight);
    restoreBtn->SetText("Restore…");
    Theme::StyleButton(restoreBtn, &Theme::GhostButton, "restore");
    restoreBtn->SetTooltip("Add the accounts from a backup file");
    restoreBtn->onClick = [this]() { OpenRestoreDialog(); };
    window_->AddChild(restoreBtn);

    vx -= Theme::kButtonBackup + Theme::kButtonGap;
    auto backupBtn = std::make_shared<UltraCanvasButton>(
        "auth-backup", vx, actionY, Theme::kButtonBackup, Theme::kButtonHeight);
    backupBtn->SetText("Back up…");
    Theme::StyleButton(backupBtn, &Theme::GhostButton, "backup");
    backupBtn->SetTooltip("Save every account to an encrypted backup file");
    backupBtn->onClick = [this]() { OpenBackupDialog(); };
    window_->AddChild(backupBtn);

    vx -= Theme::kButtonPassword + Theme::kButtonGap;
    auto pwBtn = std::make_shared<UltraCanvasButton>(
        "auth-pw", vx, actionY, Theme::kButtonPassword, Theme::kButtonHeight);
    pwBtn->SetText("Password…");
    Theme::StyleButton(pwBtn, &Theme::GhostButton, "password");
    pwBtn->SetTooltip("Change the master password");
    pwBtn->onClick = [this]() { OpenChangePasswordDialog(); };
    window_->AddChild(pwBtn);

    // --- status line, at the foot --------------------------------------------
    auto footer = std::make_shared<UltraCanvasContainer>(
        "auth-footer", 0, kWindowHeight - kFooterHeight, kWindowWidth, kFooterHeight);
    Theme::SetFill(footer, Theme::CardBackground);
    UltraCanvasThemeFollow::Style(footer, "rule", [](UltraCanvasContainer& c, const UltraCanvasTheme&) {
        c.SetBorderTop(1.0f, Theme::Divider());
    });
    window_->AddChild(footer);

    statusLabel_ = std::make_shared<UltraCanvasLabel>(
        "auth-status", margin, (kFooterHeight - 18) / 2, width, 18, "");
    statusLabel_->SetFont(Theme::kUiFont, Theme::kSizeSecondary);
    Theme::SetInk(statusLabel_, Theme::TextMuted);
    footer->AddChild(statusLabel_);

    // --- the cards -------------------------------------------------------------
    // The list scrolls, so the account count is not capped by window height.
    listContainer_ = CreateScrollableContainer(
        "auth-list", margin, kHeaderHeight, width,
        kWindowHeight - kHeaderHeight - kFooterHeight - 8);
    {
        // The cards are laid out to the list's width less the vertical bar;
        // a horizontal bar would only ever be a pixel of rounding.
        ContainerStyle style = listContainer_->GetContainerStyle();
        style.autoShowHorizontalScrollbar = false;
        listContainer_->SetContainerStyle(style);
    }
    window_->AddChild(listContainer_);

    // The empty state: a heading and one line on how to begin, centred in
    // the list where the cards will be.
    emptyLabel_ = std::make_shared<UltraCanvasLabel>(
        "auth-empty", 0, 96, width, 24, "");
    emptyLabel_->SetFont(Theme::kUiFont, Theme::kSizeHeading, FontWeight::Bold);
    Theme::SetInk(emptyLabel_, Theme::TextPrimary);
    emptyLabel_->SetAlignment(TextAlignment::Center);
    listContainer_->AddChild(emptyLabel_);

    // Short enough to fit the list width at body size: a longer wording
    // clipped on a 720 px window.
    emptyHint_ = std::make_shared<UltraCanvasLabel>(
        "auth-empty-hint", 0, 126, width, 20, "");
    emptyHint_->SetFont(Theme::kUiFont, Theme::kSizeBody);
    Theme::SetInk(emptyHint_, Theme::TextSecondary);
    emptyHint_->SetAlignment(TextAlignment::Center);
    listContainer_->AddChild(emptyHint_);

    if (store_.IsLocked()) {
        // Launched over an existing vault that has not been opened yet: the
        // window comes up locked and Show() puts the lock screen over it, so
        // the first unlock is the same throttled path as every later one.
        // Nothing about the accounts is rendered before the password.
        locked_ = true;
        lockMessage_ = "Enter your master password to unlock your accounts.";
        ShowEmptyState(false);
        SetSummary("Locked");
        SetStatus("Locked.");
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
    if (emptyLabel_) emptyLabel_->SetText(show ? "No accounts yet" : "");
    if (emptyHint_) {
        emptyHint_->SetText(
            show ? "Use \"Scan QR code\" or \"Enter key\" above to add your first one."
                 : "");
    }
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
            Lock("The window was minimised.");
            return;
        }
        if (prefs_.idleLockSeconds > 0 &&
            now - lastActivity_ >= static_cast<int64_t>(prefs_.idleLockSeconds)) {
            Lock("Locked after " + MinutesText(prefs_.idleLockSeconds) +
                 " without input.");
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
    lockMessage_ = reason + " Enter your master password to show the codes again.";

    // Order: take the codes off the screen, then drop the vault. Nothing on a
    // card survives the first step, and nothing in memory survives the second.
    ClearRows();
    ClearClipboardIfOurs();
    ShowEmptyState(false);
    SetSummary("Locked");
    SetStatus("Locked.");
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
    dialog->onResult = [this](DialogResult result) {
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
    SetSummary(accounts.empty()       ? "No accounts yet"
               : accounts.size() == 1 ? "1 account"
                                      : std::to_string(accounts.size()) + " accounts");

    const long cardWidth = kWindowWidth - 2 * Theme::kMargin - 22;  // scrollbar
    const long pad       = Theme::kCardPadding;
    // Identity and code share one column to the right of the monogram.
    const long textX     = pad + Theme::kMonogramSize + 14;
    // The ring's box is wider than the ring it draws (see Theme::kRingBox);
    // this puts the visible ring a card padding in from the right edge.
    const long ringX     = cardWidth - Theme::kRingBox - 6;
    // The icon buttons end where the ring (or the HOTP button) begins.
    const long ringActionsRight = ringX + 6;
    const long hotpActionsRight = cardWidth - pad - Theme::kButtonNext - Theme::kButtonGap;
    const long actionsY  = (Theme::kCardHeight - Theme::kIconButton) / 2;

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
        listContainer_->AddChild(row.card);

        // --- identity -----------------------------------------------------
        const std::string issuerText = account.params.issuer.empty()
                                           ? account.params.accountName
                                           : account.params.issuer;
        row.monogram = std::make_shared<UltraCanvasBadge>(
            id + "-mono", pad, (Theme::kCardHeight - Theme::kMonogramSize) / 2,
            Theme::kMonogramSize, Theme::kMonogramSize);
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

        // The labels stop short of the action buttons, which share their
        // height at the right of the card.
        const long actionsRight = row.isHotp ? hotpActionsRight : ringActionsRight;
        const long textWidth = actionsRight - 3 * (Theme::kIconButton + 4) - textX;
        row.issuerLabel = std::make_shared<UltraCanvasLabel>(
            id + "-issuer", textX, 12, textWidth, 20, issuerText);
        row.issuerLabel->SetFont(Theme::kUiFont, Theme::kSizeBody,
                                 FontWeight::Bold);
        Theme::SetInk(row.issuerLabel, Theme::TextPrimary);
        row.card->AddChild(row.issuerLabel);

        row.accountLabel = std::make_shared<UltraCanvasLabel>(
            id + "-account", textX, 32, textWidth, 18,
            SubtitleFor(account.params));
        row.accountLabel->SetFont(Theme::kUiFont, Theme::kSizeSecondary);
        Theme::SetInk(row.accountLabel, Theme::TextSecondary);
        row.card->AddChild(row.accountLabel);

        // --- code ---------------------------------------------------------
        // Bottom band, with room below it: at an earlier height this label's
        // box ended exactly on the card border.
        row.codeLabel = std::make_shared<UltraCanvasLabel>(
            id + "-code", textX, 54, 230, 36,
            CodePlaceholder(account.params.digits));
        row.codeLabel->SetFont(Theme::kCodeFont, Theme::kSizeCode,
                               FontWeight::Bold);
        Theme::SetInk(row.codeLabel, Theme::CodeText);
        if (prefs_.hideCodes) {
            // A label with a click handler reports the hand cursor, which is
            // the affordance: the mask is something to click.
            const std::string key = account.key;
            row.codeLabel->onClick = [this, key]() { RevealRow(key); };
            row.codeLabel->SetTooltip("Click to show the code");
        }
        row.card->AddChild(row.codeLabel);

        // Copy, right after the code. This first position is an estimate;
        // PlaceAfterCode moves it to where the label's text actually ends
        // once the code is on it (RefreshCodes, at the end of this build).
        const long copyX = textX + CodeWidthEstimate(account.params.digits) + kAfterCodeGap;
        row.copyButton = std::make_shared<UltraCanvasButton>(
            id + "-copy", copyX, 54 + (36 - Theme::kIconButton) / 2,
            Theme::kIconButton, Theme::kIconButton);
        Theme::StyleIconButton(row.copyButton, "copy", CopyTooltip(row.isHotp));
        {
            const std::string key = account.key;
            row.copyButton->onClick = [this, key]() { CopyCode(key); };
        }
        row.card->AddChild(row.copyButton);

        // Wide enough for "click to show" in bold; at 110 it clipped to
        // "click to sh…", which reads as a cut-off menu entry.
        row.countdownLabel = std::make_shared<UltraCanvasLabel>(
            id + "-left", copyX + Theme::kIconButton + 6, 63, 130, 20, "");
        row.countdownLabel->SetFont(Theme::kUiFont, Theme::kSizeSecondary,
                                    FontWeight::Bold);
        Theme::SetInk(row.countdownLabel, Theme::TextMuted);
        row.card->AddChild(row.countdownLabel);

        if (row.isHotp) {
            // A counter-based code is only produced on demand: generating one
            // spends it, so it must be an explicit action, never a timer tick.
            row.actionButton = std::make_shared<UltraCanvasButton>(
                id + "-next", cardWidth - pad - Theme::kButtonNext,
                (Theme::kCardHeight - Theme::kButtonHeight) / 2,
                Theme::kButtonNext, Theme::kButtonHeight);
            row.actionButton->SetText("Next code");
            Theme::StyleSecondary(row.actionButton, "next");
            row.actionButton->SetTooltip(
                "Make the next code. Each one counts: the service expects them in order");
            const std::string key = account.key;
            row.actionButton->onClick = [this, key]() { AdvanceHotpRow(key); };
            row.card->AddChild(row.actionButton);
        } else {
            // The ring empties as the time step runs out, with the seconds
            // left in its centre — the number is the real signal, the colour
            // and the arc the glanceable one. A display, not a control:
            // disabled, or a click on it would set its value.
            row.countdownRing = std::make_shared<UltraCanvasGaugeDiagramElement>(
                id + "-ring", ringX, (Theme::kCardHeight - Theme::kRingBox) / 2 - 5,
                Theme::kRingBox, Theme::kRingBox);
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
            row.card->AddChild(row.countdownRing);
        }

        // --- actions ------------------------------------------------------
        // Icon buttons, laid out from the right inwards so the row does not
        // reflow between TOTP and HOTP cards. The tooltip names each one.
        long bx = actionsRight - Theme::kIconButton;
        row.removeButton = std::make_shared<UltraCanvasButton>(
            id + "-del", bx, actionsY, Theme::kIconButton, Theme::kIconButton);
        Theme::StyleIconButton(row.removeButton, "delete", "Remove this account",
                               /*danger=*/true);
        {
            const std::string key = account.key;
            row.removeButton->onClick = [this, key]() { RemoveAccount(key); };
        }
        row.card->AddChild(row.removeButton);

        bx -= Theme::kIconButton + 4;
        row.revealButton = std::make_shared<UltraCanvasButton>(
            id + "-reveal", bx, actionsY, Theme::kIconButton, Theme::kIconButton);
        Theme::StyleIconButton(row.revealButton, "show",
                               "Show the setup key, to add this account elsewhere");
        {
            const std::string key = account.key;
            row.revealButton->onClick = [this, key]() {
                OpenRevealSecretDialog(key);
            };
        }
        row.card->AddChild(row.revealButton);

        bx -= Theme::kIconButton + 4;
        row.editButton = std::make_shared<UltraCanvasButton>(
            id + "-edit", bx, actionsY, Theme::kIconButton, Theme::kIconButton);
        Theme::StyleIconButton(row.editButton, "edit", "Edit name and settings");
        {
            const std::string key = account.key;
            row.editButton->onClick = [this, key]() {
                OpenEditAccountDialog(key);
            };
        }
        row.card->AddChild(row.editButton);

        rows_.push_back(std::move(row));
    }

    RefreshCodes();
}

void AuthenticatorWindow::PlaceAfterCode(Row& row) {
    if (!row.codeLabel || !row.copyButton) return;
    // Where the code label's text ends - the digits, the dots of a hidden
    // code or the dashes before the first one, in whatever monospaced face
    // the platform gave us - measured by the label itself. The estimate is
    // only for a label that cannot be measured yet (no render context).
    float textWidth = row.codeLabel->GetNaturalTextWidth();
    if (textWidth <= 0.f) {
        textWidth = static_cast<float>(CodeWidthEstimate(row.params.digits));
    }
    const float textEnd = row.codeLabel->GetX() + row.codeLabel->GetBorderLeftWidth() +
                          row.codeLabel->GetPaddingLeft() + textWidth;
    const float copyX = std::round(textEnd) + static_cast<float>(kAfterCodeGap);
    if (std::abs(row.copyButton->GetX() - copyX) >= 1.f) {
        row.copyButton->SetPosition(copyX, row.copyButton->GetY());
    }
    if (row.countdownLabel) {
        const float labelX = copyX + static_cast<float>(Theme::kIconButton + 6);
        if (std::abs(row.countdownLabel->GetX() - labelX) >= 1.f) {
            row.countdownLabel->SetPosition(labelX, row.countdownLabel->GetY());
        }
    }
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
                row.countdownLabel->SetText("click to show");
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
            row.countdownRing->SetTooltip(std::to_string(remaining) +
                                          (remaining == 1 ? " second" : " seconds") +
                                          " until the next code");
            row.countdownRing->SetVisible(true);
        }
    }
    // The text on a code label changes width between digits, dots and
    // dashes; the copy button follows wherever it now ends.
    for (Row& row : rows_) PlaceAfterCode(row);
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
        PlaceAfterCode(row);
        // Kept so the copy button can copy this code - even once hidden mode
        // has masked it again - without spending another counter.
        WipeString(row.hotpCode);
        row.hotpCode = code;
        if (row.countdownLabel) {
            row.countdownLabel->SetText("used once");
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
    std::string validity;
    if (row->isHotp) {
        // Copying never spends a counter: it copies the code "Next code"
        // produced, and there is nothing to copy until it has been pressed.
        if (row->hotpCode.empty()) {
            SetStatus("Press \"Next code\" first: a counter-based code is only "
                      "made when it is needed.", true);
            return;
        }
        code = row->hotpCode;
    } else {
        // Generated now, not read off the card, so the copy is current even
        // in hidden-codes mode, where the card shows only dots.
        uint32_t remaining = 0;
        StoreResult generated = store_.GenerateTotp(row->key, NowUnix(), code, remaining);
        if (!generated) {
            SetStatus(generated.message, true);
            return;
        }
        validity = ", valid " + std::to_string(remaining) + " s more";
    }

    // Marked secret, so a clipboard history that honours the platform's
    // marker (KDE's Klipper, Windows' Win+V, macOS' managers, UltraClipboard)
    // does not keep it. The timed clear below only empties the clipboard; it
    // cannot reach into a history that ignored the marker.
    if (!SetClipboardText(code, ClipboardHint::Secret)) {
        WipeString(code);
        SetStatus("The clipboard is not available.", true);
        return;
    }
    WipeString(clipboardCode_);
    clipboardCode_   = code;
    clipboardClearAt_ = NowUnix() + kClipboardSeconds;
    WipeString(code);

    const std::string name = row->params.issuer.empty() ? row->params.accountName
                                                        : row->params.issuer;
    // Short enough for the status line with a long service name.
    SetStatus(name + " code copied" + validity + "; clipboard clears in " +
              std::to_string(kClipboardSeconds) + " s.");

    // The button says it worked: a tick for a moment, then the copy icon.
    for (Row& r : rows_) {
        if (!r.copyButton) continue;
        const bool thisOne = (&r == row);
        r.copiedUntil = thisOne ? NowUnix() + kCopiedSeconds : 0;
        r.copyButton->SetIcon(Theme::IconPath(thisOne ? "copied" : "copy"));
        r.copyButton->SetTooltip(thisOne ? "Copied" : CopyTooltip(r.isHotp));
    }
}

void AuthenticatorWindow::RefreshCopyButtons(int64_t now) {
    for (Row& row : rows_) {
        if (row.copiedUntil == 0 || now < row.copiedUntil || !row.copyButton) continue;
        row.copiedUntil = 0;
        row.copyButton->SetIcon(Theme::IconPath("copy"));
        row.copyButton->SetTooltip(CopyTooltip(row.isHotp));
    }
}

void AuthenticatorWindow::ClearClipboardIfOurs() {
    if (clipboardCode_.empty()) { clipboardClearAt_ = 0; return; }
    // Only our own code is taken back. Anything copied since - a password,
    // a paragraph - belongs to the user and stays.
    std::string current;
    if (GetClipboardText(current) && current == clipboardCode_) {
        SetClipboardText("");
        if (!locked_) SetStatus("Clipboard cleared.");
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
        "Remove \"" + key + "\"?\n\n"
        "You will not be able to sign in with this account's codes again "
        "unless you still have its setup key or recovery codes.",
        "Remove account",
        [this, key](bool confirmed) {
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
        SetStatus("Added " + key + ".");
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
        SetStatus("Added " + key + ".");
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
        SetStatus("Settings applied for this session but could not be saved to " +
                      prefsPath_,
                  true);
    } else {
        SetStatus("Settings saved.");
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
            return "The backup passphrase must be different from your master "
                   "password.";
        }

        // Copy what the handler needs before the dialog wipes its widgets;
        // the file picker is asynchronous and returns after this call.
        auto masterCopy = std::make_shared<UltraCryptSecureBuffer>(
            master.data(), master.size());
        auto passCopy = std::make_shared<UltraCryptSecureBuffer>(
            passphrase.data(), passphrase.size());

        FileDialogOptions opts;
        opts.title = "Save account backup";
        opts.defaultFileName = "accounts.ucaexport";
        opts.AddFilter("Authenticator backup", "ucaexport");
        opts.parentWindow = window_.get();

        // The picker is a dialog too, as far as the auto-lock is concerned.
        ++modalDepth_;
        UltraCanvasFileLoader::SaveFileDialog(
            opts, [this, masterCopy, passCopy](DialogResult result,
                                               const std::string& path) {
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
                SetStatus("Backed up " + std::to_string(count) +
                          (count == 1 ? " account to " : " accounts to ") + path);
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
        opts.title = "Open account backup";
        opts.AddFilter("Authenticator backup", "ucaexport");
        opts.parentWindow = window_.get();

        ++modalDepth_;
        UltraCanvasFileLoader::OpenFileDialog(
            opts, [this, passCopy](DialogResult result,
                                   const std::string& path) {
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
                std::string message = "Restored " +
                                      std::to_string(summary.added);
                if (summary.skippedExisting > 0) {
                    message += ", kept " +
                               std::to_string(summary.skippedExisting) +
                               " already present";
                }
                if (summary.rejected > 0) {
                    message += ", could not read " +
                               std::to_string(summary.rejected);
                }
                message += ".";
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
        SetStatus("That account is no longer in the list.", true);
        return;
    }

    auto dialog = std::make_shared<EditAccountDialog>();
    dialog->onAccept = [this, key](const Otp::Parameters& edited) -> std::string {
        std::string newKey;
        StoreResult updated = store_.Update(key, edited, newKey);
        if (!updated) return updated.message;
        RebuildRows();
        SetStatus(newKey == key ? "Updated " + newKey + "."
                                : "Renamed to " + newKey + ".");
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
        SetStatus("That account is no longer in the list.", true);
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
    dialog->onResult = [this](DialogResult) { recoverDialog_.reset(); };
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
        SetStatus("Master password changed.");
        return std::string();
    };
    dialog->CreateChangePasswordDialog();
    ShowTracked(dialog);
}

} // namespace Authenticator
} // namespace UltraCanvas
