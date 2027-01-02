// Tests/UltraCloud/test_localised.cpp
// Why a cloud call failed, in the person's language: Result::localMessage is
// the translation, Result::message stays the English one a log, a bug report
// and these tests compare, and what a server said stays word for word. The
// catalogue is written here, so the test does not depend on a translation.
#include "test_framework.h"

#include <UltraCanvasPathUtf8.h>
#include <UltraCloud/UltraCloudFtp.h>
#include <UltraCloud/UltraCloudHttp.h>
#include <UltraLocalisation/UltraLocalisation.h>
#include <UltraNet/UltraNetResultText.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

using namespace UltraCloud;
using UltraCanvas::LocalisedText;
using UltraCanvas::TrBoth;
using UltraCanvas::UltraLocalisation;

namespace {

namespace fs = std::filesystem;

// German for as long as it lives, from a catalogue of its own.
struct German {
    fs::path root = fs::temp_directory_path() /
            ("ultracloud-localised-" +
             std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    German() {
        fs::create_directories(root / "de");
        std::ofstream(root / "de" / "Standard.json", std::ios::binary)
                << "{ \"@language\": \"de\",\n"
                   "  \"upload {0}\": \"Hochladen von {0}\",\n"
                   "  \"list {0}\": \"Auflisten von {0}\",\n"
                   "  \"the storage is full ({0})\": \"der Speicher ist voll ({0})\",\n"
                   "  \"it asks to wait {0} s\": \"er bittet um {0} s Geduld\",\n"
                   "  \"the service is limiting requests - {0} ({1})\": \"der Dienst drosselt - {0} ({1})\",\n"
                   "  \"no server was found under this name\": \"kein Server unter diesem Namen\",\n"
                   "  \"not found\": \"nicht gefunden\",\n"
                   "  \"access was refused\": \"Zugriff verweigert\",\n"
                   "  \"the file could not be written on this computer\": \"Datei nicht schreibbar\",\n"
                   "  \"the server answered with HTTP {0}\": \"der Server antwortete mit HTTP {0}\",\n"
                   "  \"no answer\": \"keine Antwort\",\n"
                   "  \"the sign-in was declined in the browser\": \"im Browser abgelehnt\",\n"
                   "  \"the sign-in was refused: {0}\": \"die Anmeldung wurde abgelehnt: {0}\",\n"
                   "  \"{0} - the server said \\\"{1}\\\"\": \"{0} - der Server sagte \\\"{1}\\\"\",\n"
                   "  \"the server said \\\"{0}\\\"\": \"der Server sagte \\\"{0}\\\"\" }\n";
        UltraLocalisation::SetFolders(UltraCanvas::PathToUtf8(root), "");
        UltraLocalisation::Load("de", "UltraCloudTests");
    }
    ~German() {
        UltraLocalisation::SetFolders("", "");
        UltraLocalisation::Load("en", "UltraCloudTests");
        std::error_code ec;
        fs::remove_all(root, ec);
    }
};

// FromHttp is the providers' own.
struct Http : HttpProviderBase {
    Http() : HttpProviderBase(nullptr) {}
    using HttpProviderBase::FromHttp;
};

UltraNetResult Failed(UltraNetResultCode code, const std::string& message,
                      const std::string& diagnostics = "") {
    UltraNetResult r = UltraNetResult::Error(code, message);
    r.diagnostics = diagnostics;
    return r;
}

} // namespace

TEST(localised_refusal_keeps_the_english_message) {
    German german;
    UltraNetResult net;
    net.success = true;
    UltraNetResponse answer;
    answer.statusCode = 507;
    const Result r = Http::FromHttp(net, answer, TrBoth("upload {0}", "/a.txt"));
    REQUIRE_EQ(r.message, std::string("upload /a.txt: the storage is full (HTTP 507)"));
    REQUIRE_EQ(r.ShownMessage(), std::string("Hochladen von /a.txt: der Speicher ist voll (HTTP 507)"));
    REQUIRE(r.code == ResultCode::StorageFull);
}

TEST(localised_reason_inside_a_reason) {
    German german;
    UltraNetResult net;
    net.success = true;
    UltraNetResponse answer;
    answer.statusCode = 429;
    answer.headers.Set("Retry-After", "30");
    const Result r = Http::FromHttp(net, answer, TrBoth("list {0}", "/"));
    REQUIRE_EQ(r.message, std::string("list /: the service is limiting requests - it asks to "
                                      "wait 30 s (HTTP 429)"));
    REQUIRE_EQ(r.ShownMessage(),
               std::string("Auflisten von /: der Dienst drosselt - er bittet um 30 s Geduld (HTTP 429)"));
}

TEST(localised_network_reason_by_its_code) {
    German german;
    const Result r = FromFtp(Failed(UltraNetResultCode::HostNotFound, "Could not resolve host: nas"),
                             TrBoth("list {0}", "/"));
    REQUIRE_EQ(r.message, std::string("list /: Could not resolve host: nas"));
    REQUIRE_EQ(r.ShownMessage(), std::string("Auflisten von /: kein Server unter diesem Namen"));
}

TEST(localised_servers_own_words_stay) {
    German german;
    // A reply the transport has no code for, and one beside a reason.
    const Result refused = FromFtp(
            Failed(UltraNetResultCode::Unknown, "RETR response: 550",
                   "Error: RETR response: 550\nLast server reply: 550 Permission denied\n"),
            TrBoth("list {0}", "/"));
    REQUIRE_EQ(refused.ShownMessage(),
               std::string("Auflisten von /: der Server sagte \"550 Permission denied\""));
    const LocalisedText missing = UltraNet_ResultText(
            Failed(UltraNetResultCode::NotFound, "gone", "Last server reply: 550 No such file\n"));
    REQUIRE_EQ(missing.english, std::string("gone"));
    REQUIRE_EQ(missing.local, std::string("nicht gefunden - der Server sagte \"550 No such file\""));
    // "226 Transfer complete" before the connection went is no refusal.
    REQUIRE_EQ(UltraNet_RefusingReply(Failed(UltraNetResultCode::Timeout, "slow",
                                             "Last server reply: 226 Transfer complete\n")),
               std::string());
}

TEST(localised_unknown_failure_shows_the_english) {
    German german;
    const Result r = FromFtp(Failed(UltraNetResultCode::Unknown, "Server returned nothing"),
                             TrBoth("list {0}", "/"));
    REQUIRE_EQ(r.ShownMessage(), std::string("Auflisten von /: Server returned nothing"));
}

TEST(localised_english_keeps_the_transports_wording) {
    // No catalogue: the same text in both, the host name in it.
    const Result r = FromFtp(Failed(UltraNetResultCode::HostNotFound, "Could not resolve host: nas"),
                             TrBoth("list {0}", "/"));
    REQUIRE_EQ(r.ShownMessage(), std::string("list /: Could not resolve host: nas"));
    REQUIRE_EQ(r.ShownMessage(), r.message);
}

TEST(localised_plain_message_is_shown_as_it_is) {
    German german;
    Result r = Result::Error(ResultCode::Unknown, "a plug-in's own text");
    REQUIRE_EQ(r.ShownMessage(), std::string("a plug-in's own text"));
    r.message = "changed after";
    r.localMessage.clear();
    REQUIRE_EQ(r.ShownMessage(), std::string("changed after"));
}

TEST(localised_access_refused_by_the_server_or_by_this_computer) {
    German german;
    REQUIRE_EQ(UltraNet_ResultText(Failed(UltraNetResultCode::AccessDenied, "denied")).local,
               std::string("Zugriff verweigert"));
    REQUIRE_EQ(UltraNet_ResultText(Failed(UltraNetResultCode::AccessDenied,
                                          "cannot create output file: /x")).local,
               std::string("Datei nicht schreibbar"));
}

TEST(localised_bare_http_status_is_translated_a_services_own_words_stay) {
    German german;
    REQUIRE_EQ(UltraNet_ResultText(Failed(UltraNetResultCode::HttpError, "HTTP 503")).local,
               std::string("der Server antwortete mit HTTP 503"));
    REQUIRE_EQ(UltraNet_ResultText(Failed(UltraNetResultCode::HttpError, "HTTP 503 - maintenance")).local,
               std::string("HTTP 503 - maintenance"));
}

TEST(localised_failure_text_is_never_empty) {
    German german;
    REQUIRE_EQ(UltraNet_FailureText(Failed(UltraNetResultCode::HostNotFound, "Could not resolve host")),
               std::string("kein Server unter diesem Namen"));
    REQUIRE_EQ(UltraNet_FailureText(Failed(UltraNetResultCode::Unknown, "")), std::string("keine Antwort"));
    // An async request has no result: its response says what went wrong.
    UltraNetResponse response;
    response.transferCode  = UltraNetResultCode::HostNotFound;
    response.transferError = "Could not resolve host: nas";
    REQUIRE_EQ(UltraNet_FailureText(response), std::string("kein Server unter diesem Namen"));
}

TEST(localised_sign_in_text_talks_of_the_sign_in) {
    German german;
    REQUIRE_EQ(UltraNet_SignInText(Failed(UltraNetResultCode::AuthenticationFailed,
                                          "authorization denied: access_denied")),
               std::string("im Browser abgelehnt"));
    REQUIRE_EQ(UltraNet_SignInText(Failed(UltraNetResultCode::AuthenticationFailed,
                                          "token endpoint error: invalid_client - unknown")),
               std::string("die Anmeldung wurde abgelehnt: invalid_client - unknown"));
}

TEST(localised_english_keeps_the_transports_words) {
    REQUIRE_EQ(UltraNet_FailureText(Failed(UltraNetResultCode::HostNotFound, "Could not resolve host: nas")),
               std::string("Could not resolve host: nas"));
}
