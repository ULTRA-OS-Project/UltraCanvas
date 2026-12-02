// OS/iOS/UltraCanvasSpellCheckSupport.mm
// iOS native spell check backend built on UITextChecker, the system service
// behind every UIKit text view: the languages iOS has keyboards and
// dictionaries for, and the words the user taught it, without shipping a
// dictionary file (the macOS backend's arrangement, NSSpellChecker there:
// OS/MacOS/UltraCanvasSpellCheckSupport.mm).
// Version: 2.0.0 - UITextChecker (1.0.0 was a stub)
// Last Modified: 2026-12-01
// Author: UltraCanvas Framework
//
// Link: -framework UIKit -framework Foundation (the core's iOS link line)

#include "ISpellCheckBackend.h"

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>

#include <mutex>
#include <string>
#include <vector>

namespace UltraCanvas {

namespace {

NSString* ToNSString(const std::string& text) {
    return [NSString stringWithUTF8String:text.c_str()] ?: @"";
}

std::string FromNSString(NSString* text) {
    if (!text) return std::string();
    const char* utf8 = [text UTF8String];
    return utf8 ? std::string(utf8) : std::string();
}

// UITextChecker names languages "en_US" style; codes may arrive as "en-US".
std::string NormalizeTag(const std::string& tag) {
    std::string result = tag;
    for (char& c : result) {
        if (c == '-') c = '_';
    }
    return result;
}

// One of UITextChecker's languages for `wanted` ("de_DE", "de-AT", "de"):
// the same tag, else the first with the same language, else none.
NSString* AvailableLanguageFor(const std::string& wanted) {
    NSArray<NSString*>* available = [UITextChecker availableLanguages];
    if (available.count == 0 || wanted.empty()) return nil;
    const std::string tag = NormalizeTag(wanted);
    NSString* exact = ToNSString(tag);
    for (NSString* language in available) {
        if ([language caseInsensitiveCompare:exact] == NSOrderedSame) return language;
    }
    const std::string prefix = tag.substr(0, tag.find('_'));
    for (NSString* language in available) {
        const std::string candidate = FromNSString(language);
        if (candidate.substr(0, candidate.find('_')) == prefix) return language;
    }
    return nil;
}

} // namespace

class SpellCheckBackendIOS : public ISpellCheckBackend {
public:
    ~SpellCheckBackendIOS() override {
        Shutdown();
    }

    std::string GetBackendName() const override { return "UITextChecker"; }

    bool Initialize() override {
        std::lock_guard<std::mutex> lock(mutex);
        @autoreleasepool {
            if (!checker) checker = [[UITextChecker alloc] init];
            if (!checker || [UITextChecker availableLanguages].count == 0) return false;
            if (!language) {
                // The user's first language that UITextChecker has, else
                // its first.
                for (NSString* preferred in [NSLocale preferredLanguages]) {
                    language = AvailableLanguageFor(FromNSString(preferred));
                    if (language) break;
                }
                if (!language) language = [UITextChecker availableLanguages].firstObject;
            }
            return language != nil;
        }
    }

    void Shutdown() override {
        std::lock_guard<std::mutex> lock(mutex);
        checker = nil;
        language = nil;
    }

    std::vector<SpellLanguageInfo> EnumerateLanguages() override {
        std::lock_guard<std::mutex> lock(mutex);
        std::vector<SpellLanguageInfo> languages;
        @autoreleasepool {
            NSLocale* english = [NSLocale localeWithLocaleIdentifier:@"en_US"];
            NSLocale* current = [NSLocale currentLocale];
            for (NSString* tag in [UITextChecker availableLanguages]) {
                const std::string code = NormalizeTag(FromNSString(tag));
                if (code.empty()) continue;
                SpellLanguageInfo info = ResolveSpellLanguageNames(code);
                info.code = code;
                info.isAvailable = true;
                // The system's names when it has them.
                NSString* inEnglish = [english localizedStringForLocaleIdentifier:tag];
                NSString* native = [current localizedStringForLocaleIdentifier:tag];
                if (inEnglish.length > 0) info.displayName = FromNSString(inEnglish);
                if (native.length > 0) info.nativeName = FromNSString(native);
                languages.push_back(std::move(info));
            }
        }
        return languages;
    }

    bool SetLanguage(const std::string& languageCode) override {
        std::lock_guard<std::mutex> lock(mutex);
        @autoreleasepool {
            NSString* found = AvailableLanguageFor(languageCode);
            if (!found) return false;
            language = found;
            return true;
        }
    }

    std::string GetLanguage() const override {
        std::lock_guard<std::mutex> lock(mutex);
        return NormalizeTag(FromNSString(language));
    }

    bool IsWordCorrect(const std::string& word) override {
        std::lock_guard<std::mutex> lock(mutex);
        @autoreleasepool {
            NSString* subject = ToNSString(word);
            if (subject.length == 0 || !checker || !language) return true;
            const NSRange found = [checker rangeOfMisspelledWordInString:subject
                                                                   range:NSMakeRange(0, subject.length)
                                                              startingAt:0
                                                                    wrap:NO
                                                                language:language];
            return found.location == NSNotFound || found.length == 0;
        }
    }

    std::vector<std::string> GetSuggestions(const std::string& word, int maxCount) override {
        std::lock_guard<std::mutex> lock(mutex);
        std::vector<std::string> suggestions;
        @autoreleasepool {
            NSString* subject = ToNSString(word);
            if (subject.length == 0 || !checker || !language) return suggestions;
            NSArray<NSString*>* guesses = [checker guessesForWordRange:NSMakeRange(0, subject.length)
                                                              inString:subject
                                                              language:language];
            for (NSString* guess in guesses) {
                std::string candidate = FromNSString(guess);
                if (candidate.empty()) continue;
                suggestions.push_back(std::move(candidate));
                if (maxCount > 0 && suggestions.size() >= static_cast<size_t>(maxCount)) break;
            }
        }
        return suggestions;
    }

    bool AddWordToBackendDictionary(const std::string& word) override {
        std::lock_guard<std::mutex> lock(mutex);
        @autoreleasepool {
            // Learnt for every app's checker, as UIKit's "Learn Spelling" does.
            [UITextChecker learnWord:ToNSString(word)];
            return true;
        }
    }

    bool IsThreadSafe() const override { return false; }

private:
    mutable std::mutex mutex;
    UITextChecker* checker = nil;
    NSString* language = nil;
};

std::unique_ptr<ISpellCheckBackend> CreateNativeSpellCheckBackend() {
    return std::make_unique<SpellCheckBackendIOS>();
}

} // namespace UltraCanvas
