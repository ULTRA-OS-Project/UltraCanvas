// Apps/ChatCube/ui/ChatCubeKeptChats.h
// The kept chats on disk: the messages of the chats opened lately (and the
// newest few, fetched in the background), so they open at once after a
// restart too; and the chats' drafts - what each composer held, words, a
// reply and the files waiting - so nothing written is lost by closing. The
// file is encrypted (XChaCha20-Poly1305, UltraCrypt) with a random key kept
// beside it, readable by its owner only - the posture of
// UltraVault's DeviceKeyVault and ChatCube's own sign-in without a password:
// what the disk holds is not readable as text, and the key is as safe as the
// user's account on this computer. A ChatCube signed in with a password or a
// code keeps none on disk (the window asks KeptChatsFile only then).
//
//   <data folder>/cache/kept/chats.bin   "CCKEPT1\n", the nonce, the sealed JSON
//   <data folder>/cache/kept/chats.key   the 32-byte key (owner-only)
//
// Version: 0.1.1 - KeptDraft: the chats' drafts, in the same sealed file
// Version: 0.1.0
// Last Modified: 2026-12-16
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraIM/UltraIMTypes.h"

#include <utility>
#include <string>
#include <vector>

namespace ChatCube {

// Each chat (its conversation id, its messages oldest first), the one looked
// at longest ago first.
using KeptMessages = std::vector<std::pair<std::string, std::vector<UltraIMMessage>>>;

// A chat's draft: what its composer held.
struct KeptDraft {
    std::string conversationId;
    std::string text;
    UltraIMMessage replyTo;                             // the message answered (none: no messageId)
    std::vector<std::pair<std::string, bool>> files;    // waiting in the strip: path, made by ChatCube
};
using KeptDrafts = std::vector<KeptDraft>;

class KeptChatsFile {
public:
    // The folder the two files are in (made when saving).
    explicit KeptChatsFile(std::string folder) : folder_(std::move(folder)) {}

    // This build can encrypt (UltraCrypt with its backend).
    static bool Available();

    // Writes every chat, replacing the file whole (a new file, then renamed
    // over the old one). False when it could not: nothing is changed then.
    bool Save(const KeptMessages& chats, const KeptDrafts& drafts = {}) const;
    // Reads the file; an absent, altered or unreadable one is no chats and
    // no drafts. A draft's file that has gone since is left out of it.
    bool Load(KeptMessages& chats, KeptDrafts* drafts = nullptr) const;
    // The file and its key go (signed in with a password since, or signed out).
    void Remove() const;

private:
    std::string folder_;
};

} // namespace ChatCube
