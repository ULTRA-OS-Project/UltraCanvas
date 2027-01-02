// Apps/UltraAdminSupport/ui/SupportWindow.h
// UltraAdminSupport's window - everything somebody of the team decides about
// a person's question, in one place. At the left the parts the operator's
// roles open; in the middle what is in one: what waits, the conversations by
// kind, the reports, the orders, the lost second factors, and the desk: the
// publishers, releases, ads, payouts and checks the team decides about; at
// the right what is open - a conversation with what it is about beside it, a
// person, an order, a report, a page of the desk, which the portal describes.
//
// The parts and the buttons follow the roles the portal answers
// (/v1/operators/me); what somebody may do is decided there.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAADMINSUPPORT_SUPPORTWINDOW_H
#define ULTRAADMINSUPPORT_SUPPORTWINDOW_H

#include "DeskPage.h"
#include "SupportUi.h"

#include "../../UltraAdminShared/ui/ActionDialog.h"
#include "../../UltraAdminShared/ui/Conversation.h"
#include "../../UltraAdminShared/ui/Triage.h"
#include "../../UltraFeedback/ui/DesktopNotices.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCard.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace UltraAdminSupport {

class SupportWindow {
public:
    SupportWindow(UltraCanvas::UltraCanvasApplication& app, UltraFeedback::AdminSettings settings);
    ~SupportWindow();

    bool Create();
    void Show();

private:
    enum class View { Waiting, New, Mine, Help, Errors, Wishes, Inquiries, Everything, Reports, People, Orders, Desk, Found, Replies, Products, Numbers };
    // A page over the whole width: it has no list, and nothing opens beside it.
    static bool IsPage(View view) { return view == View::Replies || view == View::Products || view == View::Numbers; }

    // What is open at the right, and where it was opened from: a person's
    // page keeps it, and so does what is done there.
    struct Opened {
        enum class Kind { Nothing, Conversation, Person, Order, Report, Factor, Desk, Elsewhere };
        Kind kind = Kind::Nothing;
        std::string id;                  // of the desk, empty: what stands over its list, the figures of all of them
        Source from;
        std::string desk;                // of the desk: "publisher", "payout", ...
        bool operator==(const Opened& other) const { return kind == other.kind && id == other.id && desk == other.desk; }
    };

    // ----- the frame (SupportWindow.cpp) -----
    Container BuildTopBar();
    Container BuildSidebar();
    void AddNav(View view, const std::string& text, const std::string& desk = {}, bool inside = false);
    void AddDeskNavs(const std::map<std::string, int>& waiting);
    void UpdateAccount();
    void UpdateNav();
    void SetNotice(const std::string& text);
    void Failed(const Error& error);     // a refusal shown; a session that is over asks for the sign-in
    bool SignedIn() const { return !settings_.token.empty(); }
    bool MayAnswer() const { return me_.May("feedback.answer"); }
    Portal Store() const { return Portal(settings_.signInUrl, settings_.token); }
    UltraFeedback::AdminClient Talk() const { return UltraFeedback::AdminClient(settings_.url, settings_.token); }
    void OpenSignIn();
    void SignOut();
    void Forget();                       // nothing of the last session is left in the window
    void Connect();
    void ReadMe(std::function<void()> then);   // the roles and the second factor as they are now
    // Two-factor sign-in may have been turned on since the sign-in: before
    // something that asks for its code, that is read again.
    void WithFactor(std::function<void()> then);
    void Refresh();
    void LoadMailboxes();
    void RefreshWaiting();
    void NotifyNew(const Waiting& waiting);
    void Search(const std::string& text);

