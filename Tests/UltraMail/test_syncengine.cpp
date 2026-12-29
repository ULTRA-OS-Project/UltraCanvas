// Tests/UltraMail/test_syncengine.cpp
// Drives the SyncEngine against a fake IMailboxProtocolPlugin (canned folders /
// envelopes / bodies) — no live server — and checks it populates the LocalStore
// correctly: folder sync, envelope sync with needs-answer computation,
// incremental fetch, raw-body caching (parseable by MimeCodec) and two-sided
// flag changes.
// Version: 0.8.0 - the ~x escapes from the UCD's NFC quick check (Indic vowel
//                  signs, Hangul jamo; precomposed Greek no longer escaped)
// Version: 0.7.0 - trailing dot / space, Windows device names, the Unicode forms
//                  of a name (macOS); MigrateBodyCache from the third layout
// Version: 0.6.0 - letters outside ASCII in the case mask ("Über" / "über")
// Version: 0.5.0 - "a/b" and "a_b" get directories of their own; the escapes;
//                  MigrateBodyCache from both earlier layouts
// Version: 0.4.0 - case twins get body directories of their own (CacheDirectoryOf);
//                  MigrateBodyCache
// Version: 0.3.0 - a folder's bodies go without its case twin's
// Version: 0.2.0 - a server's inbox listed as "Inbox" is stored as INBOX
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

#include "UltraMailSyncEngine.h"
#include "UltraMailNfcEscapeTable.h"
#include "UltraMailSyncService.h"
#include "UltraMailLocalStore.h"
#include "UltraMailMimeCodec.h"

#include <UltraNet/UltraNetCore.h>
#include <UltraNet/UltraNetPlugins.h>
#include <UltraNet/UltraNetMime.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"

namespace fs = std::filesystem;
using namespace UltraMail;

namespace {

// A canned mailbox for tests. Implements the full IMailboxProtocolPlugin
// surface but serves in-memory data and records flag changes.
class FakeMailbox : public IMailboxProtocolPlugin {
public:
    std::vector<UltraNetMailFolder> folders;
    std::map<std::string, std::vector<UltraNetMailEnvelope>> envelopes;  // folder -> envs
    std::map<std::string, std::string> bodies;                          // "folder/uid" -> raw

    struct FlagCall { std::string folder; uint32_t uid; UltraNetMailFlags flags; bool set; };
    std::vector<FlagCall> flagCalls;

    // IUltraNetPlugin
    std::string GetName() const override { return "FakeMailbox"; }
    std::string GetVersion() const override { return "0.0.1"; }
    std::vector<std::string> GetSupportedSchemes() const override { return {"imap", "imaps"}; }
    UltraNetResult Initialize(const UltraNetConfig&) override { return UltraNetResult::Ok(); }
    void Shutdown() override {}

    // IMailProtocolPlugin
    UltraNetResult SendMail(const UltraNetMailMessage&, const UltraNetMailOptions&) override {
        return UltraNetResult::Error(UltraNetResultCode::UnsupportedScheme, "fake");
    }
    UltraNetResult FetchMessages(const std::string&, std::vector<UltraNetMailMessage>&,
                                 const UltraNetMailOptions&) override {
        return UltraNetResult::Ok();
    }

    // IMailboxProtocolPlugin
    bool listFoldersFails = false;
    UltraNetResult ListFolders(const std::string&, std::vector<UltraNetMailFolder>& out,
                               const UltraNetMailOptions&) override {
        if (listFoldersFails)
            return UltraNetResult::Error(UltraNetResultCode::ReceiveFailed, "list failed");
        out = folders;
        return UltraNetResult::Ok();
    }
    uint32_t uidValidity = 0;   // 0 = "STATUS unsupported" (skips the renumber check)
    uint32_t uidNext = 0;       // 0 = not reported (skips the "cache ahead" check)
    UltraNetResult GetMailboxStatus(const std::string&, const std::string& folder,
                                    UltraNetMailboxStatus& out, const UltraNetMailOptions&) override {
        out = UltraNetMailboxStatus{};
        out.uidValidity = uidValidity;
        out.uidNext = uidNext;
        auto it = envelopes.find(folder);
        out.messages = it == envelopes.end() ? 0 : static_cast<uint32_t>(it->second.size());
        return UltraNetResult::Ok();
    }
    // A real server answers "UID SEARCH UID n:*" with the highest UID even when
    // it is below n (RFC 3501): set to serve that echo.
    bool echoHighest = false;
    int  fetchEnvelopesCalls = 0;
    // Set to fail every envelope fetch with this UltraNet code — the way the
    // IMAP plug-in fails when the server cannot be reached (HostNotFound) or
    // refuses the sign-in (AuthenticationFailed).
    UltraNetResultCode fetchEnvelopesFail = UltraNetResultCode::Ok;
    UltraNetResult FetchEnvelopes(const std::string&, const std::string& folder,
                                  uint32_t sinceUid, std::vector<UltraNetMailEnvelope>& out,
                                  const UltraNetMailOptions&) override {
        out.clear();
        ++fetchEnvelopesCalls;
        if (fetchEnvelopesFail != UltraNetResultCode::Ok) {
            UltraNetResult r = UltraNetResult::Error(fetchEnvelopesFail, "could not fetch");
            r.diagnostics = "Server: imaps://x/";
            return r;
        }
        auto it = envelopes.find(folder);
        if (it != envelopes.end())
            for (const auto& e : it->second)
                if (e.uid > sinceUid) out.push_back(e);
        if (echoHighest && out.empty() && sinceUid > 0 && it != envelopes.end() &&
            !it->second.empty()) {
            const UltraNetMailEnvelope* top = &it->second.front();
            for (const auto& e : it->second) if (e.uid > top->uid) top = &e;
            out.push_back(*top);
        }
        return UltraNetResult::Ok();
    }
    int fetchMessageCalls = 0;          // per-message fetches (slow path)
    int fetchBodiesCalls  = 0;          // batched fetches (fast path)
    std::vector<uint32_t> lastBodyUids; // UIDs the batch was asked for

    UltraNetResult FetchMessage(const std::string&, const std::string& folder, uint32_t uid,
                                std::string& outRaw, const UltraNetMailOptions&) override {
        ++fetchMessageCalls;
        auto it = bodies.find(folder + "/" + std::to_string(uid));
        if (it == bodies.end())
            return UltraNetResult::Error(UltraNetResultCode::NotFound, "no body");
        outRaw = it->second;
        return UltraNetResult::Ok();
    }
    // Record the batch entry point, then delegate to the base default so the
    // bodies still stream through (the real IMAP plug-in reuses one connection).
    UltraNetResult FetchMessageBodies(
        const std::string& serverUrl, const std::string& folder,
        const std::vector<uint32_t>& uids,
        const std::function<void(uint32_t, const std::string&)>& onMessage,
        const UltraNetMailOptions& options) override {
        ++fetchBodiesCalls;
        lastBodyUids = uids;
        return IMailboxProtocolPlugin::FetchMessageBodies(serverUrl, folder, uids, onMessage, options);
    }
    UltraNetResult StoreFlags(const std::string&, const std::string& folder, uint32_t uid,
                              UltraNetMailFlags flags, bool set, const UltraNetMailOptions&) override {
        flagCalls.push_back({folder, uid, flags, set});
        return UltraNetResult::Ok();
    }
    UltraNetResult MoveMessage(const std::string&, const std::string&, uint32_t,
                               const std::string&, const UltraNetMailOptions&) override {
        return UltraNetResult::Ok();
    }
    UltraNetResult AppendMessage(const std::string&, const std::string&, const std::string&,
                                 UltraNetMailFlags, const UltraNetMailOptions&) override {
        return UltraNetResult::Ok();
    }
    // Server-side (uid -> flags) per folder the reconcile reads; the presence of
    // a uid here is the "live" set (drives deletion detection), and its flags are
    // reported flagsKnown=true. When `fetchAllFlagsFails` is set the call errors
    // so the reconcile must skip its expunge pass rather than treat "no data" as
    // "the folder is empty"; a folder with an empty list is a successful but empty
    // enumeration (also must not expunge while locals exist).
    std::map<std::string, std::vector<std::pair<uint32_t, UltraNetMailFlags>>> serverFlags;
    bool fetchAllFlagsFails = false;
    UltraNetResult FetchAllFlags(
        const std::string&, const std::string& folder,
        const std::function<void(uint32_t, UltraNetMailFlags, bool)>& onFlags,
        const UltraNetMailOptions&) override {
        if (fetchAllFlagsFails)
            return UltraNetResult::Error(UltraNetResultCode::ReceiveFailed, "boom");
        auto it = serverFlags.find(folder);
        if (it != serverFlags.end())
            for (const auto& pr : it->second) onFlags(pr.first, pr.second, /*flagsKnown=*/true);
        return UltraNetResult::Ok();
    }
    // CREATE / DELETE change the folder list the next LIST serves; a refusal
    // (set `refuseFolderOps`) changes nothing, as on a server that says NO.
    std::vector<std::string> created, deleted;
    bool refuseFolderOps = false;
    UltraNetResult CreateFolder(const std::string&, const std::string& folder,
                                const UltraNetMailOptions&) override {
        if (refuseFolderOps)
            return UltraNetResult::Error(UltraNetResultCode::Unknown, "NO [ALREADYEXISTS]");
        created.push_back(folder);
        UltraNetMailFolder f; f.name = folder; f.delimiter = "/";
        folders.push_back(f);
        return UltraNetResult::Ok();
    }
    UltraNetResult DeleteFolder(const std::string&, const std::string& folder,
                                const UltraNetMailOptions&) override {
        if (refuseFolderOps)
            return UltraNetResult::Error(UltraNetResultCode::Unknown, "NO [INUSE]");
        deleted.push_back(folder);
        folders.erase(std::remove_if(folders.begin(), folders.end(),
                                     [&](const UltraNetMailFolder& f) { return f.name == folder; }),
                      folders.end());
        envelopes.erase(folder);
        return UltraNetResult::Ok();
    }
};

UltraNetMailFolder MakeFolder(const std::string& name, const std::string& role) {
    UltraNetMailFolder f; f.name = name; f.role = role; f.delimiter = "/"; return f;
}

UltraNetMailEnvelope Env(uint32_t uid, const std::string& from,
                         const std::vector<std::string>& to, const std::string& subject,
                         UltraNetMailFlags flags) {
    UltraNetMailEnvelope e;
    e.uid = uid; e.from = from; e.to = to; e.subject = subject; e.flags = flags;
    e.date = "Wed, 14 Jan 2026 10:0" + std::to_string(uid % 10) + ":00 +0000";
    e.messageId = "<" + std::to_string(uid) + "@x>";
    return e;
}

std::string BuildRaw(const std::string& from, const std::string& subject,
                     const std::string& body) {
    UltraNetMimeBuildInput in;
    in.from = from; in.to = {"erika@example.com"}; in.subject = subject; in.body = body;
    in.date = "Wed, 14 Jan 2026 10:00:00 +0000"; in.messageId = "<b@x>";
    return UltraNet_MimeBuild(in);
}

// A store + account + fake wired for INBOX with three seeded messages.
struct Fixture {
    LocalStore store;
    FakeMailbox fake;
    std::string emlDir;

