// Apps/UltraAIApp/UltraAIPoolPages.cpp
// See the header.
// Version: 0.2.0 - sharing while UltraAI is closed; the user's own AI comes first
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module

#include "UltraAIPoolPages.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasUtils.h"           // OpenURL
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <thread>
#include <utility>

namespace UltraAIApp {

using namespace UltraCanvas;
using namespace UltraAI;
using namespace SettingsWidgets;

namespace {

constexpr int kButtonWidth = 150;
constexpr int kListener    = 1;     // this page's, with UltraAIPoolSharing

// Offers and those who use them, as the pool's own page draws them: told
// apart by blue and orange and by the shape. On the map, which is light in
// every look.
const Color kOfferColor(37, 125, 224, 255);
const Color kUserColor(244, 114, 48, 255);

void OnUiThread(std::function<void()> fn) {
    auto* app = UltraCanvasApplicationBase::GetCurrent();
    if (app) app->PostToUIThread(std::move(fn));
    else fn();
}

void Fixed(UltraCanvasUIElement& e, int width, int height) {
    e.size.width  = CSSLayout::Dimension::Px(width);
    e.size.height = CSSLayout::Dimension::Px(height);
    e.layoutItem.SetFlexGrow(0).SetFlexShrink(0);
}

std::shared_ptr<UltraCanvasContainer> MakeRow(const std::string& id, int height = 30) {
    auto row = std::make_shared<UltraCanvasContainer>(id);
    row->layout.SetFlexRow().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    Fixed(*row, kTextWidth, height);
    return row;
}

std::shared_ptr<UltraCanvasContainer> MakeColumn(const std::string& id) {
    auto col = std::make_shared<UltraCanvasContainer>(id);
    col->layout.SetFlexColumn().SetFlexGap(8).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    col->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    col->size.width = CSSLayout::Dimension::Px(kTextWidth);
    return col;
}

std::shared_ptr<UltraCanvasContainer> WideField(const std::string& id, const std::string& label,
                                                const std::string& placeholder, int width,
                                                std::shared_ptr<UltraCanvasTextInput>& out) {
    auto field = MakeField(id, label, placeholder, out);
    field->size.width = CSSLayout::Dimension::Px(width);
    return field;
}

// "https://pool.example.org" as people say it.
std::string HostOf(const std::string& address) {
    const size_t at = address.find("://");
    return at == std::string::npos ? address : address.substr(at + 3);
}

std::string StateText(const PoolShareStatus& s) {
    using State = PoolShareStatus::State;
    switch (s.state) {
        case State::Stopped:    return Tr("Not sharing.");
        case State::Connecting: return Tr("Connecting to the pool…");
        case State::Waiting:
            return s.pending ? Tr("Connected. Questions come once the pool's administrator has approved you.")
                             : Tr("Sharing: waiting for a question.");
        case State::Answering:  return TrF("Sharing: {0} is answering a question.", s.model);
        case State::Trouble:
            if (s.detail == PoolWorker::kElsewhere) {
                return Tr("Another copy of UltraAI is sharing this computer. This one waits until it has ended.");
            }
            if (s.detail == UltraAIPoolSharing::kNoStart) {
                return Tr("The program that shares while UltraAI is closed does not start. Try again with \"Start sharing\", "
                          "or untick \"Share also while UltraAI is closed\".");
            }
            return s.final ? TrF("Sharing stopped: {0}", s.detail)
                           : TrF("The pool cannot be reached; trying again. {0}", s.detail);
        case State::Resting:    break;
    }
    if (s.ownUse) {
        return Tr("Resting: your own AI comes first. Sharing goes on five minutes after you last used it.");
    }
    if (s.limitReached) return Tr("Resting: everything offered here has given its tokens for today.");
    if (s.detail == PoolWorker::kInUse) {
        return Tr("Resting: you are using the computer. Sharing starts after five minutes without a key or the mouse.");
    }
    if (s.detail == PoolWorker::kOnBattery) return Tr("Resting: the computer runs on its battery.");
    if (s.detail == PoolWorker::kCannotTell) {
        return Tr("Resting: this system does not say when you are away. Untick \"Only while I am not using the computer\" to share.");
    }
    return Tr("Nothing is offered. Tick what may answer.");
}

} // namespace

// ===== SHARE THIS COMPUTER =====

UltraAIPoolSharePage::UltraAIPoolSharePage(std::shared_ptr<std::atomic<bool>> alive) : alive_(std::move(alive)) {}

UltraAIPoolSharePage::~UltraAIPoolSharePage() {
    UltraAIPoolSharing::Instance().Listen(kListener, {});
}

std::shared_ptr<UltraCanvasContainer> UltraAIPoolSharePage::Build(UltraCanvasWindowBase* parent) {
    parent_ = parent;
    PageParts parts = MakePage("uai-set-page-pool", Tr("Share this computer"),
            Tr("Universities and schools that cannot pay for AI ask questions; your computer answers them "
            "while you do not need it."));
    BuildJoin(*parts.body);
    BuildShare(*parts.body);
    noteLabel_ = MakeText("uai-pool-note", "", kTextWidth, kNoteFontSize, NoteTextColor());
    parts.body->AddChild(noteLabel_);

    AddNote(parts, "uai-pool-note1",
            Tr("Your computer sees the questions it answers, never who asks. No file and no program of yours can "
            "be reached: a question is text for the model and nothing else."));
    AddNote(parts, "uai-pool-note2",
            Tr("An AI service - an endpoint with an API key - may be offered only when its terms allow answering "
            "other people. Its key stays on this computer."));
    AddNote(parts, "uai-pool-note3",
            Tr("Sharing goes on with this window closed. An answer that has begun is finished when you come back to the "
            "computer, but breaks off at once when you use an AI yourself."));

    UltraAIPoolSharing::Instance().Listen(kListener, [this, alive = alive_] {
        if (!alive->load()) return;
        ShowState();
        // An answer given, or the first question after the approval.
        const PoolShareStatus& status = UltraAIPoolSharing::Instance().GetStatus();
        if (status.state == PoolShareStatus::State::Waiting && status.answers != answersSeen_) {
            answersSeen_ = status.answers;
            AskPool();
        }
    });
    ShowState();
    return parts.page;
}

void UltraAIPoolSharePage::BuildJoin(UltraCanvasContainer& body) {
    const PoolSettings& s = UltraAIPoolSharing::Instance().settings;
    joinBlock_ = MakeColumn("uai-pool-join");
    joinBlock_->AddChild(WideField("uai-pool-address", Tr("Address of the pool"), "https://pool.example.org",
                                   kTextWidth, address_));
    address_->SetText(s.address);
    // Kept before joining too: the map page shows any pool's capacity.
    address_->onFocusLost = [this]() {
        auto& sharing = UltraAIPoolSharing::Instance();
        const std::string typed = PoolAddress(address_->GetText());
        if (typed.empty() || sharing.Joined() || typed == sharing.settings.address) return;
        sharing.settings.address = typed;
        sharing.Save();
    };
    auto who = MakeRow("uai-pool-who", 50);
    who->AddChild(WideField("uai-pool-name", Tr("Your name"), "", 236, name_));
    who->AddChild(WideField("uai-pool-contact", Tr("E-mail (optional)"), "", 236, contact_));
    joinBlock_->AddChild(who);
    joinBlock_->AddChild(MakeText("uai-pool-who-note", Tr("Only the pool's administrator sees your name and e-mail."),
                                  kTextWidth, kNoteFontSize, NoteTextColor()));
    joinBlock_->AddChild(WideField("uai-pool-invite", Tr("Invitation"),
                                   Tr("leave empty to ask for approval"), kTextWidth, invite_));

    onMapBox_ = MakeCheckbox("uai-pool-onmap", Tr("Show on the pool's map where this computer is"), kTextWidth, s.onMap,
                             [this](bool on) {
                                 map_->SetVisible(on);
                                 mapHint_->SetVisible(on);
                             });
    joinBlock_->AddChild(onMapBox_);
    mapHint_ = MakeText("uai-pool-maphint",
                        Tr("Click where you are; about is enough. The pool keeps it to 100 kilometres and shows no name."),
                        kTextWidth, kNoteFontSize, NoteTextColor());
    joinBlock_->AddChild(mapHint_);
    map_ = std::make_shared<UltraCanvasMapView>("uai-pool-where", 0, 0, kTextWidth, 190);
    Fixed(*map_, kTextWidth, 190);
    if (s.hasPosition) {
        map_->SetPin(GeoPoint{s.latitude, s.longitude});
        map_->CentreOn(GeoPoint{s.latitude, s.longitude}, 4);
    } else {
        map_->CentreOn(GeoPoint{25.0, 10.0}, 1);
    }
    joinBlock_->AddChild(map_);
    map_->SetVisible(s.onMap);
    mapHint_->SetVisible(s.onMap);

    joinButton_ = MakeButton("uai-pool-joinit", Tr("Join the pool"), kButtonWidth, [this]() { OnJoin(); });
    joinBlock_->AddChild(joinButton_);
    body.AddChild(joinBlock_);
}

void UltraAIPoolSharePage::BuildShare(UltraCanvasContainer& body) {
    UltraAIPoolSharing& sharing = UltraAIPoolSharing::Instance();
    shareBlock_ = MakeColumn("uai-pool-share");
    joinedLabel_ = MakeText("uai-pool-joined", "", kTextWidth);
    shareBlock_->AddChild(joinedLabel_);

    auto what = MakeLabel("uai-pool-what", Tr("What may answer"));
    what->SetFontWeight(FontWeight::Bold);
    what->SetMargin(8, 0, 0, 0);
    shareBlock_->AddChild(what);
    offers_ = MakeColumn("uai-pool-offers");
    offers_->layout.SetFlexGap(4);
    shareBlock_->AddChild(offers_);
    noOffers_ = MakeText("uai-pool-nooffers", "", kTextWidth, kNoteFontSize, NoteTextColor());
    shareBlock_->AddChild(noOffers_);

    apiBlock_ = MakeColumn("uai-pool-api");
    termsBox_ = MakeCheckbox("uai-pool-terms", Tr("The terms of the AI services ticked allow answering other people"),
                             kTextWidth, sharing.settings.termsConfirmed, [](bool on) {
                                 auto& s = UltraAIPoolSharing::Instance();
                                 s.settings.termsConfirmed = on;
                                 s.SettingsChanged(true);
                             });
    apiBlock_->AddChild(termsBox_);
    auto daily = MakeRow("uai-pool-daily-row");
    daily->AddChild(MakeLabel("uai-pool-daily-lbl", Tr("Most tokens an AI service gives a day:")));
    dailyTokens_ = std::make_shared<UltraCanvasTextInput>("uai-pool-daily", 0, 0, 110, 26);
    Fixed(*dailyTokens_, 110, 26);
    dailyTokens_->SetText(std::to_string(sharing.settings.dailyTokens));
    dailyTokens_->onEnterPressed = [this](const std::string&) { OnDailyTokens(); return true; };
    dailyTokens_->onFocusLost = [this]() { OnDailyTokens(); };
    daily->AddChild(dailyTokens_);
    apiBlock_->AddChild(daily);
    apiBlock_->SetVisible(false);
    shareBlock_->AddChild(apiBlock_);

    auto when = MakeLabel("uai-pool-when", Tr("When"));
    when->SetFontWeight(FontWeight::Bold);
    when->SetMargin(8, 0, 0, 0);
    shareBlock_->AddChild(when);
    shareBlock_->AddChild(MakeText("uai-pool-own",
                                   Tr("Never while an AI works for you, or in the five minutes after: your own use always "
                                      "comes first."),
                                   kTextWidth, kNoteFontSize, NoteTextColor()));
    awayBox_ = MakeCheckbox("uai-pool-away", Tr("Only while I am not using the computer"), kTextWidth,
                            sharing.settings.onlyWhenAway, [](bool on) {
                                auto& s = UltraAIPoolSharing::Instance();
                                s.settings.onlyWhenAway = on;
                                s.SettingsChanged(false);
                            });
    shareBlock_->AddChild(awayBox_);
    mainsBox_ = MakeCheckbox("uai-pool-mains", Tr("Only while it is plugged in"), kTextWidth, sharing.settings.onlyOnMains,
                             [](bool on) {
                                 auto& s = UltraAIPoolSharing::Instance();
                                 s.settings.onlyOnMains = on;
                                 s.SettingsChanged(false);
                             });
    shareBlock_->AddChild(mainsBox_);
    if (sharing.CanShareInBackground()) {
        backgroundBox_ = MakeCheckbox("uai-pool-background", Tr("Share also while UltraAI is closed"), kTextWidth,
                                      sharing.SharesInBackground(), [this](bool on) { OnBackground(on); });
        shareBlock_->AddChild(backgroundBox_);
    }

    auto buttons = MakeRow("uai-pool-buttons", 34);
    buttons->SetMargin(8, 0, 0, 0);
    startButton_ = MakeButton("uai-pool-start", Tr("Start sharing"), kButtonWidth, [this]() {
        UltraAIPoolSharing::Instance().Start();
        ShowState();
        OfferBackground();
    });
    stopButton_ = MakeButton("uai-pool-stop", Tr("Stop sharing"), kButtonWidth, [this]() {
        UltraAIPoolSharing::Instance().Stop();
        ShowState();
    });
    leaveButton_ = MakeButton("uai-pool-leave", Tr("Leave the pool"), kButtonWidth, [this]() { OnLeave(); });
    buttons->AddChild(startButton_);
    buttons->AddChild(stopButton_);
    buttons->AddChild(leaveButton_);
    shareBlock_->AddChild(buttons);
    stateLabel_ = MakeText("uai-pool-state", "", kTextWidth);
    shareBlock_->AddChild(stateLabel_);
    givenLabel_ = MakeText("uai-pool-given", "", kTextWidth);
    shareBlock_->AddChild(givenLabel_);
    body.AddChild(shareBlock_);
}

void UltraAIPoolSharePage::SetNote(const std::string& text) {
    if (noteLabel_) noteLabel_->SetText(text);
}

void UltraAIPoolSharePage::ShowState() {
    if (!joinBlock_) return;
    const UltraAIPoolSharing& sharing = UltraAIPoolSharing::Instance();
    const bool joined = sharing.Joined();
    joinBlock_->SetVisible(!joined);
    shareBlock_->SetVisible(joined);
    joinButton_->SetDisabled(busy_);
    if (!joined) return;
    std::string joinedText = TrF("Joined {0} as {1}.", HostOf(sharing.settings.address), sharing.settings.donorName);
    if (donor_.status == "pending") joinedText += " " + Tr("The pool's administrator has not approved you yet.");
    if (donor_.status == "suspended") joinedText += " " + Tr("The pool's administrator has suspended this computer.");
    joinedLabel_->SetText(joinedText);
    startButton_->SetDisabled(busy_ || (sharing.Sharing() && !sharing.GetStatus().final));
    stopButton_->SetDisabled(busy_ || !sharing.Sharing());
    leaveButton_->SetDisabled(busy_);
    if (backgroundBox_ && backgroundBox_->IsChecked() != sharing.SharesInBackground()) {
        backgroundBox_->SetChecked(sharing.SharesInBackground());
    }
    std::string text = StateText(sharing.GetStatus());
    if (!sharing.GetStatus().lastFailure.empty()) {
        text += "\n" + TrF("A model here could not answer: {0}", sharing.GetStatus().lastFailure);
    }
    stateLabel_->SetText(text);
}

void UltraAIPoolSharePage::ShowGiven() {
    givenLabel_->SetText(donor_.id.empty() ? std::string()
                         : TrF("Given today: answers {0}, tokens {1}. Since joining: answers {2}, tokens {3}.",
                               donor_.answersToday, donor_.tokensToday, donor_.answers, donor_.tokens));
}

void UltraAIPoolSharePage::ShowSources() {
    offers_->ClearChildren();
    PoolSettings& settings = UltraAIPoolSharing::Instance().settings;
    bool anyApi = false;
    int row = 0;
    for (const PoolSource& source : sources_) {
        const bool api = source.offer.kind == PoolOffer::Kind::Api;
        anyApi = anyApi || api;
        const bool ticked = std::find(settings.offered.begin(), settings.offered.end(), source.id) != settings.offered.end();
        offers_->AddChild(MakeCheckbox("uai-pool-offer-" + std::to_string(row++),
                                       api ? TrF("{0} - AI service", source.title) : TrF("{0} - runs here", source.title),
                                       kTextWidth, ticked, [id = source.id](bool on) {
                                           auto& sharing = UltraAIPoolSharing::Instance();
                                           auto& offered = sharing.settings.offered;
                                           offered.erase(std::remove(offered.begin(), offered.end(), id), offered.end());
                                           if (on) offered.push_back(id);
                                           sharing.SettingsChanged(true);
                                       }));
    }
    apiBlock_->SetVisible(anyApi);
    noOffers_->SetVisible(sources_.empty());
    noOffers_->SetText(listed_ ? Tr("Nothing here can answer yet: install a chat model on the Local models page, or add a chat "
                                    "endpoint under Accounts.")
                               : std::string());
}

void UltraAIPoolSharePage::Refresh() {
    UltraAIPoolSharing& sharing = UltraAIPoolSharing::Instance();
    sharing.LookAtStartup();
    ShowState();
    if (!sharing.Joined()) return;
    sharing.ListSources([this, alive = alive_](std::vector<PoolSource> sources) {
        if (!alive->load()) return;
        sources_ = std::move(sources);
        listed_  = true;
        ShowSources();
    });
    AskPool();
}

void UltraAIPoolSharePage::AskPool() {
    const UltraAIPoolSharing& sharing = UltraAIPoolSharing::Instance();
    if (!sharing.Joined()) return;
    std::thread([this, alive = alive_, address = sharing.settings.address, token = sharing.Token()] {
        PoolClient client(address, token);
        PoolDonor donor;
        const Error error = client.GetDonor(donor);
        OnUiThread([this, alive, donor, error] {
            if (!alive->load()) return;
            if (error.IsOk()) donor_ = donor;
            if (!error.IsOk()) SetNote(TrF("The pool could not be asked: {0}", error.message));
            else if (askFailed_) SetNote("");
            askFailed_ = !error.IsOk();
            ShowGiven();
            ShowState();
        });
    }).detach();
}

void UltraAIPoolSharePage::RestoreDefaults() {
    awayBox_->SetChecked(true);
    mainsBox_->SetChecked(true);
    auto& sharing = UltraAIPoolSharing::Instance();
    sharing.settings.onlyWhenAway = true;
    sharing.settings.onlyOnMains  = true;
    sharing.SettingsChanged(false);
}

void UltraAIPoolSharePage::OnDailyTokens() {
    auto& sharing = UltraAIPoolSharing::Instance();
    const long long typed = std::strtoll(dailyTokens_->GetText().c_str(), nullptr, 10);
    const int64_t tokens = std::clamp<long long>(typed, 1000, 1000000000);
    dailyTokens_->SetText(std::to_string(tokens));
    if (tokens == sharing.settings.dailyTokens) return;
    sharing.settings.dailyTokens = tokens;
    sharing.SettingsChanged(true);
}

void UltraAIPoolSharePage::OnBackground(bool on) {
    auto& sharing = UltraAIPoolSharing::Instance();
    if (on == sharing.SharesInBackground()) return;     // ShowState() has set the box
    sharing.settings.backgroundAsked = true;
    sharing.Save();
    std::string error;
    if (!sharing.SetShareInBackground(on, error)) {
        UltraCanvasDialogManager::ShowError(error, Tr("Share this computer"), nullptr, parent_);
    }
    ShowState();
}

void UltraAIPoolSharePage::OfferBackground() {
    auto& sharing = UltraAIPoolSharing::Instance();
    if (sharing.settings.backgroundAsked || !sharing.Sharing() || !sharing.CanShareInBackground() || sharing.SharesInBackground()) return;
    sharing.settings.backgroundAsked = true;
    sharing.Save();
    UltraCanvasDialogManager::ShowConfirmation(
        Tr("Go on sharing while UltraAI is closed? A small program without a window then shares this computer from when "
           "you sign in until you sign out. Your own use of the computer and of AI comes first there too."),
        Tr("Share also while UltraAI is closed"),
        [this, alive = alive_](bool confirmed) { if (confirmed && alive->load()) OnBackground(true); }, parent_);
}

void UltraAIPoolSharePage::OnJoin() {
    if (busy_) return;
    UltraAIPoolSharing& sharing = UltraAIPoolSharing::Instance();
    const std::string address = PoolAddress(address_->GetText());
    if (address.empty()) {
        SetNote(Tr("Type the pool's address first; it starts with https://."));
        return;
    }
    PoolDonor donor;
    donor.name = name_->GetText();
    if (donor.name.find_first_not_of(' ') == std::string::npos) {
        SetNote(Tr("Type your name first: the pool's administrator approves people, not computers."));
        return;
    }
    donor.contact     = contact_->GetText();
    donor.onMap       = onMapBox_->IsChecked();
    donor.hasPosition = donor.onMap && map_->HasPin();
    if (donor.hasPosition) {
        donor.latitude  = map_->GetPin().latitude;
        donor.longitude = map_->GetPin().longitude;
    }
    sharing.settings.address     = address;
    sharing.settings.onMap       = donor.onMap;
    sharing.settings.hasPosition = donor.hasPosition;
    sharing.settings.latitude    = donor.latitude;
    sharing.settings.longitude   = donor.longitude;
    sharing.Save();

    busy_ = true;
    ShowState();
    SetNote(TrF("Contacting {0}…", HostOf(address)));
    std::thread([this, alive = alive_, address, donor, invite = invite_->GetText()] {
        PoolClient client(address);
        PoolDonor made;
        std::string token;
        const Error error = client.Join(donor, invite, made, token);
        OnUiThread([this, alive, made, token, error] {
            // Kept also when the window has closed meanwhile: the pool tells
            // the token once.
            const bool kept = error.IsOk() && UltraAIPoolSharing::Instance().SetJoined(made.name, token);
            if (!alive->load()) return;
            busy_ = false;
            ShowState();
            if (!error.IsOk()) {
                SetNote(TrF("The pool did not take this computer: {0}", error.message));
                return;
            }
            if (!kept) {
                SetNote(Tr("Joined, but the password store of UltraAI could not keep the pool's token. Please join again."));
                return;
            }
            donor_ = made;
            ShowGiven();
            SetNote(Tr("Tick what may answer, then start sharing."));
            Refresh();
        });
    }).detach();
}

void UltraAIPoolSharePage::OnLeave() {
    if (busy_) return;
    auto leave = [this, alive = alive_] {
        if (!alive->load()) return;
        UltraAIPoolSharing& sharing = UltraAIPoolSharing::Instance();
        busy_ = true;
        ShowState();
        std::thread([this, alive, address = sharing.settings.address, token = sharing.Token()] {
            PoolClient client(address, token);
            const Error error = client.Leave();
            OnUiThread([this, alive, error] {
                // A pool that does not know this computer has nothing to forget.
                const bool gone = error.IsOk() || error.code == ErrorCode::AuthenticationFailed;
                if (gone) UltraAIPoolSharing::Instance().SetLeft();
                if (!alive->load()) return;
                busy_ = false;
                if (gone) donor_ = PoolDonor{};
                ShowGiven();
                ShowState();
                SetNote(gone ? Tr("This computer has left the pool, and the pool has forgotten it.")
                             : TrF("The pool could not be asked: {0}", error.message));
            });
        }).detach();
    };
    UltraCanvasDialogManager::ShowConfirmation(
        Tr("Leave the pool? It forgets this computer and what it has given."), Tr("Leave the pool"),
        [leave](bool confirmed) { if (confirmed) leave(); }, parent_);
}

// ===== CAPACITY AND MAP =====

UltraAIPoolMapPage::UltraAIPoolMapPage(std::shared_ptr<std::atomic<bool>> alive) : alive_(std::move(alive)) {}

std::shared_ptr<UltraCanvasContainer> UltraAIPoolMapPage::Build(UltraCanvasWindowBase* parent) {
    parent_ = parent;
    PageParts parts = MakePage("uai-set-page-poolmap", Tr("Capacity and map"),
            Tr("What is connected to the pool now, and where it comes from and goes to."));

    // Four figures, a number over its name.
    auto figures = MakeRow("uai-pmap-figures", 48);
    const std::array<std::string, 4> names = {Tr("Computers"), Tr("AI services"), Tr("Tokens a second"), Tr("Answers today")};
    for (size_t i = 0; i < figures_.size(); ++i) {
        const std::string id = "uai-pmap-figure-" + std::to_string(i);
        auto box = std::make_shared<UltraCanvasContainer>(id + "-box");
        box->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Start);
        Fixed(*box, 114, 48);
        figures_[i] = MakeLabel(id, "-", 18.0f);
        figures_[i]->SetFontWeight(FontWeight::Bold);
        box->AddChild(figures_[i]);
        box->AddChild(MakeLabel(id + "-name", names[i], kNoteFontSize, NoteTextColor()));
        figures->AddChild(box);
    }
    parts.body->AddChild(figures);

