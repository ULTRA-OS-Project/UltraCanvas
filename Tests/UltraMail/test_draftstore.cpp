// Tests/UltraMail/test_draftstore.cpp
// Messages kept instead of sent (drafts.db): a draft comes back as it was
// saved - recipients, body, attachments, pictures, the reply it is -, saving
// it again replaces it, an account's drafts are its own, and a kept draft's
// UID in the message list is never one a mail server gives.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

#include "UltraMailDraftStore.h"
#include "UltraMailMimeCodec.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace UltraMail;

namespace {

SavedDraft Sample(const std::string& account = "erika") {
    SavedDraft s;
    s.accountId = account;
    Draft& d = s.draft;
    d.fromName = "Erika Example"; d.fromAddr = "erika@example.com";
    d.to  = { "\"Smith, Anna\" <anna@example.org>", "bob@example.com" };
    d.cc  = { "cc@example.com" };
    d.bcc = { "hidden@example.com" };
    d.subject = "Grüße";
    d.body = "<p>Hello</p>"; d.bodyIsHtml = true; d.textBody = "Hello";
    d.inReplyTo = "<1@example.org>"; d.references = "<0@example.org> <1@example.org>";
    d.secureMethod = "smime"; d.sign = true;
    Attachment a; a.filename = "n.bin"; a.mediaType = "application/octet-stream";
    a.data = { 0, 1, 2, 0, 255 };
    d.attachments.push_back(a);
    Attachment p; p.filename = "p.png"; p.mediaType = "image/png"; p.contentId = "pic@x";
    p.isInline = true; p.data = { 9, 8 };
    d.inlineParts.push_back(p);
    return s;
}

DraftStore Fresh(const std::string& tag) {
    DraftStore s;
    REQUIRE(!s.IsOpen());
    REQUIRE(s.Open("drafts-" + tag, ":memory:").success);
    REQUIRE(s.IsOpen());
    return s;
}

} // namespace

TEST(draftstore_round_trip) {
    DraftStore store = Fresh("roundtrip");
    SavedDraft s = Sample();
    REQUIRE(store.Save(s).success);
    REQUIRE(s.id > 0);
    REQUIRE(s.savedAt > 0);

    SavedDraft back; bool found = false;
    REQUIRE(store.Load(s.id, back, found).success);
    REQUIRE(found);
    REQUIRE_EQ(back.accountId, std::string("erika"));
    REQUIRE(back.draft.to == s.draft.to);
    REQUIRE(back.draft.cc == s.draft.cc);
    REQUIRE(back.draft.bcc == s.draft.bcc);
    REQUIRE_EQ(back.draft.subject, s.draft.subject);
    REQUIRE_EQ(back.draft.body, s.draft.body);
    REQUIRE(back.draft.bodyIsHtml);
    REQUIRE_EQ(back.draft.textBody, s.draft.textBody);
    REQUIRE_EQ(back.draft.inReplyTo, s.draft.inReplyTo);
    REQUIRE_EQ(back.draft.references, s.draft.references);
    REQUIRE_EQ(back.draft.secureMethod, s.draft.secureMethod);
    REQUIRE(back.draft.sign && !back.draft.encrypt);
    REQUIRE_EQ(back.attachments, 1);
    REQUIRE(back.draft.attachments.at(0).data == s.draft.attachments.at(0).data);
    REQUIRE_EQ(back.draft.inlineParts.size(), std::size_t(1));
    REQUIRE_EQ(back.draft.inlineParts.at(0).contentId, std::string("pic@x"));
    REQUIRE(back.draft.inlineParts.at(0).isInline);
}

TEST(draftstore_saving_again_replaces) {
    DraftStore store = Fresh("replace");
    SavedDraft s = Sample();
    REQUIRE(store.Save(s).success);
    const int64_t id = s.id;
    s.draft.subject = "Changed";
    s.draft.attachments.clear();
    REQUIRE(store.Save(s).success);
    REQUIRE_EQ(s.id, id);

    std::vector<SavedDraft> list;
    REQUIRE(store.List("erika", list).success);
    REQUIRE_EQ(list.size(), std::size_t(1));
    REQUIRE_EQ(list[0].draft.subject, std::string("Changed"));
    REQUIRE_EQ(list[0].attachments, 0);   // a picture in the text is not an attachment
    REQUIRE(list[0].draft.body.empty());  // a listing carries no bodies

    // Deleted while its window was open: saving it keeps it all the same.
    REQUIRE(store.Remove(id).success);
    REQUIRE(store.Save(s).success);
    REQUIRE(s.id > 0);
    REQUIRE(s.id != id);   // an id is never given twice
    int n = 0;
    REQUIRE(store.Count("erika", n).success);
    REQUIRE_EQ(n, 1);
}

TEST(draftstore_remove_and_accounts) {
    DraftStore store = Fresh("remove");
    SavedDraft a = Sample("erika"), b = Sample("erika"), c = Sample("work");
    REQUIRE(store.Save(a).success);
    REQUIRE(store.Save(b).success);
    REQUIRE(store.Save(c).success);
    std::vector<SavedDraft> list;
    REQUIRE(store.List("erika", list).success);
    REQUIRE_EQ(list.size(), std::size_t(2));
    REQUIRE_EQ(list[0].id, b.id);   // the latest first

    REQUIRE(store.Remove(a.id).success);
    SavedDraft back; bool found = true;
    REQUIRE(store.Load(a.id, back, found).success);
    REQUIRE(!found);

    REQUIRE(store.RemoveAccount("erika").success);
    int n = -1;
    REQUIRE(store.Count("erika", n).success);
    REQUIRE_EQ(n, 0);
    REQUIRE(store.Load(c.id, back, found).success);
    REQUIRE(found);
    REQUIRE_EQ(back.draft.attachments.size(), std::size_t(1));   // another account's parts stay
}

TEST(draftstore_not_open_is_an_error_to_save) {
    DraftStore store;
    SavedDraft s = Sample();
    REQUIRE(!store.Save(s).success);
    REQUIRE_EQ(s.id, int64_t(0));
    std::vector<SavedDraft> list;
    REQUIRE(store.List("erika", list).success);
    REQUIRE(list.empty());
}

TEST(draftstore_uids_are_apart_from_the_servers) {
    REQUIRE(!IsLocalDraftUid(0));
    REQUIRE(!IsLocalDraftUid(INT64_C(4294967295)));   // the largest IMAP UID
    REQUIRE(IsLocalDraftUid(LocalDraftUid(1)));
    REQUIRE_EQ(LocalDraftId(LocalDraftUid(42)), int64_t(42));
}

TEST(draftstore_as_a_message) {
    SavedDraft s = Sample();
    s.id = 7; s.savedAt = 1700000000;
    const MessageEnvelope m = DraftEnvelope(s, "Drafts");
    REQUIRE_EQ(m.folder, std::string("Drafts"));
    REQUIRE_EQ(m.uid, LocalDraftUid(7));
    REQUIRE((m.flags & Flag_Seen) != 0);
    REQUIRE((m.flags & Flag_Draft) != 0);
    REQUIRE_EQ(m.date, int64_t(1700000000));

    const ParsedMessage parsed = MimeCodec::Parse(DraftMessageText(s));
    REQUIRE(parsed.body.find("Hello") != std::string::npos);
    REQUIRE(!parsed.attachments.empty());
}
