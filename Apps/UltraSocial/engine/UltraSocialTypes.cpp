// Apps/UltraSocial/engine/UltraSocialTypes.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraSocialTypes.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <cctype>

using UltraCanvas::Tr;

namespace UltraSocial {

std::string ToString(SocialNetwork network) {
    switch (network) {
        case SocialNetwork::Mastodon: return "mastodon";
        case SocialNetwork::Bluesky:  return "bluesky";
        case SocialNetwork::Telegram: return "telegram";
        case SocialNetwork::Reddit:   return "reddit";
        case SocialNetwork::X:        return "x";
        case SocialNetwork::LinkedIn: return "linkedin";
        case SocialNetwork::Facebook: return "facebook";
        case SocialNetwork::Discord:  return "discord";
    }
    return "mastodon";
}

SocialNetwork SocialNetworkFromString(const std::string& s) {
    if (s == "bluesky")  return SocialNetwork::Bluesky;
    if (s == "telegram") return SocialNetwork::Telegram;
    if (s == "reddit")   return SocialNetwork::Reddit;
    if (s == "x")        return SocialNetwork::X;
    if (s == "linkedin") return SocialNetwork::LinkedIn;
    if (s == "facebook") return SocialNetwork::Facebook;
    if (s == "discord")  return SocialNetwork::Discord;
    return SocialNetwork::Mastodon;
}

std::string NetworkDisplayName(SocialNetwork network) {
    switch (network) {
        case SocialNetwork::Mastodon: return "Mastodon";
        case SocialNetwork::Bluesky:  return "Bluesky";
        case SocialNetwork::Telegram: return "Telegram";
        case SocialNetwork::Reddit:   return "Reddit";
        case SocialNetwork::X:        return "X";
        case SocialNetwork::LinkedIn: return "LinkedIn";
        case SocialNetwork::Facebook: return Tr("Facebook Page");
        case SocialNetwork::Discord:  return "Discord";
    }
    return Tr("Network");
}

std::string MakeAccountId(SocialNetwork network,
                          const std::string& a,
                          const std::string& b) {
    std::string id = ToString(network);
    for (const std::string* part : {&a, &b}) {
        if (part->empty()) continue;
        id += '-';
        for (unsigned char c : *part) {
            if (std::isalnum(c) || c == '.' || c == '_' || c == '-') {
                id += static_cast<char>(std::tolower(c));
            } else {
                id += '-';
            }
        }
    }
    return id;
}

} // namespace UltraSocial
