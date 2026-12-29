// Tests/UltraMail/MessageListTest.cpp
// The message list of the mail view.
//
// A refresh leaves it where the reader scrolled it. A mail check rebuilds the
// rows in place, and used to bring the selected message back into view each
// time - so reading further down the list than the message last clicked was
// interrupted every few minutes. The rows in view stay in view, whatever
// arrives or goes above them; at the top the list stays at the top, where new
// mail shows.
//
// Several messages are selected at once (Ctrl / Shift with a click or the
// arrow keys, Ctrl+A) and acted on together: the Delete key and the row
// menu's Delete hand all of them to onDeleteMany, one message to onDelete.
// Selecting several opens none of them and marks none read. A message taken
// out from here hands the selection to the one after it.
//
// The filter panel beside the search field narrows the list by an address,
// the subject and a span of days, together. Its two date fields show a whole
// date however narrow the list is: there its Clear button goes under them.
// The list's title ends in "…" there when it is too long, and the whole of it
// is the tooltip under the pointer.
//
// The search field finds a word in the text of the downloaded messages, read
// off the UI thread, as well as in the sender and the subject.
//
// While a message is read, the five below it and the two above are made
// ready: those on this computer read ahead, the others asked for.
//
// A deletion shows while the server works on it: the rows red and counted in
// the title, each one out of the list as the server confirms it.
//
// A filter belongs to its account: another account starts unfiltered, and
// coming back puts it on again and asks "Keep filter" / "Reset filter".
//
// Builds the mail view on an in-memory store in a real window, so it runs
// under Xvfb (xvfb-run -a) and skips itself without a DISPLAY.
// Version: 1.6.0 - the messages around the one being read are made ready (PrefetchAround)
// Version: 1.5.0 - the list's title in a narrow list
// Version: 1.4.0 - the filter panel's date fields in a narrow list
// Version: 1.3.0 - a deletion shows while it runs (MarkDeleting, MessageDeleted)
// Version: 1.3.0 - so does what the search field holds
// Version: 1.2.0 - a filter belongs to its account (Keep filter / Reset filter)
// Version: 1.1.0 - the search field looks in the messages' text
// Version: 1.0.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDatePicker.h"
#include "UltraCanvasGroupBox.h"
#include "UltraCanvasListView.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSplitPane.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTooltipManager.h"
#include "UltraCanvasWindow.h"
#include "UltraMailMailView.h"
#include "UltraMailStorage.h"
#include "UltraMailSyncEngine.h"   // CachedBodyPath
#include "../DisplayRequired.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace UltraCanvas;
using namespace UltraMail;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

// Without a display there is nothing to test, so the suite skips - unless
// ULTRACANVAS_TEST_DISPLAY_REQUIRED=1, which CI's virtual-display step sets.
#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

constexpr int64_t kFirstDate = 1'700'000'000;   // uid 1; each uid a minute later

MessageEnvelope Mail(int64_t uid, bool read = true) {
    MessageEnvelope m;
    m.accountId = "erika";
    m.folder = "INBOX";
    m.uid = uid;
    m.subject = "Message " + std::to_string(uid);
    m.fromName = "Sender " + std::to_string(uid % 4);
    m.fromAddr = "sender" + std::to_string(uid % 4) + "@example.com";
    m.to = {"erika@example.com"};
    m.date = kFirstDate + uid * 60;
    m.flags = read ? Flag_Seen : Flag_None;
    return m;
}

UCEvent Key(UCKeys key, bool shift = false, bool ctrl = false) {
    UCEvent event;
    event.type = UCEventType::KeyDown;
    event.virtualKey = key;
    event.shift = shift;
    event.ctrl = ctrl;
    return event;
}

// The UI thread's posted tasks without the native wait of RunOnce(): the
// messages' text is read on a worker and handed over through them.
class TestApplication : public UltraCanvasApplication {
public:
    using UltraCanvasApplicationBase::ProcessPostedTasks;
    using UltraCanvasApplicationBase::ProcessTimers;
};

