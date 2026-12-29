// Tests/UltraMail/test_prefetch.cpp
// Messages made ready before they are opened (UltraMailPrefetch.h): which
// rows around the one being read, a message file prepared like the reading
// pane reads it, what is kept of it and for how long, the worker that
// prepares them and the queue that downloads them.
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

#include "UltraMailPrefetch.h"
#include "UltraMailStorage.h"

#include "UltraCanvasPathUtf8.h"
#include "UltraCrypt/UltraCryptCore.h"

#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace UltraMail;
namespace fs = std::filesystem;
using UltraCanvas::PathToUtf8;

namespace {

fs::path Fresh(const std::string& tag) {
    const fs::path dir = fs::temp_directory_path() / ("ultramail-prefetch-" + tag);
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    return dir;
}

MessageEnvelope Mail(int64_t uid) {
    MessageEnvelope m;
    m.accountId = "erika";
    m.folder = "INBOX";
    m.uid = uid;
    return m;
}

const std::string kHtmlMessage =
    "From: Max <max@example.net>\r\nTo: erika@example.com\r\nSubject: Report\r\n"
    "MIME-Version: 1.0\r\nContent-Type: multipart/mixed; boundary=\"outer\"\r\n\r\n"
    "--outer\r\nContent-Type: multipart/related; boundary=\"inner\"\r\n\r\n"
    "--inner\r\nContent-Type: text/html; charset=utf-8\r\n\r\n"
    "<html><body><h1>Quarter</h1><p>Orders &amp; costs</p><img src=\"cid:chart\"></body></html>\r\n"
    "--inner\r\nContent-Type: image/png\r\nContent-ID: <chart>\r\n"
    "Content-Transfer-Encoding: base64\r\n\r\nAQIDBA==\r\n--inner--\r\n"
    "--outer\r\nContent-Type: application/pdf; name=\"q3.pdf\"\r\n"
    "Content-Disposition: attachment; filename=\"q3.pdf\"\r\n"
    "Content-Transfer-Encoding: base64\r\n\r\nJVBERg==\r\n--outer--\r\n";

PreparedMessagePtr OfSize(std::size_t bytes) {
    auto m = std::make_shared<PreparedMessage>();
    m->raw.assign(bytes, 'x');
    return m;
}

} // namespace

TEST(prefetch_five_below_and_two_above_nearest_first) {
    REQUIRE(PrefetchRows(10, 100) == (std::vector<int>{11, 9, 12, 8, 13, 14, 15}));
    // At the ends of the list: what there is.
    REQUIRE(PrefetchRows(0, 100) == (std::vector<int>{1, 2, 3, 4, 5}));
    REQUIRE(PrefetchRows(1, 100) == (std::vector<int>{2, 0, 3, 4, 5, 6}));
    REQUIRE(PrefetchRows(99, 100) == (std::vector<int>{98, 97}));
    REQUIRE(PrefetchRows(97, 100) == (std::vector<int>{98, 96, 99, 95}));
    REQUIRE(PrefetchRows(0, 1).empty());
    // Nothing selected, or a row that is gone.
    REQUIRE(PrefetchRows(-1, 100).empty());
    REQUIRE(PrefetchRows(100, 100).empty());
    REQUIRE(PrefetchRows(0, 0).empty());
}

