// Apps/ChatCube/ui/ChatCubeProfileWindow.h
// The Edit profile window: the ChatCube account's name, e-mail address and
// phone number, and how signing in on this computer is protected.
//
//   Profile
//     (picture)  Profile picture
//                [Change picture] [Remove]
//                who sees it
//     Name           [ Erin                         ]
//     E-mail         [ erin@example.org             ]
//     Phone number   [ +49 151 2345 6789            ]
//     Kept for you alone, to recover your account ...       [Save profile]
//
//   Signing in on this computer
//     [ A password and a code from UltraAuthenticator  v ]
//     what that protects against, in one sentence
//     Current password [ ••••••• ]      (when there is one now)
//     Current code     [ ______ ]       (when a code is asked for now)
//     New password     [ ••••••• ]  Repeat [ ••••••• ]
//     [QR]  In UltraAuthenticator: Add account - scan this code
//           (or type the key: JBSW Y3DP ...), then type the code it shows
//           [ ______ ]
//                                                [Save sign-in protection]
//     status line
//
// Under the e-mail address: "Confirmed", or Check (once the link the relay
// e-mailed was opened) and Send again; under the phone number, the code the
// relay texted to type back. Below, "Getting this ID back": account recovery
// on or off - the relay then keeps a copy of the key, which a link e-mailed
// to the confirmed address brings back on another computer (the sign-in
// page's "Recover my ChatCube ID").
//
// The picture (where the network takes one: ChatCube Direct) is chosen and
// placed with the framework's UltraCanvasProfilePictureEditor, kept under
// the 32 KiB a sealed body carries, and is saved as soon as it is chosen
// (or removed), as the messengers do: to every contact, end to end. *Save
// profile* is for the fields under it. The name goes to the contacts; the e-mail and the phone number into the
// identity's key vault and to the relay, for the owner alone (UltraIM's
// account profile). The protection is UltraIM's sign-in protection: the
// identity's vault behind a password, and/or the code of an authenticator
// app - UltraAuthenticator scans the QR code from this screen, any other
// authenticator from a phone. Changing it asks for what protects it now.
//
// Version: 0.1.8 - a phone number is confirmed only with a paid plan: ShowPlan shows the relay the pass of the
//                  owner's ULTRA OS Cloud account (SetCloud), and the row under the number says what is missing
// Version: 0.1.7 - FitToWidth: a narrow window (a phone) has everything as wide as it has room for
// Version: 0.1.6 - ConnectionChanged: what the relay says (confirmed, recovery) read again when it is back;
//                  while it cannot be reached the window says so instead of "offers no recovery"
// Version: 0.1.5 - the picture is saved as soon as it is chosen or removed (SavePicture), not with Save
//                  profile: chosen, it looked set while the main window and the contacts had none
// Version: 0.1.4 - a save the relay refused or could not be reached for: the picture, stored all the same,
//                  is told to the main window and shown as saved (PictureAfterFailedSave)
// Version: 0.1.3 - the profile picture (where the network takes one): chosen, placed, sent with Save profile
// Version: 0.1.2 - the e-mail address confirmed by the link e-mailed to it; recovery by an e-mailed link
// Version: 0.1.1 - confirming the e-mail and phone with the relay's codes; account recovery on or off
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasWindow.h"
#include "ChatCubeCloud.h"
#include "UltraIM/UltraIMTypes.h"

#include <functional>
#include <map>
#include <memory>
#include <string>

namespace UltraCanvas {
class UltraCanvasButton;
class UltraCanvasProfilePictureEditor;
class UltraCanvasContainer;
class UltraCanvasDropdown;
class UltraCanvasLabel;
class UltraCanvasQRCode;
class UltraCanvasTextInput;
}

namespace ChatCube {

class ChatCubeProfileWindow {
public:
    explicit ChatCubeProfileWindow(std::string providerId);
    ~ChatCubeProfileWindow();
    // The owner's ULTRA OS Cloud account, as ChatCube has it: where the pass
    // for a paid plan comes from (ShowPlan). None: a ChatCube without it.
    void SetCloud(std::shared_ptr<CloudStorage> cloud) { cloud_ = std::move(cloud); }

    // Opens the window over `host` (or brings it forward) and fills it from
    // the provider. With `preset`, the protection list starts on it - the
    // choice made when the ID was created, finished here (an authenticator
    // to scan) - and `currentPassword` fills the current password's field.
    void Show(UltraCanvas::UltraCanvasWindowBase* host);
    void Show(UltraCanvas::UltraCanvasWindowBase* host, UltraIMSignInProtection preset,
              const std::string& currentPassword);
    void Close();
    // The network's connection came or went, or it said something new of the
    // profile (the main window tells): an open window asks again what the relay says - which addresses are confirmed,
    // whether it offers recovery - without touching what is being typed.
    void ConnectionChanged();

