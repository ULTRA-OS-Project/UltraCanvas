// Apps/ChatCube/ui/ChatCubeProfileWindow.cpp
// The Edit profile window - see the header.
// Version: 0.1.12 - the corners are the theme's
// Version: 0.1.11 - a phone number is confirmed only with a paid plan (relay 1.19): the pass of the owner's ULTRA OS
//                   Cloud account is shown to the relay when the window opens (ShowPlan), the row under the number
//                   says when a plan is what is missing, and Getting this ID back says that the number does it too
// Version: 0.1.10 - an e-mail with the address's link, or an SMS with the phone number's code, that could not
//                   be sent is said: under the field, in place of what to do with it (UpdateVerification), after
//                   Save profile and after Send again
// Version: 0.1.9 - opens over the main window, centred on it and on its monitor (its parent), not at a
//                   place worked out by hand
// Version: 0.1.8 - a narrow window (a phone): the cards, the fields and the texts as wide as it has room
//                   for (FitWidths)
// Version: 0.1.7 - ConnectionChanged; UpdateRecovery says the relay cannot be reached while it cannot
// Version: 0.1.6 - SavePicture: the picture saved and sent as soon as it is chosen or removed
// Version: 0.1.5 - PictureAfterFailedSave: a picture stored by a save that then failed (the relay out of
//                  reach, or refusing the rest) is shown as saved and told to the main window, which kept
//                  the logo beside the ID until the next start
// Version: 0.1.4 - the profile picture: UltraCanvasProfilePictureEditor at the head of the card, kept under
//                  32 KiB, sent with Save profile (UltraIMAccountProfile::pictureChanged)
// Version: 0.1.3 - follows a change of the look while open (OnLook, SetInk); the scroll bar and the
//                  dropdown in the theme's colours
// Version: 0.1.2 - the e-mail address confirmed by the link e-mailed to it (Check, Send again); recovery
//                  by an e-mailed link, on once the address is confirmed
// Version: 0.1.1 - confirming the e-mail and phone with the relay's codes; account recovery on or off
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework / ULTRA OS

#include "ChatCubeProfileWindow.h"
#include "ChatCubeFit.h"
#include "ChatCubeControls.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasClipboard.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasProfilePicture.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasWindow.h"
#include "UltraIM/UltraIMCore.h"
#include "Plugins/QRCode/UltraCanvasQRCode.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <system_error>

using namespace UltraCanvas;