TEST(prefetch_prepares_a_message_file) {
    UltraCrypt_Initialize();
    const fs::path dir = Fresh("file");
    const std::string path = PathToUtf8(dir / "7.eml");
    REQUIRE(PrepareMessageFile(path) == nullptr);   // not downloaded

    StorageKey key;
    if (UltraCrypt_IsAvailable()) {
        UltraCryptSecureBuffer bytes;
        UltraCrypt_RandomSecureBuffer(32, bytes);
        key = std::make_shared<const UltraCryptSecureBuffer>(std::move(bytes));
    }
    SetBodyKey(key);
    REQUIRE(WriteBodyFile(path, kHtmlMessage));
    const PreparedMessagePtr ready = PrepareMessageFile(path);
    REQUIRE(ready != nullptr);
    REQUIRE(ready->problem == PreparedMessage::Problem::Nothing);
    REQUIRE_EQ(ready->raw, kHtmlMessage);
    REQUIRE(!ready->secureForm);
    REQUIRE(ready->parsed.bodyIsHtml);
    REQUIRE(ready->parsed.body.find("<h1>Quarter</h1>") != std::string::npos);
    REQUIRE(ready->plainText.find("Orders & costs") != std::string::npos);
    REQUIRE_EQ(ready->parsed.attachments.size(), static_cast<std::size_t>(1));
    REQUIRE_EQ(ready->parsed.attachments[0].filename, std::string("q3.pdf"));
    REQUIRE(ready->images.byContentId.count("chart") == 1);
    BodyStamp stamp;
    REQUIRE(StampOf(path, stamp));
    REQUIRE(ready->stamp == stamp);

    // Sealed with a key this mailbox does not have.
    if (key) {
        SetBodyKey(nullptr);
        const PreparedMessagePtr closed = PrepareMessageFile(path);
        REQUIRE(closed != nullptr);
        REQUIRE(closed->problem == PreparedMessage::Problem::Undecryptable);
        REQUIRE(closed->raw.empty());
    }
    SetBodyKey(nullptr);
    fs::remove_all(dir);
}

TEST(prefetch_leaves_encrypted_mail_unopened) {
    const fs::path dir = Fresh("secure");
    const std::string path = PathToUtf8(dir / "8.eml");
    const std::string raw =
        "From: Max <max@example.net>\r\nSubject: Closed\r\nMIME-Version: 1.0\r\n"
        "Content-Type: application/pkcs7-mime; smime-type=enveloped-data; name=\"smime.p7m\"\r\n"
        "Content-Transfer-Encoding: base64\r\n\r\nMIIB\r\n";
    REQUIRE(WriteBodyFile(path, raw));
    const PreparedMessagePtr ready = PrepareMessageFile(path);
    REQUIRE(ready != nullptr);
    REQUIRE(ready->secureForm);
    REQUIRE_EQ(ready->raw, raw);
    REQUIRE(ready->parsed.body.empty());
    REQUIRE(ready->parsed.attachments.empty());
    fs::remove_all(dir);
}

TEST(prefetch_keeps_the_last_used_messages) {
    PreparedMessages kept(/*maxCount=*/3, /*maxBytes=*/1000);
    const BodyStamp stamp;   // OfSize's
    kept.Keep("a", OfSize(100));
    kept.Keep("b", OfSize(100));
    kept.Keep("c", OfSize(100));
    REQUIRE(kept.Find("a", stamp) != nullptr);   // used: "b" is now the oldest
    kept.Keep("d", OfSize(100));
    REQUIRE_EQ(kept.Count(), static_cast<std::size_t>(3));
    REQUIRE(kept.Find("b", stamp) == nullptr);
    REQUIRE(kept.Find("a", stamp) != nullptr);

    // By size: the oldest go until the new one fits.
    kept.Keep("e", OfSize(450));
    kept.Keep("f", OfSize(450));
    REQUIRE(kept.Bytes() <= 1000);
    REQUIRE(kept.Find("e", stamp) != nullptr);
    REQUIRE(kept.Find("f", stamp) != nullptr);
    // One too large to keep pushes nothing out - but the older version of it
    // goes.
    kept.Keep("g", OfSize(600));
    REQUIRE(kept.Find("g", stamp) == nullptr);
    REQUIRE(kept.Find("e", stamp) != nullptr);
    kept.Keep("e", OfSize(600));
    REQUIRE(kept.Find("e", stamp) == nullptr);

    // The file was written again: what was made from the old one is dropped.
    kept.Clear();
    REQUIRE_EQ(kept.Bytes(), static_cast<std::size_t>(0));
    kept.Keep("a", OfSize(10));
    BodyStamp newer;
    newer.modified = 5;
    REQUIRE(kept.Find("a", newer) == nullptr);
    REQUIRE_EQ(kept.Count(), static_cast<std::size_t>(0));

    // What could not be read is not remembered.
    auto broken = std::make_shared<PreparedMessage>();
    broken->problem = PreparedMessage::Problem::Unreadable;
    kept.Keep("x", broken);
    kept.Keep("y", nullptr);
    REQUIRE_EQ(kept.Count(), static_cast<std::size_t>(0));
}

