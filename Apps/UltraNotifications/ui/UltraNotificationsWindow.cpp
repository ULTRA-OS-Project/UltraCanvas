// Apps/UltraNotifications/ui/UltraNotificationsWindow.cpp
// UltraNotifications' main window. See the header.
// Version: 0.1.5 - its desktop notice is a total of other programs' counts (DesktopNoticeKind::TotalOfOthers):
//                  the bell shows it, no taskbar button
// Version: 0.1.4 - a Theme button in the footer: System, Light or Dark for UltraNotifications alone
// Version: 0.1.3 - Open falls back to the centre's OpenDefault (the application in front); the
//                  centre names its Delete button itself
// Version: 0.1.2 - no chip row; a row goes only by "Delete message" while it runs
//                  (SetKeepRowsDismissedElsewhere)
// Version: 0.1.1 - the look from the theme (UltraCanvasTheme roles): the window, the
//                  footer and the message centre's colours follow a dark look
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraNotificationsWindow.h"

#include "Plugins/UltraMessage/UltraCanvasMessageCenter.h"
#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDesktopShell.h"
#include "UltraCanvasEvent.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasWindow.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <string>

#ifndef ULTRANOTIFICATIONS_VERSION
#error "ULTRANOTIFICATIONS_VERSION must come from Docs/UltraNotifications/CHANGELOG.md via CMake"
#endif

using namespace UltraCanvas;

namespace UltraNotifications {

namespace {
// The desktop notice the bell reads (UltraCanvasDesktopShell::PublishNotice).
const char* const kNoticeName = "UltraNotifications";
// Its count totals the other programs' notifications, which they show on
// their own taskbar buttons: the bell shows it, no button does.
constexpr DesktopNoticeKind kNoticeKind = DesktopNoticeKind::TotalOfOthers;
const char* const kAppId = "org.ultraos.ultranotifications";
} // namespace

UltraNotificationsWindow::UltraNotificationsWindow(UltraCanvasApplication& app) : app_(app) {}

UltraNotificationsWindow::~UltraNotificationsWindow() {
    if (themeHandler_) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
    // The count goes with the program: a bell must not show what nobody
    // keeps counting.
    UltraCanvasDesktopShell::RemoveNotice(kNoticeName);
    if (center_) {
        center_->onUnreadCountChanged = nullptr;
        center_->Disconnect();
    }
}

bool UltraNotificationsWindow::Create() {
    WindowConfig config;
    config.title = std::string("UltraNotifications ") + ULTRANOTIFICATIONS_VERSION;
    config.width = 1000;
    config.height = 680;
    config.minWidth = 640;
    config.minHeight = 400;
    config.backgroundColor = UltraCanvasTheme::Current().roles.ground;
    window_ = CreateWindow(config);
    if (!window_) return false;
    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);

    center_ = CreateMessageCenter("notifications.center");
    center_->layoutItem.SetFlexGrow(1.0f).SetFlexShrink(1.0f).SetFlexBasis(CSSLayout::Dimension::Px(0));
    center_->onOpen = [this](const MessageCenterEntry& entry) { Open(entry); };
    center_->onUnreadCountChanged = [this](int unread) { UnreadChanged(unread); };
    // What is here stays here: a toast closed or cleared from the system's
    // list does not take its row along; the user deletes it.
    // ... and so the centre's button and row menu read "Delete".
    center_->SetKeepRowsDismissedElsewhere(true);
    window->AddChild(center_);

    // Quit, while closing only hides the window (SetKeepRunning).
    // In the centre's own footer, after the bus: one bar, not two.
    quit_ = CreateButton("notifications.quit", 0, 0, 72, 22, Tr("Quit"));
    quit_->SetThemeVariant(ButtonVariant::Ghost);
    quit_->SetTooltip(Tr("Stop UltraNotifications running in the background (Ctrl+Q)"));
    quit_->onClick = [this]() { Quit(); };
    quit_->layoutItem.SetFlexShrink(0.0f).SetFlexGrow(0.0f);
    quit_->SetMargin(0, 0, 0, 8);
    quit_->SetVisible(keepRunning_);
    // UltraNotifications has no settings window: its own look - System,
    // Light or Dark, whatever the desktop shows - is behind this button.
    auto look = CreateButton("notifications.theme", 0, 0, 72, 22, AppLookCaption());
    look->SetThemeVariant(ButtonVariant::Ghost);
    look->SetTooltip(AppLookNote());
    look->onClick = [this]() { ShowAppLookDialog(window_.get()); };
    look->layoutItem.SetFlexShrink(0.0f).SetFlexGrow(0.0f);
    look->SetMargin(0, 0, 0, 8);
    if (auto footer = center_->GetFooter()) {
        footer->AddChild(look);
        footer->AddChild(quit_);
    }
    ApplyLook();
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) { ApplyLook(); });

    window->InstallEventFilter("ultranotifications-keys", [this](const UCEvent& event) { return OnKey(event); },
                               {UCEventType::KeyDown});
    window->onWindowClosing = [this]() {
        if (keepRunning_) {
            // In the background: the window goes, the count stays.
            window_->Hide();
            shown_ = false;
            return false;
        }
        app_.RequestExit();
        return true;
    };

    UltraMsgConnectOptions options = UltraCanvasMessageCenter::DefaultConnectOptions();
    options.appId = kAppId;
    options.displayName = "UltraNotifications";
    // Not connected (no bus could be reached or started): the centre says
    // why in its status line, and the window still opens.
    center_->Connect(options);
    return true;
}