    explicit Fixture(const std::string& tag) {
        REQUIRE(store.Open("sync-" + tag, ":memory:").success);
        Account a; a.accountId = "erika"; a.email = "erika@example.com"; a.shortName = "erika";
        REQUIRE(store.UpsertAccount(a).success);

        emlDir = (fs::temp_directory_path() / ("ultramail_sync_" + tag)).string();
        fs::remove_all(UltraCanvas::PathFromUtf8(emlDir));

        fake.folders = { MakeFolder("INBOX", "inbox"), MakeFolder("Sent", "sent") };
        fake.envelopes["INBOX"] = {
            Env(1, "Boss <boss@acme.com>",  {"erika@example.com"}, "Please reply", UltraNetMailFlags::NoFlags),
            Env(2, "Ann <ann@x.com>",       {"erika@example.com"}, "Re: thanks",   UltraNetMailFlags::Answered),
            Env(3, "List <list@x.com>",     {"other@x.com"},       "Newsletter",   UltraNetMailFlags::Seen),
        };
        fake.bodies["INBOX/1"] = BuildRaw("Boss <boss@acme.com>", "Please reply", "Can you reply soon?");
        fake.bodies["INBOX/2"] = BuildRaw("Ann <ann@x.com>", "Re: thanks", "thanks!");
        fake.bodies["INBOX/3"] = BuildRaw("List <list@x.com>", "Newsletter", "news");
    }
    ~Fixture() { std::error_code ec; fs::remove_all(UltraCanvas::PathFromUtf8(emlDir), ec); }
};

int NeedsFor(LocalStore& s) {
    std::vector<AccountStatus> st;
    s.GetAccountStatus(st);
    for (auto& x : st) if (x.accountId == "erika") return x.needsAnswer;
    return -1;
}
int UnreadFor(LocalStore& s) {
    std::vector<AccountStatus> st;
    s.GetAccountStatus(st);
    for (auto& x : st) if (x.accountId == "erika") return x.unread;
    return -1;
}

} // namespace

TEST(sync_outcome_classifies_a_network_gap) {
    // The codes UltraNet produces when the server is not there at all …
    for (auto c : {UltraNetResultCode::HostNotFound, UltraNetResultCode::ConnectionRefused,
                   UltraNetResultCode::ConnectionReset, UltraNetResultCode::ConnectionTimeout,
                   UltraNetResultCode::Timeout}) {
        SyncOutcome o = SyncOutcome::Fail(UltraNetResult::Error(c, "gap"));
        REQUIRE(!o.ok);
        REQUIRE(o.code == c);
        REQUIRE(o.NetworkUnreachable());
    }
    // … and the ones that prove it answered.
    for (auto c : {UltraNetResultCode::AuthenticationFailed, UltraNetResultCode::TlsCertificateInvalid,
                   UltraNetResultCode::TlsHandshakeFailed, UltraNetResultCode::AccessDenied,
                   UltraNetResultCode::NotFound, UltraNetResultCode::Unknown}) {
        SyncOutcome o = SyncOutcome::Fail(UltraNetResult::Error(c, "no"));
        REQUIRE(!o.NetworkUnreachable());
    }
    // A failure that did not come from UltraNet carries no code.
    SyncOutcome local = SyncOutcome::Fail("disk full");
    REQUIRE(local.code == UltraNetResultCode::Unknown);
    REQUIRE(!local.NetworkUnreachable());
    // Success is never a gap.
    REQUIRE(!SyncOutcome{}.NetworkUnreachable());
}

