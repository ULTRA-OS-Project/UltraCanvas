// Plugins/UltraIM/direct/DirectSpareDevices.cpp
// ChatCube Direct - the spare key between the owner's devices, and the device
// that becomes the main one with it
//
// DirectSpareKey.h says what a spare key is. This file is how it gets where
// it is kept, and what happens when it is used:
//
//   made     on the main device. MakeSpareKey draws the six words and shows
//            them; GiveSpareKey has them typed back - a passphrase nobody
//            wrote down opens nothing - and only then encrypts the ID's key
//            under them and seals the copy for the one device that is to
//            keep it, in the session the two have ({"type": "spare"}). The
//            words are kept nowhere.
//   kept     the device stores the copy in its vault and says so
//            ("spare-kept"). It takes one from its ID's main device alone,
//            and only when it keeps none: a second one would replace the
//            first, and the main device that sends it may be the one in the
//            wrong hands - whoever holds it would swap the owner's copy for
//            one whose words they know. The owner deletes the old one at the
//            device first (DeleteSpareKey, "spare-gone").
//   used     BecomeMainDevice opens the copy with the passphrase, checks
//            that the key is the ID's, and writes a "main" entry that names
//            this device's own key into the ID's list - which the ID's key
//            signs, so nobody without it can. The device that was main is
//            off the list with that entry. This device keeps its key, its
//            sessions and its chats: to everybody else it is the device it
//            was, and now the main one.
//
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraCanvas Framework

#include "DirectProvider.h"
#include "DirectShared.h"
#include "DirectSpareKey.h"

#include "UltraIM/UltraIMCore.h"

#include <utility>

namespace UltraIMDirect {

using UltraCanvas::JSONValue;

namespace {

const char* const kMainOnly = "A spare key is made on your main device - this is a linked device";
const char* const kNoSpare = "This device keeps no spare key";

} // namespace

// ============================================================================
// MADE, ON THE MAIN DEVICE
// ============================================================================

void DirectProvider::MakeSpareKey(const std::string& deviceId, UltraIMSpareKeyCallback onResult) {
    if (!onResult) return;
    auto refuse = [onResult](UltraIMResultCode code, const std::string& text) {
        onResult(UltraIMResult::Error(code, text), {});
    };
    if (!identity_.IsKnown()) return refuse(UltraIMResultCode::NotAuthenticated, "Not signed in");
    if (!identity_.IsValid()) return refuse(UltraIMResultCode::PermissionDenied, kMainOnly);
    const DeviceListState list = GetOwnDevices();
    if (deviceId == GetDeviceId() || !list.Has(deviceId))
        return refuse(UltraIMResultCode::InvalidArgument,
                      "A spare key is kept by one of your linked devices - not by the main device, which holds "
                      "the key itself");
    std::vector<std::string> words;
    if (!DrawSpareWords(words))
        return refuse(UltraIMResultCode::PluginError, "No passphrase could be drawn on this computer");
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        spareWords_ = words;
        spareFor_ = deviceId;
    }
    onResult(UltraIMResult::Ok(), words);
}

void DirectProvider::GiveSpareKey(const std::string& typedPassphrase, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (!identity_.IsValid()) return finish(UltraIMResult::Error(UltraIMResultCode::PermissionDenied, kMainOnly));
    std::vector<std::string> shown, typed;
    std::string device, problem;
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        shown = spareWords_;
        device = spareFor_;
    }
    if (shown.empty() || device.empty())
        return finish(UltraIMResult::Error(UltraIMResultCode::InvalidState, "Make the spare key first"));
    if (!ReadSpareWords(typedPassphrase, typed, problem))
        return finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed, problem));
    if (typed != shown)
        return finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed,
                                           "These are not the six words that were shown, in their order - compare "
                                           "them with what you wrote down"));
    if (!GetOwnDevices().Has(device))
        return finish(UltraIMResult::Error(UltraIMResultCode::NotFound,
                                           "That device is not one of this ChatCube ID's devices any more"));
    // The key is stretched from the words (Argon2id): a moment, on the worker.
    Enqueue([this, typed, device, finish]() {
        std::string copy, error;
        if (!SealSpareKey(identity_, device, typed, NowMs(), copy, error))
            return finish(UltraIMResult::Error(UltraIMResultCode::PluginError, error));
        {
            std::lock_guard<std::mutex> lock(accountMutex_);
            spareWords_.clear();
            spareFor_.clear();
        }
        JSONValue body = JSONValue::MakeObject();
        body.Set("type", JSONValue("spare"));
        body.Set("copy", JSONValue(copy));
        QueueBody(kDirectConversation, {DeviceAddress(identity_.userId, device)},
                  "o-" + UltraIM_NewClientMessageId(), UltraCanvas::JSON::Serialize(body), NowMs());
        start_.Set("spare_pending", device);
        finish(UltraIMResult::Ok());
        TellDevices();
    });
}