    map_ = std::make_shared<UltraCanvasMapView>("uai-pmap-map", 0, 0, kTextWidth, 240);
    Fixed(*map_, kTextWidth, 240);
    map_->SetPinOnClick(false);
    map_->CentreOn(GeoPoint{25.0, 10.0}, 1);
    parts.body->AddChild(map_);

    auto legend = MakeRow("uai-pmap-legend", 18);
    auto sign = [](const std::string& id, const std::string& shape, const Color& color) {
        auto label = MakeLabel(id, shape, kTextFontSize, color);
        SettingsPageKit::FollowKitLook(label, [color](UltraCanvasUIElement& e) {
            static_cast<UltraCanvasLabel&>(e).SetTextColor(color);
        });
        return label;
    };
    legend->AddChild(sign("uai-pmap-legend-offer", "\xE2\x97\x8F", kOfferColor));
    legend->AddChild(MakeLabel("uai-pmap-legend-offer-lbl", Tr("Offers"), kNoteFontSize, NoteTextColor()));
    legend->AddChild(sign("uai-pmap-legend-user", "\xE2\x97\x86", kUserColor));
    legend->AddChild(MakeLabel("uai-pmap-legend-user-lbl", Tr("Universities and schools"), kNoteFontSize, NoteTextColor()));
    parts.body->AddChild(legend);

