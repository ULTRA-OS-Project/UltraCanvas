// Apps/UltraVerify/ui/VerifyCheck.cpp
// Check: reads the code somebody shows - with the camera, from a picture or
// pasted - and says what it says. No account, and no network once the keys
// are here (core/ShownCode.h). Nothing that is scanned is kept or sent.
//
// Author: UltraCanvas Framework / ULTRA OS
#include "VerifyWindow.h"

#include "UltraCanvasDebug.h"
#include "UltraCanvasFileLoader.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <ctime>

using namespace UltraCanvas;

namespace UltraVerify {

namespace {
constexpr unsigned kScanMs = 200;
constexpr float kCameraHeight = 340.0f;
}

void VerifyWindow::BuildCheck() {
    UltraCanvasContainer& pane = NewPane(Tr("Check a code"),
                                         Tr("Somebody shows you a code of UltraVerify's: read it here. It needs no account and no network, and nothing of it is kept."));
    checkedPane_ = Ui::MakeColumn("uvChecked");
    pane.AddChild(checkedPane_);

    auto section = Ui::MakeSection("uvScan", "");
    if (QRCodeUtils::IsDecoderAvailable()) {
        camera_ = std::make_shared<UltraCanvasVideoRecorderElement>("uvCamera", 0, 0, 0, kCameraHeight);
        camera_->layoutItem.SetFlexShrink(0);
        VideoCaptureConfig capture;
        capture.captureAudio = false;      // a code has no sound: no microphone is opened
        capture.width = 1280;
        capture.height = 720;
        camera_->SetConfig(capture);
        VideoRecorderStyle style = camera_->GetStyle();
        style.showRecordButton = false;    // nothing is recorded
        style.showElapsedTime = false;
        style.showCameraSelect = true;
        camera_->SetStyle(style);
        camera_->onPermissionChanged = [this](CameraPermission permission) {
            if (permission != CameraPermission::Denied) return;
            app_.PostToUIThread([this]() {
                CloseCamera();
                SetNotice(Tr("The camera may not be used. Read the code from a picture, or paste its address."), true);
            });
        };
        // The system's words for it are English and about pipelines: into the log.
        camera_->onError = [this](const std::string& message) {
            debugOutput << "UltraVerify: camera: " << message << std::endl;
            app_.PostToUIThread([this]() {
                CloseCamera();
                SetNotice(Tr("No camera is there to use. Read the code from a picture, or paste its address."), true);
            });
        };
        camera_->SetVisible(false);
        section->AddContent(camera_);
        auto row = Ui::MakeRow("uvScanRow", Ui::kControlHeight + 4);
        cameraButton_ = Ui::MakePill("uvCameraButton", Tr("Open the camera"), 140, ButtonVariant::Primary);
        cameraButton_->onClick = [this]() {
            if (scanTimer_) CloseCamera();
            else OpenCamera();
        };
        row->AddChild(cameraButton_);
        auto picture = Ui::MakePill("uvFromPicture", Tr("From a picture…"), 130);
        picture->onClick = [this]() { CheckPicture(); };
        row->AddChild(picture);
        row->AddStretchSpacer(1);
        section->AddContent(row);
    }
    auto line = Ui::Grow(CreateTextInput("uvPasted", 0, 0, 0, Ui::kControlHeight));
    line->SetPlaceholder(Tr("Or the address the camera of a telephone read"));
    line->SetAccessibleName(Tr("The address in the code"));
    line->SetMaxLength(static_cast<int>(kLongestCode));
    const auto check = [this, weak = std::weak_ptr<UltraCanvasTextInput>(line)]() {
        const auto input = weak.lock();
        if (input && !Trimmed(input->GetText()).empty()) Check(input->GetText());
    };
    line->onEnterPressed = [check](const std::string&) {
        check();
        return true;
    };
    auto row = Ui::MakeRow("uvPasteRow");
    row->AddChild(line);
    auto button = Ui::MakePill("uvPasteCheck", Tr("Check"), 100);
    button->onClick = check;
    row->AddChild(button);
    section->AddContent(row);
    pane.AddChild(section);
    if (keys_.empty()) pane.AddChild(Ui::MakeWrapped("uvNoKeys", VerdictText(Verdict::NoKeys), Ui::SizeSmall(), LabelVariant::Muted));
}

// ----- the camera -----

void VerifyWindow::OpenCamera() {
    if (!camera_ || scanTimer_) return;
    SetNotice("");
    checkedUntil_ = 0;
    if (checkedPane_) checkedPane_->ClearChildren();
    camera_->SetVisible(true);
    if (!camera_->OpenCamera(true)) {
        camera_->SetVisible(false);
        SetNotice(Tr("No camera is there to use. Read the code from a picture, or paste its address."), true);
        return;
    }
    cameraButton_->SetText(Tr("Close the camera"));
    scanTimer_ = app_.StartTimer(kScanMs, true, [this](TimerId) { PollCamera(); });
}

void VerifyWindow::CloseCamera() {
    if (scanTimer_) app_.StopTimer(scanTimer_);
    scanTimer_ = 0;
    if (camera_) {
        camera_->CloseCamera();
        camera_->SetVisible(false);
    }
    if (cameraButton_) cameraButton_->SetText(Tr("Open the camera"));
}

void VerifyWindow::PollCamera() {
    const auto recorder = camera_ ? camera_->GetRecorder() : nullptr;
    const UCVideoFramePtr frame = recorder ? recorder->GetPreviewFrame() : nullptr;
    if (!frame || !frame->IsValid()) return;
    std::string error;
    for (const QRScanResult& found : QRCodeUtils::ScanQRCodeImage(*frame, &error)) {
        if (!found.valid) continue;
        const std::string text = found.data;
        CloseCamera();
        Check(text);
        return;
    }
}

void VerifyWindow::CheckPicture() {
    FileDialogOptions open;
    open.SetTitle(Tr("Open a picture of the code"));
    UltraCanvasFileLoader::AddPictureLoadTypes(open);
    open.SetParentWindow(window_.get());
    open.registerAsRecent = false;      // somebody's name and age are in it
    UltraCanvasFileLoader::OpenFileDialog(open, [this, guard = pane_alive_](DialogResult result, const std::string& path) {
        if (!*guard || result != DialogResult::OK || path.empty()) return;
        async_.Run([path]() {
                       std::string error;
                       const auto found = QRCodeUtils::ScanQRCodeFile(path, &error);
                       return found.empty() ? std::string() : found.front().data;
                   },
                   [this](const std::string& text) {
                       if (text.empty()) SetNotice(Tr("There is no code to read in that picture."), true);
                       else Check(text);
                   },
                   pane_alive_);
    });
}

// ----- what it says -----

void VerifyWindow::Check(const std::string& scanned, bool keysAreNew) {
    SetNotice("");
    if (const std::string id = OrganisationIn(scanned); !id.empty()) {
        CheckOrganisation(id);
        return;
    }
    const CheckedCode checked = CheckCode(scanned, keys_, std::time(nullptr));
    // Signed with a key this machine has not seen: there may be a new one.
    if (!keysAreNew && (checked.verdict == Verdict::UnknownKey || checked.verdict == Verdict::NoKeys)) {
        async_.Run([client = client_]() { return client.Keys(); },
                   [this, scanned](const Result<std::vector<SigningKey>>& keys) {
                       if (keys && !keys.Value().empty()) {
                           keys_ = keys.Value();
                           SaveKeys(keys_);
                       }
                       Check(scanned, true);
                   },
                   pane_alive_);
        return;
    }
    ShowChecked(checked);
}

void VerifyWindow::ShowChecked(const CheckedCode& checked) {
    if (checked.verdict != Verdict::Good) {
        Say(Tr("This code is not good"), VerdictText(checked.verdict), false);
        return;
    }
    Say(StatementText(checked.what, checked.organisation),
        checked.name + "\n\n" + Tr("Is that their name? Ask them, or let them show you something with their name on it: a code can be shown on somebody else's telephone.") + "\n\n" +
            TrF("Signed by UltraVerify. {0}.", HowText(checked.strength)),
        true);
    checkedUntil_ = checked.until;
}

void VerifyWindow::CheckOrganisation(const std::string& id) {
    async_.Run([client = client_, id]() { return client.GetOrganisation(id); },
               [this](const Result<Organisation>& found) {
                   if (!found) {
                       if (found.error.code == "network") Refused(found.error);
                       else Say(Tr("Not confirmed"), Tr("No organisation with this address is confirmed by UltraVerify today."), false);
                       return;
                   }
                   const Organisation& o = found.Value();
                   Say(o.name, Trimmed(o.registerName + " " + o.number) + "\n" + o.countryName + (o.domain.empty() ? "" : "\n" + o.domain) + "\n\n" +
                                   TrF("Confirmed by UltraVerify until {0}.", DayText(o.until)), true);
               },
               pane_alive_);
}

void VerifyWindow::Say(const std::string& title, const std::string& text, bool good) {
    if (!checkedPane_) return;
    checkedUntil_ = 0;
    checkedPane_->ClearChildren();
    auto card = Ui::MakeSection("uvAnswer", "");
    card->AddContent(MakeBadge("uvAnswerBadge", good ? Tr("Good") : Tr("Not good"), good ? BadgeVariant::Successful : BadgeVariant::Danger));
    card->AddContent(Ui::MakeWrapped("uvAnswerTitle", title, Ui::SizeTitle(), LabelVariant::Heading, FontWeight::Bold));
    card->AddContent(Ui::MakeWrapped("uvAnswerText", text, Ui::SizeBody()));
    checkedPane_->AddChild(card);
    pane_->ScrollToVertical(0);
}

} // namespace UltraVerify