    // ----- the lists (SupportLists.cpp) -----
    void ShowView(View view, const std::string& desk = {});
    void Reload();
    void FillFilter();
    void FillEverythingFilter();         // the kinds, the apps, the states and the order, and words to look for
    void LookForWords(const std::string& words);
    void ClearList(const std::string& info);
    void ListFailed(const Error& error);
    void ListFilled(int shown = 0, int total = 0);   // the list is as it is read: where it stood, and "Show more"
    void ShowWaiting();
    void LoadConversations();
    void ShowConversations(const std::vector<UltraFeedback::Item>& items, int total);
    void ShowReports(const Page<ReportRow>& page);
    void ShowOrders(const std::vector<RefundRequest>& requests, const OrderPage& page);
    void ShowPeople(const std::vector<FactorRemoval>& factors);
    void ShowFound(const Found& found);
    void AddGroup(const std::string& id, const std::string& text);
    void AddRow(const Opened& what, const std::string& title, const std::string& line, const std::string& badge = {},
                UltraCanvas::BadgeVariant variant = UltraCanvas::BadgeVariant::Neutral);
    void AddOrderRow(const OrderRow& order);
    void AddConversationRow(const ConversationRow& row);
    void AddReportRow(const ReportRow& row);
    void MarkOpen();                     // the entry that is open is marked in the list

    // ----- what is open -----
    void Open(const Opened& what, bool again = false);
    void OpenFrom(const Opened& what);   // from what is open now: "Back" leads there
    std::optional<Opened> Here(const Target& target) const;   // the page of it in this window, if the roles open it
    void ShowNothing(const std::string& text);
    UltraCanvas::UltraCanvasContainer& StartDetail(bool withAbout = false);
    std::string NameOf(const Opened& what) const;

    // (SupportConversation.cpp)
    void LoadConversation(int64_t id);
    void ShowConversation(const UltraFeedback::Item& item, const std::string& alsoOpen);
    void ShowAbout(const UltraFeedback::Item& item);
    void ShowAboutOrder(const Order& order);
    void SaveTriage();
    void SendAnswer();
    void LoadReplies();
    void WriteTo(const Person& person);

    // (SupportPeople.cpp)
    void LoadPerson(const std::string& account, const Source& from);
    void ShowPerson(const Person& person);
    void AskForAccount(const std::string& account = {}, const std::string& email = {});
    void ChangeStorage(const Person& person, const std::string& what);
    void AskFactorOff(const Person& person);
    void SignOutEverywhere(const Person& person);
    void ShowFactor(const FactorRemoval& removal);
    void AddRemoval(UltraCanvas::UltraCanvasContainer& pane, const FactorRemoval& removal);

    // (SupportOrders.cpp)
    void LoadOrder(const std::string& id);
    void ShowOrder(const Order& order);
    void GiveBack(const Order& order, const Source& from);
    void EndRecurring(const Order& order);
    void DecideRefund(const RefundRequest& request, bool make);
    void GotOrder(const Order& order);   // after something was done to it
    std::vector<Act> OrderActs(const Order& order, const Source& from);

    // (SupportService.cpp: the pages of the feedback service)
    void LoadPage();
    UltraCanvas::UltraCanvasContainer& StartPage(const std::string& intro = {}, std::function<void()> add = nullptr);
    void PageFilled();
    void ShowReplies();
    void ShowProducts();
    void ShowNumbers(const UltraFeedback::Stats& stats);
    void EditReply(const UltraFeedback::StandardReply& reply, bool isNew);
    void EditProduct(const UltraFeedback::Product& product, bool isNew);

    // (SupportDesk.cpp: what the portal describes, whatever it is)
    bool HasDesk(const std::string& kind) const;
    std::string AreaOf(const std::string& kind) const;
    void ShowDeskList(const DeskList& list);
    void FillDeskHead();
    void LoadDeskSheet(const Opened& what);
    void ShowDeskSheet(const DeskSheet& sheet);
    void ShowDeskOverview();
    std::vector<Act> DeskActs(const std::vector<DeskAct>& acts, const Opened& at, const std::string& about, const std::string& version);
    void DoDeskAct(const DeskAct& act, const Opened& at, const std::string& about, const std::string& version);
    void DidDeskAct(const DeskAct& act, const Opened& at, const DeskDone& done);
    DeskView OfDesk();

