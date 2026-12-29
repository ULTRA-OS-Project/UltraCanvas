// Tests/UltraIM/FakeProvider.h
// A provider that answers from memory, for the UltraIM tests
// Version: 0.1.3 - `editable`: takes edits (`support`, `edits`, `editAnswer`) and pictures; ChangeOnTheWay, for
//                  the tests of the real providers
// Version: 0.1.2 - `peerToPeer`, `outOfReach`: a network without a server for its chats, one that cannot connect
// Version: 0.1.1 - `searchable`: SearchMessages by reading its history
// Version: 0.1.0
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
#pragma once

#include "UltraIM/UltraIMCore.h"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class FakeProvider : public IUltraIMProviderPlugin {
public:
    explicit FakeProvider(std::string id, bool connected = true)
        : id_(std::move(id)), connected_(connected) {}

    std::string GetProviderId() const override { return id_; }
    std::string GetDisplayName() const override { return "Fake " + id_; }
    std::string GetVersion() const override { return "1.0"; }
    UltraIMCapabilityFlags GetCapabilities() const override {
        auto flags = UltraIMCapabilityFlags::TextMessages | UltraIMCapabilityFlags::VoiceCalls;
        if (peerToPeer) flags = flags | UltraIMCapabilityFlags::PeerToPeer;
        if (editable) flags = flags | UltraIMCapabilityFlags::EditMessage | UltraIMCapabilityFlags::ImageMessages;
        return searchable ? flags | UltraIMCapabilityFlags::SearchMessages : flags;
    }
    UltraIMLoginType GetLoginType() const override { return UltraIMLoginType::KeyPair; }

    UltraIMResult Initialize(const UltraIMConfig& config, UltraIMEventSink sink) override {
        (void)config;
        sink_ = std::move(sink);
        return UltraIMResult::Ok();
    }
    void Shutdown() override { shutDown = true; }

    void SignIn(const UltraIMCredentials& credentials, UltraIMResultCallback onResult) override {
        (void)credentials;
        connected_ = true;
        onResult(UltraIMResult::Ok());
    }
    void SignOut() override { connected_ = false; }
    UltraIMConnectionState GetConnectionState() const override {
        if (outOfReach) return UltraIMConnectionState::Error;
        return connected_ ? UltraIMConnectionState::Connected : UltraIMConnectionState::Disconnected;
    }

    void FetchConversations(UltraIMConversationsCallback onResult) override {
        onResult(UltraIMResult::Ok(), conversations);
    }
    void FetchMessages(const std::string& conversationId, const std::string& beforeMessageId, int limit,
                       UltraIMMessagesCallback onResult) override {
        (void)beforeMessageId; (void)limit;
        UltraIMMessage message;
        message.messageId = "h1";
        message.conversationId = conversationId;
        message.text = "history";
        onResult(UltraIMResult::Ok(), {message});
    }

    // With `searchable`: its one-message history, read as a provider
    // without a search of its own would.
    void SearchMessages(const UltraIMMessageSearch& search, UltraIMSearchCallback onResult) override {
        if (!searchable) return IUltraIMProviderPlugin::SearchMessages(search, onResult);
        UltraIM_SearchByFetching(
            [this](const std::string& conversationId, const std::string& before, int limit, UltraIMMessagesCallback done) {
                if (!before.empty()) return done(UltraIMResult::Ok(), {});
                FetchMessages(conversationId, before, limit, done);
            },
            search, onResult);
    }

    UltraIMResult SendText(const std::string& conversationId, const std::string& text,
                           const UltraIMSendOptions& options) override {
        std::lock_guard<std::mutex> lock(mutex);
        lastConversation = conversationId;
        lastText = text;
        lastClientId = options.clientMessageId;
        return UltraIMResult::Ok();
    }
    // With `editable`: a picture as a text is, and what it was asked to
    // change - {message id, new words}, answered with `editAnswer`.
    UltraIMResult SendImage(const std::string& conversationId, const std::string& localPath, const std::string& caption,
                            const UltraIMSendOptions& options) override {
        if (!editable) return IUltraIMProviderPlugin::SendImage(conversationId, localPath, caption, options);
        if (whileSending) whileSending();
        return SendText(conversationId, caption, options);
    }
    UltraIMResult EditMessage(const std::string& conversationId, const std::string& messageId,
                              const std::string& newText) override {
        if (!editable) return IUltraIMProviderPlugin::EditMessage(conversationId, messageId, newText);
        std::lock_guard<std::mutex> lock(mutex);
        edits.emplace_back(messageId, newText);
        return editAnswer;
    }
    UltraIMEditSupport GetEditSupport() const override { return support; }

    bool CanCall(const std::string& conversationId, bool video) const override {
        (void)video;
        return conversationId == "direct";
    }
    UltraIMResult StartCall(const std::string& conversationId, bool video, std::string& outCallId) override {
        (void)video;
        outCallId = "call-" + conversationId;
        return UltraIMResult::Ok();
    }

    void FetchSharedCredentials(const std::string& forProviderId, UltraIMSharedCredentialsCallback onResult) override {
        if (forProviderId != "telegram")
            return onResult(UltraIMResult::Error(UltraIMResultCode::NotFound, "none for " + forProviderId), {});
        UltraIMCredentials c;
        c.apiId = "1017053";
        c.apiHash = "0123456789abcdef0123456789abcdef";
        onResult(UltraIMResult::Ok(), c);
    }

    void Raise(const UltraIMEvent& event) {
        if (sink_) sink_(event);
    }

    std::vector<UltraIMConversation> conversations;
    std::atomic<bool> shutDown{false};
    bool searchable = false;
    bool peerToPeer = false;
    std::atomic<bool> outOfReach{false};
    bool editable = false;
    UltraIMEditSupport support;
    UltraIMResult editAnswer = UltraIMResult::Ok();
    std::vector<std::pair<std::string, std::string>> edits;
    std::function<void()> whileSending;     // runs inside SendImage
    std::mutex mutex;
    std::string lastConversation, lastText, lastClientId;

private:
    std::string id_;
    std::atomic<bool> connected_;
    UltraIMEventSink sink_;
};

// For the test of a real provider, which is used without the manager: a
// picture `clientId` it is about to send with the caption `from` has `to` by
// the time it is up. The provider asks for the words then
// (UltraIM_WordsToSend), under its own id - which a fake one has here.
inline bool ChangeOnTheWay(const std::string& providerId, const std::string& conversationId,
                           const std::string& clientId, const std::string& from, const std::string& to) {
    UltraIM_Initialize();
    if (!UltraIM_HasProvider(providerId)) {
        auto stand = std::make_shared<FakeProvider>(providerId);
        stand->editable = true;
        stand->support.lateWords = true;
        if (!UltraIM_RegisterProvider(stand)) return false;
    }
    UltraIMMessage message;
    message.providerId = providerId;
    message.conversationId = conversationId;
    message.clientMessageId = message.messageId = clientId;
    message.type = UltraIMMessageType::Image;
    message.text = from;
    message.isOwn = true;
    message.deliveryStatus = UltraIMDeliveryStatus::Sending;
    UltraIM_AnnounceMessage(providerId, message);
    return static_cast<bool>(UltraIM_EditMessage(providerId, conversationId, clientId, to));
}
