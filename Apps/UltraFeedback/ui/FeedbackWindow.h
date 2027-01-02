// Apps/UltraFeedback/ui/FeedbackWindow.h
// UltraFeedback's window: the public board (read without signing in) with
// its filters and votes, the roadmap, the person's own items with what is
// unread on them, the items they follow, an item with its thread, and the
// form (NewItemDialog.h).
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAFEEDBACK_FEEDBACKWINDOW_H
#define ULTRAFEEDBACK_FEEDBACKWINDOW_H

#include "DesktopNotices.h"
#include "FeedbackUi.h"
#include "NewItemDialog.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCard.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraFeedback {

class FeedbackWindow {
public:
    FeedbackWindow(UltraCanvas::UltraCanvasApplication& app, std::string serviceUrl);
    ~FeedbackWindow();

    bool Create();
    void Show();
    // Opens the form at once, as another application's "Report a problem" asks.
    void OpenForm(const NewItemPreset& preset);

private:
    enum class View { Board, Roadmap, Mine, Following };

    // ----- building -----
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildTopBar();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildSidebar();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildBoardPane();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildRoadmapPane();
    void FillProductFilter();
    std::shared_ptr<UltraCanvas::UltraCanvasCard> MakeItemCard(const std::string& id, const Item& item, bool withStatus);

    // ----- showing -----
    void ShowView(View view);
    void Reload();                      // the list of the view shown
    void ShowItems(const ItemPage& page);
    void ShowRoadmap(const Roadmap& roadmap);
    void SelectItem(int64_t id);
    void ShowDetail(const Item& item);
    void ShowEmptyDetail(const std::string& text);
    void SetNotice(const std::string& text);
    void UpdateAccount();
    void UpdateNav();

    // ----- acting -----
    bool SignedIn() const { return session_.SignedIn(); }
    void AskToSignIn();
    // A question without a session: sign in, or ask on the page in the
    // browser, which needs an address only.
    void AskHowToGetHelp(const std::string& about);
    void OpenAccount();
    void FollowSession();               // the shared session, read again
    void RenewSession();                // the next access token, when this one ran out
    void RefreshUnread();
    void Vote();
    void Follow();
    void SendComment();
    void GotPerson(const Result<Person>& me);
    void SetMail(bool on);              // the team's answers by email too, or in the app alone
    // An answer that came while the window was not looked at, told on the desktop.
    void NotifyAnswers(const std::vector<Item>& mine);
    void PostDesktopNotification(const Item& item);
    void PresentItem(int64_t id);
    void AttachFiles();                 // to one's own item, after it was sent
    void Tick();

    UltraCanvas::UltraCanvasApplication& app_;
    Client client_;
    UltraAccount::Session session_;
    std::string personName_;
    std::vector<Product> products_;

    View view_ = View::Board;
    Listing listing_;
    std::vector<Item> items_;
    std::vector<std::pair<int64_t, UltraCanvas::UltraCanvasCard*>> cards_;   // the list's cards, by item
    Item detail_;
    int64_t selected_ = 0;
    int unread_ = 0;
    int listTurn_ = 0;                  // counts the lists asked for: an answer to an older one is dropped
    int detailTurn_ = 0;
    int ticks_ = 0;
    UltraCanvas::TimerId timer_ = 0;
    int themeHandler_ = -1;
    std::map<int64_t, int> told_;       // the unread entries of each of the person's items already told of
    bool mailWanted_ = true;            // as the service last said
    bool renewing_ = false;             // RenewSession is asking
    bool toldKnown_ = false;            // false until the first list: what was unread at the start is not news
    DesktopNotices notices_;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> search_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> account_, navBoard_, navRoadmap_, navMine_, navFollowing_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> notice_, listInfo_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> boardPane_, roadmapPane_, filters_, list_, detailPane_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> roadmapColumns_[3];
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> kindFilter_, productFilter_, statusFilter_, sortFilter_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea> comment_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> commentSend_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> mail_;

    // Last: its destructor waits for the calls still under way, and their
    // answers must find nothing of the window left to touch.
    Async async_;
};

} // namespace UltraFeedback

#endif // ULTRAFEEDBACK_FEEDBACKWINDOW_H