// ============================================================================
// KEPT, ON A LINKED DEVICE
// ============================================================================

bool DirectProvider::HandleSpareBody(const Envelope& envelope, const JSONValue& body) {
    const std::string type = body["type"].GetString();
    if (type != "spare" && type != "spare-kept" && type != "spare-gone") return false;
    const std::string sender = DeviceAddress(envelope.from, envelope.fromDevice);
    const DeviceListState list = GetOwnDevices();
    if (type == "spare") {
        // From the ID's main device alone, to a linked one: nobody else has
        // the key a copy is of.
        if (!IsLinkedDevice() || envelope.fromDevice != list.mainDevice) return true;
        const std::string copy = body["copy"].GetString();
        SpareKeyNote note;
        bool kept = false;
        std::string why;
        std::string held;
        {
            std::lock_guard<std::mutex> lock(accountMutex_);
            held = spareCopy_;
        }
        SpareKeyNote mine;
        const bool keepsOne = !held.empty() && ReadSpareKeyNote(held, mine) && mine.userId == identity_.userId &&
                              mine.deviceId == GetDeviceId();
        if (!ReadSpareKeyNote(copy, note) || note.userId != identity_.userId || note.deviceId != GetDeviceId()) {
            why = "not-this";
        } else if (keepsOne) {
            // Not replaced on the main device's word alone.
            why = "has-one";
        } else {
            std::string back;
            WithVault([&](UltraVault::DeviceKeyVault& v) { v.Store("spare", copy); });
            WithVault([&](UltraVault::DeviceKeyVault& v) { v.Retrieve("spare", back); });
            kept = back == copy;
            if (kept) {
                std::lock_guard<std::mutex> lock(accountMutex_);
                spareCopy_ = copy;
            } else {
                why = "not-stored";
            }
        }
        JSONValue answer = JSONValue::MakeObject();
        answer.Set("type", JSONValue("spare-kept"));
        answer.Set("id", JSONValue(envelope.id));
        answer.Set("kept", JSONValue(kept));
        answer.Set("why", JSONValue(why));
        QueueBody(kDirectConversation, {sender}, "o-" + UltraIM_NewClientMessageId(),
                  UltraCanvas::JSON::Serialize(answer), NowMs());
        if (kept) TellDevices();
        return true;
    }
    // What a linked device says back, on the main device.
    if (!identity_.IsValid() || !list.Has(envelope.fromDevice)) return true;
    if (type == "spare-kept") {
        store_.RemoveOutbox(body["id"].GetString(), sender);
        if (start_.Get("spare_pending") != envelope.fromDevice) return true;
        start_.Set("spare_pending", std::string());
        if (body["kept"].GetBoolean(false)) {
            start_.Set("spare_device", envelope.fromDevice);
            TellDevices();
        } else if (body["why"].GetString() == "has-one") {
            TellDevices("That device keeps a spare key already, and did not take the new one. Delete the old one "
                        "there first - Settings > Networks > Devices on that device - then make a new one here.");
        } else {
            TellDevices("That device could not keep the spare key. Make a new one.");
        }
    } else if (start_.Get("spare_device") == envelope.fromDevice) {
        start_.Set("spare_device", std::string());
        TellDevices();
    }
    return true;
}