TEST(sync_now_keeps_the_inbox_failure_code_and_details) {
    Fixture fx("syncnow-fail");
    SyncService svc(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;

    fx.fake.fetchEnvelopesFail = UltraNetResultCode::HostNotFound;
    SyncOutcome r = svc.SyncNow("erika", "imaps://x/", opts);
    REQUIRE(!r.ok);
    REQUIRE(r.code == UltraNetResultCode::HostNotFound);
    REQUIRE(r.NetworkUnreachable());
    REQUIRE_EQ(r.message, std::string("could not fetch"));
    REQUIRE_EQ(r.diagnostics, std::string("Server: imaps://x/"));
    REQUIRE_EQ(r.stats.folders, 2);           // the folder LIST before it still counts

    fx.fake.fetchEnvelopesFail = UltraNetResultCode::AuthenticationFailed;
    r = svc.SyncNow("erika", "imaps://x/", opts);
    REQUIRE(!r.ok);
    REQUIRE(!r.NetworkUnreachable());

    fx.fake.fetchEnvelopesFail = UltraNetResultCode::Ok;
    r = svc.SyncNow("erika", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE(r.code == UltraNetResultCode::Ok);
}

TEST(sync_folders_populates_store) {
    Fixture fx("folders");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;

    SyncOutcome r = engine.SyncFolders("erika", "imaps://mail.example.com/", opts);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.folders, 2);

    std::vector<Folder> folders;
    REQUIRE(fx.store.ListFolders("erika", folders).success);
    REQUIRE_EQ(folders.size(), (size_t)2);
    bool inbox = false;
    for (auto& f : folders) if (f.name == "INBOX") { inbox = true; REQUIRE(f.role == FolderRole::Inbox); }
    REQUIRE(inbox);
}

// A server that lists its inbox as "Inbox" (IMAP names it in any case; a JMAP
// server lists the role=inbox mailbox by its display name): the folder is
// INBOX, where the inbox sync stores the mail, and the account bar counts it.
// The "Inbox" row an older version kept beside it goes.
TEST(sync_folders_stores_listed_inbox_as_INBOX) {
    Fixture fx("inbox-case");
    fx.fake.folders = { MakeFolder("Inbox", "inbox"), MakeFolder("Sent", "sent") };
    Folder stale; stale.accountId = "erika"; stale.name = "Inbox"; stale.role = FolderRole::Inbox;
    REQUIRE(fx.store.UpsertFolder(stale).success);
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    REQUIRE(engine.SyncMessages("erika", "INBOX", "imaps://x/", opts).ok);
    REQUIRE(engine.SyncFolders("erika", "imaps://x/", opts).ok);

    std::vector<Folder> folders;
    REQUIRE(fx.store.ListFolders("erika", folders).success);
    REQUIRE_EQ(folders.size(), (size_t)2);
    bool inbox = false;
    for (auto& f : folders) {
        REQUIRE(f.name != "Inbox");
        if (f.name == "INBOX") { inbox = true; REQUIRE(f.role == FolderRole::Inbox); }
    }
    REQUIRE(inbox);
    std::vector<AccountStatus> st;
    REQUIRE(fx.store.GetAccountStatus(st).success);
    REQUIRE_EQ(st.size(), (size_t)1);
    REQUIRE_EQ(st[0].unread, 2);   // messages 1 and 2; 3 is \Seen
}

// The server dropping "Work" takes Work's bodies and none of work's: the two
// have directories of their own, also where the file system ignores case.
namespace {
bool SameDirectoryNoCase(const fs::path& a, const fs::path& b) {
    std::string x = UltraCanvas::PathToUtf8(a), y = UltraCanvas::PathToUtf8(b);
    for (auto* s : {&x, &y})
        for (char& c : *s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return x == y;
}
} // namespace

// A folder's body directory: its name where that is in title case - which the
// usual folders' names are, so their caches stay where they were - else the
// name and a mask of the letters whose case differs. Names that differ only in
// case never meet in one directory, also where the file system ignores case.
TEST(cache_directory_of_a_folder) {
    REQUIRE_EQ(CacheDirectoryOf("INBOX"), std::string("INBOX"));
    REQUIRE_EQ(CacheDirectoryOf("Sent Items"), std::string("Sent Items"));
    REQUIRE_EQ(CacheDirectoryOf("[Gmail]/All Mail"), std::string("[Gmail]_All Mail"));
    REQUIRE_EQ(CacheDirectoryOf("INBOX.Drafts"), std::string("INBOX.Drafts"));
    REQUIRE_EQ(CacheDirectoryOf("2024 Projects"), std::string("2024 Projects"));
    REQUIRE_EQ(CacheDirectoryOf("Work"), std::string("Work"));
    REQUIRE_EQ(CacheDirectoryOf("work"), std::string("work~1"));
    REQUIRE_EQ(CacheDirectoryOf("WORK"), std::string("WORK~e"));
    REQUIRE_EQ(CacheDirectoryOf("a~b"), std::string("a~~b~3"));
    REQUIRE_EQ(CacheDirectoryOf("A~B"), std::string("A~~B"));
    REQUIRE_EQ(FolderOfCacheDirectory("work~1"), std::string("work"));
    REQUIRE_EQ(FolderOfCacheDirectory("a~~b~3"), std::string("a~b"));
    REQUIRE_EQ(FolderOfCacheDirectory("Sent Items"), std::string("Sent Items"));
    REQUIRE_EQ(FolderOfCacheDirectory("[Gmail]_Bin"), std::string("[Gmail]/Bin"));

    // '/' is '_' as it always was; a literal '_', and '\' and ':' that were
    // '_' as well, are escapes of their own - and so are the characters
    // Windows refuses in a name.
    REQUIRE_EQ(CacheDirectoryOf("A/B"), std::string("A_B"));
    REQUIRE_EQ(CacheDirectoryOf("A_B"), std::string("A~uB"));
    REQUIRE_EQ(CacheDirectoryOf("A\\B"), std::string("A~rB"));
    REQUIRE_EQ(CacheDirectoryOf("A:B"), std::string("A~kB"));
    REQUIRE_EQ(CacheDirectoryOf("What?"), std::string("What~q"));
    REQUIRE_EQ(CacheDirectoryOf("A*B\"<C>|D"), std::string("A~sB~w~lC~g~pD"));
    REQUIRE_EQ(CacheDirectoryOf(""), std::string("INBOX"));
    // Letters outside ASCII count as letters: "über" and "Über" were one
    // directory on Windows and macOS.
    REQUIRE_EQ(CacheDirectoryOf("\xc3\x9c" "ber"), std::string("\xc3\x9c" "ber"));             // Über
    REQUIRE_EQ(CacheDirectoryOf("\xc3\xbc" "ber"), std::string("\xc3\xbc" "ber~1"));           // über
    REQUIRE_EQ(CacheDirectoryOf("\xc3\x9c" "BER"), std::string("\xc3\x9c" "BER~e"));           // ÜBER
    REQUIRE_EQ(CacheDirectoryOf("Entw\xc3\xbc" "rfe"), std::string("Entw\xc3\xbc" "rfe"));     // Entwürfe
    REQUIRE_EQ(CacheDirectoryOf("ENTW\xc3\x9c" "RFE"), std::string("ENTW\xc3\x9c" "RFE~ef"));  // its Ü a letter of the mask
    REQUIRE_EQ(CacheDirectoryOf("\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4"),                      // Вход
               std::string("\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4"));
    REQUIRE_EQ(CacheDirectoryOf("\xd0\xb2\xd1\x85\xd0\xbe\xd0\xb4"),                      // вход
               std::string("\xd0\xb2\xd1\x85\xd0\xbe\xd0\xb4~1"));
    REQUIRE_EQ(CacheDirectoryOf("\xce\x91\xce\xb8"), std::string("\xce\x91\xce\xb8"));     // Αθ
    REQUIRE_EQ(CacheDirectoryOf("\xce\xb1\xce\x98"), std::string("\xce\xb1\xce\x98~3"));   // αΘ
    REQUIRE_EQ(CacheDirectoryOf("\xe5\x8f\x97\xe4\xbf\xa1"), std::string("\xe5\x8f\x97\xe4\xbf\xa1"));   // no case
    // Windows drops a trailing dot or space and refuses its device names;
    // macOS takes the composed and decomposed spelling of "über" as one name.
    REQUIRE_EQ(CacheDirectoryOf("Notes."), std::string("Notes~t"));
    REQUIRE_EQ(CacheDirectoryOf("Notes "), std::string("Notes~n"));
    REQUIRE_EQ(CacheDirectoryOf("."), std::string("~t"));
    REQUIRE_EQ(CacheDirectoryOf(".."), std::string(".~t"));
    REQUIRE_EQ(CacheDirectoryOf("A. B"), std::string("A. B"));            // a dot inside stays
    REQUIRE_EQ(CacheDirectoryOf("Con"), std::string("C~zon"));
    REQUIRE_EQ(CacheDirectoryOf("CON"), std::string("CON~6"));            // the mask makes it no device
    REQUIRE_EQ(CacheDirectoryOf("con"), std::string("con~1"));            // the mask makes it no device
    REQUIRE_EQ(CacheDirectoryOf("Nul.Txt"), std::string("N~zul.Txt"));
    REQUIRE_EQ(CacheDirectoryOf("Com1"), std::string("C~zom1"));
    REQUIRE_EQ(CacheDirectoryOf("Com10"), std::string("Com10"));          // not a device
    REQUIRE_EQ(CacheDirectoryOf("Console"), std::string("Console"));
    REQUIRE_EQ(CacheDirectoryOf("U" "\xcc\x88" "ber"), std::string("U~x000308ber"));   // U + combining diaeresis
    REQUIRE_EQ(CacheDirectoryOf("\xe2\x84\xa6"), std::string("~x002126"));           // the Ohm sign
    // Every character the NFC quick check does not pass, from the Unicode data:
    // Tamil O written as its two parts, and Hangul GA as its two jamo, are
    // escaped; the precomposed forms - already NFC - stay as they are.
    REQUIRE_EQ(CacheDirectoryOf("\xe0\xae\x92\xe0\xaf\x97"), std::string("\xe0\xae\x92~x000bd7"));  // U+0B92 U+0BD7
    REQUIRE_EQ(CacheDirectoryOf("\xe0\xae\x94"), std::string("\xe0\xae\x94"));                         // U+0B94
    REQUIRE_EQ(CacheDirectoryOf("\xe1\x84\x80\xe1\x85\xa1"), std::string("\xe1\x84\x80~x001161"));  // U+1100 U+1161
    REQUIRE_EQ(CacheDirectoryOf("\xea\xb0\x80"), std::string("\xea\xb0\x80"));                         // U+AC00
    REQUIRE_EQ(CacheDirectoryOf("\xe1\xbc\x80"), std::string("\xe1\xbc\x80"));                         // U+1F00, NFC
    REQUIRE_EQ(CacheDirectoryOf("\xe1\xbd\xb1"), std::string("~x001f71"));                               // U+1F71, not NFC
    REQUIRE_EQ(FolderOfCacheDirectory("C~zon"), std::string("Con"));
    REQUIRE_EQ(FolderOfCacheDirectory("Notes~t"), std::string("Notes."));
    REQUIRE_EQ(FolderOfCacheDirectory("U~x000308ber"), std::string("U" "\xcc\x88" "ber"));
    REQUIRE_EQ(FolderOfCacheDirectory("A~uB"), std::string("A_B"));
    REQUIRE_EQ(FolderOfCacheDirectory("A_B"), std::string("A/B"));

    const std::vector<std::string> twins = { "work", "Work", "WORK", "wORK", "WoRk",
                                             "work~1", "Work~1", "inbox", "Inbox", "INBOX",
                                             "a/b", "a_b", "a\\b", "a:b", "A/b", "A_B", "a~ub",
                                             "a~b", "a~~b", "a__b", "a/_b", "a_/b", "What?",
                                             "\xc3\x9c" "ber", "\xc3\xbc" "ber", "\xc3\x9c" "BER",
                                             "U" "\xcc\x88" "ber", "u" "\xcc\x88" "ber",
                                             "Notes", "Notes.", "Notes ", "Notes~t", ".", "..",
                                             "Con", "CON", "con", "C~zon", "Nul.Txt", "Com1",
                                             "\xe2\x84\xa6", "\xce\xa9",
                                             "\xe0\xae\x92\xe0\xaf\x97", "\xe0\xae\x94",
                                             "\xe1\x84\x80\xe1\x85\xa1", "\xea\xb0\x80" };
    // Every name reads back from its directory, and no two share one.
    for (const std::string& name : twins)
        REQUIRE_EQ(FolderOfCacheDirectory(CacheDirectoryOf(name)), name);
    for (std::size_t i = 0; i < twins.size(); ++i)
        for (std::size_t j = i + 1; j < twins.size(); ++j)
            REQUIRE(!SameDirectoryNoCase(CacheDirectoryOf(twins[i]), CacheDirectoryOf(twins[j])));
}

// An earlier version cached every folder under its plain name. Once, at the
// start, a folder whose directory is named otherwise now has its bodies moved
// there; the others stay as they are.
TEST(migrate_body_cache_moves_an_earlier_layout_once) {
    Fixture fx("migrate");
    for (const char* name : { "work", "Sent" }) {
        Folder f; f.accountId = "erika"; f.name = name;
        REQUIRE(fx.store.UpsertFolder(f).success);
    }
    MessageEnvelope m; m.accountId = "erika"; m.folder = "work"; m.uid = 3; m.fromAddr = "a@x.com";
    REQUIRE(fx.store.UpsertMessage(m).success);
    const fs::path account = UltraCanvas::PathFromUtf8(fx.emlDir) / "erika";
    fs::create_directories(account / "work");
    fs::create_directories(account / "Sent");
    std::ofstream(account / "work" / "3.eml") << "raw";
    std::ofstream(account / "Sent" / "4.eml") << "raw";

    REQUIRE_EQ(MigrateBodyCache(fx.emlDir, fx.store), 1);
    REQUIRE(fs::exists(UltraCanvas::PathFromUtf8(CachedBodyPath(fx.emlDir, "erika", "work", 3))));
    REQUIRE(!fs::exists(account / "work"));
    REQUIRE(fs::exists(account / "Sent" / "4.eml"));   // already where it belongs
    REQUIRE(fs::exists(UltraCanvas::PathFromUtf8(CachedBodyPath(fx.emlDir, "erika", "Sent", 4))));

    // Done once: a directory of the old name made later is left alone.
    fs::create_directories(account / "work");
    REQUIRE_EQ(MigrateBodyCache(fx.emlDir, fx.store), 0);
    REQUIRE(fs::exists(account / "work"));
}

// Where the file system ignores case (Windows, macOS) "Work" and "work"
// shared one directory - here a link makes it so. "work" moves out only what
// is its own; what both had under one number is deleted, to be downloaded
// again; "Work"'s bodies stay where they are.
// The first layout wrote "a/b" and "a_b" both as "a_b": one directory on
// every file system. Each takes out its own bodies ("a/b" to "a_b~3", "a_b"
// to "a~ub~3"), and one both numbered alike is deleted, to be downloaded
// again. A directory of the second layout (the case mask, '_' as itself)
// moves too; one that layout shared, and that is now another folder's own
// ("a_b~3"), is left to that folder.
TEST(migrate_body_cache_splits_a_and_a_underscore_b) {
    Fixture fx("migrate-underscore");
    for (const char* name : { "a/b", "a_b", "my_box" }) {
        Folder f; f.accountId = "erika"; f.name = name;
        REQUIRE(fx.store.UpsertFolder(f).success);
    }
    auto message = [&](const char* folder, int64_t uid) {
        MessageEnvelope m; m.accountId = "erika"; m.folder = folder; m.uid = uid; m.fromAddr = "a@x.com";
        REQUIRE(fx.store.UpsertMessage(m).success);
    };
    message("a/b", 1); message("a_b", 2); message("a/b", 5); message("a_b", 5); message("my_box", 8);
    const fs::path account = UltraCanvas::PathFromUtf8(fx.emlDir) / "erika";
    fs::create_directories(account / "a_b");
    for (const char* file : { "1.eml", "2.eml", "5.eml" }) std::ofstream(account / "a_b" / file) << "raw";
    fs::create_directories(account / "my_box~5");               // the second layout's
    std::ofstream(account / "my_box~5" / "8.eml") << "raw";

    REQUIRE_EQ(MigrateBodyCache(fx.emlDir, fx.store), 3);
    auto cached = [&](const char* folder, int64_t uid) {
        return fs::exists(UltraCanvas::PathFromUtf8(CachedBodyPath(fx.emlDir, "erika", folder, uid)));
    };
    REQUIRE(cached("a/b", 1));             // moved to "a_b~3"
    REQUIRE(cached("a_b", 2));             // moved to "a~ub~3"
    REQUIRE(!fs::exists(account / "a_b"));
    REQUIRE(!cached("a_b", 1));
    REQUIRE(!cached("a/b", 2));
    REQUIRE(!cached("a/b", 5));            // whose? nobody's for sure
    REQUIRE(!cached("a_b", 5));
    REQUIRE(cached("my_box", 8));          // "my_box~5" -> "my~ubox~5"
    REQUIRE(!fs::exists(account / "my_box~5"));
}

// "über" was cached as "über" by both earlier layouts (their mask knew ASCII
// letters only): its bodies move to "über~1".
TEST(migrate_body_cache_moves_a_name_with_a_letter_outside_ascii) {
    Fixture fx("migrate-umlaut");
    const std::string ueber = "\xc3\xbc" "ber";
    Folder f; f.accountId = "erika"; f.name = ueber;
    REQUIRE(fx.store.UpsertFolder(f).success);
    const fs::path account = UltraCanvas::PathFromUtf8(fx.emlDir) / "erika";
    fs::create_directories(account / UltraCanvas::PathFromUtf8(ueber));
    std::ofstream(account / UltraCanvas::PathFromUtf8(ueber) / "3.eml") << "raw";

    REQUIRE_EQ(MigrateBodyCache(fx.emlDir, fx.store), 1);
    REQUIRE(fs::exists(UltraCanvas::PathFromUtf8(CachedBodyPath(fx.emlDir, "erika", ueber, 3))));
    REQUIRE(!fs::exists(account / UltraCanvas::PathFromUtf8(ueber)));
}

// The third layout (#1221) cached "Notes." under "Notes." - which Windows
// cannot make - and a decomposed "über" with its combining mark: both move.
// The generated table: ranges sorted and apart - NeedsCodeEscape searches it
// in halves.
TEST(nfc_escape_table_is_sorted) {
    char32_t previous = 0;
    bool first = true;
    for (const NfcEscapeRange& r : kNfcEscapeRanges) {
        REQUIRE(r.first <= r.last);
        if (!first) REQUIRE(r.first > previous + 1);
        previous = r.last;
        first = false;
    }
    REQUIRE(!first);
}

TEST(migrate_body_cache_moves_the_third_layout) {
    Fixture fx("migrate-layout3");
    const std::string decomposed = "U" "\xcc\x88" "ber";
    for (const std::string& name : { std::string("Notes."), decomposed }) {
        Folder f; f.accountId = "erika"; f.name = name;
        REQUIRE(fx.store.UpsertFolder(f).success);
    }
    const fs::path account = UltraCanvas::PathFromUtf8(fx.emlDir) / "erika";
    for (const std::string& name : { std::string("Notes."), decomposed }) {
        fs::create_directories(account / UltraCanvas::PathFromUtf8(name));
        std::ofstream(account / UltraCanvas::PathFromUtf8(name) / "4.eml") << "raw";
    }
    REQUIRE_EQ(MigrateBodyCache(fx.emlDir, fx.store), 2);
    REQUIRE(fs::exists(account / "Notes~t" / "4.eml"));
    REQUIRE(fs::exists(account / "U~x000308ber" / "4.eml"));
    REQUIRE(!fs::exists(account / "Notes."));
}

TEST(migrate_body_cache_splits_a_directory_case_twins_shared) {
    Fixture fx("migrate-twins");
    for (const char* name : { "Work", "work" }) {
        Folder f; f.accountId = "erika"; f.name = name;
        REQUIRE(fx.store.UpsertFolder(f).success);
    }
    auto message = [&](const char* folder, int64_t uid) {
        MessageEnvelope m; m.accountId = "erika"; m.folder = folder; m.uid = uid; m.fromAddr = "a@x.com";
        REQUIRE(fx.store.UpsertMessage(m).success);
    };
    message("work", 1); message("Work", 2); message("work", 5); message("Work", 5);
    const fs::path account = UltraCanvas::PathFromUtf8(fx.emlDir) / "erika";
    fs::create_directories(account / "work");
    for (const char* file : { "1.eml", "2.eml", "5.eml" }) std::ofstream(account / "work" / file) << "raw";
    std::error_code ec;
    fs::create_directory_symlink("work", account / "Work", ec);
    if (ec) return;   // no links here: nothing to simulate with

    REQUIRE_EQ(MigrateBodyCache(fx.emlDir, fx.store), 1);
    REQUIRE(fs::exists(UltraCanvas::PathFromUtf8(CachedBodyPath(fx.emlDir, "erika", "work", 1))));
    REQUIRE(fs::exists(UltraCanvas::PathFromUtf8(CachedBodyPath(fx.emlDir, "erika", "Work", 2))));
    REQUIRE(!fs::exists(account / "work" / "1.eml"));   // moved out
    REQUIRE(!fs::exists(account / "work" / "5.eml"));   // whose? nobody's for sure
    REQUIRE(!fs::exists(UltraCanvas::PathFromUtf8(CachedBodyPath(fx.emlDir, "erika", "work", 5))));
}

TEST(removed_folder_keeps_its_case_twins_bodies) {
    Fixture fx("case-twin");
    fx.fake.folders = { MakeFolder("INBOX", "inbox"), MakeFolder("Work", ""),
                        MakeFolder("work", ""), MakeFolder("Old", "") };
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    REQUIRE(engine.SyncFolders("erika", "imaps://x/", opts).ok);

    auto store = [&](const std::string& folder, int64_t uid) {
        MessageEnvelope m; m.accountId = "erika"; m.folder = folder; m.uid = uid;
        m.fromAddr = "a@x.com"; m.date = 1000 + uid;
        REQUIRE(fx.store.UpsertMessage(m).success);
        const fs::path p = UltraCanvas::PathFromUtf8(engine.BodyPath("erika", folder, uid));
        fs::create_directories(p.parent_path());
        std::ofstream(p) << "raw";
        return p;
    };
    const fs::path work1 = store("Work", 1);
    const fs::path twin = store("work", 1);
    REQUIRE(!SameDirectoryNoCase(work1.parent_path(), twin.parent_path()));
    const fs::path old1 = store("Old", 1);
    const fs::path oldStray = old1.parent_path() / "7.eml";
    std::ofstream(oldStray) << "raw";

    fx.fake.folders = { MakeFolder("INBOX", "inbox"), MakeFolder("work", "") };
    REQUIRE(engine.SyncFolders("erika", "imaps://x/", opts).ok);

    REQUIRE(!fs::exists(work1));               // Work's body went
    REQUIRE(fs::exists(twin));                 // work's stayed
    REQUIRE(!fs::exists(old1.parent_path()));  // no twin: the whole directory went
}

TEST(sync_messages_computes_needs_answer) {
    Fixture fx("msgs");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);

    SyncOutcome r = engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.messages, 3);

    std::vector<MessageEnvelope> msgs;
    fx.store.ListMessages("erika", "INBOX", 0, msgs);
    REQUIRE_EQ(msgs.size(), (size_t)3);
    // From "Boss <boss@acme.com>" is parsed into name + address.
    bool found = false;
    for (auto& m : msgs) if (m.uid == 1) {
        found = true;
        REQUIRE_EQ(m.fromAddr, std::string("boss@acme.com"));
        REQUIRE_EQ(m.fromName, std::string("Boss"));
    }
    REQUIRE(found);

    // uid 1: to owner, unanswered -> needs answer; uid 2: answered; uid 3: not to owner.
    REQUIRE_EQ(NeedsFor(fx.store), 1);
    // unread inbox unseen: uid1 (unseen) + uid2 (unseen) = 2; uid3 is Seen.
    REQUIRE_EQ(UnreadFor(fx.store), 2);
}

