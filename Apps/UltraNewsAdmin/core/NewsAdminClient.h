// Apps/UltraNewsAdmin/core/NewsAdminClient.h
// The client side of ULTRA OS News for the team: the posts the desktop's
// ULTRA OS News widget shows, written, scheduled, pinned, published and
// withdrawn. The service is part of the UltraStore portal
// (Server/UltraStorePortal, its README's "ULTRA OS News", under
// <store root>/news/v1/admin/); an operator signs in there with the account
// they have at the portal (UltraFeedback::AdminClient::SignIn - the same
// session UltraFeedback Admin uses) and sends the session as the bearer.
//
// The HTTP call is UltraAccount's (a function the caller may hand in), so a
// test answers from a map and nothing here touches the network in a test.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRANEWSADMIN_NEWSADMINCLIENT_H
#define ULTRANEWSADMIN_NEWSADMINCLIENT_H

#include "UltraAccountClient.h"

#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <vector>

namespace UltraNewsAdmin {

using UltraAccount::Done;
using UltraAccount::Error;
using UltraAccount::HttpCall;
using UltraAccount::HttpReply;
using UltraAccount::Result;

// The news service the project runs, and where an operator signs in.
inline constexpr const char* kDefaultServiceUrl = "https://store.ultraos.eu/news";
inline constexpr const char* kDefaultSignInUrl = "https://store.ultraos.eu";

// The categories a post has, in the order the editor offers them (the
// service's Post.CATEGORIES).
const std::vector<std::string>& Categories();
// The states a post is in: draft, scheduled, live, ended.
const std::vector<std::string>& States();

struct Post {
    int64_t id = 0;                 // 0: not saved yet
    std::string slug;               // its address: <store>/news/<slug>/
    std::string title, summary, body;
    std::string category = "announcement";
    std::string link;               // "Read more at": where the widget leads instead of the post's page; "" none
    bool pinned = false;
    std::string publishedAt;        // ISO 8601 in UTC, "2026-12-16T10:00:00Z"; "" a draft
    std::string expiresAt;          // ISO 8601 in UTC; "" never
    // As the service answers them (read only):
    std::string state;              // draft, scheduled, live, ended
    std::string url;                // the post's own page
    std::string author, created, updated;

    bool Readable() const { return state == "live" || state == "ended"; }
};

// Who the bearer is, and whether the role writes the news (news.post).
struct NewsStaff {
    std::string id, name, role;
    bool mayWrite = false;
};

// What the list is asked for; empty is every one.
struct PostFilter {
    std::string state, category, query;
};

class NewsAdminClient {
public:
    NewsAdminClient(std::string serviceUrl, std::string token, HttpCall call = UltraAccount::UltraNetCall());

    const std::string& Url() const { return url_; }

    Result<NewsStaff> Me() const;
    // Every post, the drafts and the scheduled ones too, the newest first.
    Result<std::vector<Post>> Posts(const PostFilter& filter = {}) const;
    Result<Post> Get(int64_t id) const;
    // A new post (`post.id` 0) or the changes to one; `publishNow` publishes
    // it at once when it is not published yet.
    Result<Post> Save(const Post& post, bool publishNow = false) const;
    Result<Post> Publish(int64_t id) const;
    Result<Post> Unpublish(int64_t id) const;
    Result<Done> Delete(int64_t id) const;

    // The body Save sends (for the test).
    static std::string SaveBody(const Post& post, bool publishNow);

private:
    Result<std::string> Ask(const std::string& method, const std::string& path, const std::string& jsonBody = {}) const;

    std::string url_, token_;
    HttpCall call_;
};

// Reads a post as the service answers it.
std::optional<Post> ParsePost(const std::string& json);

// ----- times -----
// The service speaks UTC; a person types and reads their own local time.
// "2026-12-16T10:00:00Z" -> seconds since 1970; nullopt for what is no such time.
std::optional<std::time_t> ParseIsoUtc(const std::string& iso);
std::string FormatIsoUtc(std::time_t when);                       // -> "2026-12-16T10:00:00Z"
// What the editor's field shows: "2026-12-16 11:00" in the machine's zone; "" for "".
std::string LocalFieldOf(const std::string& iso);
// What a person typed ("2026-12-16 11:00", "2026-12-16T11:00", "2026-12-16")
// in the machine's zone -> ISO UTC; "" for an empty field; nullopt for what
// is no time.
std::optional<std::string> IsoOfLocalField(const std::string& field);

// What ULTRA OS News Admin keeps between runs, in its data folder
// (<data>/UltraNewsAdmin/settings.json, the user's alone: the token acts
// for the team).
struct NewsAdminSettings {
    std::string url = kDefaultServiceUrl;
    std::string signInUrl = kDefaultSignInUrl;
    std::string token;
    std::string email;              // the account last signed in with, to fill the form

    static std::string DefaultPath();
    static NewsAdminSettings Load(const std::string& pathUtf8 = DefaultPath());
    bool Save(const std::string& pathUtf8 = DefaultPath()) const;
    // The environment over the file: ULTRANEWS_ADMIN_URL, _SIGNIN_URL, _TOKEN.
    NewsAdminSettings WithEnvironment() const;
};

} // namespace UltraNewsAdmin

#endif // ULTRANEWSADMIN_NEWSADMINCLIENT_H