namespace ChatCube {

namespace {

constexpr int kWindowWidth = 520;
constexpr int kWindowHeight = 760;
constexpr int kFieldWidth = 440;
constexpr int kHalfField = (kFieldWidth - 10) / 2;
constexpr int kQrSide = 180;
constexpr float kPictureSide = 88.0f;
// The largest picture ChatCube Direct carries in one sealed body.
constexpr size_t kMaxPictureBytes = 32 * 1024;

// Where a chosen picture is written before Save profile hands it to the
// network, which keeps its own copy: emptied whenever the window is built.
std::filesystem::path PictureStaging() {
    return UltraCanvasDataFolder("ChatCube") / "cache" / "profile-picture";
}

// The protections in the list's order, which is UltraIMSignInProtection's.
constexpr int kProtectionCount = 4;

std::string ProtectionName(int index) {
    switch (index) {
        case 0: return Tr("No password - this computer signs in by itself");
        case 1: return Tr("A password");
        case 2: return Tr("A code from UltraAuthenticator");
        default: break;
    }
    return Tr("A password and a code from UltraAuthenticator (strongest)");
}

std::string ProtectionAbout(int index) {
    switch (index) {
        case 0:
            return Tr("Whoever can use this computer account can open ChatCube. The key to your ID is still "
                      "encrypted on disk, with a key kept beside it.");
        case 1:
            return Tr("The key to your ChatCube ID is encrypted with your password, so without it nobody can "
                      "read the key - not even from a copy of the files. ChatCube asks for it at every start. "
                      "Keep it safe: nobody can recover it for you.");
        case 2:
            return Tr("ChatCube asks for the 6-digit code that UltraAuthenticator (or any authenticator app) "
                      "shows, at every start - each code works once. It keeps someone at this computer out of "
                      "ChatCube; the key itself is encrypted as without a password.");
        default: break;
    }
    return Tr("Both: the key to your ID is encrypted with your password, and the authenticator's code is "
              "asked for after it.");
}

// A caption over its field.
std::shared_ptr<UltraCanvasContainer> Field(const std::string& id, const std::string& caption,
                                            const std::shared_ptr<UltraCanvasUIElement>& field) {
    auto column = std::make_shared<UltraCanvasContainer>(id);
    column->layout.SetFlexColumn().SetFlexGap(3).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    column->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    column->AddChild(MakeLabel(id + "-caption", caption, 9.0f, &Look::inkMuted));
    column->AddChild(field);
    return column;
}

std::shared_ptr<UltraCanvasLabel> MakeNote(const std::string& id, const std::string& text, int width) {
    auto note = MakeLabel(id, text, 9.0f, &Look::inkMuted);
    note->SetWrap(TextWrap::WrapWord);
    note->size.width = CSSLayout::Dimension::Px(static_cast<float>(width));
    return note;
}

std::shared_ptr<UltraCanvasTextInput> MakePasswordInput(const std::string& id, const std::string& placeholder,
                                                        int width) {
    auto input = MakeInput(id, placeholder, width);
    input->SetInputType(TextInputType::Password);
    return input;
}

// The Base32 key out of an otpauth:// link, in groups of four, for an
// authenticator that has no camera: typed by hand.
std::string KeyOfLink(const std::string& link) {
    const size_t at = link.find("secret=");
    if (at == std::string::npos) return std::string();
    const size_t end = link.find('&', at);
    const std::string key = link.substr(at + 7, end == std::string::npos ? std::string::npos : end - at - 7);
    std::string grouped;
    for (size_t i = 0; i < key.size(); ++i) {
        if (i && i % 4 == 0) grouped += ' ';
        grouped += key[i];
    }
    return grouped;
}

} // namespace

ChatCubeProfileWindow::ChatCubeProfileWindow(std::string providerId) : providerId_(std::move(providerId)) {}

ChatCubeProfileWindow::~ChatCubeProfileWindow() {
    Close();
}

void ChatCubeProfileWindow::Close() {
    if (qr_) qr_->SetContent(std::string());     // the link holds the authenticator's secret
    if (window_) {
        if (!closed_) window_->Close();
        window_.reset();
    }
    closed_ = true;
    authenticatorShown_ = false;
}

void ChatCubeProfileWindow::Show(UltraCanvasWindowBase* host) {
    if (window_ && !closed_) {
        window_->RaiseAndFocus();
        return;
    }
    Close();
    Build(host);
    planAsked_ = false;
    Load();
}

void ChatCubeProfileWindow::Show(UltraCanvasWindowBase* host, UltraIMSignInProtection preset,
                                 const std::string& currentPassword) {
    Show(host);
    if (!window_) return;
    protection_->SetSelectedIndex(static_cast<int>(preset), false);
    if (!currentPassword.empty()) currentPassword_->SetText(currentPassword);
    UpdateProtectionForm();
}

void ChatCubeProfileWindow::Build(UltraCanvasWindowBase* host) {
    WindowConfig wc;
    wc.title = Tr("Edit profile - ChatCube");
    wc.width = kWindowWidth;
    wc.height = kWindowHeight;
    wc.resizable = true;
    wc.type = WindowType::Standard;
    wc.backgroundColor = L().ground;
    // Over the main window, centred on it and on its monitor: Create does
    // that for a window with a parent and no place of its own.
    wc.parentWindow = host;
    window_ = CreateWindow(wc);
    if (!window_ || !window_->IsCreated()) {
        window_.reset();
        return;
    }
    closed_ = false;
    OnLook(window_, [](UltraCanvasWindow& w) {
        w.SetBackgroundColor(L().ground);
        w.RequestRedraw();
    });
    window_->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    // A phone, a window made narrow: everything as wide as there is room for.
    window_->onWindowResize = [this](int width, int) { FitToWidth(width); };
    window_->onWindowClosed = [this]() {
        closed_ = true;
        if (qr_) qr_->SetContent(std::string());
    };

    // Everything in one column that scrolls when the window is short.
    auto page = std::make_shared<UltraCanvasContainer>("cc-profile-page");
    OnLook(page, [](UltraCanvasContainer& c) {
        // The theme's scroll bar.
        ContainerStyle pageStyle = ContainerStyle::FromTheme(UltraCanvasTheme::Current(), c.GetContainerStyle());
        pageStyle.autoShowScrollbars = true;
        pageStyle.autoShowHorizontalScrollbar = false;
        c.SetContainerStyle(pageStyle);
    });
    page->layout.SetFlexColumn().SetFlexGap(10).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    page->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    page->SetPadding(18, 20, 18, 20);
    window_->AddChild(page);
    page_ = page;

    auto card = [](const std::string& id) {
        auto c = std::make_shared<UltraCanvasContainer>(id);
        c->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
        c->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
        c->size.width = CSSLayout::Dimension::Px(static_cast<float>(kFieldWidth + 40));
        OnLook(c, [](UltraCanvasContainer& box) {
            box.SetBackgroundColor(L().panel);
            box.SetBorders(1.0f, L().line, 14.0f);
        });
        c->SetPadding(16, 20, 16, 20);
        return c;
    };

    // ---- the profile ---------------------------------------------------------------
    auto profile = card("cc-profile-card");
    auto heading = MakeLabel("cc-profile-heading", Tr("Profile"), 13.0f);
    heading->SetFontWeight(FontWeight::Bold);
    profile->AddChild(heading);
    // The picture, where the network takes one (Load shows it).
    {
        std::error_code ec;
        std::filesystem::remove_all(PictureStaging(), ec);
    }
    picture_ = std::make_shared<UltraCanvasProfilePictureEditor>("cc-profile-picture", 0, 0,
                                                                 static_cast<float>(kFieldWidth), kPictureSide);
    picture_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    picture_->SetHint(Tr("A photo of you, or anything square. Your contacts see it beside your name; it goes "
                         "to them end to end encrypted, like a message."));
    UltraCanvasProfilePicture* face = picture_->GetPicture();
    face->SetOutputDirectory(PathToUtf8(PictureStaging()));
    face->SetOutputSize(256);
    face->SetMaxOutputBytes(kMaxPictureBytes);
    StyleButton(picture_->GetChooseButton(), false);
    StyleButton(picture_->GetRemoveButton(), false, true);
    OnLook(picture_->GetRemoveButton(), [](UltraCanvasButton& b) { b.SetTextColors(L().danger); });
    picture_->onPictureChanged = [this](const std::string& path) {
        stagedPicture_ = path;
        pictureChanged_ = true;
        SavePicture();
    };
    picture_->onPictureError = [this](const std::string& error) {
        SetProfileStatus(TrF("The picture could not be used: {0}", error), true);
    };
    picture_->SetVisible(false);
    profile->AddChild(picture_);
    name_ = MakeInput("cc-profile-name", Tr("Your name, as your contacts see it"), kFieldWidth);
    // The initials follow the name while no picture is set.
    name_->onTextChanged = [this](const std::string& text) { picture_->SetName(Trim(text)); };
    profile->AddChild(Field("cc-profile-name-field", Tr("Name"), name_));
    // Under each: whether the relay has it confirmed - or, for the address,
    // Check (after opening the link e-mailed to it), for the phone the code to type.
    auto verifyRow = [this](int index, const std::string& id) {
        VerifyRow& v = verify_[index];
        const auto channel = static_cast<UltraIMContactChannel>(index);
        v.row = MakeRow(id, 6);
        v.state = MakeLabel(id + "-state", "", 9.0f, &Look::inkMuted);
        v.state->SetWrap(TextWrap::WrapWord);
        v.state->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
        v.row->AddChild(v.state);
        v.code = MakeInput(id + "-code", "123 456", 90);
        v.code->onEnterPressed = [this, channel](const std::string&) { Confirm(channel); return true; };
        v.row->AddChild(v.code);
        v.confirm = MakeButton(id + "-confirm", Tr("Confirm"), 84, true);
        v.confirm->SetOnClick([this, channel]() { Confirm(channel); });
        v.row->AddChild(v.confirm);
        v.again = MakeButton(id + "-again", Tr("Send again"), 96);
        v.again->SetOnClick([this, channel]() { SendAgain(channel); });
        v.row->AddChild(v.again);
        v.row->size.width = CSSLayout::Dimension::Px(static_cast<float>(kFieldWidth));
        v.row->SetVisible(false);
        return v.row;
    };
    email_ = MakeInput("cc-profile-email", "you@example.org", kFieldWidth);
    profile->AddChild(Field("cc-profile-email-field", Tr("E-mail address"), email_));
    profile->AddChild(verifyRow(static_cast<int>(UltraIMContactChannel::Email), "cc-profile-email-verify"));
    phone_ = MakeInput("cc-profile-phone", "+49 151 2345 6789", kFieldWidth);
    phone_->onEnterPressed = [this](const std::string&) { SaveProfile(); return true; };
    profile->AddChild(Field("cc-profile-phone-field", Tr("Phone number, with + and the country code"), phone_));
    profile->AddChild(verifyRow(static_cast<int>(UltraIMContactChannel::Phone), "cc-profile-phone-verify"));
    profile->AddChild(MakeNote("cc-profile-note",
                               Tr("Your contacts see your name. The e-mail address and the phone number are kept "
                               "for you alone - in the key vault on this computer and on your relay - to "
                               "recover your account with; nobody else is shown them."),
                               kFieldWidth));
    auto profileRow = MakeRow("cc-profile-actions", 10);
    saveProfile_ = MakeButton("cc-profile-save", Tr("Save profile"), 130, true);
    saveProfile_->SetOnClick([this]() { SaveProfile(); });
    profileRow->AddChild(saveProfile_);
    profileStatus_ = MakeLabel("cc-profile-status", "", kTextFont, &Look::inkMuted);
    profileStatus_->SetWrap(TextWrap::WrapWord);
    profileStatus_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    profileRow->AddChild(profileStatus_);
    profile->AddChild(profileRow);
    page->AddChild(profile);

    // ---- getting this ID back ------------------------------------------------------------
    auto recovery = card("cc-recovery-card");
    auto recoveryHeading = MakeLabel("cc-recovery-heading", Tr("Getting this ID back"), 13.0f);
    recoveryHeading->SetFontWeight(FontWeight::Bold);
    recovery->AddChild(recoveryHeading);
    recoveryText_ = MakeNote("cc-recovery-text", "", kFieldWidth);
    recovery->AddChild(recoveryText_);
    auto recoveryRow = MakeRow("cc-recovery-actions", 10);
    recoveryButton_ = MakeButton("cc-recovery-toggle", Tr("Turn recovery on"), 170);
    recoveryButton_->SetOnClick([this]() { ToggleRecovery(); });
    recoveryRow->AddChild(recoveryButton_);
    recoveryStatus_ = MakeLabel("cc-recovery-status", "", kTextFont, &Look::inkMuted);
    recoveryStatus_->SetWrap(TextWrap::WrapWord);
    recoveryStatus_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    recoveryRow->AddChild(recoveryStatus_);
    recovery->AddChild(recoveryRow);
    page->AddChild(recovery);

    // ---- signing in --------------------------------------------------------------------
    auto security = card("cc-protection-card");
    auto securityHeading = MakeLabel("cc-protection-heading", Tr("Signing in on this computer"), 13.0f);
    securityHeading->SetFontWeight(FontWeight::Bold);
    security->AddChild(securityHeading);
    protection_ = std::make_shared<UltraCanvasDropdown>("cc-protection", 0, 0, kFieldWidth, kControlHeight);
    protection_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    OnLook(protection_, [](UltraCanvasDropdown& drop) {
        DropdownStyle dropStyle = DropdownStyle::FromTheme(UltraCanvasTheme::Current(), drop.GetStyle());
        dropStyle.fontSize = kTextFont;
        dropStyle.cornerRadius = kControlRadius;
        dropStyle.maxItemWidth = static_cast<float>(kFieldWidth + 60);
        drop.SetStyle(dropStyle);
    });
    for (int i = 0; i < kProtectionCount; ++i) protection_->AddItem(ProtectionName(i));
    protection_->SetAccessibleName(Tr("How signing in is protected"));
    protection_->onSelectionChanged = [this](int, const DropdownItem&) { UpdateProtectionForm(); };
    security->AddChild(protection_);
    protectionText_ = MakeNote("cc-protection-about", "", kFieldWidth);
    security->AddChild(protectionText_);

    currentPassword_ = MakePasswordInput("cc-protection-current", Tr("Your password now"), kFieldWidth);
    currentPasswordRow_ = Field("cc-protection-current-field", Tr("Current password"), currentPassword_);
    security->AddChild(currentPasswordRow_);
    currentCode_ = MakeInput("cc-protection-current-code", "123 456", 140);
    currentCodeRow_ = Field("cc-protection-current-code-field", Tr("The code UltraAuthenticator shows now"), currentCode_);
    security->AddChild(currentCodeRow_);

    newPasswordRow_ = MakeRow("cc-protection-new", 10);
    newPassword_ = MakePasswordInput("cc-protection-new-password", Tr("8 characters or more"), kHalfField);
    newPasswordRow_->AddChild(Field("cc-protection-new-field", Tr("New password"), newPassword_));
    repeatPassword_ = MakePasswordInput("cc-protection-repeat", Tr("The same again"), kHalfField);
    repeatPassword_->onEnterPressed = [this](const std::string&) { SaveProtection(); return true; };
    newPasswordRow_->AddChild(Field("cc-protection-repeat-field", Tr("Repeat it"), repeatPassword_));
    security->AddChild(newPasswordRow_);

    newAuthenticator_ = MakeButton("cc-protection-new-authenticator", Tr("Use a new authenticator"), 200);
    newAuthenticator_->SetOnClick([this]() { StartAuthenticator(); });
    security->AddChild(newAuthenticator_);

    // The authenticator to add: its QR code, and the key for one that types it.
    authenticatorBox_ = MakeRow("cc-authenticator", 14);
    authenticatorBox_->layout.SetFlexAlignItems(CSSLayout::AlignItems::Start);
    qr_ = std::make_shared<UltraCanvasQRCode>("cc-authenticator-qr", 0, 0, kQrSide, kQrSide);
    qr_->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    qr_->size.width = CSSLayout::Dimension::Px(static_cast<float>(kQrSide));
    qr_->size.height = CSSLayout::Dimension::Px(static_cast<float>(kQrSide));
    qr_->SetForegroundColor(Colors::Black);
    qr_->SetBackgroundColor(Colors::White);
    qr_->SetQuietZoneModules(2);
    authenticatorBox_->AddChild(qr_);
    auto steps = std::make_shared<UltraCanvasContainer>("cc-authenticator-steps");
    steps->layout.SetFlexColumn().SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    steps->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    const int stepsWidth = kFieldWidth - kQrSide - 14;
    steps->AddChild(MakeNote("cc-authenticator-how",
                             Tr("1. In UltraAuthenticator choose Add account and scan this code - from the screen, "
                             "or with your phone's authenticator app. Without a camera, type the key below."),
                             stepsWidth));
    authenticatorKey_ = MakeLabel("cc-authenticator-key", "", 9.5f, &Look::ink);
    authenticatorKey_->SetWrap(TextWrap::WrapWord);
    authenticatorKey_->size.width = CSSLayout::Dimension::Px(static_cast<float>(stepsWidth));
    steps->AddChild(authenticatorKey_);
    steps->AddChild(MakeNote("cc-authenticator-then", Tr("2. Type the 6-digit code it shows for ChatCube:"), stepsWidth));
    newCode_ = MakeInput("cc-authenticator-code", "123 456", 140);
    newCode_->onEnterPressed = [this](const std::string&) { SaveProtection(); return true; };
    steps->AddChild(newCode_);
    authenticatorBox_->AddChild(steps);
    security->AddChild(authenticatorBox_);

    auto securityRow = MakeRow("cc-protection-actions", 10);
    saveProtection_ = MakeButton("cc-protection-save", Tr("Save sign-in protection"), 200, true);
    saveProtection_->SetOnClick([this]() { SaveProtection(); });
    securityRow->AddChild(saveProtection_);
    protectionStatus_ = MakeLabel("cc-protection-status", "", kTextFont, &Look::inkMuted);
    protectionStatus_->SetWrap(TextWrap::WrapWord);
    protectionStatus_->layoutItem.SetFlexGrow(1).SetFlexShrink(1);
    securityRow->AddChild(protectionStatus_);
    security->AddChild(securityRow);
    page->AddChild(security);

    // Escape closes, as in the framework's other secondary windows.
    window_->eventCallback = [this](const UCEvent& event) {
        if (event.type == UCEventType::KeyUp && event.virtualKey == UCKeys::Escape) {
            Close();
            return true;
        }
        return false;
    };
    FitToWidth(static_cast<int>(window_->GetWidth()));
    window_->Show();
}

void ChatCubeProfileWindow::FitToWidth(int width) {
    if (!page_ || width <= 0) return;
    // The cards are the field's width and their padding; the page's own padding around them.
    constexpr int cardWidth = kFieldWidth + 40;
    const int room = width - 40;
    FitRule rule;
    rule.column = static_cast<float>(kFieldWidth);
    rule.wideFrom = static_cast<float>(kFieldWidth - 40);     // a field, a text across the card
    rule.partFrom = static_cast<float>(kHalfField - 20);      // half a row: one of two fields
    const int lack = std::max(0, cardWidth - room);
    FitWidths(*page_, static_cast<float>(lack), rule, builtWidths_);
    // A confirmation's words over its field and buttons when the row is too narrow for both.
    for (VerifyRow& v : verify_) {
        if (!v.row || !v.state) continue;
        v.row->layout.SetFlexWrap(lack > 0 ? CSSLayout::FlexWrap::Wrap : CSSLayout::FlexWrap::NoWrap);
        v.state->layoutItem.SetFlexBasis(lack > 0 ? CSSLayout::Dimension::Pct(100) : CSSLayout::Dimension::Auto());
        v.row->InvalidateLayout();
    }
    page_->InvalidateLayout();
    if (window_) window_->RequestRedraw();
}

void ChatCubeProfileWindow::Load() {
    if (!window_) return;
    current_ = UltraIM_GetSignInProtection(providerId_);
    protection_->SetSelectedIndex(static_cast<int>(current_), false);
    UpdateProtectionForm();
    UltraIM_FetchAccountProfile(providerId_, [this](const UltraIMResult& r, const UltraIMAccountProfile& p) {
        if (!window_) return;
        if (!r) {
            SetProfileStatus(r.message, true);
            return;
        }
        name_->SetText(p.displayName);
        email_->SetText(p.email);
        phone_->SetText(p.phoneNumber);
        picture_->SetVisible(p.pictureSupported);
        picture_->SetName(p.displayName);
        picture_->SetPicturePath(p.picturePath);
        pictureChanged_ = false;
        stagedPicture_.clear();
        profile_ = p;
        UpdateVerification();
        UpdateRecovery();
        if (p.email.empty() || p.phoneNumber.empty())
            SetProfileStatus(Tr("Add your e-mail address and phone number: they are how you get your account back."));
        ShowPlan();
    });
}

void ChatCubeProfileWindow::ShowPlan() {
    // Nothing to show a relay that confirms no number, or one that knows a
    // plan paid for a while yet.
    constexpr int64_t kSoon = 7 * 24 * 3600;
    if (planAsked_ || !cloud_ || !profile_.phoneCodesAvailable) return;
    if (profile_.paidPlan && profile_.paidUntil > static_cast<int64_t>(std::time(nullptr)) + kSoon) return;
    UltraIMProviderInfo info;
    if (!UltraIM_GetProviderInfo(providerId_, info) || info.localUserId.empty() ||
        info.connectionState != UltraIMConnectionState::Connected)
        return;                                 // ConnectionChanged comes again
    planAsked_ = true;
    const bool had = profile_.paidPlan;
    cloud_->AskPlanPass(info.localUserId, [this, had](CloudStorage::PlanPass state, const std::string& pass) {
        if (!window_) return;
        planState_ = state;
        if (state != CloudStorage::PlanPass::Given) return UpdateVerification();
        UltraIM_ShowPlanPass(providerId_, pass, [this, had](const UltraIMResult& r) {
            if (!window_) return;
            if (!r) {
                // Not taken: the relay's own words, where a number waits for it.
                planState_ = CloudStorage::PlanPass::NotAnswered;
                UpdateVerification();
                if (NeedsPlan() && !profile_.phoneNumber.empty() && r.code != UltraIMResultCode::CapabilityMissing)
                    SetProfileStatus(r.message, true);
                return;
            }
            Refresh([this, had]() {
                // A number typed while the relay knew no plan got no code: now it does.
                if (!had && profile_.paidPlan && !profile_.phoneNumber.empty() && !profile_.phoneVerified)
                    SendAgain(UltraIMContactChannel::Phone);
            });
        });
    });
}

void ChatCubeProfileWindow::Refresh(std::function<void()> then) {
    UltraIM_FetchAccountProfile(providerId_, [this, then](const UltraIMResult& r, const UltraIMAccountProfile& p) {
        if (!window_ || !r) return;
        profile_ = p;
        // After a save the network's own copy is shown; the staged one goes.
        if (!pictureChanged_) ShowStoredPicture(p);
        UpdateVerification();
        UpdateRecovery();
        if (then) then();
    });
}

void ChatCubeProfileWindow::ConnectionChanged() {
    if (window_ && !closed_) Refresh([this]() { ShowPlan(); });
}

void ChatCubeProfileWindow::ShowStoredPicture(const UltraIMAccountProfile& stored) {
    if (!stored.pictureSupported || stored.picturePath == picture_->GetPicturePath()) return;
    const std::string staged = picture_->GetPicturePath();
    picture_->SetPicturePath(stored.picturePath);
    std::error_code ec;
    if (!staged.empty() && PathFromUtf8(staged).parent_path() == PictureStaging())
        std::filesystem::remove(PathFromUtf8(staged), ec);
}

void ChatCubeProfileWindow::PictureAfterFailedSave(const std::string& error, bool pictureAlone) {
    // What the provider had before this save (Load, Refresh).
    const std::string before = profile_.picturePath;
    UltraIM_FetchAccountProfile(providerId_, [this, before, error, pictureAlone](const UltraIMResult& r,
                                                                                 const UltraIMAccountProfile& p) {
        if (!window_ || !r || p.picturePath == before) return;      // not taken: still to save
        profile_ = p;
        pictureChanged_ = false;
        stagedPicture_.clear();
        ShowStoredPicture(p);
        // The picture alone (SavePicture): nothing of the person's is lost,
        // the relay's words are a note. With Save profile, the fields were.
        if (pictureAlone)
            SetProfileStatus(p.picturePath.empty()
                                 ? TrF("Your picture is removed, and your contacts are told. (Your relay said: {0})", error)
                                 : TrF("Your picture is saved and goes to your contacts. (Your relay said: {0})", error));
        else
            SetProfileStatus(p.picturePath.empty()
                                 ? TrF("Your picture is removed, and your contacts are told. The rest could not be saved: {0}", error)
                                 : TrF("Your picture is saved and goes to your contacts. The rest could not be saved: {0}", error),
                             true);
        if (onProfileChanged) onProfileChanged(p);
    });
}

void ChatCubeProfileWindow::UpdateVerification() {
    for (int index = 0; index < 2; ++index) {
        VerifyRow& v = verify_[index];
        const bool email = index == static_cast<int>(UltraIMContactChannel::Email);
        const std::string& value = email ? profile_.email : profile_.phoneNumber;
        const bool confirmed = email ? profile_.emailVerified : profile_.phoneVerified;
        // Nothing to say without a value, or without a relay that confirms it.
        const bool confirms = email ? profile_.recoveryAvailable || profile_.waitsForEmail : profile_.phoneCodesAvailable;
        v.row->SetVisible(!value.empty() && confirms);
        // Nothing went out: there is no link to open and no code to type, only
        // another to ask for.
        const bool notSent = !confirmed && (email ? profile_.emailLinkFailed : profile_.phoneCodeFailed);
        // An SMS costs the relay's operator money: no code without a paid
        // plan (relay 1.19). What is missing, and where it is got.
        const bool needsPlan = !email && NeedsPlan();
        const bool plansToSee = needsPlan && planState_ == CloudStorage::PlanPass::NotPaid;
        if (confirmed) {
            v.state->SetText(Tr("Confirmed"));
            SetInk(v.state, &Look::accent);
        } else if (needsPlan) {
            v.state->SetText(
                plansToSee ? Tr("Not confirmed - that takes a paid ULTRA OS Cloud plan, and your account has none.")
                : planState_ == CloudStorage::PlanPass::NotAnswered && planAsked_
                    ? Tr("Not confirmed - ChatCube could not ask your ULTRA OS Cloud account for your plan. It asks "
                         "again when this window is opened.")
                    : Tr("Not confirmed - that takes a paid ULTRA OS Cloud plan. Sign in to your ULTRA OS Cloud "
                         "account in Settings > Networks > Cloud storage on a computer; ChatCube then tells your "
                         "relay."));
            SetInk(v.state, &Look::inkMuted);
        } else if (notSent) {
            v.state->SetText(email ? Tr("Not confirmed yet - the e-mail with the link could not be sent:")
                                   : Tr("Not confirmed yet - the SMS with the code could not be sent:"));
            SetInk(v.state, &Look::danger);
        } else {
            v.state->SetText(email ? Tr("Not confirmed yet - open the link we e-mailed you, then:")
                                   : Tr("Not confirmed yet - type the code we sent by SMS:"));
            SetInk(v.state, &Look::inkMuted);
        }
        v.code->SetVisible(!confirmed && !email && !notSent && !needsPlan);
        v.confirm->SetText(email ? Tr("Check") : Tr("Confirm"));
        v.confirm->SetVisible(!confirmed && !notSent && !needsPlan);
        v.again->SetText(plansToSee ? Tr("See the plans") : Tr("Send again"));
        v.again->SetVisible(!confirmed && (!needsPlan || plansToSee));
    }
    if (window_) window_->RequestRedraw();
}

void ChatCubeProfileWindow::Confirm(UltraIMContactChannel channel) {
    if (channel == UltraIMContactChannel::Email) {
        // The link was opened in a browser: whether the relay saw it.
        UltraIM_FetchAccountProfile(providerId_, [this](const UltraIMResult& r, const UltraIMAccountProfile& p) {
            if (!window_) return;
            if (!r) return SetProfileStatus(r.message, true);
            profile_ = p;
            UpdateVerification();
            UpdateRecovery();
            SetProfileStatus(p.emailVerified     ? Tr("Your e-mail address is confirmed.")
                             : p.emailLinkFailed ? Tr("The e-mail could not be sent. Check the address, or try again later.")
                                                 : Tr("Not yet - open the link in the e-mail we sent, or Send again."),
                             !p.emailVerified);
        });
        return;
    }
    VerifyRow& v = verify_[static_cast<int>(channel)];
    const std::string code = Trim(v.code->GetText());
    if (code.empty()) return SetProfileStatus(Tr("Type the code first."), true);
    v.confirm->SetDisabled(true);
    UltraIM_VerifyContact(providerId_, channel, code, [this, channel](const UltraIMResult& r) {
        if (!window_) return;
        VerifyRow& row = verify_[static_cast<int>(channel)];
        row.confirm->SetDisabled(false);
        if (!r) return SetProfileStatus(r.message, true);
        row.code->SetText(std::string());
        SetProfileStatus(Tr("Your phone number is confirmed."));
        Refresh();
    });
}

void ChatCubeProfileWindow::SendAgain(UltraIMContactChannel channel) {
    if (channel == UltraIMContactChannel::Phone && NeedsPlan()) {
        // The button reads "See the plans" then: the store's page for them.
        const std::string more = cloud_ ? cloud_->GetInfo().moreUrl : std::string();
        OpenURL(more.rfind("http", 0) == 0 ? more : std::string("https://store.ultraos.eu/storage/"));
        return;
    }
    UltraIM_ResendContactCode(providerId_, channel, [this, channel](const UltraIMResult& r) {
        if (!window_) return;
        const bool email = channel == UltraIMContactChannel::Email;
        if (r) {
            const std::string sent = email ? Tr("A new link is on its way to your e-mail - the one before no longer works.")
                                           : Tr("A new code is on its way by SMS.");
            SetProfileStatus(sent);
            // (The main window's status line may still say that none was sent.)
            if (onSaved) onSaved(sent);
        } else {
            SetProfileStatus(r.message, true);
        }
        // The row under the field follows: a link to open or a code to type
        // now, or none. What could not be sent is said in the reader's
        // language; asking too often, or a relay out of reach, in its own
        // words (above).
        const bool refused = !r && r.code == UltraIMResultCode::InvalidArgument;
        Refresh([this, refused, email]() {
            if (!refused || !(email ? profile_.emailLinkFailed : profile_.phoneCodeFailed)) return;
            SetProfileStatus(email ? Tr("The e-mail could not be sent. Check the address, or try again later.")
                                   : Tr("The SMS could not be sent. Check the phone number, or try again later."), true);
        });
    });
}

void ChatCubeProfileWindow::UpdateRecovery() {
    const bool confirmed = profile_.emailVerified;
    // Nothing heard from the relay (connecting, or the connection lost): what
    // it offers is not known - which is not the same as offering nothing.
    // ConnectionChanged asks again once it is back.
    UltraIMProviderInfo info;
    const bool reachable = !UltraIM_GetProviderInfo(providerId_, info) ||
                           info.connectionState == UltraIMConnectionState::Connected;
    if (!profile_.recoveryAvailable && !reachable) {
        recoveryText_->SetText(Tr("Your relay cannot be reached at the moment. Whether it offers recovery, and "
                               "which of your addresses are confirmed, shows here as soon as it answers again."));
        recoveryButton_->SetVisible(false);
        recoveryStatus_->SetText(std::string());
    } else if (!profile_.recoveryAvailable) {
        recoveryText_->SetText(Tr("Your relay does not offer recovery - it needs to be able to send e-mail. "
                               "Without it, a ChatCube ID lost with its computer cannot come back: keep "
                               "ChatCube's data folder in your backups."));
        recoveryButton_->SetVisible(false);
    } else if (profile_.recoveryEnabled) {
        recoveryText_->SetText(Tr("Recovery is on. On another computer, \"Recover my ChatCube ID\" on the sign-in "
                               "page has a link e-mailed to your address; opening it and confirming brings this "
                               "ID back there. You get an e-mail whenever that happens. Your relay keeps a copy "
                               "of your key for it.") +
                               (profile_.phoneRecoveryAvailable && profile_.phoneVerified
                                    ? " " + Tr("Without that mailbox, your confirmed phone number does it too: the link "
                                               "then comes by SMS, and the ID is handed over a day after you confirm - "
                                               "until then every device signed in to it can stop it.")
                                    : std::string()));
        recoveryButton_->SetText(Tr("Turn recovery off"));
        recoveryButton_->SetVisible(true);
        recoveryButton_->SetDisabled(false);
    } else {
        recoveryText_->SetText(Tr("If this computer is lost, your ID can come back on another one: your relay keeps "
                               "a copy of your key and gives it back to the computer that asked, once you confirm "
                               "through the link it e-mails to your confirmed address - so keep that mailbox safe. "
                               "Whoever runs the relay can read that copy, so turn this on only with a relay you "
                               "trust."));
        recoveryButton_->SetText(Tr("Turn recovery on"));
        recoveryButton_->SetVisible(true);
        recoveryButton_->SetDisabled(!confirmed);
        if (!confirmed) recoveryStatus_->SetText(Tr("Confirm your e-mail address first."));
        else recoveryStatus_->SetText(std::string());
    }
    if (window_) window_->RequestRedraw();
}

void ChatCubeProfileWindow::ToggleRecovery() {
    const bool on = !profile_.recoveryEnabled;
    recoveryButton_->SetDisabled(true);
    recoveryStatus_->SetText(on ? Tr("Turning recovery on\xE2\x80\xA6") : Tr("Turning recovery off\xE2\x80\xA6"));
    UltraIM_SetRecoveryEnabled(providerId_, on, [this, on](const UltraIMResult& r) {
        if (!window_) return;
        recoveryButton_->SetDisabled(false);
        if (!r) {
            recoveryStatus_->SetText(r.message);
            SetInk(recoveryStatus_, &Look::danger);
            return;
        }
        SetInk(recoveryStatus_, &Look::inkMuted);
        recoveryStatus_->SetText(on ? Tr("Recovery is on.") : Tr("Recovery is off - the relay deleted its copy of your key."));
        if (onSaved) onSaved(on ? Tr("Account recovery is on.") : Tr("Account recovery is off."));
        Refresh();
    });
}

UltraIMSignInProtection ChatCubeProfileWindow::Chosen() const {
    const int index = protection_ ? protection_->GetSelectedIndex() : 0;
    return static_cast<UltraIMSignInProtection>(std::clamp(index, 0, 3));
}

void ChatCubeProfileWindow::SetProfileStatus(const std::string& text, bool error) {
    if (!profileStatus_) return;
    profileStatus_->SetText(text);
    SetInk(profileStatus_, error ? &Look::danger : &Look::inkMuted);
}

void ChatCubeProfileWindow::SetProtectionStatus(const std::string& text, bool error) {
    if (!protectionStatus_) return;
    protectionStatus_->SetText(text);
    SetInk(protectionStatus_, error ? &Look::danger : &Look::inkMuted);
}

void ChatCubeProfileWindow::UpdateProtectionForm() {
    if (!window_) return;
    const UltraIMSignInProtection chosen = Chosen();
    protectionText_->SetText(ProtectionAbout(static_cast<int>(chosen)));
    const bool nowPassword = UltraIM_ProtectionHasPassword(current_);
    const bool nowCode = UltraIM_ProtectionHasCode(current_);
    const bool wantPassword = UltraIM_ProtectionHasPassword(chosen);
    const bool wantCode = UltraIM_ProtectionHasCode(chosen);
    // What protects it now proves any change of it.
    currentPasswordRow_->SetVisible(nowPassword);
    currentCodeRow_->SetVisible(nowCode);
    newPasswordRow_->SetVisible(wantPassword);
    newPassword_->SetPlaceholder(nowPassword ? Tr("Leave empty to keep it") : Tr("8 characters or more"));
    // A code wanted and none there: the authenticator to add, at once.
    if (wantCode && !nowCode && !authenticatorShown_) StartAuthenticator();
    authenticatorBox_->SetVisible(wantCode && authenticatorShown_);
    newAuthenticator_->SetVisible(wantCode && nowCode && !authenticatorShown_);
    window_->RequestRedraw();
}

void ChatCubeProfileWindow::StartAuthenticator() {
    std::string link;
    const UltraIMResult r = UltraIM_StartAuthenticatorSetup(providerId_, link);
    if (!r) {
        SetProtectionStatus(r.message, true);
        return;
    }
    qr_->SetContent(link);
    authenticatorKey_->SetText(TrF("Key: {0}", KeyOfLink(link)));
    newCode_->SetText(std::string());
    authenticatorShown_ = true;
    authenticatorBox_->SetVisible(UltraIM_ProtectionHasCode(Chosen()));
    newAuthenticator_->SetVisible(false);
    if (window_) window_->RequestRedraw();
}

void ChatCubeProfileWindow::SavePicture() {
    // With what the account has now (Load, Refresh), so that choosing a
    // picture does not save a name half typed. Not loaded yet (no name):
    // the picture waits for Save profile, and says so.
    UltraIMAccountProfile profile = profile_;
    if (profile.displayName.empty()) {
        SetProfileStatus(stagedPicture_.empty() ? Tr("Picture removed - Save profile tells your contacts.")
                                                : Tr("New picture - Save profile sends it to your contacts."));
        return;
    }
    profile.pictureChanged = true;
    profile.picturePath = stagedPicture_;
    SetProfileStatus(Tr("Saving your picture\xE2\x80\xA6"));
    UltraIM_UpdateAccountProfile(providerId_, profile, [this, profile](const UltraIMResult& r) {
        if (!window_) return;
        if (!r) {
            SetProfileStatus(r.message, true);
            PictureAfterFailedSave(r.message, true);
            return;
        }
        // (Another one chosen meanwhile is on its own way.)
        if (stagedPicture_ == profile.picturePath) {
            pictureChanged_ = false;
            stagedPicture_.clear();
        }
        SetProfileStatus(profile.picturePath.empty()
                             ? Tr("Your picture is removed. Your contacts see your initials again once they are online.")
                             : Tr("Your picture is saved. Your contacts get it as soon as they are online."));
        Refresh();
        if (onProfileChanged) onProfileChanged(profile);
    });
}

void ChatCubeProfileWindow::SaveProfile() {
    UltraIMAccountProfile profile;
    profile.displayName = Trim(name_->GetText());
    profile.email = Trim(email_->GetText());
    profile.phoneNumber = Trim(phone_->GetText());
    if (profile.displayName.empty()) return SetProfileStatus(Tr("Type the name your contacts see."), true);
    if (profile.email.empty()) return SetProfileStatus(Tr("Type your e-mail address - it is how you recover the account."), true);
    if (profile.phoneNumber.empty())
        return SetProfileStatus(Tr("Type your phone number - it is how you recover the account."), true);
    if (pictureChanged_) {
        profile.pictureChanged = true;
        profile.picturePath = stagedPicture_;
    }
    saveProfile_->SetDisabled(true);
    SetProfileStatus(Tr("Saving\xE2\x80\xA6"));
    UltraIM_UpdateAccountProfile(providerId_, profile, [this, profile](const UltraIMResult& r) {
        if (!window_) return;
        saveProfile_->SetDisabled(false);
        if (!r) {
            SetProfileStatus(r.message, true);
            if (profile.pictureChanged) PictureAfterFailedSave(r.message);
            return;
        }
        if (profile.pictureChanged) {
            pictureChanged_ = false;
            stagedPicture_.clear();
            SetProfileStatus(profile.picturePath.empty()
                                 ? Tr("Saved. Your contacts see your initials again once they are online.")
                                 : Tr("Saved. Your contacts get the new picture as soon as they are online."));
        } else {
            SetProfileStatus(Tr("Saved. A changed e-mail address or phone number gets a code to confirm it."));
        }
        Refresh([this]() {
            // Not "gets a code", then: it is saved, and nothing was sent.
            const bool noLink = profile_.recoveryAvailable && profile_.emailLinkFailed;
            const bool noCode = profile_.phoneCodesAvailable && profile_.phoneCodeFailed;
            if (noLink && noCode)
                SetProfileStatus(Tr("Saved, but neither the e-mail with the link nor the SMS with the code could be "
                                    "sent. Check the address and the number, or send them again later."), true);
            else if (noLink)
                SetProfileStatus(Tr("Saved, but the e-mail with the link for your address could not be sent. "
                                    "Check the address, or send it again later."), true);
            else if (noCode)
                SetProfileStatus(Tr("Saved, but the SMS with the code for your phone number could not be sent. "
                                    "Check the number, or send it again later."), true);
        });
        if (onProfileChanged) onProfileChanged(profile);
        if (onSaved) onSaved(Tr("Your profile is saved."));
    });
}

void ChatCubeProfileWindow::SaveProtection() {
    UltraIMProtectionChange change;
    change.protection = Chosen();
    const bool wantPassword = UltraIM_ProtectionHasPassword(change.protection);
    const bool wantCode = UltraIM_ProtectionHasCode(change.protection);
    if (UltraIM_ProtectionHasPassword(current_)) change.currentPassword = currentPassword_->GetText();
    if (UltraIM_ProtectionHasCode(current_)) change.currentCode = Trim(currentCode_->GetText());
    if (wantPassword) {
        change.newPassword = newPassword_->GetText();
        if (change.newPassword != repeatPassword_->GetText())
            return SetProtectionStatus(Tr("The two new passwords are not the same."), true);
    }
    if (wantCode && authenticatorShown_) {
        change.newCode = Trim(newCode_->GetText());
        if (change.newCode.empty())
            return SetProtectionStatus(Tr("Type the code the authenticator shows, to show it was added."), true);
    }
    if (change.protection == current_ && change.newPassword.empty() && !authenticatorShown_)
        return SetProtectionStatus(Tr("Nothing to change."));
    saveProtection_->SetDisabled(true);
    SetProtectionStatus(Tr("Saving\xE2\x80\xA6 (the password is stretched: this takes a moment)"));
    UltraIM_SetSignInProtection(providerId_, change, [this](const UltraIMResult& r) {
        if (!window_) return;
        saveProtection_->SetDisabled(false);
        if (!r) {
            SetProtectionStatus(r.message, true);
            return;
        }
        current_ = UltraIM_GetSignInProtection(providerId_);
        authenticatorShown_ = false;
        qr_->SetContent(std::string());
        currentPassword_->SetText(std::string());
        currentCode_->SetText(std::string());
        newPassword_->SetText(std::string());
        repeatPassword_->SetText(std::string());
        newCode_->SetText(std::string());
        protection_->SetSelectedIndex(static_cast<int>(current_), false);
        UpdateProtectionForm();
        const std::string text = TrF("Signing in now: {0}.", ProtectionName(static_cast<int>(current_)));
        SetProtectionStatus(TrF("Saved. {0}", text));
        if (onSaved) onSaved(text);
    });
}

} // namespace ChatCube
