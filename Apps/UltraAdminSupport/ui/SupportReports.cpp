// Apps/UltraAdminSupport/ui/SupportReports.cpp
// A report from the store: what somebody wrote about an app, a review, an
// ad or a publisher, what it is about as it stands today, and the decision.
// Author: UltraCanvas Framework / ULTRA OS
#include "SupportWindow.h"

#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

using namespace UltraCanvas;

namespace UltraAdminSupport {

void SupportWindow::LoadReport(int64_t id) {
    async_.Run([store = Store(), id]() { return store.GetReport(id); },
               [this, turn = openTurn_](const Result<Report>& report) {
                   if (turn != openTurn_) return;
                   if (report) {
                       ShowReport(report.Value());
                       return;
                   }
                   ShowNothing(report.error.message);
                   if (report.error.status == 401) Failed(report.error);
               });
}

void SupportWindow::ShowReport(const Report& report) {
    auto& pane = StartDetail();
    pane.AddChild(Ui::MakeWrapped("suReportTitle", TrF("{0}: {1}", ReportAboutText(report.about, report.aboutName), report.targetName), Ui::SizeHeading(), LabelVariant::Heading,
                                  FontWeight::Bold));
    pane.AddChild(Ui::MakeWrapped("suReportLine", TrF("Report {0}", report.id) + "  ·  " + report.kind + "  ·  " + MomentText(report.at) + "  ·  " +
                                                      ReportStateText(report.state, report.stateName),
                                  Ui::SizeSmall(), LabelVariant::Muted));

    auto said = MakeBox("suReportSaid", Tr("What was reported"));
    said->AddChild(Ui::MakeWrapped("suReportText", report.text, Ui::SizeBody()));
    AddText(said, "suReportBy", report.reporter.empty() ? Tr("Without an address: nobody can be answered.") : TrF("From {0}", report.reporter), LabelVariant::Muted);
    pane.AddChild(said);

    // ----- what it is about, as it is now -----
    if (report.app) {
        const ReportedApp& app = *report.app;
        auto box = MakeBox("suReportApp", app.name);
        AddText(box, "suRpPublisher", app.publisher, LabelVariant::Muted);
        if (app.suspended) AddText(box, "suRpSuspended", TrF("Suspended: {0}", app.suspendReason));
        std::vector<Act> acts = {{"suRpOpen", Tr("Open its page"), [url = app.url]() { OpenURL(url); }}};
        if (HasDesk("app")) acts.push_back({"suRpDesk", Tr("All about the app"), [this, id = app.id]() { OpenFrom({Opened::Kind::Desk, id, {}, "app"}); }});
        if (app.mayChange && !app.suspended)
            acts.push_back({"suRpSuspend", Tr("Suspend the app..."), [this, report, id = app.id, name = app.name]() {
                                ChangeReported(report, TrF("Suspend {0}", name),
                                               Tr("The store offers it no more and nobody downloads it. Whoever has it keeps it. Its publisher reads the reason."), Tr("Suspend"), true,
                                               [id](const Portal& store, const std::string& reason) { return store.SetAppSuspended(id, true, reason); });
                            }});
        if (app.mayChange && app.suspended)
            acts.push_back({"suRpReinstate", Tr("Offer it again..."), [this, report, id = app.id, name = app.name]() {
                                ChangeReported(report, TrF("Offer {0} again", name), {}, Tr("Offer it again"), false,
                                               [id](const Portal& store, const std::string& reason) { return store.SetAppSuspended(id, false, reason); });
                            }});
        AddActs(box, "suRpActs", acts);
        pane.AddChild(box);
    }
    if (report.review) {
        const ReportedReview& review = *report.review;
        auto box = MakeBox("suReportReview", TrF("A review of {0}", review.appName.empty() ? review.app : review.appName));
        AddText(box, "suRvBy", TrF("{0} of 5 stars, {1}, {2}", review.rating, review.by, DayText(review.at)), LabelVariant::Muted);
        AddText(box, "suRvTitle", review.title);
        AddText(box, "suRvText", review.text);
        if (!review.removedAt.empty()) AddText(box, "suRvRemoved", TrF("Removed on {0}: {1}", DayText(review.removedAt), review.removedReason), LabelVariant::Muted);
        std::vector<Act> acts;
        if (review.mayChange && review.removedAt.empty())
            acts.push_back({"suRvRemove", Tr("Remove the review..."), [this, report, id = review.id]() {
                                ChangeReported(report, Tr("Remove the review"), Tr("Nobody reads it any more, and it does not count. Its writer reads the reason."), Tr("Remove"), true,
                                               [id](const Portal& store, const std::string& reason) { return store.SetReviewRemoved(id, true, reason); });
                            }});
        if (review.mayChange && !review.removedAt.empty())
            acts.push_back({"suRvRestore", Tr("Show the review again"), [this, report, id = review.id]() {
                                ChangeReported(report, Tr("Show the review again"), {}, Tr("Show it again"), false,
                                               [id](const Portal& store, const std::string&) { return store.SetReviewRemoved(id, false, {}); });
                            }});
        AddActs(box, "suRvActs", acts);
        pane.AddChild(box);
    }
    if (!report.publisher.empty()) {
        auto box = MakeBox("suReportPublisher", report.publisher);
        AddText(box, "suRpState", report.publisherState, LabelVariant::Muted);
        if (HasDesk("publisher"))
            AddActs(box, "suRpMore", {{"suRpAll", Tr("All about the publisher"), [this, slug = report.target]() { OpenFrom({Opened::Kind::Desk, slug, {}, "publisher"}); }}});
        pane.AddChild(box);
    }

    // ----- the decision -----
    auto decision = MakeBox("suReportDecision", Tr("Decision"));
    if (report.state == "open") {
        AddText(decision, "suRdHint", Tr("Closing a report changes nothing about what it is about: suspend or remove that first, where it has to be."), LabelVariant::Muted);
        if (report.mayDecide)
            AddActs(decision, "suRdActs", {{"suRdResolve", Tr("Resolved..."), [this, report]() { DecideReport(report, true); }, ButtonVariant::Primary},
                                           {"suRdDismiss", Tr("Dismiss..."), [this, report]() { DecideReport(report, false); }}});
    } else {
        auto facts = MakeFacts("suRdFacts");
        AddFact(facts, "suRdState", Tr("State"), ReportStateText(report.state, report.stateName));
        AddFact(facts, "suRdBy", Tr("Decided by"), TrF("{0}, {1}", report.handledBy, MomentText(report.handledAt)));
        AddFact(facts, "suRdOutcome", Tr("The reporter reads"), report.outcome);
        AddFact(facts, "suRdFindings", Tr("Findings"), report.findings);
        decision->AddChild(facts);
    }
    if (me_.Opens("people") && (report.review || report.app || !report.publisher.empty()))
        AddActs(decision, "suRdPerson", {{"suRdOpenPerson", report.review ? Tr("Open the writer's account") : Tr("Open the publisher's account"),
                                          [this, id = report.id]() { OpenFrom({Opened::Kind::Person, {}, Source::Report(id)}); }}});
    pane.AddChild(decision);
}

// ===========================================================================
// Acting
// ===========================================================================
void SupportWindow::DecideReport(const Report& report, bool resolve) {
    Action action;
    action.id = "rd";
    action.title = resolve ? Tr("Close the report as resolved") : Tr("Dismiss the report");
    action.button = resolve ? Tr("Close as resolved") : TrC("a report", "Dismiss");
    action.fields = {{"outcome", Tr("The reporter reads"), FieldKind::Line, {}, Tr("One line about how it ended"), Tr("Write the line the reporter reads."), {}},
                     {"findings", Tr("Findings"), FieldKind::Area, report.findings, Tr("For the team only"), {}, {}}};
    AskFor<Report>(
        window_.get(), async_, action,
        [store = Store(), id = report.id, resolve](const Values& values) { return store.DecideReport(id, resolve, values.at("findings"), values.at("outcome")); },
        [this](const Report& now) {
            SetNotice(Tr("The report is closed."));
            ShowReport(now);
            if (view_ != View::Waiting) Reload();
            RefreshWaiting();
        });
}

// Whose the file is, and what it is called, is not answered.
void SupportWindow::StopShared() {
    Action action;
    action.id = "sh";
    action.title = Tr("A shared file");
    action.intro = Tr("Nobody fetches it any more, until it is allowed again. Whose it is, and what it is called, is not shown.");
    action.button = Tr("Do it");
    action.fields = {{"word", Tr("Its link"), FieldKind::Line, {}, Tr("The whole address, or the word at its end"), Tr("Enter the link."), {}},
                     {"do", Tr("What to do"), FieldKind::Choice, {}, {}, {}, {{"stop", TrC("a shared file", "Stop it")}, {"allow", TrC("a shared file", "Allow it again")}}},
                     {"why", Tr("Why"), FieldKind::Line, {}, Tr("The audit log keeps it"), {}, {}}};
    AskFor<Done>(
        window_.get(), async_, action,
        [store = Store()](const Values& values) { return store.SetSharedStopped(values.at("word"), values.at("do") == "stop", values.at("why")); },
        [this](const Done&) { SetNotice(Tr("Done.")); });
}

// Something done to what a report is about; the report is read anew then.
void SupportWindow::ChangeReported(const Report& report, const std::string& title, const std::string& intro, const std::string& button, bool needsReason,
                                   std::function<Result<Done>(const Portal&, const std::string& reason)> change) {
    Action action;
    action.id = "rc";
    action.title = title;
    action.intro = intro;
    action.button = button;
    action.dangerous = needsReason;
    if (needsReason) action.fields = {{"reason", Tr("Reason"), FieldKind::Line, {}, {}, Tr("Say why."), {}}};
    AskFor<Report>(
        window_.get(), async_, action,
        [store = Store(), id = report.id, change = std::move(change)](const Values& values) {
            const auto reason = values.find("reason");
            const Result<Done> done = change(store, reason == values.end() ? std::string() : reason->second);
            return done ? store.GetReport(id) : Result<Report>::Fail(done.error);
        },
        [this](const Report& now) {
            SetNotice(Tr("Done."));
            ShowReport(now);
        });
}

} // namespace UltraAdminSupport
