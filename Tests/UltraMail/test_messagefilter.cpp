// Tests/UltraMail/test_messagefilter.cpp
// "Show emails ▸" filters of the message list.
// Version: 0.3.0 - the filter panel's conditions (MessageCriteria)
// Version: 0.2.0 - the account bar's first counter: New today
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "test_framework.h"

#include "UltraMailMessageFilter.h"

#include <string>

using namespace UltraMail;

namespace {
MessageEnvelope Mail(const std::string& from, const std::string& subject) {
    MessageEnvelope m;
    m.fromAddr = from;
    m.subject = subject;
    return m;
}
} // namespace

TEST(filter_all_and_same_sender) {
    MessageFacts none;
    REQUIRE(FilterMatches({}, Mail("a@x.example", "hi"), none));
    MessageFilter same{MessageFilterKind::SameSender, "Anna@X.example"};
    REQUIRE(FilterMatches(same, Mail("anna@x.example", "hi"), none));   // case-insensitive
    REQUIRE(!FilterMatches(same, Mail("bob@x.example", "hi"), none));
    REQUIRE(!FilterMatches({MessageFilterKind::SameSender, ""}, Mail("", "hi"), none));
    REQUIRE_EQ(Describe(same), std::string("From Anna@X.example"));
}

TEST(filter_by_facts) {
    MessageFacts f;
    const MessageEnvelope m = Mail("a@x.example", "hello");
    REQUIRE(!FilterMatches({MessageFilterKind::Unread, ""}, m, f));
    f.unread = true;
    REQUIRE(FilterMatches({MessageFilterKind::Unread, ""}, m, f));
    REQUIRE(!FilterMatches({MessageFilterKind::NeedsAnswer, ""}, m, f));
    f.needsAnswer = true;
    REQUIRE(FilterMatches({MessageFilterKind::NeedsAnswer, ""}, m, f));
    REQUIRE(!FilterMatches({MessageFilterKind::Spam, ""}, m, f));
    f.spam = true;
    REQUIRE(FilterMatches({MessageFilterKind::Spam, ""}, m, f));
}

TEST(filter_social_media_by_brand) {
    MessageFacts f;
    const MessageEnvelope m = Mail("notify@brand.example", "New comment");
    REQUIRE(!FilterMatches({MessageFilterKind::SocialMedia, ""}, m, f));
    f.brand = BrandCategory::Social;
    REQUIRE(FilterMatches({MessageFilterKind::SocialMedia, ""}, m, f));
    f.brand = BrandCategory::Messaging;
    REQUIRE(FilterMatches({MessageFilterKind::SocialMedia, ""}, m, f));
    f.brand = BrandCategory::Shopping;
    REQUIRE(!FilterMatches({MessageFilterKind::SocialMedia, ""}, m, f));
}

TEST(filter_payments_by_brand_or_subject) {
    MessageFacts f;
    const MessageFilter pay{MessageFilterKind::Payments, ""};
    REQUIRE(!FilterMatches(pay, Mail("a@shop.example", "Your newsletter"), f));
    REQUIRE(FilterMatches(pay, Mail("a@shop.example", "Your Invoice #1234"), f));
    REQUIRE(FilterMatches(pay, Mail("a@shop.example", "Ihre Rechnung vom 12.09."), f));
    REQUIRE(FilterMatches(pay, Mail("a@shop.example", "Votre facture"), f));
    REQUIRE(FilterMatches(pay, Mail("a@shop.example", "Receipt for your order"), f));
    f.brand = BrandCategory::Payment;   // PayPal, Stripe, ...
    REQUIRE(FilterMatches(pay, Mail("service@paypal.example", "Security notice"), f));
    f.brand = BrandCategory::Banking;   // a bank or broker
    REQUIRE(FilterMatches(pay, Mail("alerts@bank.example", "Security notice"), f));
    f.brand = BrandCategory::Crypto;    // an exchange or wallet
    REQUIRE(FilterMatches(pay, Mail("no-reply@exchange.example", "Security notice"), f));
    f.brand = BrandCategory::Gaming;
    REQUIRE(!FilterMatches(pay, Mail("no-reply@games.example", "Security notice"), f));
}

TEST(filter_social_media_without_the_registry) {
    MessageFacts none;   // no brand known
    const MessageFilter social{MessageFilterKind::SocialMedia, ""};
    // A social network's domain, or a subdomain of it.
    REQUIRE(FilterMatches(social, Mail("notification@facebookmail.com", "Hi"), none));
    REQUIRE(FilterMatches(social, Mail("no-reply@mail.instagram.com", "Hi"), none));
    REQUIRE(FilterMatches(social, Mail("messages-noreply@linkedin.com", "Hi"), none));
    // Not a lookalike that merely ends in the same letters.
    REQUIRE(!FilterMatches(social, Mail("sales@notx.com", "Offer"), none));
    // A self-hosted fediverse server.
    REQUIRE(FilterMatches(social, Mail("notifications@mastodon.example.org", "Hi"), none));
    REQUIRE(FilterMatches(social, Mail("noreply@social.example.net", "Hi"), none));
    // Notification wording from anywhere.
    REQUIRE(FilterMatches(social, Mail("a@club.example", "Anna commented on your photo"), none));
    REQUIRE(FilterMatches(social, Mail("a@club.example", "Max hat deinen Beitrag kommentiert"), none));
    REQUIRE(FilterMatches(social, Mail("a@club.example", "You have a new follower"), none));
    // Ordinary mail stays out.
    REQUIRE(!FilterMatches(social, Mail("anna@example.com", "Lunch tomorrow?"), none));
    REQUIRE(!LooksLikeSocialMedia("", ""));
}

