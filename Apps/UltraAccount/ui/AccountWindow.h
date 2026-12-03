// Apps/UltraAccount/ui/AccountWindow.h
// The UltraAccount window: the one ULTRA OS account a person signs in with,
// for every application that needs one - UltraStore's purchases,
// UltraAuthenticator's recovery from a forgotten master password, and next
// cloud storage and the paid AI services.
//
// Signing in is the browser's (UltraAccountClient.h): *Sign in with the
// browser* opens the account's chooser - one of the accounts signed in in
// the browser, another one, or a new one - and *Create an account* its
// sign-up page; either way the window waits - with *Cancel* - and shows the
// account the person went on with once they are back. The password and
// closing the account are pages of the account itself, which the window
// opens. Signed in, it shows who is, and the recovery keys
// applications have left with the account, which the person can remove.
// Signing in here signs in every application on this machine (Session).
//
// The wait for the browser runs on a thread of its own and comes back to
// the window through PostToUIThread. Every other call is one small HTTPS
// request made on the window's thread, with the status line saying what it
// is doing.
//
// Version: 0.3.0 - *Create an account* is a browser sign-in that starts at
//                  the account's sign-up page and ends signed in here;
//                  signing in goes by the account's chooser. Where the
//                  browser could not come back by itself (the mailed link
//                  opened in another browser, or too late), the window says
//                  to sign in with the browser
// Version: 0.2.0 - sign-in through the browser; the sign-up, code and
//                  forgotten-password pages, the phone number and the
//                  subscription are gone with the earlier account service
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAACCOUNT_ACCOUNTWINDOW_H
#define ULTRAACCOUNT_ACCOUNTWINDOW_H

#include "../core/UltraAccountClient.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasWindow.h"

#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace UltraAccount {

class AccountWindow {
public:
    AccountWindow(UltraCanvas::UltraCanvasApplication& app, std::string serviceUrl);
    ~AccountWindow();
    AccountWindow(const AccountWindow&) = delete;
    AccountWindow& operator=(const AccountWindow&) = delete;

    bool Create();
    void Show();

private:
    enum class Page { SignIn, Waiting, Account };

    // One browser sign-in under way: what its thread and the window share.
    struct SignInRun {
        std::atomic<bool> cancelled{false};
    };

    // ----- building -----
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> NewPage(const std::string& id);
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> AddLabel(UltraCanvas::UltraCanvasContainer& page, const std::string& id,
                                                            long x, long& y, long w, long h, const std::string& text,
                                                            float size, bool bold = false, bool muted = false);
    std::shared_ptr<UltraCanvas::UltraCanvasButton> AddButton(UltraCanvas::UltraCanvasContainer& page, const std::string& id,
                                                              long x, long y, long w, const std::string& text, bool primary);
    void BuildSignIn();
    void BuildWaiting();
    void BuildAccount();

    // ----- acting -----
    void ShowPage(Page page);
    void SetStatus(const std::string& text, bool isError = false);
    void StartSignIn(SignInStart start = SignInStart::ChooseAccount);
    static std::string CreatedHint();
    void CancelSignIn();
    void FinishSignIn(const std::shared_ptr<SignInRun>& run, const Result<Session>& signedIn);
    void StopSignInThread();
    void OpenAccountPage();
    void Refresh();
    void SignOut();
    void RemoveRecoveryKey();
    void SignedOut(const std::string& why, bool isError);
    // The session with a token the account takes now; false after showing
    // why not (and the sign-in page, when the session is over).
    bool Current();

    UltraCanvas::UltraCanvasApplication& app_;
    Client client_;
    Session session_;

    std::thread signInThread_;
    std::shared_ptr<SignInRun> signInRun_;
    std::string signInUrl_;   // the account's sign-in address of the run under way
    SignInStart signInStart_ = SignInStart::ChooseAccount;   // how that run started

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> signInPage_, waitingPage_, accountPage_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> status_;

    // Sign in
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> signInService_, waitingIntro_, waitingHint_;
    // The account
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> accountName_, accountEmail_, recoveryList_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> recoveryPicker_;
    std::vector<RecoveryKey> recoveryKeys_;

    static constexpr long kWidth = 560;
    static constexpr long kHeight = 520;
    static constexpr long kMargin = 28;
};

} // namespace UltraAccount

#endif // ULTRAACCOUNT_ACCOUNTWINDOW_H
