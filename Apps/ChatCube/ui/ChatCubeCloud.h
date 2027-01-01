// Apps/ChatCube/ui/ChatCubeCloud.h
// ChatCube and the ULTRA OS Cloud: the storage large files go through.
//
// A file larger than the relay takes (kDirectFileBytes) is encrypted by
// ChatCube Direct on this computer, stored here - in the folder /ChatCube of
// its sender's own cloud storage - and fetched by the other side with a word
// that travels in the encrypted message. This class is that storage as
// UltraIM knows it (IUltraIMFileStore, UltraIM_SetFileStore) and what the
// Settings window and the chat window say about it: who is signed in, how
// much is used, the largest file.
//
// The account is an UltraCloud account of ChatCube's own - <folder>/accounts.db,
// its tokens in a vault beside it (<folder>/vault, UltraVault::DeviceKeyVault).
// The process has one UltraVault store that the networks' vaults take turns in,
// so every read and write here is a turn of its own (DeviceKeyVault::Use).
//
// Sending needs an account whose plan includes it; receiving needs none. A
// phone receives (CHATCUBE_CLOUD_SIGN_IN is not defined there): its sign-in in
// the browser is still to come. A ChatCube built without UltraCloud has a
// storage that is never ready and fetches nothing.
//
// Put, Fetch and Remove wait for the network; everything else answers at once,
// or with an Answer on the UI thread.
//
// Version: 0.2.0 - AskPlanPass: the pass that says the account pays for a plan, which ChatCube's relay takes
//                  before it texts the code that confirms a phone number
// Version: 0.1.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraIM/UltraIMTypes.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>

namespace ChatCube {

// The largest file ChatCube Direct sends through the relay; a larger one
// goes through the storage.
inline constexpr int64_t kDirectFileBytes = 64LL * 1024 * 1024;

class CloudStorage final : public IUltraIMFileStore {
public:
    // What the owner chose (Settings > Networks > Cloud storage).
    struct Choices {
        bool send = true;               // large files go through it
        int  deleteAfterDays = 0;       // what is older goes from it; 0: never
    };
    // How it stands, as last heard.
    struct Info {
        bool        canSignIn = false;  // this ChatCube can have an account in it
        bool        signedIn = false;
        bool        signInAgain = false;    // the account ended the sign-in
        std::string account;            // whose: an e-mail address
        int64_t     largestFile = 0;    // for somebody else; 0: the plan has none of it
        int64_t     usedBytes = -1;     // -1: not known
        int64_t     limitBytes = -1;
        std::string moreUrl;            // the store's page to get more
        int64_t     ownBytes = -1;      // ChatCube's part of it
        int         ownFiles = 0;
    };
    // "" when it worked, else why not, for a person to read.
    using Answer = std::function<void(const std::string& error)>;

    // `folder` is its place in ChatCube's data folder; `toUI` runs a task on
    // the UI thread.
    CloudStorage(std::string folder, std::function<void(std::function<void()>)> toUI);
    ~CloudStorage() override;
    // Ends what runs; nothing answers any more.
    void Close();

    // Whether a file of this size may go, from what is known; and why not,
    // for a person to read ("" when it may).
    enum class LargeFile { Goes, NoAccountHere, NotSignedIn, SignInAgain, SwitchedOff, NotInPlan, TooLarge, NoRoom };
    LargeFile Takes(int64_t fileBytes) const;
    std::string WhyNot(LargeFile answer, int64_t fileBytes) const;

    void SetChoices(const Choices& choices);
    Info GetInfo() const;
    // Asks how full the storage is and what the plan has, and deletes what is
    // older than the owner wants it kept. Also done by itself, when ChatCube
    // starts and every few hours.
    void Refresh(Answer done = {});
    // The account's own page in the browser, which `openUrl` opens (on the UI
    // thread); waits for it up to five minutes.
    void SignIn(std::function<void(const std::string& url)> openUrl, Answer done);
    void CancelSignIn();
    bool IsSigningIn() const { return signingIn_; }
    // What is stored stays, and is fetched by whoever has the word.
    void SignOut(Answer done);

    // The pass that says this account pays for a plan and vouches for the
    // ChatCube ID `chatCubeId`: what ChatCube's relay takes before it texts
    // the code that confirms a phone number (an SMS costs its operator money).
    // Asked of the account each time - a pass is good for minutes. `pass` is
    // "" unless it is Given.
    enum class PlanPass { Given, NotSignedIn, NotPaid, NotAnswered };
    using PlanPassAnswer = std::function<void(PlanPass state, const std::string& pass)>;
    void AskPlanPass(const std::string& chatCubeId, PlanPassAnswer done);

    // ---- IUltraIMFileStore -------------------------------------------------
    UltraIMFileStoreState State() override;
    UltraIMResult Put(const std::string& localPath, const std::string& name, const UltraIMTransferWatch& watch,
                      UltraIMStoredFile& stored) override;
    UltraIMResult Fetch(const UltraIMStoredFile& stored, const std::string& localPath, int64_t expectedBytes,
                        const UltraIMTransferWatch& watch) override;
    UltraIMResult Remove(const std::string& name) override;

private:
    struct Service;                     // the UltraCloud side (ChatCubeCloud.cpp)

    void Run();                         // the worker: refreshing, signing out
    void Post(std::function<void()> job);
    void Tell(const Answer& done, const std::string& error);
    std::string RefreshNow();
    void LoadInfo();
    void SaveInfo();
    void Learn(const std::function<void(Info&)>& change);

    std::string folder_;
    std::function<void(std::function<void()>)> toUI_;
    std::unique_ptr<Service> service_;

    std::mutex savingMutex_;
    mutable std::mutex mutex_;          // info_, choices_, jobs_, uploaded_
    std::condition_variable wake_;
    Info    info_;
    Choices choices_;
    std::deque<std::function<void()>> jobs_;
    std::set<std::string> uploaded_;    // stored, and the word for it still to come
    std::atomic<bool> closing_{false};
    std::atomic<bool> signingIn_{false};
    std::atomic<bool> signInCancelled_{false};
    std::thread worker_;
    std::thread signIn_;
};

} // namespace ChatCube