TEST(sync_parses_rfc2822_and_iso8601_envelope_dates) {
    // IMAP delivers an RFC 2822 Date header in the envelope's date field; JMAP
    // delivers an ISO 8601 UTCDate (receivedAt) in the same field. Both must
    // reach the store as the same epoch — otherwise a JMAP account's list shows
    // blank dates (the date is stored as 0).
    Fixture fx("dates");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);

    auto env = [](uint32_t uid, const std::string& date) {
        UltraNetMailEnvelope e;
        e.uid = uid; e.from = "a@x.com"; e.to = {"erika@example.com"};
        e.subject = "d"; e.messageId = "<" + std::to_string(uid) + "@x>";
        e.date = date;
        return e;
    };
    // The same instant, three ways: RFC 2822, ISO 8601 UTC, ISO 8601 +01:00.
    fx.fake.envelopes["INBOX"] = {
        env(10, "Fri, 17 Jul 2026 09:00:00 +0000"),
        env(11, "2026-07-17T09:00:00Z"),
        env(12, "2026-07-17T10:00:00+01:00"),
    };

    REQUIRE(engine.SyncMessages("erika", "INBOX", "imaps://x/", opts,
                                /*fetchBodies=*/false).ok);

    std::vector<MessageEnvelope> msgs;
    fx.store.ListMessages("erika", "INBOX", 0, msgs);
    int64_t dRfc = 0, dIso = 0, dOff = 0;
    for (const auto& m : msgs) {
        if (m.uid == 10) dRfc = m.date;
        if (m.uid == 11) dIso = m.date;
        if (m.uid == 12) dOff = m.date;
    }
    REQUIRE(dRfc > 0);          // RFC 2822 still parses (regression guard)
    REQUIRE(dIso > 0);          // ISO 8601 now parses — the JMAP fix
    REQUIRE_EQ(dIso, dRfc);     // same instant, UTC
    REQUIRE_EQ(dOff, dRfc);     // 10:00 +01:00 is 09:00 UTC — the same instant
}