    chartData_ = std::make_shared<ChartDataVector>();
    chart_ = CreateLineChartElement("uai-pmap-chart", 0, 0, kTextWidth, 170);
    Fixed(*chart_, kTextWidth, 170);
    chart_->SetChartTitle(Tr("Tokens a second, the last 24 hours"));
    chart_->SetCustomTooltipGenerator([texts = chartTexts_](const ChartDataPoint&, size_t index) {
        return index < texts->size() ? (*texts)[index] : std::string();
    });
    chart_->SetXAxisLabelMode(XAxisLabelMode::DataLabel);
    chart_->SetLineWidth(2.0f);
    chart_->SetShowDataPoints(false);
    chart_->SetShowValueLabels(false);
    chart_->SetEntranceAnimation(false);
    chart_->SetEmptyMessage(Tr("No figures yet"));
    chart_->SetDataSource(chartData_);
    auto look = [](UltraCanvasUIElement& e) {
        auto& chart = static_cast<UltraCanvasLineChartElement&>(e);
        const UltraCanvasTheme& theme = UltraCanvasTheme::Current();
        chart.SetLineColor(theme.ForThisLook(kOfferColor));
        chart.SetBackgroundColor(PageBackground());
        chart.SetPlotAreaColor(PageBackground());
        chart.SetGridColor(Rule());
        chart.SetAxisColor(NoteTextColor());
        chart.SetPlotBorderColor(Rule());
        chart.SetEmptyMessageColor(NoteTextColor());
    };
    look(*chart_);
    SettingsPageKit::FollowKitLook(chart_, look);
    parts.body->AddChild(chart_);

