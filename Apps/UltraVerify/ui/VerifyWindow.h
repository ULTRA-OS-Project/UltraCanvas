// Apps/UltraVerify/ui/VerifyWindow.h
// UltraVerify's window. Check reads a code somebody shows, without an account
// and without a network; the other pages are the signed-in person's: what is
// proven of them and who was told, the organisations they act for, and the
// way through a check.
//
//   VerifyWindow.cpp         the frame, the session, signing in, which page is shown
//   VerifyProofs.cpp         My proofs: the proofs, the code to show, the mark, who was told
//   VerifyCheck.cpp          Check: the camera, a picture, a pasted address
//   VerifyOrganisation.cpp   Organisation: its state, its people, its website
//   VerifyGet.cpp            Get verified: what can be asked for, and one check step by step
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAVERIFY_VERIFYWINDOW_H
#define ULTRAVERIFY_VERIFYWINDOW_H

#include "CoverPicture.h"
#include "VerifyUi.h"

#include "Plugins/QRCode/UltraCanvasQRCode.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasSidebarNavigation.h"
#include "UltraCanvasVideoRecorderElement.h"
#include "UltraCanvasWindow.h"

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace UltraVerify {

class VerifyWindow {
public:
    VerifyWindow(UltraCanvas::UltraCanvasApplication& app, std::string serviceUrl, std::string accountUrl);
    ~VerifyWindow();
    VerifyWindow(const VerifyWindow&) = delete;
    VerifyWindow& operator=(const VerifyWindow&) = delete;

    bool Create();
    void Show();

private:
    // What stands between the person and their pages, or that nothing does.
    // The page Check is there in every one of them.
    enum class Stage { Loading, Unreachable, Off, SignedOut, SigningIn, OnceMore, Ready };
    enum class Page { Proofs, Check, Organisation, Get };

    // One browser sign-in under way: what its thread and the window share.
    struct SignInRun {
        std::atomic<bool> cancelled{false};
    };

    // ----- the frame (VerifyWindow.cpp) -----
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildTopBar();
    std::shared_ptr<UltraCanvas::UltraCanvasSidebarNavigation> BuildNavigation();
    void SetNotice(const std::string& text, bool isError = false);
    void Refused(const Error& error) { SetNotice(ErrorText(error), true); }
    void UpdateFrame();
    void Decide();                      // which stage what is known leads to
    void ShowPage(Page page);
    void Rebuild();                     // the page shown, once more
    UltraCanvas::UltraCanvasContainer& NewPane(const std::string& title, const std::string& text = {});
    void BuildStage();                  // what stands in place of a page that needs the person

    void LoadKeys();
    void LoadMe();
    void GotMe(const Me& me);
    // A session that ended or lacks the scope leads to its page; true when it did.
    bool Handled(const Error& error);
    void Tick();
    void FollowSession();               // the shared session, read again
    void RenewSession();                // the next access token, when this one ran out
    bool SignedIn() const { return session_.SignedIn(); }
    // The answer to a question: done only when the person who was asked is
    // still the one signed in - another application can change that meanwhile.
    std::function<void(bool)> WhenYes(std::function<void()> then);

    void StartSignIn(UltraAccount::SignInStart start);
    void CancelSignIn();
    void FinishSignIn(const std::shared_ptr<SignInRun>& run, const Result<UltraAccount::Session>& signedIn);
    void StopSignInThread();

    // A signed-in call on a thread of its own. Its answer is dropped when the
    // page it was asked from is gone; a refusal is said in the notice after
    // `otherwise`, when there is one.
    template <typename T, typename Call>
    void Ask(Call call, std::function<void(const T&)> then, std::function<void(const Error&)> otherwise = {}) {
        async_.Run([client = client_, token = session_.token, call = std::move(call)]() { return call(client, token); },
                   [this, then = std::move(then), otherwise = std::move(otherwise)](const Result<T>& answer) {
                       if (answer) {
                           then(answer.Value());
                           return;
                       }
                       if (Handled(answer.error)) return;
                       if (otherwise) otherwise(answer.error);
                       Refused(answer.error);
                   },
                   pane_alive_);
    }
    // The same for a call that answers with the person's state: shown anew.
    template <typename Call>
    void ChangeMe(Call call, const std::string& done) {
        Ask<Me>(std::move(call), [this, done](const Me& me) {
            me_ = me;
            Rebuild();
            SetNotice(done);
        });
    }

    // ----- My proofs (VerifyProofs.cpp) -----
    void BuildProofs();
    void AddShow(UltraCanvas::UltraCanvasContainer& pane);
    void AddMark(UltraCanvas::UltraCanvasContainer& pane);
    void AddChecks(UltraCanvas::UltraCanvasContainer& pane);
    void AddTold(UltraCanvas::UltraCanvasContainer& pane);
    void DeleteProof(const std::string& kind, const std::string& question);
    void ShowTheCode(const ShownCode& code);
    void UpdateShown();                 // how long the code is good

    // ----- Check (VerifyCheck.cpp) -----
    void BuildCheck();
    void OpenCamera();
    void CloseCamera();
    void PollCamera();
    void CheckPicture();
    void Check(const std::string& scanned, bool keysAreNew = false);
    void ShowChecked(const CheckedCode& checked);
    void CheckOrganisation(const std::string& id);
    void Say(const std::string& title, const std::string& text, bool good);

    // ----- Organisation (VerifyOrganisation.cpp) -----
    void BuildOrganisation();
    void LoadManaged();
    void ShowManaged(const Managed& managed);
    void SayLoading();
    void ChangeManaged(const std::string& id, const std::string& action, const Fields& fields, const std::string& done);

    // ----- Get verified (VerifyGet.cpp) -----
    void BuildGet();
    void AddIdentity(UltraCanvas::UltraCanvasContainer& pane);
    void AddPhone(UltraCanvas::UltraCanvasContainer& pane);
    void AddApplication(UltraCanvas::UltraCanvasContainer& pane);
    void UpdateApplication();           // what a sole trader is not asked
    void SendApplication();
    void OpenCase(const std::string& id);
    void GotCase(const Case& check, const std::string& done = {});
    void BuildCase();
    void AddSteps(UltraCanvas::UltraCanvasContainer& pane, const Case& check);
    void AddPicture(UltraCanvas::UltraCanvasContainer& pane, const Case& check);
    void AddText(UltraCanvas::UltraCanvasContainer& pane, const std::string& id, const std::string& title, const std::string& text, const std::string& caption,
                 const std::string& button, const std::string& action, const std::string& field);
    void ActOnCase(const std::string& action, const Fields& fields, const std::string& done);
    // Lets the person choose a file and hands over its bytes.
    void ChooseFile(const std::string& title, const std::string& kind, const std::vector<std::string>& extensions,
                    std::function<void(std::vector<uint8_t> bytes, const std::string& path)> chosen);
    void SendPicture();
    void SendPaper();

    UltraCanvas::UltraCanvasApplication& app_;
    Client client_;
    UltraAccount::Client accountClient_;
    UltraAccount::Session session_;
    UltraAccount::Session kept_;        // the one this machine keeps, as last read: another one is followed

    std::vector<SigningKey> keys_;
    std::optional<Me> me_;
    std::optional<Error> meError_;
    Stage stage_ = Stage::Loading;
    Page page_ = Page::Proofs;
    int meTurn_ = 0;                    // counts the answers asked for: an older one is dropped
    std::shared_ptr<bool> pane_alive_;  // switched off when the page is built anew: its answers are dropped
    int ticks_ = 0;
    bool renewing_ = false;
    UltraCanvas::TimerId timer_ = 0;
    int themeHandler_ = -1;

    std::thread signInThread_;
    std::shared_ptr<SignInRun> signInRun_;
    std::string signInUrl_;             // the account's sign-in address of the run under way
    UltraAccount::SignInStart signInStart_ = UltraAccount::SignInStart::ChooseAccount;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> account_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> notice_;
    std::shared_ptr<UltraCanvas::UltraCanvasSidebarNavigation> navigation_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> body_, pane_;

    // My proofs
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> shownPane_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> shownLeft_;
    int64_t shownUntil_ = 0;
    // Check
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> checkedPane_;
    std::shared_ptr<UltraCanvas::UltraCanvasVideoRecorderElement> camera_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> cameraButton_;
    UltraCanvas::TimerId scanTimer_ = 0;
    int64_t checkedUntil_ = 0;
    // Organisation
    std::string organisation_;          // the one shown
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> managedPane_;
    // Get verified
    std::optional<Case> case_;          // the check that is open on the page
    std::unique_ptr<Ui::Form> form_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> kind_, how_;
    std::shared_ptr<CoverPicture> picture_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> pictureRoom_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> noNumber_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> choosePicture_, sendPicture_;

    // Last: its destructor waits for the calls still under way, and their
    // answers must find nothing of the window left to touch.
    Async async_;
};

} // namespace UltraVerify

#endif // ULTRAVERIFY_VERIFYWINDOW_H