TEST(sync_messages_streams_each_header) {
    Fixture fx("stream");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);

    // onMessageStored fires once per header as it lands, so the UI can fill the
    // list incrementally instead of waiting for the whole mailbox.
    std::vector<MessageEnvelope> streamed;
    SyncOutcome r = engine.SyncMessages(
        "erika", "INBOX", "imaps://x/", opts, /*fetchBodies=*/false,
        [&](const MessageEnvelope& m) { streamed.push_back(m); });
    REQUIRE(r.ok);

    // One callback per envelope, and the count matches what was stored.
    REQUIRE_EQ(streamed.size(), (size_t)3);
    REQUIRE_EQ(r.stats.messages, 3);

    // The streamed value is the decoded envelope (name/address parsed), delivered
    // in the plug-in's order (uids 1, 2, 3 here) — not a bare uid.
    REQUIRE(streamed[0].uid == 1 && streamed[1].uid == 2 && streamed[2].uid == 3);
    REQUIRE_EQ(streamed[0].fromAddr, std::string("boss@acme.com"));
    REQUIRE_EQ(streamed[0].fromName, std::string("Boss"));

    // Each message was already persisted by the time its callback ran.
    std::vector<MessageEnvelope> msgs;
    fx.store.ListMessages("erika", "INBOX", 0, msgs);
    REQUIRE_EQ(msgs.size(), (size_t)3);
}

TEST(sync_messages_is_incremental) {
    Fixture fx("incr");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);

    // A new message arrives.
    fx.fake.envelopes["INBOX"].push_back(
        Env(4, "New <new@x.com>", {"erika@example.com"}, "Question", UltraNetMailFlags::NoFlags));

    SyncOutcome r = engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.messages, 1);   // only the new one (sinceUid was 3)

    std::vector<MessageEnvelope> msgs;
    fx.store.ListMessages("erika", "INBOX", 0, msgs);
    REQUIRE_EQ(msgs.size(), (size_t)4);
}

TEST(cached_body_path_keeps_a_non_ascii_folder_name) {
    // IMAP folder names are often outside the ANSI code page ("Entw\xc3\xbcrfe",
    // "\xd0\x9a\xd0\xbe\xd1\x80\xd0\xb7\xd0\xb8\xd0\xbd\xd0\xb0"). Joined onto the path as a
    // bare std::string, Windows converted them in that code page and the body
    // was cached under a mangled folder - one EmailCleaner, reading the same
    // cache as UTF-8, never found. Every part must go through PathFromUtf8.
    for (const std::string folder : { std::string("Entw\xc3\xbcrfe"),
                                      std::string("\xd0\x9a\xd0\xbe\xd1\x80\xd0\xb7\xd0\xb8\xd0\xbd\xd0\xb0") }) {
        const std::string expected = UltraCanvas::PathToUtf8(
            UltraCanvas::PathFromUtf8("cache") / UltraCanvas::PathFromUtf8("erika-\xc3\xb6") /
            UltraCanvas::PathFromUtf8(folder) / "7.eml");
        REQUIRE_EQ(CachedBodyPath("cache", "erika-\xc3\xb6", folder, 7), expected);
    }
}

TEST(fetch_bodies_writes_parseable_eml) {
    Fixture fx("bodies");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);

    SyncOutcome r = engine.SyncMessages("erika", "INBOX", "imaps://x/", opts, /*fetchBodies=*/true);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.bodies, 3);

    // The engine must fetch all bodies through the ONE batched entry point (which
    // the IMAP plug-in serves over a single reused connection), not reconnect per
    // message. One call, carrying every UID.
    REQUIRE_EQ(fx.fake.fetchBodiesCalls, 1);
    REQUIRE_EQ(fx.fake.lastBodyUids.size(), static_cast<std::size_t>(3));

    const std::string path = engine.BodyPath("erika", "INBOX", 1);
    REQUIRE(fs::exists(UltraCanvas::PathFromUtf8(path)));
    std::ifstream is(UltraCanvas::PathFromUtf8(path), std::ios::binary);
    std::string raw((std::istreambuf_iterator<char>(is)), std::istreambuf_iterator<char>());
    ParsedMessage pm = MimeCodec::Parse(raw);
    REQUIRE_EQ(pm.subject, std::string("Please reply"));
    REQUIRE(pm.body.find("Can you reply soon?") != std::string::npos);
}

TEST(a_downloaded_body_is_scanned_once_and_its_verdict_stored) {
    Fixture fx("scan");
    // A phishing body under UID 1: the link says paypal.com and goes to a
    // numeric address. The scan runs where the body is cached, so the message
    // list can colour its badge without ever re-reading the .eml.
    fx.fake.bodies["INBOX/1"] = BuildRaw(
        "Boss <boss@acme.com>", "Please reply",
        "<html><body><a href=\"http://198.51.100.7/login\">www.paypal.com</a>"
        "</body></html>");

    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    REQUIRE(engine.SyncMessages("erika", "INBOX", "imaps://x/", opts,
                                /*fetchBodies=*/true).ok);

    MessageSecurity sec;
    REQUIRE(fx.store.GetSecurity("erika", "INBOX", 1, sec).success);
    REQUIRE(sec.Scanned());
    REQUIRE(sec.level == ThreatLevel::Scam);
    REQUIRE(sec.reason.find("198.51.100.7") != std::string::npos);

    // An ordinary message in the same batch is scanned too, and comes out clean
    // but for its "Re:" to nothing - which only counts from a stranger: the
    // badge spares Ann once she is in the address book (FindingOnlyFromStrangers).
    MessageSecurity ordinary;
    REQUIRE(fx.store.GetSecurity("erika", "INBOX", 2, ordinary).success);
    REQUIRE(ordinary.Scanned());
    REQUIRE(ordinary.findings == "unsolicited-reply");
    MessageSecurity plain;
    REQUIRE(fx.store.GetSecurity("erika", "INBOX", 3, plain).success);
    REQUIRE(plain.Scanned());
    REQUIRE(plain.level == ThreatLevel::Clean);
}

TEST(set_flag_updates_server_and_local) {
    Fixture fx("flags");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);
    REQUIRE_EQ(NeedsFor(fx.store), 1);        // uid 1 pending

    // Answering uid 1 clears its needs-answer, both server-side and locally.
    SyncOutcome r = engine.SetFlag("erika", "INBOX", 1, Flag_Answered, true, "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE_EQ(fx.fake.flagCalls.size(), (size_t)1);
    REQUIRE(fx.fake.flagCalls[0].uid == 1u);
    REQUIRE(fx.fake.flagCalls[0].set == true);
    REQUIRE(UltraNetHasFlag(fx.fake.flagCalls[0].flags, UltraNetMailFlags::Answered));

    REQUIRE_EQ(NeedsFor(fx.store), 0);
}

// Reading a message's stored flags by uid (0 when the row is gone).
static uint32_t FlagsFor(LocalStore& s, int64_t uid) {
    std::vector<MessageEnvelope> msgs;
    s.ListMessages("erika", "INBOX", 0, msgs);
    for (const auto& m : msgs) if (m.uid == uid) return m.flags;
    return 0;
}
static bool HasUid(LocalStore& s, int64_t uid) {
    std::vector<MessageEnvelope> msgs;
    s.ListMessages("erika", "INBOX", 0, msgs);
    for (const auto& m : msgs) if (m.uid == uid) return true;
    return false;
}

TEST(reconcile_flags_updates_read_state_and_expunges) {
    Fixture fx("reconcile");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);
    // Seeded: uid1 unread, uid2 answered, uid3 seen — all three present.
    REQUIRE(!(FlagsFor(fx.store, 1) & Flag_Seen));
    REQUIRE(HasUid(fx.store, 3));
    REQUIRE_EQ(UnreadFor(fx.store), 2);       // uid1 + uid2 unseen

    // Another client read uid1 and deleted uid3; uid2 is unchanged.
    fx.fake.serverFlags["INBOX"] = {
        { 1u, UltraNetMailFlags::Seen },
        { 2u, UltraNetMailFlags::Answered },
    };
    SyncOutcome r = engine.ReconcileFlags("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.reconciled, 1);        // uid1 flipped to Seen
    REQUIRE_EQ(r.stats.expunged, 1);          // uid3 removed
    REQUIRE(FlagsFor(fx.store, 1) & Flag_Seen);
    REQUIRE(!HasUid(fx.store, 3));
    // uid1 is now read and uid3 is gone; uid2 (answered but never seen) is the
    // one message still unread.
    REQUIRE_EQ(UnreadFor(fx.store), 1);
}

TEST(reconcile_flags_never_expunges_when_the_server_fetch_fails) {
    Fixture fx("reconcile-fail");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);

    // A failed flag fetch must be a no-op, not "the folder is empty" — otherwise
    // a transient network error would delete every locally-held message.
    fx.fake.fetchAllFlagsFails = true;
    SyncOutcome r = engine.ReconcileFlags("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(r.ok);                            // non-fatal
    REQUIRE_EQ(r.stats.expunged, 0);
    REQUIRE(HasUid(fx.store, 1));
    REQUIRE(HasUid(fx.store, 2));
    REQUIRE(HasUid(fx.store, 3));
}

TEST(reconcile_flags_never_expunges_on_empty_enumeration) {
    Fixture fx("reconcile-empty");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);

    // The regression that wiped the cache: a SUCCESSFUL fetch that reports no
    // UIDs (an empty/uncaptured server response) must not be read as "the folder
    // is empty" while we still hold messages — it must delete nothing.
    fx.fake.serverFlags["INBOX"] = {};        // success, but enumerates nothing
    SyncOutcome r = engine.ReconcileFlags("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.expunged, 0);
    REQUIRE(HasUid(fx.store, 1));
    REQUIRE(HasUid(fx.store, 2));
    REQUIRE(HasUid(fx.store, 3));
}