void DirectProvider::DeleteSpareKey(UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (!GetDeviceSafety().keepsSpareKey)
        return finish(UltraIMResult::Error(UltraIMResultCode::NotFound, kNoSpare));
    bool gone = false;
    WithVault([&](UltraVault::DeviceKeyVault& v) { gone = v.Remove("spare") || !v.Has("spare"); });
    if (!gone)
        return finish(UltraIMResult::Error(UltraIMResultCode::PluginError,
                                           "The spare key could not be deleted from the key vault"));
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        spareCopy_.clear();
    }
    // The main device is told, so that it does not count on a copy that is
    // not there (it shows which device keeps one).
    const std::string main = GetOwnDevices().mainDevice;
    if (!main.empty() && main != GetDeviceId()) {
        JSONValue body = JSONValue::MakeObject();
        body.Set("type", JSONValue("spare-gone"));
        QueueBody(kDirectConversation, {DeviceAddress(identity_.userId, main)}, "o-" + UltraIM_NewClientMessageId(),
                  UltraCanvas::JSON::Serialize(body), NowMs());
    }
    TellDevices();
    finish(UltraIMResult::Ok());
}

// ============================================================================
// USED: THIS DEVICE BECOMES THE MAIN ONE
// ============================================================================

void DirectProvider::BecomeMainDevice(const std::string& passphrase, UltraIMResultCallback onResult) {
    auto finish = [onResult](const UltraIMResult& r) { if (onResult) onResult(r); };
    if (!IsLinkedDevice() || !GetDeviceSafety().keepsSpareKey)
        return finish(UltraIMResult::Error(UltraIMResultCode::NotFound, kNoSpare));
    std::vector<std::string> words;
    std::string problem, copy;
    if (!ReadSpareWords(passphrase, words, problem))
        return finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed, problem));
    {
        std::lock_guard<std::mutex> lock(accountMutex_);
        copy = spareCopy_;
    }
    // Stretching the words takes a moment (Argon2id): on the worker.
    Enqueue([this, words, copy, finish]() {
        Identity id;
        switch (OpenSpareKey(copy, identity_.userId, GetDeviceId(), words, id)) {
            case SpareKeyOpened::Yes:
                break;
            case SpareKeyOpened::WrongWords:
                return finish(UltraIMResult::Error(UltraIMResultCode::AuthFailed,
                                                   "That passphrase does not open the spare key - look at the words "
                                                   "and their order"));
            case SpareKeyOpened::NotThis:
                return finish(UltraIMResult::Error(UltraIMResultCode::PluginError,
                                                   "The spare key kept here is not this ChatCube ID's"));
        }
        BecomeMainWith(std::move(id), finish);
    });
}

void DirectProvider::BecomeMainWith(Identity id, std::function<void(const UltraIMResult&)> finish) {
    // Whose key it is: the ID's own, or nothing is written with it.
    if (!id.IsValid() || id.userId != identity_.userId || id.signPublic != identity_.signPublic)
        return finish(UltraIMResult::Error(UltraIMResultCode::PluginError, "That is not this ChatCube ID's key"));
    auto shared = std::make_shared<Identity>(std::move(id));
    // The ID's key is this device's to hold from here on: kept as a main
    // device keeps it, and the session begun anew as one - on the worker,
    // which is where a session is ended.
    auto settle = [this, shared, finish]() {
        Enqueue([this, shared, finish]() {
            SignOut();
            identity_ = std::move(*shared);
            if (!SaveIdentity()) {
                // Back to what the vault says this device is.
                Identity known;
                known.signPublic = identity_.signPublic;
                known.userId = identity_.userId;
                identity_ = std::move(known);
                return finish(UltraIMResult::Error(UltraIMResultCode::PluginError,
                                                   "The ChatCube ID's key could not be stored in the key vault"));
            }
            WithVault([](UltraVault::DeviceKeyVault& v) {
                v.Remove("linked");
                v.Remove("spare");
            });
            {
                std::lock_guard<std::mutex> lock(accountMutex_);
                spareCopy_.clear();
            }
            SignInNow(UltraIMCredentials(), [this, finish](const UltraIMResult& r) {
                finish(r);
                TellDevices();
            });
        });
    };
    const std::string mine = GetDeviceId();
    // Written already - by an attempt that did not get to keep the key: the
    // list says this is the main device, and now it is.
    if (GetOwnDevices().mainDevice == mine) return settle();
    const Identity& device = device_;
    WriteOwnEntry([shared, &device](const DeviceListState& list, DeviceEntry& entry, std::string& error) {
        if (!MakeDeviceEntry(*shared, list, "main", device.signPublic, NowMs(), entry)) {
            error = "The entry that makes this the main device could not be signed";
            return false;
        }
        return true;
    }, 3, [settle, finish](const UltraIMResult& r) {
        if (!r) return finish(r);
        settle();
    });
}

} // namespace UltraIMDirect
