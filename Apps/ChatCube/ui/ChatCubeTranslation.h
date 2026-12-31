// Apps/ChatCube/ui/ChatCubeTranslation.h
// Messages translated on this device, with UltraAI's offline translator (its
// "marian" adapter: small models, no chat model, no server): which language a
// message is in, the languages that are here, fetching one, and what is shown
// under each message.
//
// Nothing happens on its own. The switch in Settings > Handling > Translation
// is off until the owner turns it on or downloads a language there, and a
// message's Translate opens that page until then; after that a message is
// translated when its menu's Translate is chosen; a language is fetched when
// the owner says so. No words of a message leave the device: the only thing on
// the line is the download of a language.
//
// Translating and fetching run on threads of their own. Everything here is
// called on the UI thread, and every callback comes on it.
//
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraIM/UltraIMTypes.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace ChatCube {

// What is shown under a message's own words.
struct MessageTranslation {
    std::string caption;            // "Translated automatically from Spanish", or what it is waiting for
    std::string text;               // "" while it is waiting
};

class Translation {
public:
    // Hands a piece of work to the UI thread. Nothing it was handed may run
    // once this object is gone.
    using ToUI = std::function<void(std::function<void()>)>;

    explicit Translation(ToUI toUI);
    ~Translation();                 // a download under way stops; what came of it is kept
    Translation(const Translation&) = delete;
    Translation& operator=(const Translation&) = delete;

    // Whether this build can translate at all: without UltraAI's translator
    // in it, or a way to fetch a language, nothing about it is shown.
    static bool IsBuiltIn();

    // ===== The languages =====

    // The ones it can translate between ("de", "en", "es", ...), in the order
    // of their names, and a name for one in the language ChatCube speaks.
    static std::vector<std::string> Languages();
    static std::string NameOf(const std::string& language);
    // The language to translate into: `chosen`, or when that is "" the one
    // ChatCube speaks - English where that is none of Languages().
    static std::string Target(const std::string& chosen);

    enum class Stage { Missing, Waiting, Fetching, Here };
    struct LanguageState {
        Stage       stage = Stage::Missing;
        int64_t     bytes = 0;          // what it takes; 0 for English, which is in the others and always Here
        double      done = 0.0;         // Fetching: how far, 0 to 1
        std::string error;              // Missing: why the last try did not work
    };
    LanguageState StateOf(const std::string& language) const;
    // Those of the two that are not here.
    std::vector<std::string> Missing(const std::string& source, const std::string& target) const;
    static std::string FetchHost();         // where a language comes from
    // One after another. What had come of one that was stopped, or whose line
    // went dead, is kept: the next Fetch goes on from there.
    void Fetch(const std::string& language);
    void StopFetching(const std::string& language);
    // Deletes it from the disk. `done` with whether all of it is gone.
    void Remove(const std::string& language, std::function<void(bool gone)> done = nullptr);

    // ===== Messages =====

    // The words of a message there is something to translate in, without the
    // marks of Markdown; "" when there is none (a file, an emoji, a link).
    static std::string WordsOf(const UltraIMMessage& message);
    // The language a message is in; "" when that is not clear. Not always one
    // of Languages(). `sameSender`: other messages of the same person.
    static std::string Guess(const UltraIMMessage& message, const std::vector<std::string>& sameSender);

    // Translates `message` and shows it. Languages still being fetched are
    // waited for; ones that are not here and not being fetched are not
    // fetched by this: it then does nothing (ask Missing first).
    void Translate(const UltraIMMessage& message, const std::string& source, const std::string& target);
    void Hide(const std::string& clientId);
    void HideAll();
    // What is shown under a message now; null for nothing - also when its
    // words are not those that were translated any more.
    const MessageTranslation* Of(const UltraIMMessage& message) const;
    // A message waits for a language that is being fetched.
    bool IsWaiting(const UltraIMMessage& message) const;
    // Stops fetching what the message waits for, and what waits with it.
    void StopWaiting(const UltraIMMessage& message);

    // The models in memory let go: about 100 MB. Loaded again, in a moment,
    // by the next translation. Done by itself a few minutes after the last.
    void Rest();

    std::function<void()> onMessagesChanged;                    // paint them again
    std::function<void()> onLanguagesChanged;                   // the Settings page
    std::function<void(const std::string& text)> onError;       // for the status line

private:
    void Fetched();
    void ShowProgress();
    void Run(const std::string& clientId);

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace ChatCube
