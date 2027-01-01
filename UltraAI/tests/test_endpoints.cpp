// UltraAI/tests/test_endpoints.cpp
// UltraAI's endpoints (Apps/UltraAIApp/UltraAIEndpoints.h): what is typed for
// the draft tokens, the file they are kept in, and the options an adapter is
// given. Its settings folder is one of the test's own.
//
// Linux only: elsewhere the settings folder is the account's own.
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "UltraAIEndpoints.h"
#include "UltraCanvasPathUtf8.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <variant>

#include <stdlib.h>   // mkdtemp, setenv

using namespace UltraAIApp;
namespace fs = std::filesystem;

namespace {

#define EXPECT_TRUE(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " #cond " at " << __FILE__ << ":" \
                  << __LINE__ << std::endl; std::exit(1); } \
} while (0)

void TestTyped() {
    std::optional<int64_t> value = 7;
    EXPECT_TRUE(ParseDraftTokens("", value) && !value);
    value = 7;
    EXPECT_TRUE(ParseDraftTokens("  ", value) && !value);
    EXPECT_TRUE(ParseDraftTokens("0", value) && value == 0);
    EXPECT_TRUE(ParseDraftTokens(" 4 ", value) && value == 4);
    EXPECT_TRUE(ParseDraftTokens("64", value) && value == kMaxDraftTokens);
    for (const char* wrong : {"-1", "65", "4.5", "4 5", "four", "+4", "99999999999999999999"}) {
        value = 7;
        EXPECT_TRUE(!ParseDraftTokens(wrong, value));
        EXPECT_TRUE(value == 7);                    // left as it was
    }
    EXPECT_TRUE(DraftTokensText(std::nullopt).empty());
    EXPECT_TRUE(DraftTokensText(0) == "0");
}

Endpoint Ollama(const std::string& id, std::optional<int64_t> draft) {
    Endpoint e;
    e.id = e.name = id;
    e.providerId = "openai";
    e.baseUrl = "http://127.0.0.1:11434";
    e.defaultModel = "qwen4:35b-a3b";
    e.modes = {AICapability::Chat};
    e.draftTokens = draft;
    return e;
}

void TestStored() {
    EndpointStore& store = EndpointStore::Instance();
    store.Upsert(Ollama("unset", std::nullopt));
    store.Upsert(Ollama("off", 0));
    store.Upsert(Ollama("four", 4));
    EXPECT_TRUE(store.Save());
    EXPECT_TRUE(store.Load());
    EXPECT_TRUE(store.All().size() == 3);
    EXPECT_TRUE(store.FindById("unset") && !store.FindById("unset")->draftTokens);
    EXPECT_TRUE(store.FindById("off") && store.FindById("off")->draftTokens == 0);
    EXPECT_TRUE(store.FindById("four") && store.FindById("four")->draftTokens == 4);

    // A file from before the setting, and one with numbers out of its range.
    std::ofstream(EndpointStore::ConfigPath(), std::ios::trunc)
        << R"([{"id":"old","provider":"openai"},{"id":"below","provider":"openai","draftNumPredict":-1},)"
           R"({"id":"text","provider":"openai","draftNumPredict":"4"}])";
    EXPECT_TRUE(store.Load());
    EXPECT_TRUE(store.All().size() == 3);
    for (const Endpoint& e : store.All()) EXPECT_TRUE(!e.draftTokens);
}

void TestHandedOver() {
    EXPECT_TRUE(ToTextLLMConfig(Ollama("unset", std::nullopt)).providerOptions.empty());
    const auto given = [](const Endpoint& e) -> std::optional<int64_t> {
        const auto options = ToTextLLMConfig(e).providerOptions;
        const auto it = options.find("draft_num_predict");
        if (it == options.end()) return std::nullopt;
        EXPECT_TRUE(std::holds_alternative<int64_t>(it->second));
        return std::get<int64_t>(it->second);
    };
    EXPECT_TRUE(given(Ollama("off", 0)) == 0);
    Endpoint e = Ollama("four", 4);
    EXPECT_TRUE(given(e) == 4);
    e.providerId = "qwen";
    EXPECT_TRUE(given(e) == 4);
    // A provider that refuses a field it does not know is not given it.
    for (const char* other : {"anthropic", "qwen-cloud", "local", "colibri"}) {
        e.providerId = other;
        EXPECT_TRUE(!given(e));
    }
}

} // namespace

int main() {
    std::string folder =
        UltraCanvas::PathToUtf8(fs::temp_directory_path() / "ultraai-endpoints-XXXXXX");
    EXPECT_TRUE(mkdtemp(folder.data()) != nullptr);
    setenv("XDG_CONFIG_HOME", folder.c_str(), 1);
    setenv("HOME", folder.c_str(), 1);
    EXPECT_TRUE(EndpointStore::ConfigPath().rfind(folder, 0) == 0);

    TestTyped();
    TestStored();
    TestHandedOver();

    std::error_code ignored;
    fs::remove_all(UltraCanvas::PathFromUtf8(folder), ignored);
    std::cout << "endpoints: all passed" << std::endl;
    return 0;
}