TEST(sync_messages_resets_the_folder_when_uidvalidity_changes) {
    Fixture fx("uidvalidity");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);

    // First sync under UIDVALIDITY 100: the seeded uid1/2/3 land and the folder
    // records validity 100.
    fx.fake.uidValidity = 100;
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(HasUid(fx.store, 1));
    REQUIRE(HasUid(fx.store, 3));

    // The server renumbers the mailbox (new UIDVALIDITY) and the same messages
    // come back under fresh, LOWER uids — an incremental fetch keyed on the old
    // max uid would miss them. The engine must drop the stale cache and refetch.
    fx.fake.uidValidity = 200;
    fx.fake.envelopes["INBOX"] = {
        Env(10, "Boss <boss@acme.com>", {"erika@example.com"}, "Please reply", UltraNetMailFlags::NoFlags),
        Env(11, "Ann <ann@x.com>",      {"erika@example.com"}, "Re: thanks",   UltraNetMailFlags::Seen),
    };
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(!HasUid(fx.store, 1));            // stale uids discarded
    REQUIRE(!HasUid(fx.store, 3));
    REQUIRE(HasUid(fx.store, 10));            // refetched from UID 0
    REQUIRE(HasUid(fx.store, 11));
}

// ---- The body cache follows the index ---------------------------------------

namespace {
bool BodyCached(const SyncEngine& engine, int64_t uid, const std::string& folder = "INBOX") {
    return fs::exists(engine.BodyPath("erika", folder, uid));
}
} // namespace

TEST(reconcile_flags_deletes_the_bodies_of_expunged_mail) {
    Fixture fx("reconcile-bodies");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts, /*fetchBodies=*/true);
    REQUIRE(BodyCached(engine, 1));
    REQUIRE(BodyCached(engine, 2));
    REQUIRE(BodyCached(engine, 3));

    // An earlier version dropped uid2's row when the server expunged it but
    // left the body behind; and a sync running alongside has just written a
    // newer message's body (uid 9, not in the index snapshot yet).
    REQUIRE(fx.store.RemoveMessage("erika", "INBOX", 2).success);
    REQUIRE(!engine.WriteBody("erika", "INBOX", 9, fx.fake.bodies["INBOX/1"]).empty());

    // The server now lists uid1 only: uid3 was deleted elsewhere.
    fx.fake.serverFlags["INBOX"] = { { 1u, UltraNetMailFlags::Seen } };
    SyncOutcome r = engine.ReconcileFlags("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.expunged, 1);         // uid3's row
    REQUIRE_EQ(r.stats.bodiesRemoved, 2);    // uid3's body + uid2's leftover
    REQUIRE(BodyCached(engine, 1));
    REQUIRE(!BodyCached(engine, 2));
    REQUIRE(!BodyCached(engine, 3));
    REQUIRE(BodyCached(engine, 9));          // newer than the snapshot: untouched
}

TEST(reconcile_flags_keeps_every_body_when_the_folder_was_not_enumerated) {
    Fixture fx("reconcile-bodies-fail");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts, /*fetchBodies=*/true);

    fx.fake.serverFlags["INBOX"] = {};       // success, but enumerates nothing
    SyncOutcome r = engine.ReconcileFlags("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.bodiesRemoved, 0);
    REQUIRE(BodyCached(engine, 1));
    REQUIRE(BodyCached(engine, 2));
    REQUIRE(BodyCached(engine, 3));
}

TEST(move_message_deletes_the_source_body) {
    Fixture fx("move-body");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts, /*fetchBodies=*/true);
    REQUIRE(BodyCached(engine, 2));

    REQUIRE(engine.MoveMessage("erika", "INBOX", 2, "Trash", "imaps://x/", opts).ok);
    REQUIRE(!HasUid(fx.store, 2));
    REQUIRE(!BodyCached(engine, 2));
    REQUIRE(BodyCached(engine, 1));
}

TEST(forget_message_drops_the_row_and_the_body) {
    Fixture fx("forget");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts, /*fetchBodies=*/true);

    REQUIRE(engine.ForgetMessage("erika", "INBOX", 3).success);
    REQUIRE(!HasUid(fx.store, 3));
    REQUIRE(!BodyCached(engine, 3));
    // A message whose body was never downloaded is forgotten just the same.
    REQUIRE(fx.store.RemoveMessage("erika", "INBOX", 1).success);
    REQUIRE(engine.ForgetMessage("erika", "INBOX", 1).success);
}

TEST(a_uidvalidity_reset_deletes_the_folders_old_bodies) {
    Fixture fx("uidvalidity-bodies");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    fx.fake.uidValidity = 100;
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts, /*fetchBodies=*/true);
    REQUIRE(BodyCached(engine, 1));
    REQUIRE(BodyCached(engine, 3));

    fx.fake.uidValidity = 200;
    fx.fake.envelopes["INBOX"] = {
        Env(10, "Boss <boss@acme.com>", {"erika@example.com"}, "Please reply", UltraNetMailFlags::NoFlags),
    };
    fx.fake.bodies["INBOX/10"] = fx.fake.bodies["INBOX/1"];
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts, /*fetchBodies=*/true);
    REQUIRE(!BodyCached(engine, 1));         // the old numbering's files are gone
    REQUIRE(!BodyCached(engine, 3));
    REQUIRE(BodyCached(engine, 10));         // the new one is cached
}

// ---- Mail an incremental fetch cannot reach --------------------------------
// "UID > the highest held" never looks below the highest UID again. These
// cover the ways mail ended up there and stayed out of the list for good.

namespace {
std::string SubjectOf(LocalStore& s, int64_t uid) {
    std::vector<MessageEnvelope> msgs;
    s.ListMessages("erika", "INBOX", 0, msgs);
    for (const auto& m : msgs) if (m.uid == uid) return m.subject;
    return "<none>";
}
// The server lists exactly the fake's INBOX envelopes, with their flags.
void ServerListsInbox(FakeMailbox& fake) {
    fake.serverFlags["INBOX"].clear();
    for (const auto& e : fake.envelopes["INBOX"])
        fake.serverFlags["INBOX"].push_back({e.uid, e.flags});
}
} // namespace

TEST(refresh_folder_fetches_mail_an_earlier_sync_skipped) {
    Fixture fx("refresh-missed");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);
    // An interrupted sync stored uid 3 (newest first) but never uid 2: the
    // highest UID is 3, so every later incremental fetch starts above it.
    REQUIRE(fx.store.RemoveMessage("erika", "INBOX", 2).success);
    REQUIRE(!HasUid(fx.store, 2));
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(!HasUid(fx.store, 2));            // the incremental fetch cannot reach it

    ServerListsInbox(fx.fake);
    SyncOutcome r = engine.RefreshFolder("erika", "INBOX", "imaps://x/", opts,
                                         /*fetchBodies=*/true);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.repaired, 1);
    REQUIRE(HasUid(fx.store, 2));
    REQUIRE_EQ(SubjectOf(fx.store, 2), std::string("Re: thanks"));
    REQUIRE(fs::exists(engine.BodyPath("erika", "INBOX", 2)));   // and its body

    // Nothing is missing now: a second refresh repairs nothing.
    r = engine.RefreshFolder("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.repaired, 0);
}

TEST(refresh_folder_fetches_rows_stored_blank_again) {
    Fixture fx("refresh-blank");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);
    // How an earlier version stored uid 2 when its header could not be read.
    MessageEnvelope blank;
    blank.accountId = "erika"; blank.folder = "INBOX"; blank.uid = 2;
    REQUIRE(fx.store.UpsertMessage(blank).success);
    std::vector<int64_t> blanks;
    REQUIRE(fx.store.ListBlankUids("erika", "INBOX", blanks).success);
    REQUIRE_EQ(blanks.size(), (size_t)1);
    REQUIRE_EQ(blanks[0], (int64_t)2);

    ServerListsInbox(fx.fake);
    SyncOutcome r = engine.RefreshFolder("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE_EQ(SubjectOf(fx.store, 2), std::string("Re: thanks"));
    REQUIRE(fx.store.ListBlankUids("erika", "INBOX", blanks).success);
    REQUIRE(blanks.empty());
}

TEST(sync_messages_drops_a_cache_ahead_of_the_servers_uidnext) {
    Fixture fx("uidnext");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    // UIDVALIDITY never known (an older server, or one read wrongly): the
    // renumber check alone cannot tell the cache is stale.
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(HasUid(fx.store, 3));

    // The mailbox now numbers its mail 1 and 2, and will hand out 3 next.
    // Holding UID 3 already, the incremental fetch would ask for "4:*" and
    // never see the new mail - nor would the stale subject of uid 1 change.
    fx.fake.uidValidity = 7;
    fx.fake.uidNext = 3;
    fx.fake.envelopes["INBOX"] = {
        Env(1, "Reddit <noreply@redditmail.com>", {"erika@example.com"}, "gpt6.1 sol",
            UltraNetMailFlags::NoFlags),
        Env(2, "Hetzner <noreply@hetzner.com>",   {"erika@example.com"}, "Verification code",
            UltraNetMailFlags::NoFlags),
    };
    SyncOutcome r = engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE(r.stats.cacheReset);
    REQUIRE_EQ(r.stats.serverMessages, 2);
    REQUIRE(!HasUid(fx.store, 3));
    REQUIRE_EQ(SubjectOf(fx.store, 1), std::string("gpt6.1 sol"));
    REQUIRE_EQ(SubjectOf(fx.store, 2), std::string("Verification code"));

    // Consistent now: the next sync keeps the cache.
    fx.fake.uidNext = 3;
    r = engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);
    REQUIRE(!r.stats.cacheReset);
    REQUIRE(HasUid(fx.store, 1));
}