std::vector<int64_t> Uids(const std::vector<MessageEnvelope>& mail) {
    std::vector<int64_t> uids;
    for (const auto& m : mail) uids.push_back(m.uid);
    return uids;
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   UltraMail Message List Suite"         << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    TestApplication app;
    if (!app.Initialize("MessageListTest")) SKIP_ALL("application would not initialise");

    LocalStore store;
    if (!store.Open("message-list-test", ":memory:").success) {
        std::cerr << "FAIL: the store would not open" << std::endl;
        return 1;
    }
    std::vector<Account> accounts(1);
    accounts[0].accountId = "erika";
    accounts[0].email = "erika@example.com";
    accounts[0].shortName = "erika";
    store.UpsertAccount(accounts[0]);
    UltraMail::Folder inbox;
    inbox.accountId = "erika";
    inbox.name = "INBOX";
    inbox.role = FolderRole::Inbox;
    inbox.delimiter = "/";
    store.UpsertFolder(inbox);
    // Newest first: uid 80 is row 0. Every fifth message is unread.
    for (int64_t uid = 1; uid <= 80; ++uid) store.UpsertMessage(Mail(uid, uid % 5 != 0));

    WindowConfig cfg;
    cfg.title = "MessageListTest";
    cfg.width = 1100;
    cfg.height = 600;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();

    auto page = CreateContainer("page", 0, 0, 1100, 600);
    page->layout.SetFlexColumn();
    window->AddChild(page);

    MailView view;
    view.SetStore(&store);
    auto root = view.Build();
    page->AddChild(root);
    root->layoutItem.SetFlexGrow(1).SetAlignSelf(CSSLayout::AlignSelf::Stretch);
    view.SetAccounts(accounts);

    std::vector<int64_t> deletedOne, markedRead;
    std::vector<std::vector<int64_t>> deletedMany;
    view.onDelete = [&](const MessageEnvelope& m) { deletedOne.push_back(m.uid); };
    view.onDeleteMany = [&](const std::vector<MessageEnvelope>& mail) {
        deletedMany.push_back(Uids(mail));
    };
    view.onMarkRead = [&](const MessageEnvelope& m) { markedRead.push_back(m.uid); };

    view.ShowAccount("erika");
    auto frames = [&]() {
        for (int frame = 0; frame < 3; ++frame) {
            page->RequestRedraw();
            window->UpdateAndRender();
        }
    };
    frames();

    auto* list = dynamic_cast<UltraCanvasListView*>(root->FindChildById("messageList"));
    auto* box  = dynamic_cast<UltraCanvasGroupBox*>(root->FindChildById("listBox"));
    TEST("the mail view has its message list", list != nullptr && box != nullptr);
    if (!list || !box) return 1;
    IListSelection* selection = list->GetSelection();
    TEST("the list takes several rows at once",
         dynamic_cast<UltraCanvasMultiSelection*>(selection) != nullptr);
    TEST("all 80 messages are listed, newest first",
         view.ShownMessages().size() == 80 && view.ShownMessages().front().uid == 80);
    const int rowHeight = list->GetScrollMetrics().rowHeight;
    TEST("the rows have one height", rowHeight > 0);
    TEST("the list is taller than its view", list->GetScrollMetrics().maxScroll > 40 * rowHeight);
    if (!selection || rowHeight <= 0) return 1;

    // ----- a refresh leaves the list where it was scrolled to -----
    selection->Select(2);   // a click on the third row: uid 78 is being read
    frames();
    TEST("a click selects one message", Uids(view.SelectedMessages()) == std::vector<int64_t>{78});
    const int scrolledTo = 40 * rowHeight + 7;
    list->SetVerticalScrollOffset(scrolledTo);
    frames();
    TEST("the list scrolls from code", list->GetVerticalScrollOffset() == scrolledTo);
    const int64_t topUid = view.ShownMessages()[40].uid;

    view.Reload();          // a mail check that changed nothing
    frames();
    TEST("a refresh does not bring the selected message back into view",
         list->GetVerticalScrollOffset() == scrolledTo);

    for (int64_t uid = 81; uid <= 83; ++uid) store.UpsertMessage(Mail(uid, /*read=*/false));
    view.Reload();          // three new messages, above everything
    frames();
    TEST("new mail above keeps the same rows in view",
         list->GetVerticalScrollOffset() == scrolledTo + 3 * rowHeight &&
         view.ShownMessages()[static_cast<std::size_t>(list->GetVerticalScrollOffset() / rowHeight)].uid == topUid);
    TEST("the message being read stays selected at its new row",
         Uids(view.SelectedMessages()) == std::vector<int64_t>{78} && selection->IsSelected(5));

    store.UpsertMessage(Mail(84, /*read=*/false));
    view.AppendMessages("erika", {Mail(84, /*read=*/false)});   // streamed in by a sync
    frames();
    TEST("mail streaming in keeps the same rows in view",
         list->GetVerticalScrollOffset() == scrolledTo + 4 * rowHeight);

    store.RemoveMessage("erika", "INBOX", 83);   // deleted from another device
    view.Reload();
    frames();
    TEST("a message gone above keeps the same rows in view",
         list->GetVerticalScrollOffset() == scrolledTo + 3 * rowHeight &&
         view.ShownMessages()[static_cast<std::size_t>(list->GetVerticalScrollOffset() / rowHeight)].uid == topUid);

    list->SetVerticalScrollOffset(0);
    store.UpsertMessage(Mail(85, /*read=*/false));
    view.Reload();
    frames();
    TEST("at the top the list stays at the top, where new mail shows",
         list->GetVerticalScrollOffset() == 0 && view.ShownMessages().front().uid == 85);
    TEST("a refresh in the background marks nothing read", markedRead.empty());

    // ----- several messages selected -----
    // Rows now: 85, 84, 82, 81, 80, 79, 78 ...
    markedRead.clear();
    selection->Select(1);                        // uid 84 (unread): a click reads it
    frames();
    TEST("a click on an unread message reads it", markedRead == std::vector<int64_t>{84});
    selection->Select(2, /*addToSelection=*/true);   // Ctrl+click: uid 82, unread
    selection->Select(3, /*addToSelection=*/true);   // uid 81, unread
    frames();
    TEST("Ctrl+click adds rows to the selection",
         Uids(view.SelectedMessages()) == (std::vector<int64_t>{84, 82, 81}));
    TEST("selecting several reads none of them", markedRead == std::vector<int64_t>{84});
    TEST("the title says how many are selected",
         box->GetTitle().find("3 selected") != std::string::npos);

    list->OnEvent(Key(UCKeys::Delete));
    TEST("the Delete key hands every selected message over together",
         deletedMany.size() == 1 && deletedMany[0] == (std::vector<int64_t>{84, 82, 81}) &&
         deletedOne.empty());
    // The server took them: the store no longer has them, and the list is
    // refreshed (as the app does after the action).
    for (int64_t uid : {84, 82, 81}) store.RemoveMessage("erika", "INBOX", uid);
    view.Reload();
    frames();
    TEST("the deleted messages left the list", view.ShownMessages().size() == 81);
    TEST("the message after the one being read is selected in its place",
         Uids(view.SelectedMessages()) == std::vector<int64_t>{80});

    list->OnEvent(Key(UCKeys::Delete));
    TEST("the Delete key hands one selected message over alone",
         deletedOne == std::vector<int64_t>{80} && deletedMany.size() == 1);
    view.DeleteSelected();
    TEST("DeleteSelected does the same", deletedOne == (std::vector<int64_t>{80, 80}));

    // The keyboard: Shift with the arrow keys takes a range, Ctrl+A all.
    selection->Select(1);                        // uid 80
    list->OnEvent(Key(UCKeys::Down, /*shift=*/true));
    list->OnEvent(Key(UCKeys::Down, /*shift=*/true));
    TEST("Shift+Down extends the selection",
         Uids(view.SelectedMessages()) == (std::vector<int64_t>{80, 79, 78}));
    list->OnEvent(Key(UCKeys::Up, /*shift=*/true));
    TEST("Shift+Up takes the range back",
         Uids(view.SelectedMessages()) == (std::vector<int64_t>{80, 79}));
    list->OnEvent(Key(UCKeys::A, /*shift=*/false, /*ctrl=*/true));
    TEST("Ctrl+A selects every message", view.SelectedMessages().size() == 81);
    list->OnEvent(Key(UCKeys::Down));
    TEST("an arrow key alone goes back to one message", view.SelectedMessages().size() == 1);

    // ----- the filter panel -----
    auto* funnel = dynamic_cast<UltraCanvasButton*>(root->FindChildById("messageFilterButton"));
    auto* panel  = root->FindChildById("messageFilterPanel");
    TEST("the list has its filter button and panel", funnel != nullptr && panel != nullptr);
    if (funnel && panel) {
        TEST("the panel is closed until asked for", !panel->IsVisible());
        if (funnel->onClick) funnel->onClick();
        TEST("the filter button opens the panel", panel->IsVisible());
        if (funnel->onClick) funnel->onClick();
        TEST("and closes it again", !panel->IsVisible());
    }
    MessageCriteria criteria;
    criteria.address = "SENDER1@example";
    view.SetCriteria(criteria);
    bool allSender1 = !view.ShownMessages().empty();
    for (const auto& m : view.ShownMessages()) allSender1 = allSender1 && m.fromAddr == "sender1@example.com";
    TEST("an address narrows the list to its mail", allSender1 && view.ShownMessages().size() == 21);
    TEST("the title says the list is filtered",
         box->GetTitle().find("filtered") != std::string::npos);
    criteria.subject = "message 7";
    view.SetCriteria(criteria);
    // Sender 1 is every uid of the form 4k+1; of those, "7" occurs in 17, 37, 57, 73, 77.
    TEST("the subject narrows it further, every word of it",
         Uids(view.ShownMessages()) == (std::vector<int64_t>{77, 73, 57, 37, 17}));
    criteria = MessageCriteria{};
    criteria.dateFrom  = kFirstDate + 70 * 60;   // from uid 70 ...
    criteria.dateUntil = kFirstDate + 75 * 60;   // ... to before uid 75
    view.SetCriteria(criteria);
    TEST("a span of days takes its first and leaves out its end",
         Uids(view.ShownMessages()) == (std::vector<int64_t>{74, 73, 72, 71, 70}));
    view.ShowFolder("erika", "INBOX");
    TEST("the conditions stay across a refresh of the folder", view.ShownMessages().size() == 5);
    view.SetCriteria({});
    TEST("no condition: everything again", view.ShownMessages().size() == 81);

    // ----- its date fields, in a wide and in the narrowest list -----
    auto* split = dynamic_cast<UltraCanvasSplitPane*>(root->FindChildById("mailInnerSplit"));
    auto* from  = dynamic_cast<UltraCanvasDatePicker*>(root->FindChildById("messageFilterFrom"));
    auto* to    = dynamic_cast<UltraCanvasDatePicker*>(root->FindChildById("messageFilterTo"));
    auto* clear = root->FindChildById("messageFilterClear");
    TEST("the panel has its date fields and its Clear button", split && from && to && clear);
    if (funnel && panel && split && from && to && clear) {
        funnel->onClick();
        const auto topOf    = [](UltraCanvasUIElement* e) { return e->GetPositionInWindow().y; };
        const auto bottomOf = [&](UltraCanvasUIElement* e) { return topOf(e) + e->GetHeight(); };
        const auto rightOf  = [](UltraCanvasUIElement* e) { return e->GetPositionInWindow().x + e->GetWidth(); };
        // What a field needs for a whole date, beside its margin and button.
        IRenderContext* ctx = window->GetRenderContext();
        ctx->SetFontFace(from->GetStyle().fontFamily, FontWeight::Normal, FontSlant::Normal);
        ctx->SetFontSize(from->GetStyle().fontSize);
        const float needed = static_cast<float>(ctx->GetTextLineWidth("2026-12-24"))
                           + from->GetStyle().paddingLeft + from->GetStyle().buttonWidth;

        split->SetPaneFixedSize(0, 520);
        frames();
        TEST("a wide list has the dates and Clear in one row",
             bottomOf(clear) <= bottomOf(from) + 1 && bottomOf(to) <= bottomOf(from) + 1);
        TEST("a wide list's date fields show a whole date", from->GetWidth() >= needed && to->GetWidth() >= needed);
        split->SetPaneFixedSize(0, 300);
        frames();
        std::cerr << "      300 px: fields " << from->GetWidth() << " / " << to->GetWidth()
                  << ", a date needs " << needed << std::endl;
        TEST("the narrowest list's date fields show a whole date",
             from->GetWidth() >= needed && to->GetWidth() >= needed);
        TEST("... beside each other, with Clear under them",
             topOf(from) == topOf(to) && topOf(clear) >= bottomOf(from));
        TEST("... all of it inside the panel, and the list under it",
             bottomOf(clear) <= bottomOf(panel) + 1 && rightOf(to) <= rightOf(panel) + 1
             && topOf(list) >= bottomOf(clear));
        funnel->onClick();

        // ----- the list's title there: all 81 selected make it a long one -----
        list->OnEvent(Key(UCKeys::A, /*shift=*/false, /*ctrl=*/true));
        frames();
        const std::string mark = "\xE2\x80\xA6";
        const std::string whole = box->GetTitle();
        const std::string cut   = box->GetShownTitle();
        std::cerr << "      300 px: \"" << cut << "\" of \"" << whole << "\"" << std::endl;
        TEST("a title too long for the list ends in an ellipsis",
             whole.find("81 selected") != std::string::npos && cut != whole
             && cut.size() > mark.size() && cut.compare(cut.size() - mark.size(), mark.size(), mark) == 0);
        const auto pointAt = [&](UCEventType type, int x, int y) {
            UCEvent event;
            event.type = type;
            event.pointer = Point2Di(x, y);
            const Point2Df origin = box->GetPositionInWindow();
            event.pointerWindow = Point2Di(static_cast<int>(origin.x) + x, static_cast<int>(origin.y) + y);
            box->OnEvent(event);
        };
        const auto tooltipShows = [&](const std::string& text) {
            return (UltraCanvasTooltipManager::IsVisible() || UltraCanvasTooltipManager::IsPending())
                   && UltraCanvasTooltipManager::GetCurrentText() == text;
        };
        UltraCanvasTooltipManager::HideTooltipImmediately();
        pointAt(UCEventType::MouseMove, 60, 8);
        TEST("and the whole of it is the tooltip under the pointer", tooltipShows(whole));
        pointAt(UCEventType::MouseLeave, -1, -1);
        TEST("which goes with the pointer", !UltraCanvasTooltipManager::IsPending());
        split->SetPaneFixedSize(0, 520);
        frames();
        TEST("a wide list shows the whole title", box->GetShownTitle() == whole);
        UltraCanvasTooltipManager::HideTooltipImmediately();
        pointAt(UCEventType::MouseMove, 60, 8);
        TEST("and needs no tooltip for it",
             !UltraCanvasTooltipManager::IsPending() && !UltraCanvasTooltipManager::IsVisible());
        selection->Select(0);
        frames();
    }

    // ----- the search field and the messages' text -----
    namespace fs = std::filesystem;
    const fs::path mailDir = fs::temp_directory_path() / "ultramail-message-list-test";
    std::error_code ec;
    fs::remove_all(mailDir, ec);
    auto writeBody = [&](int64_t uid, const std::string& contentType, const std::string& body) {
        const std::string path = CachedBodyPath(PathToUtf8(mailDir), "erika", "INBOX", uid);
        fs::create_directories(PathFromUtf8(path).parent_path(), ec);
        return WriteBodyFile(path, "From: sender@example.com\r\nSubject: Message\r\nContent-Type: " +
                                   contentType + "; charset=utf-8\r\n\r\n" + body + "\r\n");
    };
    const bool written =
        writeBody(40, "text/plain", "The harbour festival starts on Friday.") &&
        writeBody(41, "text/html", "<html><body><p>Meet at the <b>HARBOUR</b> caf\xC3\xA9</p></body></html>") &&
        writeBody(42, "text/plain", "Nothing of interest here.");
    TEST("three message bodies are on disk", written);
    view.SetMailDir(PathToUtf8(mailDir));

    // ----- the messages around the one being read -----
    {
        std::vector<std::vector<int64_t>> asked;
        view.onPrefetchBodies = [&](std::vector<MessageEnvelope> mail) { asked.push_back(Uids(mail)); };
        auto wait = [&](const std::function<bool()>& done, int forMs) {
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(forMs);
            while (std::chrono::steady_clock::now() < deadline) {
                app.ProcessTimers();
                app.ProcessPostedTasks();
                window->UpdateAndRender();
                if (done()) return true;
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            return done();
        };
        const std::vector<MessageEnvelope> shown = view.ShownMessages();
        auto uid = [&](int row) { return shown[static_cast<std::size_t>(row)].uid; };
        auto ready = [&](int row) {
            BodyStamp stamp;
            const MessageEnvelope& m = shown[static_cast<std::size_t>(row)];
            return StampOf(CachedBodyPath(PathToUtf8(mailDir), "erika", "INBOX", m.uid), stamp) &&
                   view.Prepared().Has(MessageKey(m), stamp);
        };
        // Row 20 is read; one below and one above are on this computer.
        const bool there = writeBody(uid(20), "text/plain", "Read now.") &&
                           writeBody(uid(21), "text/plain", "Next.") &&
                           writeBody(uid(18), "text/plain", "Two above.");
        // Rows stepped over quickly ask for nothing; the one stayed on does.
        selection->Select(10);
        selection->Select(15);
        selection->Select(20);
        TEST("nothing is fetched ahead inside the click", asked.empty());
        TEST("the messages around it are asked for, once",
             there && wait([&]() { return !asked.empty(); }, 5000) && asked.size() == 1);
        TEST("five below and two above, the nearest first, those on this computer left out",
             asked.size() == 1 && asked[0] == (std::vector<int64_t>{uid(19), uid(22), uid(23), uid(24), uid(25)}));
        TEST("those on this computer are read ahead",
             wait([&]() { return ready(21) && ready(18); }, 5000));
        TEST("none of them is marked read or selected",
             Uids(view.SelectedMessages()) == std::vector<int64_t>{uid(20)});

        // One of them arrives, as the application downloads it.
        writeBody(uid(22), "text/plain", "Two below.");
        view.BodyArrived(shown[22]);
        TEST("a downloaded one is read ahead as well", wait([&]() { return ready(22); }, 5000));

        // At the ends of the list there are fewer.
        asked.clear();
        selection->Select(0);
        TEST("the first message has none above",
             wait([&]() { return !asked.empty(); }, 5000) &&
             asked[0] == (std::vector<int64_t>{uid(1), uid(2), uid(3), uid(4), uid(5)}));
        asked.clear();
        selection->Select(static_cast<int>(shown.size()) - 1);
        const int last = static_cast<int>(shown.size()) - 1;
        TEST("the last message has none below",
             wait([&]() { return !asked.empty(); }, 5000) &&
             asked[0] == (std::vector<int64_t>{uid(last - 1), uid(last - 2)}));

        // Bodies downloaded in the background reach their rows.
        MessageSecurity security;
        security.level = ThreatLevel::Clean;
        security.verifiedDomain = "example.com";
        security.verifiedBy = "DKIM";
        security.attachments = 2;
        auto tooltip = [&](int row) {
            return GetStringValue(list->GetModel()->GetData(ListIndex{row, 1}, ListDataRole::ToolTipRole));
        };
        const std::string before = tooltip(30);
        store.SetSecurity("erika", "INBOX", uid(30), security);
        view.BodiesArrived("erika", "INBOX", {uid(30)});
        TEST("a message downloaded in the background gets its verdict in the list", tooltip(30) != before);
        const std::string plain = tooltip(31);
        store.SetSecurity("erika", "INBOX", uid(31), security);
        view.Reload();
        TEST("and so does one a mail check brought, at the refresh after it", tooltip(31) != plain);
        view.onPrefetchBodies = nullptr;
        selection->Select(0);
        frames();
    }

    auto* search = dynamic_cast<UltraCanvasTextInput*>(root->FindChildById("messageSearch"));
    TEST("the list has its search field", search != nullptr);
    if (search && written) {
        auto type = [&](const std::string& text) {
            search->SetText(text);
            if (search->onTextChanged) search->onTextChanged(text);   // as typing reports it
        };
        // The bodies are read on a worker: the matches arrive in a moment.
        auto pumpUntil = [&](const std::function<bool()>& done) {
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
            while (std::chrono::steady_clock::now() < deadline) {
                app.ProcessPostedTasks();
                window->UpdateAndRender();
                if (done()) return true;
            }
            return false;
        };
        type("harbour");
        TEST("a word only in the messages' text is found once they are read",
             pumpUntil([&]() { return view.ShownMessages().size() == 2; }) &&
             Uids(view.ShownMessages()) == (std::vector<int64_t>{41, 40}));
        TEST("the title stops saying the text is being searched",
             pumpUntil([&]() { return box->GetTitle().find("searching") == std::string::npos; }));
        type("CAF\xC3\x89 harbour");   // upper case, an accent, two words
        TEST("every word, in any case, in an HTML body without its markup",
             pumpUntil([&]() { return Uids(view.ShownMessages()) == std::vector<int64_t>{41}; }));
        type("harbour 40");             // one word in the text, one in the subject
        TEST("a word in the text and a word in the subject together",
             pumpUntil([&]() { return Uids(view.ShownMessages()) == std::vector<int64_t>{40}; }));
        type("body");                   // only in the HTML's tag names
        TEST("the markup itself is not searched", view.ShownMessages().empty());
        type("");
        TEST("an empty search: everything again", view.ShownMessages().size() == 81);
    }
    fs::remove_all(mailDir, ec);

    // ----- a filter belongs to its account -----
    // Left with a filter, an account gets it back on the next visit, with
    // the question whether to keep it; another account starts unfiltered.
    UltraCanvasDialogManager::SetUseNativeDialogs(false);
    accounts.resize(2);
    accounts[1].accountId = "max";
    accounts[1].email = "max@example.com";
    accounts[1].shortName = "max";
    store.UpsertAccount(accounts[1]);
    UltraMail::Folder maxInbox = inbox;
    maxInbox.accountId = "max";
    store.UpsertFolder(maxInbox);
    for (int64_t uid = 1; uid <= 3; ++uid) {
        MessageEnvelope m = Mail(uid, /*read=*/false);
        m.accountId = "max";
        store.UpsertMessage(m);
    }
    view.SetAccounts(accounts);
    auto settle = [&]() {
        app.ProcessPostedTasks();   // the question is asked a moment after the switch
        frames();
    };
    auto question = []() { return UltraCanvasDialogManager::GetCurrentModalDialog(); };
    auto answer = [&](const std::string& label) {
        auto dialog = question();
        if (!dialog) return false;
        auto* button = dynamic_cast<UltraCanvasButton*>(dialog->FindChildById("DialogBtn_Custom_" + label));
        if (!button || !button->onClick) return false;
        button->onClick();
        settle();
        return question() == nullptr;
    };
    MessageCriteria fromSender1;
    fromSender1.address = "sender1@example";
    auto filterErika = [&]() {
        view.SetCriteria(fromSender1);
        MessageFilter unread;
        unread.kind = MessageFilterKind::Unread;
        view.SetFilter(unread);
    };
    filterErika();
    const std::size_t filtered = view.ShownMessages().size();
    TEST("the account's list is filtered (unread, from sender 1)",
         filtered > 0 && filtered < 20 && view.Criteria().Active() && view.Filter().Active());

    view.ShowAccount("max");
    settle();
    TEST("another account starts unfiltered", !view.Criteria().Active() && !view.Filter().Active() &&
                                              view.ShownMessages().size() == 3);
    TEST("and asks nothing", question() == nullptr);

    view.ShowAccount("erika");
    settle();
    TEST("coming back puts the account's filter on again",
         view.Criteria() == fromSender1 && view.Filter().kind == MessageFilterKind::Unread &&
         view.ShownMessages().size() == filtered);
    auto asked = question();
    TEST("and asks about it, naming the account and the filter",
         asked && asked->GetHeading().find("erika@example.com") != std::string::npos &&
         asked->GetHeading().find("Unread") != std::string::npos &&
         asked->GetHeading().find("sender1@example") != std::string::npos);
    TEST("Keep filter closes the question", answer("Keep filter"));
    TEST("and the filter stays", view.Criteria() == fromSender1 && view.ShownMessages().size() == filtered);

    view.ShowAccount("max");
    view.ShowAccount("erika");
    settle();
    TEST("the next return asks again", question() != nullptr);
    TEST("Reset filter closes the question", answer("Reset filter"));
    TEST("and shows all of the account's mail", !view.Criteria().Active() && !view.Filter().Active() &&
                                               view.ShownMessages().size() == 81);
    view.ShowAccount("max");
    view.ShowAccount("erika");
    settle();
    TEST("an account left unfiltered asks nothing on the way back", question() == nullptr);

    // A counter of the account bar sets a filter of its own: the parked one goes.
    filterErika();
    view.ShowAccount("max");
    MessageFilter newToday;
    newToday.kind = MessageFilterKind::NewToday;
    view.ShowInbox("erika", newToday);
    settle();
    TEST("a counter's filter is not asked about", question() == nullptr && !view.Criteria().Active() &&
                                                 view.Filter().kind == MessageFilterKind::NewToday);
    view.SetFilter(MessageFilter{});
    view.ShowAccount("max");
    view.ShowAccount("erika");
    settle();
    TEST("and the filter it replaced is gone", question() == nullptr);

    // The new-mail notification opens its message, not a filter that could hide it.
    filterErika();
    view.ShowAccount("max");
    TEST("a message opened from the notification is shown",
         view.OpenMessage("erika", "INBOX", 80));
    settle();
    TEST("unfiltered, and nothing asked", question() == nullptr && !view.Criteria().Active());
    view.ShowAccount("max");
    view.ShowAccount("erika");
    settle();
    TEST("the filter waits for the next visit", question() != nullptr && view.Criteria() == fromSender1);
    TEST("Reset filter again", answer("Reset filter"));

    // The app's own way from a notification: it switches to the account
    // (which puts the account's filter on again) and then opens the message.
    filterErika();
    view.ShowAccount("max");
    view.ShowAccount("erika");                       // SwitchToAccount
    TEST("a message the filter put on again would hide is shown",
         view.OpenMessage("erika", "INBOX", 80));     // sender 0: not sender 1
    settle();
    TEST("the filter is off and nothing is asked",
         question() == nullptr && !view.Criteria().Active() && !view.Filter().Active() &&
         Uids(view.SelectedMessages()) == std::vector<int64_t>{80});
    view.ShowAccount("max");
    view.ShowAccount("erika");
    settle();
    TEST("it is asked about on the next visit", question() != nullptr && view.Criteria() == fromSender1);
    TEST("Reset filter once more", answer("Reset filter"));

    // A notification of the account on screen, while its filter hides the message.
    filterErika();
    TEST("a message the account's own filter hides is shown",
         view.OpenMessage("erika", "INBOX", 80));
    settle();
    TEST("with the filter off", !view.Criteria().Active() && !view.Filter().Active() &&
                                Uids(view.SelectedMessages()) == std::vector<int64_t>{80});
    view.ShowAccount("max");
    view.ShowAccount("erika");
    settle();
    TEST("and kept for the next visit", question() != nullptr);
    TEST("Reset filter after the notification", answer("Reset filter"));

    // ... and while the search hides it.
    if (search) {
        search->SetText("Message 3");
        if (search->onTextChanged) search->onTextChanged("Message 3");
        TEST("the search hides the message", view.ShownMessages().size() < 81);
        TEST("a message the search hides is shown", view.OpenMessage("erika", "INBOX", 80));
        TEST("with the search emptied", search->GetText().empty() && view.ShownMessages().size() == 81);
    }

    view.ShowAccount("max");
    view.ShowAccount("erika");
    settle();
    TEST("the search is asked about on the next visit", question() != nullptr);
    TEST("Reset filter empties the search field",
         answer("Reset filter") && search && search->GetText().empty() && view.ShownMessages().size() == 81);

    // ----- the search belongs to its account too -----
    if (search) {
        auto type = [&](const std::string& text) {
            search->SetText(text);
            if (search->onTextChanged) search->onTextChanged(text);
        };
        type("Message 7");
        const std::size_t found = view.ShownMessages().size();
        TEST("a search narrows the list", found > 0 && found < 81);
        view.ShowAccount("max");
        settle();
        TEST("another account starts with an empty search field", search->GetText().empty());
        TEST("and lists all of its mail, asking nothing",
             view.ShownMessages().size() == 3 && question() == nullptr &&
             box->GetTitle().find("Message 7") == std::string::npos);

        type("Message 2");
        TEST("it has a search of its own", view.ShownMessages().size() == 1);
        view.ShowInbox("erika", MessageFilter{});   // its card in the account bar
        settle();
        TEST("coming back fills in the account's own search",
             search->GetText() == "Message 7" && view.ShownMessages().size() == found);
        asked = question();
        TEST("and asks about it, naming what was searched",
             asked && asked->GetHeading().find("Message 7") != std::string::npos);
        TEST("Keep filter keeps the search",
             answer("Keep filter") && search->GetText() == "Message 7" && view.ShownMessages().size() == found);

        view.ShowFolder("max", "INBOX");            // its folder in the tree
        settle();
        TEST("each account gets its own back", search->GetText() == "Message 2" &&
                                               view.ShownMessages().size() == 1 && question() != nullptr);
        TEST("Reset filter shows all of its mail",
             answer("Reset filter") && search->GetText().empty() && view.ShownMessages().size() == 3);
        view.ShowAccount("erika");
        settle();
        TEST("and leaves the other account's search alone",
             search->GetText() == "Message 7" && answer("Reset filter") && view.ShownMessages().size() == 81);
        view.ShowAccount("max");
        view.ShowAccount("erika");
        settle();
        TEST("no search, no question", question() == nullptr && search->GetText().empty());
    }

    // A filter that lets the message through stays on.
    filterErika();
    TEST("a message the filter lets through is shown", view.OpenMessage("erika", "INBOX", 85));
    TEST("and the filter stays", view.Criteria() == fromSender1 && view.Filter().Active());
    view.SetCriteria({});
    view.SetFilter(MessageFilter{});

    // ----- a deletion shows while the server works on it -----
    // The app marks what it deletes as it starts (red rows, "deleting {n}…")
    // and reports each message the server has done: its row goes at once.
    const std::vector<MessageEnvelope> three(view.ShownMessages().begin(),
                                             view.ShownMessages().begin() + 3);
    view.MarkDeleting(three, true);
    frames();
    TEST("the messages being deleted are marked",
         view.IsDeleting(three[0]) && view.IsDeleting(three[1]) && view.IsDeleting(three[2]) &&
         !view.IsDeleting(view.ShownMessages()[3]));
    TEST("the title says how many are being deleted",
         box->GetTitle().find("deleting 3") != std::string::npos);
    deletedOne.clear();
    deletedMany.clear();
    list->OnEvent(Key(UCKeys::A, /*shift=*/false, /*ctrl=*/true));
    list->OnEvent(Key(UCKeys::Delete));
    TEST("a second Delete leaves out what is being deleted already",
         deletedMany.size() == 1 && deletedMany[0].size() == view.ShownMessages().size() - 3);
    selection->Select(0);
    frames();
    deletedOne.clear();
    view.DeleteSelected();
    TEST("one being deleted already is not handed over again", deletedOne.empty());
    view.Reload();
    frames();
    TEST("a refresh of the list keeps them marked",
         view.IsDeleting(three[1]) && box->GetTitle().find("deleting 3") != std::string::npos);

    const std::size_t before = view.ShownMessages().size();
    store.RemoveMessage("erika", "INBOX", three[0].uid);   // the server took the first
    view.MessageDeleted(three[0]);
    app.ProcessPostedTasks();
    frames();
    TEST("a message the server has deleted leaves the list at once",
         view.ShownMessages().size() == before - 1 && !view.IsDeleting(three[0]) &&
         box->GetTitle().find("deleting 2") != std::string::npos);
    view.MarkDeleting({three[1], three[2]}, false);         // the server refused the rest
    frames();
    TEST("a failed deletion leaves the rest as they were",
         !view.IsDeleting(three[1]) && !view.IsDeleting(three[2]) &&
         view.ShownMessages().size() == before - 1 &&
         box->GetTitle().find("deleting") == std::string::npos);

    window->Close();
    std::cerr << "----------------------------------------" << std::endl;
    std::cerr << (testCount - failCount) << " of " << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}