TEST(prefetch_prepares_in_order_and_drops_what_is_no_longer_wanted) {
    const fs::path dir = Fresh("worker");
    for (int i = 1; i <= 6; ++i)
        REQUIRE(WriteBodyFile(PathToUtf8(dir / (std::to_string(i) + ".eml")),
                              "Subject: " + std::to_string(i) + "\r\n\r\nText\r\n"));
    auto job = [&dir](int i) {
        return MessagePreparer::Job{std::to_string(i), PathToUtf8(dir / (std::to_string(i) + ".eml"))};
    };

    std::mutex lock;
    std::condition_variable changed;
    std::vector<std::string> done;
    bool held = true;
    // The first one is held on the worker until the reader has moved on.
    auto ready = [&](const std::string& key, PreparedMessagePtr message) {
        std::unique_lock<std::mutex> hold(lock);
        if (message) done.push_back(key);
        changed.notify_all();
        changed.wait_for(hold, std::chrono::seconds(10), [&]() { return !held; });
    };
    {
        MessagePreparer preparer;
        // 9 does not exist: nothing is reported for it.
        preparer.Want({job(1), job(2), job(3)}, ready);
        {
            std::unique_lock<std::mutex> hold(lock);
            REQUIRE(changed.wait_for(hold, std::chrono::seconds(10), [&]() { return done.size() == 1; }));
        }
        preparer.Want({job(1), job(9), job(5), job(4)}, ready);
        {
            std::unique_lock<std::mutex> hold(lock);
            held = false;
            changed.notify_all();
            REQUIRE(changed.wait_for(hold, std::chrono::seconds(10), [&]() { return done.size() == 3; }));
            // 1 was being prepared already, 2 and 3 were not wanted any more.
            REQUIRE(done == (std::vector<std::string>{"1", "5", "4"}));
        }
        // The worker ends when it has nothing to do, and starts again.
        preparer.Want({job(6)}, ready);
        std::unique_lock<std::mutex> hold(lock);
        REQUIRE(changed.wait_for(hold, std::chrono::seconds(10), [&]() { return done.size() == 4; }));
    }
    std::error_code ec;
    fs::remove_all(dir, ec);
}

TEST(prefetch_downloads_one_at_a_time_what_is_wanted_now) {
    PrefetchQueue queue;
    MessageEnvelope next;
    REQUIRE(!queue.Begin(next));
    queue.Want({Mail(1), Mail(2), Mail(3)}, 0);
    REQUIRE(queue.Begin(next));
    REQUIRE_EQ(next.uid, static_cast<int64_t>(1));
    REQUIRE(!queue.Begin(next));                         // one is on its way
    queue.Want({Mail(1), Mail(7), Mail(8), Mail(9)}, 1); // the reader moved on
    REQUIRE_EQ(queue.Waiting(), static_cast<std::size_t>(3));   // 1 is on its way
    REQUIRE(!queue.Begin(next));
    queue.End(true, 2);
    REQUIRE(queue.Begin(next));
    REQUIRE_EQ(next.uid, static_cast<int64_t>(7));

    // The server does not deliver it: the others are not tried one by one,
    // and it does not stand in their way the next time.
    queue.End(false, 3);
    REQUIRE_EQ(queue.Waiting(), static_cast<std::size_t>(0));
    REQUIRE(!queue.Begin(next));
    queue.Want({Mail(7), Mail(8)}, 4);
    REQUIRE(queue.Begin(next));
    REQUIRE_EQ(next.uid, static_cast<int64_t>(8));
    queue.End(true, 5);
    REQUIRE(!queue.Begin(next));
    // Later it is tried again.
    queue.Want({Mail(7)}, 3 + PrefetchQueue::kRetrySec);
    REQUIRE(queue.Begin(next));
    REQUIRE_EQ(next.uid, static_cast<int64_t>(7));
}