TEST(filter_by_the_account_bar_counters) {
    // New today: the unread mail since midnight, as the account bar counts
    // it; read mail is not in it. (The "Unread" counter shows all unread
    // mail, Unread.)
    const MessageEnvelope m = Mail("a@x.example", "hello");
    const MessageFilter today{MessageFilterKind::NewToday, ""};
    const MessageFilter unread{MessageFilterKind::Unread, ""};
    MessageFacts f;
    f.unread = true;
    f.today = true;
    REQUIRE(FilterMatches(today, m, f));
    REQUIRE(FilterMatches(unread, m, f));
    f.today = false;
    REQUIRE(!FilterMatches(today, m, f));
    REQUIRE(FilterMatches(unread, m, f));
    f.unread = false;
    f.today = true;
    REQUIRE(!FilterMatches(today, m, f));
    REQUIRE_EQ(Describe(today), std::string("New today"));
    REQUIRE((today == MessageFilter{MessageFilterKind::NewToday, ""}));
    REQUIRE(!(today == unread));
}

TEST(criteria_none_set_keeps_everything) {
    MessageCriteria none;
    REQUIRE(!none.Active());
    REQUIRE_EQ(none.Count(), 0);
    REQUIRE(CriteriaMatch(none, Mail("a@x.example", "hi"), "Anna", "hi"));
}

TEST(criteria_address_matches_sender_name_and_recipients) {
    MessageEnvelope m = Mail("anna@x.example", "Lunch");
    m.to = {"bob@y.example", "Carol <carol@z.example>"};
    MessageCriteria c;
    c.address = "ANNA";
    REQUIRE(c.Active());
    REQUIRE(CriteriaMatch(c, m, "Anna Meier", "Lunch"));          // case-insensitive
    c.address = "meier";
    REQUIRE(CriteriaMatch(c, m, "Anna Meier", "Lunch"));          // the sender's name
    c.address = "@z.example";
    REQUIRE(CriteriaMatch(c, m, "Anna Meier", "Lunch"));          // a recipient
    c.address = "anna carol";
    REQUIRE(CriteriaMatch(c, m, "Anna Meier", "Lunch"));          // every word, anywhere
    c.address = "anna dave";
    REQUIRE(!CriteriaMatch(c, m, "Anna Meier", "Lunch"));
    c.address = "lunch";
    REQUIRE(!CriteriaMatch(c, m, "Anna Meier", "Lunch"));         // not the subject
}

TEST(criteria_subject_takes_the_shown_subject) {
    const MessageEnvelope m = Mail("a@x.example", "=?utf-8?q?raw?=");
    MessageCriteria c;
    c.subject = "invoice march";
    REQUIRE(CriteriaMatch(c, m, "A", "Your March invoice"));
    REQUIRE(!CriteriaMatch(c, m, "A", "Your April invoice"));
    // In capitals or not, in every script; an accent may be left out.
    for (const char* typed : {"übersetzung", "ÜBERSETZUNG", "ubersetzung"}) {
        c.subject = typed;
        REQUIRE(CriteriaMatch(c, m, "A", "Ihre Übersetzung"));
    }
    c.subject = "привет";
    REQUIRE(CriteriaMatch(c, m, "A", "Привет"));
    c.subject = "übung";
    REQUIRE(!CriteriaMatch(c, m, "A", "Ubung"));
}

TEST(criteria_dates_are_from_inclusive_until_exclusive) {
    MessageEnvelope m = Mail("a@x.example", "hi");
    MessageCriteria c;
    c.dateFrom = 1000;
    c.dateUntil = 2000;
    REQUIRE_EQ(c.Count(), 1);
    m.date = 999;  REQUIRE(!CriteriaMatch(c, m, "", "hi"));
    m.date = 1000; REQUIRE(CriteriaMatch(c, m, "", "hi"));
    m.date = 1999; REQUIRE(CriteriaMatch(c, m, "", "hi"));
    m.date = 2000; REQUIRE(!CriteriaMatch(c, m, "", "hi"));
    c.dateFrom = 0;                                   // open at the start
    m.date = 5;    REQUIRE(CriteriaMatch(c, m, "", "hi"));
    c.dateUntil = 0; c.dateFrom = 1500;               // open at the end
    m.date = 99999; REQUIRE(CriteriaMatch(c, m, "", "hi"));
}

TEST(criteria_conditions_combine) {
    MessageEnvelope m = Mail("billing@shop.example", "Invoice 42");
    m.date = 1500;
    MessageCriteria c;
    c.address = "shop";
    c.subject = "invoice";
    c.dateFrom = 1000;
    REQUIRE_EQ(c.Count(), 3);
    REQUIRE(CriteriaMatch(c, m, "Shop", "Invoice 42"));
    c.dateFrom = 1600;
    REQUIRE(!CriteriaMatch(c, m, "Shop", "Invoice 42"));
}