    // (SupportReports.cpp)
    void LoadReport(int64_t id);
    void ShowReport(const Report& report);
    void StopShared();
    void DecideReport(const Report& report, bool resolve);
    void ChangeReported(const Report& report, const std::string& title, const std::string& intro, const std::string& button, bool needsReason,
                        std::function<Result<Done>(const Portal&, const std::string& reason)> change);

    UltraCanvas::UltraCanvasApplication& app_;
    UltraFeedback::AdminSettings settings_;
    Operator me_;
    std::vector<UltraFeedback::Product> products_;
    std::vector<UltraFeedback::StandardReply> replies_;
    std::vector<UltraFeedback::Mailbox> mailboxes_;
    std::vector<DeskKind> kinds_;                // of the desk: what the roles open

    View view_ = View::Waiting;
    std::string found_;                          // what was searched for
    std::map<View, std::string> chosen_;         // the filter of each list
    UltraFeedback::Listing everything_;          // and the one over all conversations
    std::string mailbox_;                        // of the questions: only those that came into this one
    std::string desk_;                           // which list of the desk is shown
    DeskList deskList_;                          // as it was read last
    std::string deskHead_;                       // what stands over it, to know when that is another
    std::map<std::string, std::string> deskFilter_;   // what was chosen over each
    std::string deskWords_;
    Opened shownSheet_;                          // the page of the desk that was drawn last
    bool deskEntered_ = false;                   // it was just chosen: what stands over the list is shown with it
    int new_ = 0;                                // how many nobody has looked at
    bool about_ = false;                         // whether what is open has something beside it
    std::vector<std::pair<std::string, std::string>> orderStates_;
    Waiting waiting_;
    std::set<std::string> told_;                 // what waited already
    bool toldKnown_ = false;                     // false until the first list: what waited at the start is not news
    std::vector<FactorRemoval> factors_;

    Opened open_;
    std::vector<Opened> trail_;                  // what "Back" leads to, the last first at the end
    std::vector<std::pair<Opened, UltraCanvas::UltraCanvasCard*>> cards_;
    UltraFeedback::Item item_;                   // the open conversation
    UltraAdmin::Drafts drafts_;                  // the answers that were not sent
    Opened afterSignIn_;                         // what was open when the session ended
    std::map<std::string, std::shared_ptr<std::string>> refundOnce_;   // an operator's refund of an order, the same until it is known to be made
    int pages_ = 1;                              // how much of a long list is shown
    bool newList_ = true;                        // the next list is another one: it starts at its top
    int listPlace_ = 0;                          // how far it was scrolled
    std::string waitingShown_;                   // the entries of the waiting list as they stand there
    int listTurn_ = 0;                           // counts the lists asked for: an answer to an older one is dropped
    int openTurn_ = 0;
    int themeHandler_ = -1;
    UltraCanvas::TimerId timer_ = 0;
    UltraFeedback::DesktopNotices notices_;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> search_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> account_;
    Container side_;
    struct Nav {
        View view;
        std::string desk;
        std::shared_ptr<UltraCanvas::UltraCanvasButton> button;
    };
    std::vector<Nav> navs_;
    std::vector<std::shared_ptr<UltraCanvas::UltraCanvasButton>> navParts_;   // the desk's parts that unfold
    std::string navArea_;                        // the part of the desk that stands unfolded there
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> notice_, listInfo_;
    Container listSide_, listHead_, list_, detailPane_, aboutPane_, page_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> filter_;
    UltraAdmin::TriageBox triage_;
    UltraAdmin::AnswerBox answer_;

    // Last: its destructor waits for the calls still under way.
    Async async_;
};

} // namespace UltraAdminSupport

#endif // ULTRAADMINSUPPORT_SUPPORTWINDOW_H
