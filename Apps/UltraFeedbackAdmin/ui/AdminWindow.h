// Apps/UltraFeedbackAdmin/ui/AdminWindow.h
// UltraFeedback Admin's window - the team's side of UltraFeedback: the inbox
// of what nobody has looked at yet, the open items, one's own, the
// programming inquiries and everything with its filters; an item with its
// triage (status, priority, whose it is, the release it is meant for, what
// it is about, whether the board shows it), the conversation with the sender
// and the notes only the team reads; duplicates merged; the numbers; and the
// list of apps and libraries the form offers.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAFEEDBACKADMIN_ADMINWINDOW_H
#define ULTRAFEEDBACKADMIN_ADMINWINDOW_H

#include "../../UltraFeedback/ui/FeedbackUi.h"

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
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraFeedback {

class AdminWindow {
public:
    AdminWindow(UltraCanvas::UltraCanvasApplication& app, AdminSettings settings);
    ~AdminWindow();

    bool Create();
    void Show();

private:
    enum class View { Inbox, Open, Mine, Inquiries, All, Dashboard, Replies, Products };

    // ----- building -----
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildTopBar();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildSidebar();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildItemsPane();
    void FillProductFilter();
    void FillProductPicker(const std::shared_ptr<UltraCanvas::UltraCanvasDropdown>& picker, const std::string& chosen) const;
    void FillComponentPicker();

    // ----- showing -----
    void ShowView(View view);
    void Reload();
    void ShowItems(const ItemPage& page);
    void SelectItem(int64_t id);
    void ShowDetail(const Item& item);
    void ShowEmptyDetail(const std::string& text);
    void ShowDashboard(const Stats& stats);
    void ShowProducts();
    void ShowReplies();
    void SetNotice(const std::string& text);
    void UpdateAccount();
    void UpdateNav();
    AdminListing ListingOf(View view) const;

    // ----- acting -----
    bool SignedIn() const { return !settings_.token.empty(); }
    bool MayWrite() const { return staff_.MayWrite(); }
    AdminClient Service() const { return AdminClient(settings_.url, settings_.token); }
    void OpenSignIn();
    void SignOut();
    void Connect();                     // who the token is, the products, the first list
    void RefreshInboxCount();
    void SaveTriage();
    void SendAnswer();
    void OpenMerge();
    void OpenForward();
    void OpenProduct(const Product& product, bool isNew);
    void OpenReply(const StandardReply& reply, bool isNew);
    void LoadReplies();
    void FillReplyPicker();
    void UseReply();                    // the picked standard reply into the answer, its status beside it
    void Failed(const Error& error);    // a refusal shown; a session that is over asks for the sign-in

    UltraCanvas::UltraCanvasApplication& app_;
    AdminSettings settings_;
    Staff staff_;
    std::vector<Product> products_;     // every product, the internal and the retired ones too
    std::vector<StandardReply> replies_;

    View view_ = View::Inbox;
    Listing filter_;                    // the filters of "Everything", and the search
    std::vector<Item> items_;
    std::vector<std::pair<int64_t, UltraCanvas::UltraCanvasCard*>> cards_;
    Item detail_;
    int64_t selected_ = 0;
    int inbox_ = 0;
    int listTurn_ = 0;
    int detailTurn_ = 0;
    int themeHandler_ = -1;
    UltraCanvas::TimerId timer_ = 0;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> search_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> account_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> navs_[8];
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> notice_, listInfo_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> itemsPane_, widePane_, filters_, list_, detailPane_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> kindFilter_, productFilter_, statusFilter_, sortFilter_;

    // The open item's triage and answer; gone with the item.
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> status_, priority_, kind_, product_, component_, reply_, thenStatus_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> assignee_, release_, productOther_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> private_, internal_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea> answer_;

    // Last: its destructor waits for the calls still under way.
    Async async_;
};

} // namespace UltraFeedback

#endif // ULTRAFEEDBACKADMIN_ADMINWINDOW_H