    models_ = MakeText("uai-pmap-models", "", kTextWidth);
    parts.body->AddChild(models_);
    auto buttons = MakeRow("uai-pmap-buttons");
    buttons->AddChild(MakeButton("uai-pmap-refresh", Tr("Refresh"), kButtonWidth, [this]() { Refresh(); }));
    openButton_ = MakeButton("uai-pmap-open", Tr("Open the pool's page"), 180, []() {
        const std::string address = UltraAIPoolSharing::Instance().settings.address;
        if (!address.empty()) OpenURL(address);
    });
    buttons->AddChild(openButton_);
    parts.body->AddChild(buttons);
    note_ = MakeText("uai-pmap-note", "", kTextWidth, kNoteFontSize, NoteTextColor());
    parts.body->AddChild(note_);

    AddNote(parts, "uai-pmap-note1",
            Tr("Only computers that answered a test question correctly are counted. An offer is shown to about 100 "
            "kilometres and without a name; who does not want to be on the map is not."));
    return parts.page;
}

void UltraAIPoolMapPage::Refresh() {
    const std::string address = UltraAIPoolSharing::Instance().settings.address;
    openButton_->SetDisabled(address.empty());
    if (address.empty()) {
        note_->SetText(Tr("Type a pool's address on the page \"Share this computer\" first."));
        return;
    }
    note_->SetText(TrF("Contacting {0}…", HostOf(address)));
    std::thread([this, alive = alive_, address, asked = ++asked_] {
        PoolClient client(address);
        PoolCapacity capacity;
        const Error error = client.GetCapacity(capacity);
        OnUiThread([this, alive, asked, capacity = std::move(capacity), error] {
            if (!alive->load() || asked != asked_) return;
            if (!error.IsOk()) {
                note_->SetText(TrF("The pool could not be asked: {0}", error.message));
                return;
            }
            note_->SetText("");
            Show(capacity);
        });
    }).detach();
}