    // After a save: what was saved, for the main window's status line and header.
    std::function<void(const std::string& text)> onSaved;
    std::function<void(const UltraIMAccountProfile& profile)> onProfileChanged;

private:
    void Build(UltraCanvas::UltraCanvasWindowBase* host);
    // The cards, fields and texts for a window `width` wide: as built when
    // it is wide enough, narrower by what it lacks when not (a phone).
    void FitToWidth(int width);
    void Load();
    void SaveProfile();
    // The picture just chosen (or removed) saved at once, with the name,
    // e-mail and phone the account has now - what is typed in the fields
    // waits for Save profile.
    void SavePicture();
    // The fields the chosen protection needs, and the current one's proofs.
    void UpdateProtectionForm();
    // A new authenticator secret, shown as a QR code (and its key).
    void StartAuthenticator();
    void SaveProtection();
    // The profile again from the provider: what is confirmed, and recovery.
    // `then`, once it is here and shown.
    void Refresh(std::function<void()> then = nullptr);
    // The provider's own copy of the picture in place of the one staged for
    // a save that went through.
    void ShowStoredPicture(const UltraIMAccountProfile& stored);
    // A save that came back with an error after a picture was handed over:
    // the network keeps the picture before it asks its server about the
    // rest, so it may be stored and on its way all the same. Asked, and when
    // it is: shown as saved here and told to the main window.
    void PictureAfterFailedSave(const std::string& error, bool pictureAlone = false);
    void UpdateVerification();
    // A phone number is confirmed only for an ID whose owner pays for a plan
    // (an SMS costs the relay's operator money). When the relay knows of
    // none, or of one that ends soon: asks the owner's ULTRA OS Cloud account
    // for its pass and shows it to the relay - once each time the window
    // opens - and has the code sent that a number typed before did not get.
    void ShowPlan();
    // The relay confirms numbers, and knows no paid plan for this ID.
    bool NeedsPlan() const { return profile_.phoneCodesAvailable && !profile_.paidPlan && !profile_.phoneVerified; }
    void Confirm(UltraIMContactChannel channel);
    void SendAgain(UltraIMContactChannel channel);
    void UpdateRecovery();
    void ToggleRecovery();
    void SetProfileStatus(const std::string& text, bool error = false);
    void SetProtectionStatus(const std::string& text, bool error = false);
    UltraIMSignInProtection Chosen() const;

    std::string providerId_;
    std::shared_ptr<CloudStorage> cloud_;
    bool planAsked_ = false;                // this opening asked the account for its pass
    CloudStorage::PlanPass planState_ = CloudStorage::PlanPass::NotSignedIn;    // and what it said
    UltraIMSignInProtection current_ = UltraIMSignInProtection::DeviceKey;
    bool authenticatorShown_ = false;       // a set-up waits for its first code
    bool closed_ = true;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow>    window_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> page_;          // the column that scrolls
    std::map<UltraCanvas::CSSLayout::Element*, float>  builtWidths_;   // FitToWidth's memory
    // The picture, and one chosen or removed since the window was filled:
    // sent with the next Save profile.
    std::shared_ptr<UltraCanvas::UltraCanvasProfilePictureEditor> picture_;
    std::string stagedPicture_;
    bool pictureChanged_ = false;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> name_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> email_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> phone_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    saveProfile_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     profileStatus_;
    UltraIMAccountProfile profile_;             // as the provider said last
    // Under each of the two fields (UltraIMContactChannel's order).
    struct VerifyRow {
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> row;
        std::shared_ptr<UltraCanvas::UltraCanvasLabel>     state;     // "Confirmed" / "Type the code sent to it"
        std::shared_ptr<UltraCanvas::UltraCanvasTextInput> code;
        std::shared_ptr<UltraCanvas::UltraCanvasButton>    confirm;
        std::shared_ptr<UltraCanvas::UltraCanvasButton>    again;
    };
    VerifyRow verify_[2];
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     recoveryText_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    recoveryButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     recoveryStatus_;

    std::shared_ptr<UltraCanvas::UltraCanvasDropdown>  protection_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     protectionText_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> currentPasswordRow_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> currentPassword_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> currentCodeRow_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> currentCode_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> newPasswordRow_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> newPassword_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> repeatPassword_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    newAuthenticator_;   // replace the one there is
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> authenticatorBox_;
    std::shared_ptr<UltraCanvas::UltraCanvasQRCode>    qr_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     authenticatorKey_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> newCode_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton>    saveProtection_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel>     protectionStatus_;
};

} // namespace ChatCube
