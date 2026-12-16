// Apps/UltraNewsAdmin/core/NewsAdminClient.h
// The client side of ULTRA OS News for the team: the posts the desktop's
// ULTRA OS News widget shows, written, scheduled, pinned, published and
// withdrawn. The service is part of the UltraStore portal
// (Server/UltraStorePortal, its README's "ULTRA OS News", under
// <store root>/news/v1/admin/); an operator signs in there with the account
// they have at the portal (UltraFeedback::AdminClient::SignIn - the same
// session UltraFeedback Admin uses) and sends the session as the bearer.
//
// A post has pictures: one can be its cover (on top of its page, in the
// feeds, beside a pinned post in the widget), any can stand in its text on a
// line of its own, `![caption](picture:12)` (BlocksOf reads them as the
// news page does).
//
// The HTTP call is UltraAccount's (a function the caller may hand in), so a
// test answers from a map and nothing here touches the network in a test.
//
// Version: 0.2.1 - Picture::widgetUrl (small is a <windows.h> macro)
// Version: 0.2.0 - pictures: the cover and the pictures in the text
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

// A picture of a post, as the service converted it: all WebP.
struct Picture {
    int64_t id = 0;
    std::string caption;
    int width = 0, height = 0;
    std::string url;      // the largest file
    std::string thumb;    // 320 px wide: an editor, a list
    std::string widgetUrl; // 144 px wide: the widget ("small" in the JSON)
    std::string markup;   // the line that puts it in the text: ![caption](picture:12)
};

struct Post {
    int64_t id = 0;                 // 0: not saved yet
    std::string slug;               // its address: <store>/news/<slug>/
    std::string title, summary, body;
    std::string category = "announcement";
    std::string link;               // "Read more at": where the widget leads instead of the post's page; "" none
    bool pinned = false;
    std::string publishedAt;        // ISO 8601 in UTC, "2026-12-16T10:00:00Z"; "" a draft
    std::string expiresAt;          // ISO 8601 in UTC; "" never
    int64_t cover = 0;              // the id of the picture that is its cover; 0 none
    std::vector<Picture> pictures;  // read only: changed with AddPicture / DeletePicture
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

    // ----- pictures -----
    // A picture for a saved post: a PNG, JPEG or WebP file's bytes; the
    // file's name says which (the service checks it from the bytes).
    Result<Picture> AddPicture(int64_t postId, const std::string& bytes, const std::string& fileName,
                               const std::string& caption) const;
    Result<Picture> SetCaption(int64_t pictureId, const std::string& caption) const;
    // A picture removed; when it was the cover the post has none.
    Result<Done> DeletePicture(int64_t pictureId) const;
    // One of the post's pictures made its cover (0: none); nothing else changes.
    Result<Post> SetCover(int64_t postId, int64_t pictureId) const;
    // A picture's file (its url, thumb or small): the bytes; the files are
    // public, so no bearer goes with it.
    Result<std::string> Fetch(const std::string& url) const;

    // The body Save sends (for the test).
    static std::string SaveBody(const Post& post, bool publishNow);
    // The multipart/form-data AddPicture sends, and its content type.
    static std::string PictureBody(const std::string& boundary, const std::string& bytes, const std::string& fileName,
                                   const std::string& caption);

private:
    Result<std::string> Ask(const std::string& method, const std::string& path, const std::string& jsonBody = {},
                            const std::string& contentType = {}) const;

    std::string url_, token_;
    HttpCall call_;
};

// Reads a post as the service answers it.
std::optional<Post> ParsePost(const std::string& json);

// The picture types a post takes, by a file's name: "image/png",
// "image/jpeg", "image/webp"; "" for anything else.
std::string PictureTypeOf(const std::string& fileName);

// ----- the text as the news page draws it -----
// A paragraph (an empty line starts the next; a single line break stays in
// it), or a picture standing on a line of its own: ![caption](picture:12).
struct TextBlock {
    bool picture = false;
    std::string text;      // a paragraph's text
    int64_t pictureId = 0; // a picture's id
    std::string caption;   // a picture's caption as the line gives it
};
std::vector<TextBlock> BlocksOf(const std::string& body);
// The line that puts a picture in the text.
std::string PictureLine(int64_t pictureId, const std::string& caption);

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
