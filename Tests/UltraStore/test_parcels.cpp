// Tests/UltraStore/test_parcels.cpp
// The parcels of what the account bought, against an HTTP call that answers
// from a map: what is asked and with which token, the list as it is read,
// the news handed back as shown, the refusals, the sentence for every step
// and where a tracking link leads.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"
#include "helpers.h"

#include "Parcels.h"

#include "DataFormats/UltraCanvasJSON.h"

using namespace UltraStore;

namespace {

struct FakePortal {
    int status = 200;
    std::string body, error;
    std::vector<std::string> calls;
    AccountCall Call() {
        return [this](const std::string& method, const std::string& url, const std::string& authorization, const std::string& sent) {
            calls.push_back(method + " " + url + " [" + authorization + "] " + sent);
            HttpReply r;
            r.status = status;
            r.body = body;
            r.error = error;
            return r;
        };
    }
};

const char* const kTwo = R"json({"as_of":"2026-12-27T10:00:00.5+00:00","unread":1,"parcels":[
  {"id":7,"name":"Lamp & Shade","quantity":2,"seller":"Nordlicht","state":"shipped","carrier":"DHL","tracking":"JD1","tracking_url":"https://www.dhl.de/track?id=JD1",
   "paid_on":"2026-12-20","shipped_on":"2026-12-22","delivered_on":"","return_requested_on":"","returned_on":"","news_at":"2026-12-22T09:00:00+00:00","unread":true,
   "url":"https://store.example.org/orders/abc/?secret=s"},
  {"id":6,"name":"Chair","quantity":1,"seller":"Bolt","state":"preparing","carrier":"","tracking":"","tracking_url":"file:///etc/passwd","paid_on":"2026-12-19",
   "news_at":"","unread":false,"url":"javascript:alert(1)"},
  {"id":0,"name":"No number"}, {"id":5,"name":""}]})json";

} // namespace

TEST(the_parcels_are_read_with_their_news) {
    FakePortal portal;
    portal.body = kTwo;
    const auto list = FetchParcels("https://store.example.org/", "tok", portal.Call());
    REQUIRE(list);
    REQUIRE_EQ(portal.calls.at(0), std::string("GET https://store.example.org/v1/parcels [Bearer tok] "));
    REQUIRE_EQ(list.Value().parcels.size(), size_t(2));   // one without a number or a name is none
    REQUIRE_EQ(list.Value().Unread(), 1);
    const Parcel& lamp = list.Value().parcels[0];
    REQUIRE_EQ(lamp.name, std::string("Lamp & Shade"));
    REQUIRE_EQ(lamp.quantity, 2);
    REQUIRE_EQ(lamp.trackingUrl, std::string("https://www.dhl.de/track?id=JD1"));
    REQUIRE_EQ(lamp.NewsKey(), std::string("7@2026-12-22T09:00:00+00:00"));
    // What is no web address is not kept: the buttons open these.
    REQUIRE_EQ(list.Value().parcels[1].trackingUrl, std::string());
    REQUIRE_EQ(list.Value().parcels[1].url, std::string());
}

TEST(what_was_shown_is_handed_back_with_the_answers_own_time) {
    FakePortal portal;
    portal.body = R"({"as_of":"2026-12-27T10:01:00+00:00","unread":0})";
    REQUIRE(MarkParcelsShown("https://store.example.org", "tok", "2026-12-27T10:00:00.5+00:00", portal.Call()));
    REQUIRE_EQ(portal.calls.at(0).rfind("POST https://store.example.org/v1/parcels/seen [Bearer tok] ", 0), size_t(0));
    const auto body = UltraCanvas::JSON::Parse(portal.calls[0].substr(portal.calls[0].find('{')));
    REQUIRE_EQ(body.Get("as_of").GetString(), std::string("2026-12-27T10:00:00.5+00:00"));
}

TEST(a_sign_in_from_before_is_told_apart_from_a_store_that_does_not_answer) {
    FakePortal portal;
    REQUIRE_EQ(FetchParcels("https://store.example.org", "", portal.Call()).error.detail, std::string("signed_out"));
    REQUIRE(portal.calls.empty());   // nothing is asked without a sign-in
    portal.status = 403;
    portal.body = R"({"error":"insufficient_scope","error_description":"sign in again"})";
    REQUIRE_EQ(FetchParcels("https://store.example.org", "tok", portal.Call()).error.detail, std::string("insufficient_scope"));
    portal.status = 404;   // a portal from before the parcels
    portal.body = "<html>Not found</html>";
    REQUIRE_EQ(FetchParcels("https://store.example.org", "tok", portal.Call()).error.detail, std::string("HTTP 404"));
    portal.status = 200;
    REQUIRE(FetchParcels("https://store.example.org", "tok", portal.Call()).error.code == ErrorCode::ParseError);
    portal.status = 0;
    portal.error = "no route";
    REQUIRE(FetchParcels("https://store.example.org", "tok", portal.Call()).error.code == ErrorCode::NetworkError);
}

TEST(every_step_has_its_sentence) {
    Parcel p;
    p.seller = "Nordlicht";
    p.paidOn = "2026-12-20";
    p.state = "preparing";
    REQUIRE(ParcelSentence(p).find("Nordlicht is preparing the parcel.") != std::string::npos);
    p.state = "shipped";
    p.shippedOn = "2026-12-22";
    REQUIRE_EQ(ParcelSentence(p).rfind("On its way since ", 0), size_t(0));
    REQUIRE(ParcelSentence(p).find("2026") != std::string::npos);
    REQUIRE(ParcelSentence(p).find("with") == std::string::npos);
    p.carrier = "DHL";
    REQUIRE(ParcelSentence(p).find(", with DHL.") != std::string::npos);
    p.state = "delivered";
    p.deliveredOn = "2026-12-24";
    REQUIRE_EQ(ParcelSentence(p).rfind("Delivered on ", 0), size_t(0));
    p.returnRequestedOn = "2026-12-26";
    REQUIRE_EQ(ParcelSentence(p).rfind("You asked for a return on ", 0), size_t(0));
    p.state = "returned";
    p.returnedOn = "2026-12-30";
    REQUIRE_EQ(ParcelSentence(p).rfind("Back at the seller since ", 0), size_t(0));
    p.state = "cancelled";
    REQUIRE_EQ(ParcelSentence(p), std::string("Your money went back before the parcel was sent."));
}

TEST(where_a_tracking_link_leads) {
    REQUIRE_EQ(LinkHost("https://www.dhl.de/track?id=1"), std::string("dhl.de"));
    REQUIRE_EQ(LinkHost("https://gls-group.eu"), std::string("gls-group.eu"));
    REQUIRE_EQ(LinkHost("https://dhl.de@evil.example:8443/x"), std::string("evil.example"));
    REQUIRE_EQ(LinkHost("https://evil.example?https://dhl.de/"), std::string("evil.example"));
    REQUIRE_EQ(LinkHost("nothing"), std::string());
}