void UltraNotificationsWindow::Show() {
    if (!window_) return;
    window_->Show();
    shown_ = true;
}

void UltraNotificationsWindow::Present() {
    if (!window_) return;
    if (!shown_) {
        center_->Refresh();
        Show();
    }
    if (window_->IsMinimized()) window_->Restore();
    window_->RaiseAndFocus();
}

void UltraNotificationsWindow::SetKeepRunning(bool keep) {
    keepRunning_ = keep;
    if (quit_) quit_->SetVisible(keep);
}

void UltraNotificationsWindow::Open(const MessageCenterEntry& entry) {
    // The centre has marked the row read already. A mail opens the mail
    // program, a chat the messenger, a notification does what it offers.
    switch (entry.section) {
        case MessageCenterSection::Mail:
            UltraCanvasDesktopShell::LaunchProgram("UltraMail");
            return;
        case MessageCenterSection::Chats:
            if (entry.service == "chatcube" || entry.service == "org.ultraos.chatcube") {
                UltraCanvasDesktopShell::LaunchProgram("ChatCube");
                return;
            }
            break;
        default:
            break;
    }
    // The notification's first action, else its application in front.
    center_->OpenDefault(entry);
}

void UltraNotificationsWindow::UnreadChanged(int unread) {
    if (unread == unread_) return;
    unread_ = unread;
    std::string title = std::string("UltraNotifications ") + ULTRANOTIFICATIONS_VERSION;
    if (unread > 0) title = "(" + std::to_string(unread) + ") " + title;
    if (window_) window_->SetWindowTitle(title);
    if (unread > 0) {
        UltraCanvasDesktopShell::PublishNotice(kNoticeName, unread,
                                               unread == 1 ? Tr("1 unread notification")
                                                           : TrF("{0} unread notifications", unread),
                                               kNoticeKind);
    } else {
        UltraCanvasDesktopShell::PublishNotice(kNoticeName, 0, Tr("No unread notifications"), kNoticeKind);
    }
}

bool UltraNotificationsWindow::OnKey(const UCEvent& event) {
    if (event.type != UCEventType::KeyDown || !event.ctrl) return false;
    const bool q = event.character == 'q' || event.character == 'Q' || event.virtualKey == UCKeys::Q;
    if (!q) return false;
    Quit();
    return true;
}

// The message centre's own colours are a light set unless given: the theme's
// roles over its shape (sizes, what it shows) - the panel for the list and
// the detail, the well for the sources, the soft accent for the chosen row,
// the hover fill, ink and muted ink, the accent and danger for the marks.
void UltraNotificationsWindow::ApplyLook() {
    const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
    const ThemeRoles& r = theme.roles;
    if (window_) window_->SetBackgroundColor(r.ground);
    if (center_) {
        MessageCenterStyle style = center_->GetStyle();
        style.background = r.panel;
        style.sidebar = r.well;
        style.rowSelected = r.accentSoft;
        style.rowHover = r.hover;
        style.textPrimary = r.ink;
        style.textSecondary = r.inkMuted;
        style.unreadMark = r.accent;
        style.urgentMark = r.danger;
        // No chip row: the sections and the sources tree narrow the list.
        style.showFilters = false;
        center_->SetStyle(style);
        // The chosen source sits on the soft accent: ink on it, not the
        // text for the full accent the tree takes from the theme.
        if (auto sources = center_->GetSourcesTree()) sources->SetSelectionTextColor(r.ink);
    }
    if (window_) window_->RequestRedraw();
}

void UltraNotificationsWindow::Quit() {
    app_.RequestExit();
}

} // namespace UltraNotifications