void UltraAIPoolMapPage::Show(const PoolCapacity& c) {
    figures_[0]->SetText(std::to_string(c.computers));
    figures_[1]->SetText(std::to_string(c.apis));
    figures_[2]->SetText(std::to_string(std::llround(c.tokensPerSecond)));
    figures_[3]->SetText(std::to_string(c.answersToday));

    std::vector<MapMarker> markers;
    for (const PoolPlace& p : c.places) {
        MapMarker m;
        m.at = GeoPoint{p.latitude, p.longitude};
        if (p.offer) {
            m.color   = kOfferColor;
            m.radius  = static_cast<float>(std::min(14.0, 5.0 + 2.0 * std::sqrt(static_cast<double>(p.computers + p.apis))));
            m.tooltip = TrF("Computers: {0}", p.computers) + "\n" + TrF("AI services: {0}", p.apis) + "\n" +
                        TrF("Tokens a second: {0}", std::llround(p.tokensPerSecond));
            if (!p.country.empty()) m.tooltip = p.country + "\n" + m.tooltip;
        } else {
            m.color   = kUserColor;
            m.shape   = MapMarkerShape::Diamond;
            m.tooltip = p.name + "\n" + (p.activeToday ? Tr("Asked today") : Tr("Not yet today"));
        }
        markers.push_back(std::move(m));
    }
    // The large ones at the bottom, so that none hides another whole.
    std::stable_sort(markers.begin(), markers.end(),
                     [](const MapMarker& a, const MapMarker& b) { return a.radius > b.radius; });
    map_->SetMarkers(std::move(markers));

    chartData_->Clear();
    chartTexts_->clear();
    // The axis names at most twelve points, more than fit here: every other
    // one of those stays blank.
    const size_t named = 2 * std::max<size_t>(1, c.lastDay.size() / 12);
    for (size_t i = 0; i < c.lastDay.size(); ++i) {
        const std::time_t at = static_cast<std::time_t>(c.lastDay[i].unixTime);
        std::tm local{};
#if defined(_WIN32)
        localtime_s(&local, &at);
#else
        localtime_r(&at, &local);
#endif
        char label[8];
        std::strftime(label, sizeof label, "%H:%M", &local);
        chartData_->AddPoint(ChartDataPoint(static_cast<double>(i), c.lastDay[i].tokensPerSecond, 0.0,
                                            i % named == 0 ? label : " ", c.lastDay[i].tokensPerSecond));
        chartTexts_->push_back(std::string(label) + "\n" +
                               TrF("Tokens a second: {0}", std::llround(c.lastDay[i].tokensPerSecond)) + "\n" +
                               TrF("Computers: {0}", c.lastDay[i].computers));
    }
    chart_->SetDataSource(chartData_);
    chart_->RequestRedraw();

    std::string names;
    for (const PoolModelCapacity& m : c.models) names += (names.empty() ? "" : ", ") + m.model;
    models_->SetText(names.empty() ? Tr("Nothing is connected right now.") : TrF("Models offered: {0}", names));
}

} // namespace UltraAIApp