TEST(sync_messages_ignores_the_servers_echo_of_the_highest_uid) {
    Fixture fx("echo");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts, /*fetchBodies=*/true);
    const int bodiesBefore = fx.fake.fetchBodiesCalls;

    // No new mail; the server still answers "UID 4:*" with uid 3.
    fx.fake.echoHighest = true;
    SyncOutcome r = engine.SyncMessages("erika", "INBOX", "imaps://x/", opts,
                                        /*fetchBodies=*/true);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.messages, 0);          // not stored again
    REQUIRE_EQ(fx.fake.fetchBodiesCalls, bodiesBefore);   // nor its body downloaded again
}

TEST(sync_now_follows_mail_deleted_and_read_elsewhere) {
    Fixture fx("syncnow-reconcile");
    SyncService svc(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    REQUIRE(svc.SyncNow("erika", "imaps://x/", opts).ok);
    REQUIRE(HasUid(fx.store, 3));
    REQUIRE(!(FlagsFor(fx.store, 1) & Flag_Seen));

    // On another computer: uid 1 read, uid 3 moved to a folder.
    fx.fake.serverFlags["INBOX"] = {
        { 1u, UltraNetMailFlags::Seen },
        { 2u, UltraNetMailFlags::Answered },
    };
    SyncOutcome r = svc.SyncNow("erika", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.expunged, 1);
    REQUIRE(!HasUid(fx.store, 3));
    REQUIRE(FlagsFor(fx.store, 1) & Flag_Seen);
}

TEST(fetch_envelopes_by_uid_default_serves_only_the_uids_asked_for) {
    FakeMailbox fake;
    fake.envelopes["INBOX"] = {
        Env(5, "a <a@x.com>", {"erika@example.com"}, "five",  UltraNetMailFlags::NoFlags),
        Env(7, "b <b@x.com>", {"erika@example.com"}, "seven", UltraNetMailFlags::NoFlags),
        Env(9, "c <c@x.com>", {"erika@example.com"}, "nine",  UltraNetMailFlags::NoFlags),
    };
    std::vector<uint32_t> got;
    UltraNetMailOptions opts;
    REQUIRE(fake.FetchEnvelopesByUid("imaps://x/", "INBOX", {9, 5, 6},
            [&got](const UltraNetMailEnvelope& e) { got.push_back(e.uid); }, opts).success);
    REQUIRE_EQ(got.size(), (size_t)2);         // 6 is not on the server
    REQUIRE(std::find(got.begin(), got.end(), 5u) != got.end());
    REQUIRE(std::find(got.begin(), got.end(), 9u) != got.end());
}

TEST(refresh_folder_downloads_a_body_an_earlier_download_missed) {
    Fixture fx("refresh-body");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncFolders("erika", "imaps://x/", opts);
    // uid 2's body fails to download the first time.
    const std::string body2 = fx.fake.bodies["INBOX/2"];
    fx.fake.bodies.erase("INBOX/2");
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts, /*fetchBodies=*/true);
    REQUIRE(!fs::exists(engine.BodyPath("erika", "INBOX", 2)));
    REQUIRE(fs::exists(engine.BodyPath("erika", "INBOX", 1)));

    // The next sync gets it; the bodies it already has are not asked for.
    fx.fake.bodies["INBOX/2"] = body2;
    ServerListsInbox(fx.fake);
    SyncOutcome r = engine.RefreshFolder("erika", "INBOX", "imaps://x/", opts,
                                         /*fetchBodies=*/true);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.bodies, 1);
    REQUIRE(fs::exists(engine.BodyPath("erika", "INBOX", 2)));
    REQUIRE_EQ(fx.fake.lastBodyUids.size(), (size_t)1);
    REQUIRE_EQ(fx.fake.lastBodyUids[0], 2u);
}

// ---- The first download of a large folder ------------------------------------

namespace {
// `count` messages in the fake's INBOX, uid 1 the oldest, each with a body.
void ServeLargeInbox(FakeMailbox& fake, int count) {
    fake.envelopes["INBOX"].clear();
    fake.bodies.clear();
    for (int uid = 1; uid <= count; ++uid) {
        UltraNetMailEnvelope e = Env(static_cast<uint32_t>(uid), "Ann <ann@x.com>", {"erika@example.com"},
                                     "Message " + std::to_string(uid), UltraNetMailFlags::NoFlags);
        char date[64];
        std::snprintf(date, sizeof(date), "2026-01-%02dT%02d:%02d:00Z", 1 + uid / 1440, (uid / 60) % 24, uid % 60);
        e.date = date;
        fake.envelopes["INBOX"].push_back(e);
        fake.bodies["INBOX/" + std::to_string(uid)] =
            BuildRaw("Ann <ann@x.com>", "Message " + std::to_string(uid), "text " + std::to_string(uid));
    }
    ServerListsInbox(fake);
}
int BodiesHeld(SyncEngine& engine, int count) {
    int held = 0;
    for (int uid = 1; uid <= count; ++uid)
        if (fs::exists(UltraCanvas::PathFromUtf8(engine.BodyPath("erika", "INBOX", uid)))) ++held;
    return held;
}
} // namespace

TEST(a_first_sync_brings_every_header_but_only_the_newest_bodies) {
    Fixture fx("first-sync");
    const int count = 350;
    ServeLargeInbox(fx.fake, count);
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    SyncService svc(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    int headers = 0, headersWhenFoldersCame = -1, folderNews = 0;
    const SyncOutcome r = svc.SyncNow("erika", "imaps://x/", opts,
        [&](const MessageEnvelope&) { ++headers; },
        [&]() { ++folderNews; headersWhenFoldersCame = headers; });
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.messages, count);
    REQUIRE_EQ(headers, count);
    // The folder list is told before the first header, and once.
    REQUIRE_EQ(folderNews, 1);
    REQUIRE_EQ(headersWhenFoldersCame, 0);
    // The newest bodies came with the check, the others are counted.
    REQUIRE_EQ(r.stats.bodies, SyncEngine::kBodiesWithCheck);
    REQUIRE_EQ(r.stats.bodiesLeft, count - SyncEngine::kBodiesWithCheck);
    REQUIRE_EQ(BodiesHeld(engine, count), SyncEngine::kBodiesWithCheck);
    REQUIRE(fs::exists(UltraCanvas::PathFromUtf8(engine.BodyPath("erika", "INBOX", count))));
    REQUIRE(fs::exists(UltraCanvas::PathFromUtf8(engine.BodyPath("erika", "INBOX", count - 99))));
    REQUIRE(!fs::exists(UltraCanvas::PathFromUtf8(engine.BodyPath("erika", "INBOX", count - 100))));

    // A second check: the folders are known, nothing is left over anew.
    const SyncOutcome again = svc.SyncNow("erika", "imaps://x/", opts, {}, [&]() { ++folderNews; });
    REQUIRE(again.ok);
    REQUIRE_EQ(folderNews, 1);
    REQUIRE_EQ(again.stats.messages, 0);
    REQUIRE_EQ(again.stats.bodiesLeft, 0);
}

TEST(download_history_brings_the_other_bodies_newest_first) {
    Fixture fx("history");
    const int count = 800;
    ServeLargeInbox(fx.fake, count);
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    REQUIRE(engine.RefreshFolder("erika", "INBOX", "imaps://x/", opts, /*fetchBodies=*/true).ok);
    REQUIRE_EQ(engine.UidsWithoutBody("erika", "INBOX").size(), (size_t)700);
    REQUIRE_EQ(engine.UidsWithoutBody("erika", "INBOX").front(), (int64_t)700);

    // Uid 100 is opened by the reader meanwhile: not asked for a second time.
    std::vector<int64_t> order;
    std::vector<int> left;
    fx.fake.fetchBodiesCalls = 0;
    const SyncOutcome r = engine.DownloadHistory("erika", "INBOX", "imaps://x/", opts,
        [&](const std::vector<int64_t>& uids, int more) {
            if (left.empty()) REQUIRE(!engine.FetchBody("erika", "INBOX", 100, "imaps://x/", opts).empty());
            order.insert(order.end(), uids.begin(), uids.end());
            left.push_back(more);
        });
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.bodies, 699);
    REQUIRE_EQ(order.size(), (size_t)699);
    REQUIRE_EQ(order.front(), (int64_t)700);
    REQUIRE_EQ(order.back(), (int64_t)1);
    REQUIRE(std::is_sorted(order.rbegin(), order.rend()));
    REQUIRE(std::find(order.begin(), order.end(), (int64_t)100) == order.end());
    REQUIRE_EQ(left.front(), 650);
    REQUIRE_EQ(left.size(), (size_t)14);
    REQUIRE_EQ(left.back(), 0);
    REQUIRE_EQ(BodiesHeld(engine, count), count);
    // Everything is here: nothing is asked for.
    fx.fake.fetchBodiesCalls = 0;
    REQUIRE(engine.DownloadHistory("erika", "INBOX", "imaps://x/", opts).ok);
    REQUIRE_EQ(fx.fake.fetchBodiesCalls, 0);
}

TEST(half_written_bodies_are_cleared_away) {
    Fixture fx("halves");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts, /*fetchBodies=*/true);
    const fs::path dir = UltraCanvas::PathFromUtf8(engine.BodyPath("erika", "INBOX", 1)).parent_path();
    // One left behind by a run that was cut off, one being written now.
    std::ofstream(dir / "9.eml.3.part") << "half";
    std::ofstream(dir / "8.eml.4.part") << "half";
    fs::last_write_time(dir / "9.eml.3.part", fs::file_time_type::clock::now() - std::chrono::hours(48));
    REQUIRE_EQ(engine.PruneBodies("erika", "INBOX", {1, 2, 3}, 3), 0);
    REQUIRE(!fs::exists(dir / "9.eml.3.part"));
    REQUIRE(fs::exists(dir / "8.eml.4.part"));
    REQUIRE(fs::exists(dir / "1.eml"));
}

TEST(download_history_stops_and_goes_on_later) {
    Fixture fx("history-stop");
    const int count = 800;
    ServeLargeInbox(fx.fake, count);
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    REQUIRE(engine.RefreshFolder("erika", "INBOX", "imaps://x/", opts, /*fetchBodies=*/true).ok);

    // Stopped in the middle of a request: nothing more is stored, nor told.
    int asked = 0, portions = 0;
    REQUIRE(engine.DownloadHistory("erika", "INBOX", "imaps://x/", opts,
                                   [&](const std::vector<int64_t>&, int) { ++portions; },
                                   [&]() { return ++asked > 31; }).ok);
    REQUIRE_EQ(portions, 0);
    REQUIRE_EQ(BodiesHeld(engine, count), SyncEngine::kBodiesWithCheck + 30);

    // The server stops answering: two empty requests end it as a failure.
    std::map<std::string, std::string> bodies;
    bodies.swap(fx.fake.bodies);
    fx.fake.fetchBodiesCalls = 0;
    REQUIRE(!engine.DownloadHistory("erika", "INBOX", "imaps://x/", opts).ok);
    REQUIRE_EQ(fx.fake.fetchBodiesCalls, 2);

    // One request of mail gone from the server does not end it.
    bodies.swap(fx.fake.bodies);
    for (int uid = 371; uid <= 670; ++uid) fx.fake.bodies.erase("INBOX/" + std::to_string(uid));
    REQUIRE(engine.DownloadHistory("erika", "INBOX", "imaps://x/", opts).ok);
    REQUIRE_EQ(BodiesHeld(engine, count), count - 300);
}

// ---- The folder list follows the server -------------------------------------

namespace {
bool HasFolder(LocalStore& s, const std::string& name) {
    std::vector<Folder> folders;
    s.ListFolders("erika", folders);
    for (const auto& f : folders) if (f.name == name) return true;
    return false;
}
size_t CountIn(LocalStore& s, const std::string& folder) {
    std::vector<MessageEnvelope> msgs;
    s.ListMessages("erika", folder, 0, msgs);
    return msgs.size();
}
} // namespace

TEST(sync_folders_drops_folders_the_server_no_longer_lists) {
    Fixture fx("folders-gone");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    fx.fake.folders.push_back(MakeFolder("Projects", ""));
    fx.fake.envelopes["Projects"] = {
        Env(1, "Ann <ann@x.com>", {"erika@example.com"}, "Plan", UltraNetMailFlags::Seen) };
    fx.fake.bodies["Projects/1"] = BuildRaw("Ann <ann@x.com>", "Plan", "the plan");
    REQUIRE(engine.SyncFolders("erika", "imaps://x/", opts).ok);
    engine.SyncMessages("erika", "Projects", "imaps://x/", opts, /*fetchBodies=*/true);
    REQUIRE_EQ(CountIn(fx.store, "Projects"), (size_t)1);
    REQUIRE(fs::exists(engine.BodyPath("erika", "Projects", 1)));

    // A list that fails, or one that names nothing, removes nothing.
    fx.fake.listFoldersFails = true;
    REQUIRE(!engine.SyncFolders("erika", "imaps://x/", opts).ok);
    REQUIRE(HasFolder(fx.store, "Projects"));
    fx.fake.listFoldersFails = false;
    fx.fake.folders.clear();
    REQUIRE(engine.SyncFolders("erika", "imaps://x/", opts).ok);
    REQUIRE(HasFolder(fx.store, "Projects"));

    // Renamed on the server: the old name goes with its mail and bodies.
    fx.fake.folders = { MakeFolder("INBOX", "inbox"), MakeFolder("Sent", "sent"),
                        MakeFolder("Projects 2026", "") };
    SyncOutcome r = engine.SyncFolders("erika", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.foldersRemoved, 1);
    REQUIRE(!HasFolder(fx.store, "Projects"));
    REQUIRE(HasFolder(fx.store, "Projects 2026"));
    REQUIRE_EQ(CountIn(fx.store, "Projects"), (size_t)0);
    REQUIRE(!fs::exists(engine.BodyPath("erika", "Projects", 1)));

    // The inbox stays, and its mail with it, whatever a list says.
    engine.SyncMessages("erika", "INBOX", "imaps://x/", opts);
    REQUIRE_EQ(CountIn(fx.store, "INBOX"), (size_t)3);
    fx.fake.folders = { MakeFolder("Sent", "sent") };
    REQUIRE(engine.SyncFolders("erika", "imaps://x/", opts).ok);
    REQUIRE(HasFolder(fx.store, "INBOX"));
    REQUIRE_EQ(CountIn(fx.store, "INBOX"), (size_t)3);
}

TEST(sync_folders_keeps_the_separator_and_the_numbering) {
    Fixture fx("folders-delim");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    UltraNetMailFolder drafts = MakeFolder("INBOX.Drafts", "drafts");
    drafts.delimiter = ".";
    fx.fake.folders.push_back(drafts);
    REQUIRE(engine.SyncFolders("erika", "imaps://x/", opts).ok);
    std::vector<Folder> folders;
    fx.store.ListFolders("erika", folders);
    for (const auto& f : folders)
        if (f.name == "INBOX.Drafts") REQUIRE_EQ(f.delimiter, std::string("."));

    // The folder list used to write UIDVALIDITY 0 over the stored one before
    // every inbox sync, so a renumbered inbox was never noticed in the
    // account sync (folders, then the inbox).
    fx.fake.uidValidity = 100;
    SyncService svc(fx.store, fx.fake, fx.emlDir);
    REQUIRE(svc.SyncNow("erika", "imaps://x/", opts).ok);
    int64_t stored = 0;
    fx.store.GetFolderUidValidity("erika", "INBOX", stored);
    REQUIRE_EQ(stored, (int64_t)100);
    REQUIRE(engine.SyncFolders("erika", "imaps://x/", opts).ok);
    fx.store.GetFolderUidValidity("erika", "INBOX", stored);
    REQUIRE_EQ(stored, (int64_t)100);

    fx.fake.uidValidity = 200;   // renumbered: the same mail under new UIDs
    fx.fake.envelopes["INBOX"] = {
        Env(10, "Boss <boss@acme.com>", {"erika@example.com"}, "Please reply", UltraNetMailFlags::NoFlags) };
    SyncOutcome r = svc.SyncNow("erika", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE(r.stats.cacheReset);
    REQUIRE(!HasUid(fx.store, 1));
    REQUIRE(HasUid(fx.store, 10));
}

// A folder opened after it was deleted on the server: the failure to open it
// is answered by the folder list, which drops it - not by an error alert.
TEST(folder_still_listed_drops_a_folder_deleted_on_the_server) {
    Fixture fx("folder-gone");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    fx.fake.folders.push_back(MakeFolder("Investor", ""));
    REQUIRE(engine.SyncFolders("erika", "imaps://x/", opts).ok);
    REQUIRE(engine.FolderStillListed("erika", "Investor", "imaps://x/", opts));

    fx.fake.folders.pop_back();                     // deleted on the server
    REQUIRE(!engine.FolderStillListed("erika", "Investor", "imaps://x/", opts));
    REQUIRE(!HasFolder(fx.store, "Investor"));
    // A list that cannot be read says nothing is gone; the inbox never is.
    fx.fake.listFoldersFails = true;
    REQUIRE(engine.FolderStillListed("erika", "Investor", "imaps://x/", opts));
    REQUIRE(engine.FolderStillListed("erika", "INBOX", "imaps://x/", opts));
}

// Add folder: CREATE on the server, then the list read again so the folder
// is in the store (and the tree) at once; a refusal stores nothing.
TEST(create_folder_makes_it_on_the_server_and_lists_it) {
    Fixture fx("folder-create");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    REQUIRE(engine.SyncFolders("erika", "imaps://x/", opts).ok);

    REQUIRE(engine.CreateFolder("erika", "B&APw-cher", "imaps://x/", opts).ok);
    REQUIRE_EQ(fx.fake.created.size(), (size_t)1);
    REQUIRE_EQ(fx.fake.created[0], std::string("B&APw-cher"));
    REQUIRE(HasFolder(fx.store, "B&APw-cher"));

    fx.fake.refuseFolderOps = true;
    SyncOutcome r = engine.CreateFolder("erika", "Other", "imaps://x/", opts);
    REQUIRE(!r.ok);
    REQUIRE(r.message.find("ALREADYEXISTS") != std::string::npos);
    REQUIRE(!HasFolder(fx.store, "Other"));
    REQUIRE(!engine.CreateFolder("erika", "", "imaps://x/", opts).ok);
}

// Delete folder: DELETE on the server, then the folder leaves the store with
// its mail and cached bodies. The inbox is never asked for, and a refusal
// keeps everything.
TEST(delete_folder_drops_it_with_its_mail_and_bodies) {
    Fixture fx("folder-delete");
    SyncEngine engine(fx.store, fx.fake, fx.emlDir);
    UltraNetMailOptions opts;
    fx.fake.folders.push_back(MakeFolder("Projects", ""));
    fx.fake.envelopes["Projects"] = {
        Env(1, "Ann <ann@x.com>", {"erika@example.com"}, "Plan", UltraNetMailFlags::Seen) };
    fx.fake.bodies["Projects/1"] = BuildRaw("Ann <ann@x.com>", "Plan", "the plan");
    REQUIRE(engine.SyncFolders("erika", "imaps://x/", opts).ok);
    engine.SyncMessages("erika", "Projects", "imaps://x/", opts, /*fetchBodies=*/true);
    REQUIRE(fs::exists(engine.BodyPath("erika", "Projects", 1)));

    fx.fake.refuseFolderOps = true;
    REQUIRE(!engine.DeleteFolder("erika", "Projects", "imaps://x/", opts).ok);
    REQUIRE(HasFolder(fx.store, "Projects"));
    REQUIRE_EQ(CountIn(fx.store, "Projects"), (size_t)1);
    fx.fake.refuseFolderOps = false;

    SyncOutcome r = engine.DeleteFolder("erika", "Projects", "imaps://x/", opts);
    REQUIRE(r.ok);
    REQUIRE_EQ(r.stats.foldersRemoved, 1);
    REQUIRE_EQ(fx.fake.deleted.size(), (size_t)1);
    REQUIRE(!HasFolder(fx.store, "Projects"));
    REQUIRE_EQ(CountIn(fx.store, "Projects"), (size_t)0);
    REQUIRE(!fs::exists(engine.BodyPath("erika", "Projects", 1)));

    REQUIRE(!engine.DeleteFolder("erika", "INBOX", "imaps://x/", opts).ok);
    REQUIRE_EQ(fx.fake.deleted.size(), (size_t)1);
    REQUIRE(HasFolder(fx.store, "INBOX"));
}
