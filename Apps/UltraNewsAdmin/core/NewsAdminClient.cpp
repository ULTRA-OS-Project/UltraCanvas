// Apps/UltraNewsAdmin/core/NewsAdminClient.cpp
// Version: 0.2.1
// Author: UltraCanvas Framework / ULTRA OS
#include "NewsAdminClient.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using UltraCanvas::JSONValue;
using UltraCanvas::Tr;

namespace UltraNewsAdmin {

namespace {

std::string TrimSlash(std::string s) {
    while (!s.empty() && s.back() == '/') s.pop_back();
    return s;
}

std::string Escaped(const std::string& text) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : text) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += static_cast<char>(c);
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

void AddQuery(std::string& path, const std::string& name, const std::string& value) {
    if (value.empty()) return;
    path += path.find('?') == std::string::npos ? '?' : '&';
    path += name + "=" + Escaped(value);
}

std::string Serialize(const JSONValue& v) {
    return UltraCanvas::JSON::Serialize(v, UltraCanvas::JSONSerializeOptions());
}

std::optional<JSONValue> ParseObject(const std::string& body) {
    UltraCanvas::JSONParseResult parse;
    JSONValue v = UltraCanvas::JSON::Parse(body, &parse);
    if (!parse.success || !v.IsObject()) return std::nullopt;
    return v;
}

Error ParseError() {
    return Error{"parse", Tr("The news service's answer could not be read"), 0};
}

Picture PictureOf(const JSONValue& v) {
    Picture p;
    p.id = v.Get("id").GetInteger(0);
    p.caption = v.Get("caption").GetString();
    p.width = static_cast<int>(v.Get("width").GetInteger(0));
    p.height = static_cast<int>(v.Get("height").GetInteger(0));
    p.url = v.Get("url").GetString();
    p.thumb = v.Get("thumb").GetString();
    p.widgetUrl = v.Get("small").GetString();
    p.markup = v.Get("markup").GetString();
    return p;
}

Post PostOf(const JSONValue& v) {
    Post p;
    p.id = v.Get("id").GetInteger(0);
    p.slug = v.Get("slug").GetString();
    p.title = v.Get("title").GetString();
    p.summary = v.Get("summary").GetString();
    p.body = v.Get("body").GetString();
    p.category = v.Get("category").GetString("announcement");
    // `link` is where "Read more" leads, the post's own page when it names
    // none; `own_link` is what was typed.
    p.link = v.Get("own_link").GetString();
    p.pinned = v.Get("pinned").GetBoolean(false);
    p.publishedAt = v.Get("published").GetString();
    p.expiresAt = v.Get("expires").GetString();
    p.state = v.Get("state").GetString();
    p.url = v.Get("url").GetString();
    p.author = v.Get("author").GetString();
    p.created = v.Get("created").GetString();
    p.updated = v.Get("updated").GetString();
    p.cover = v.Get("cover").GetInteger(0);
    if (p.cover == 0 && v.Get("image").IsObject()) p.cover = v.Get("image").Get("id").GetInteger(0);
    for (const JSONValue& picture : v.Get("pictures").GetElements()) p.pictures.push_back(PictureOf(picture));
    return p;
}

Result<Picture> PictureResult(const Result<std::string>& body) {
    if (!body) return Result<Picture>::Fail(body.error);
    std::optional<JSONValue> v = ParseObject(body.Value());
    if (!v) return Result<Picture>::Fail(ParseError());
    return Result<Picture>::Succeed(PictureOf(*v));
}

std::string PicturePath(int64_t id) {
    return "/v1/admin/pictures/" + std::to_string(id);
}

std::string Lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

Result<Post> PostResult(const Result<std::string>& body) {
    if (!body) return Result<Post>::Fail(body.error);
    std::optional<JSONValue> v = ParseObject(body.Value());
    if (!v) return Result<Post>::Fail(ParseError());
    return Result<Post>::Succeed(PostOf(*v));
}

std::string PostPath(int64_t id, const char* rest = "") {
    return "/v1/admin/posts/" + std::to_string(id) + rest;
}

// Days since 1970-01-01 of a civil date (Howard Hinnant's algorithm): UTC
// with no help from the C library, which has no portable timegm.
int64_t DaysFromCivil(int64_t y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

bool LocalTm(std::time_t when, std::tm& out) {
#ifdef _WIN32
    return localtime_s(&out, &when) == 0;
#else
    return localtime_r(&when, &out) != nullptr;
#endif
}

bool UtcTm(std::time_t when, std::tm& out) {
#ifdef _WIN32
    return gmtime_s(&out, &when) == 0;
#else
    return gmtime_r(&when, &out) != nullptr;
#endif
}

// "2026-12-16", then optionally "T" or " " and "11:00" or "11:00:00".
bool ReadDateTime(const std::string& text, int& y, int& mo, int& d, int& h, int& mi, int& s, size_t& used) {
    y = mo = d = h = mi = s = 0;
    int n = 0;
    if (std::sscanf(text.c_str(), "%4d-%2d-%2d%n", &y, &mo, &d, &n) != 3) return false;
    used = static_cast<size_t>(n);
    if (used < text.size() && (text[used] == 'T' || text[used] == ' ')) {
        int m = 0;
        if (std::sscanf(text.c_str() + used + 1, "%2d:%2d%n", &h, &mi, &m) == 2) {
            used += 1 + static_cast<size_t>(m);
            int k = 0;
            if (used < text.size() && text[used] == ':' && std::sscanf(text.c_str() + used + 1, "%2d%n", &s, &k) == 1)
                used += 1 + static_cast<size_t>(k);
        }
    }
    return mo >= 1 && mo <= 12 && d >= 1 && d <= 31 && h >= 0 && h <= 23 && mi >= 0 && mi <= 59 && s >= 0 && s <= 60;
}

std::string Trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

} // namespace

const std::vector<std::string>& Categories() {
    static const std::vector<std::string> list = {"announcement", "release", "update", "security", "event", "community"};
    return list;
}

const std::vector<std::string>& States() {
    static const std::vector<std::string> list = {"draft", "scheduled", "live", "ended"};
    return list;
}

std::optional<Post> ParsePost(const std::string& json) {
    std::optional<JSONValue> v = ParseObject(json);
    if (!v) return std::nullopt;
    return PostOf(*v);
}

// ===========================================================================
// The client
// ===========================================================================
NewsAdminClient::NewsAdminClient(std::string serviceUrl, std::string token, HttpCall call)
    : url_(TrimSlash(std::move(serviceUrl))), token_(std::move(token)), call_(std::move(call)) {}

Result<std::string> NewsAdminClient::Ask(const std::string& method, const std::string& path, const std::string& jsonBody,
                                         const std::string& contentType) const {
    if (token_.empty())
        return Result<std::string>::Fail(Error{"unauthorized", Tr("Sign in with your operator account first"), 401});
    const std::string type = !contentType.empty() ? contentType : jsonBody.empty() ? std::string() : "application/json";
    const HttpReply reply = call_({method, url_ + path, "Bearer " + token_, jsonBody, type});
    if (!reply.error.empty() && reply.status == 0)
        return Result<std::string>::Fail(Error{"network", Tr("The news service could not be reached"), 0});
    if (reply.status >= 200 && reply.status < 300) return Result<std::string>::Succeed(reply.body);
    Error error{"error", {}, reply.status};
    if (const std::optional<JSONValue> v = ParseObject(reply.body)) {
        const std::string code = v->Get("error").GetString();
        if (!code.empty()) error.code = code;
        error.message = v->Get("error_description").GetString();
    }
    if (error.message.empty()) error.message = Tr("The news service refused the request");
    return Result<std::string>::Fail(error);
}

Result<NewsStaff> NewsAdminClient::Me() const {
    const Result<std::string> body = Ask("GET", "/v1/admin/me");
    if (!body) return Result<NewsStaff>::Fail(body.error);
    std::optional<JSONValue> v = ParseObject(body.Value());
    if (!v) return Result<NewsStaff>::Fail(ParseError());
    NewsStaff staff;
    staff.id = v->Get("id").GetString();
    staff.name = v->Get("name").GetString();
    staff.role = v->Get("role").GetString();
    staff.mayWrite = v->Get("may_write").GetBoolean(false);
    return Result<NewsStaff>::Succeed(staff);
}

Result<std::vector<Post>> NewsAdminClient::Posts(const PostFilter& filter) const {
    using R = Result<std::vector<Post>>;
    std::string path = "/v1/admin/posts";
    AddQuery(path, "state", filter.state);
    AddQuery(path, "category", filter.category);
    AddQuery(path, "q", filter.query);
    const Result<std::string> body = Ask("GET", path);
    if (!body) return R::Fail(body.error);
    std::optional<JSONValue> v = ParseObject(body.Value());
    if (!v || !v->Get("posts").IsArray()) return R::Fail(ParseError());
    std::vector<Post> posts;
    for (const JSONValue& p : v->Get("posts").GetElements()) posts.push_back(PostOf(p));
    return R::Succeed(posts);
}

Result<Post> NewsAdminClient::Get(int64_t id) const {
    return PostResult(Ask("GET", PostPath(id)));
}

std::string NewsAdminClient::SaveBody(const Post& post, bool publishNow) {
    JSONValue body = JSONValue::MakeObject();
    body.Set("title", JSONValue(post.title));
    body.Set("summary", JSONValue(post.summary));
    body.Set("body", JSONValue(post.body));
    body.Set("category", JSONValue(post.category));
    body.Set("link", JSONValue(post.link));
    body.Set("pinned", JSONValue(post.pinned));
    // The address is the service's to make from the title when none is typed;
    // once published it keeps it whatever is sent.
    if (!post.slug.empty()) body.Set("slug", JSONValue(post.slug));
    body.Set("published_at", JSONValue(post.publishedAt));
    body.Set("expires_at", JSONValue(post.expiresAt));
    if (publishNow) body.Set("publish", JSONValue(true));
    body.Set("cover", post.cover > 0 ? JSONValue(static_cast<int64_t>(post.cover)) : JSONValue());
    return Serialize(body);
}

Result<Post> NewsAdminClient::Save(const Post& post, bool publishNow) const {
    const std::string body = SaveBody(post, publishNow);
    return PostResult(post.id == 0 ? Ask("POST", "/v1/admin/posts", body) : Ask("PUT", PostPath(post.id), body));
}

Result<Post> NewsAdminClient::Publish(int64_t id) const {
    return PostResult(Ask("POST", PostPath(id, "/publish"), "{}"));
}

Result<Post> NewsAdminClient::Unpublish(int64_t id) const {
    return PostResult(Ask("POST", PostPath(id, "/unpublish"), "{}"));
}

Result<Done> NewsAdminClient::Delete(int64_t id) const {
    const Result<std::string> body = Ask("DELETE", PostPath(id));
    if (!body) return Result<Done>::Fail(body.error);
    return Result<Done>::Succeed(Done{});
}

// ===========================================================================
// Pictures
// ===========================================================================
std::string PictureTypeOf(const std::string& fileName) {
    const std::string name = Lower(fileName);
    const size_t dot = name.rfind('.');
    const std::string ext = dot == std::string::npos ? std::string() : name.substr(dot + 1);
    if (ext == "png") return "image/png";
    if (ext == "jpg" || ext == "jpeg") return "image/jpeg";
    if (ext == "webp") return "image/webp";
    return {};
}

std::string NewsAdminClient::PictureBody(const std::string& boundary, const std::string& bytes, const std::string& fileName,
                                         const std::string& caption) {
    // The file's own name never reaches the server's storage (it names the
    // stored file by what the bytes are); only its ending is kept here.
    std::string type = PictureTypeOf(fileName);
    if (type.empty()) type = "application/octet-stream";
    const std::string ending = type == "image/jpeg" ? "jpg" : type == "image/webp" ? "webp" : "png";
    std::string out;
    out += "--" + boundary + "\r\n";
    out += "Content-Disposition: form-data; name=\"caption\"\r\n\r\n";
    out += caption + "\r\n";
    out += "--" + boundary + "\r\n";
    out += "Content-Disposition: form-data; name=\"image\"; filename=\"picture." + ending + "\"\r\n";
    out += "Content-Type: " + type + "\r\n\r\n";
    out += bytes + "\r\n";
    out += "--" + boundary + "--\r\n";
    return out;
}

Result<Picture> NewsAdminClient::AddPicture(int64_t postId, const std::string& bytes, const std::string& fileName,
                                            const std::string& caption) const {
    if (PictureTypeOf(fileName).empty())
        return Result<Picture>::Fail(Error{"invalid", Tr("A picture is a PNG, a JPEG or a WebP file."), 0});
    // A boundary that is not in the file: one made of the clock, tried longer until it is absent.
    std::string boundary = "UltraNewsAdmin" + std::to_string(static_cast<long long>(std::time(nullptr)));
    while (bytes.find(boundary) != std::string::npos) boundary += "x";
    return PictureResult(Ask("POST", PostPath(postId, "/pictures"), PictureBody(boundary, bytes, fileName, caption),
                             "multipart/form-data; boundary=" + boundary));
}

Result<Picture> NewsAdminClient::SetCaption(int64_t pictureId, const std::string& caption) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("caption", JSONValue(caption));
    return PictureResult(Ask("PUT", PicturePath(pictureId), Serialize(body)));
}

Result<Done> NewsAdminClient::DeletePicture(int64_t pictureId) const {
    const Result<std::string> body = Ask("DELETE", PicturePath(pictureId));
    if (!body) return Result<Done>::Fail(body.error);
    return Result<Done>::Succeed(Done{});
}

Result<Post> NewsAdminClient::SetCover(int64_t postId, int64_t pictureId) const {
    JSONValue body = JSONValue::MakeObject();
    body.Set("cover", pictureId > 0 ? JSONValue(static_cast<int64_t>(pictureId)) : JSONValue());
    return PostResult(Ask("PUT", PostPath(postId), Serialize(body)));
}

Result<std::string> NewsAdminClient::Fetch(const std::string& url) const {
    if (url.empty()) return Result<std::string>::Fail(Error{"error", Tr("The picture could not be read"), 0});
    const HttpReply reply = call_({"GET", url, "", "", ""});
    if (reply.status >= 200 && reply.status < 300 && !reply.body.empty()) return Result<std::string>::Succeed(reply.body);
    return Result<std::string>::Fail(Error{reply.status == 0 ? "network" : "error", Tr("The picture could not be read"), reply.status});
}

std::string PictureLine(int64_t pictureId, const std::string& caption) {
    std::string clean;
    for (char c : caption) clean += (c == ']' || c == '\n' || c == '\r') ? ' ' : c;
    return "![" + Trimmed(clean) + "](picture:" + std::to_string(pictureId) + ")";
}

namespace {
// "![caption](picture:12)" -> 12 and the caption; false for any other line.
bool ReadPictureLine(const std::string& line, int64_t& id, std::string& caption) {
    const std::string text = Trimmed(line);
    if (text.size() < 14 || text.compare(0, 2, "![") != 0 || text.back() != ')') return false;
    const size_t close = text.find("](picture:");
    if (close == std::string::npos || text.find(']') != close) return false;
    const std::string digits = text.substr(close + 10, text.size() - close - 11);
    if (digits.empty() || digits.size() > 18) return false;
    for (char c : digits)
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    id = std::stoll(digits);
    caption = Trimmed(text.substr(2, close - 2));
    return true;
}
} // namespace

std::vector<TextBlock> BlocksOf(const std::string& body) {
    std::vector<TextBlock> out;
    std::string paragraph;
    auto flush = [&]() {
        const std::string text = Trimmed(paragraph);
        if (!text.empty()) out.push_back(TextBlock{false, text, 0, {}});
        paragraph.clear();
    };
    size_t start = 0;
    while (start <= body.size()) {
        size_t end = body.find('\n', start);
        if (end == std::string::npos) end = body.size();
        std::string line = body.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        int64_t id = 0;
        std::string caption;
        if (ReadPictureLine(line, id, caption)) {
            flush();
            out.push_back(TextBlock{true, {}, id, caption});
        } else if (Trimmed(line).empty()) {
            flush();
        } else {
            paragraph += (paragraph.empty() ? "" : "\n") + line;
        }
        start = end + 1;
    }
    flush();
    return out;
}

// ===========================================================================
// Times
// ===========================================================================
std::optional<std::time_t> ParseIsoUtc(const std::string& iso) {
    int y, mo, d, h, mi, s;
    size_t used = 0;
    const std::string text = Trimmed(iso);
    if (!ReadDateTime(text, y, mo, d, h, mi, s, used)) return std::nullopt;
    // A fraction of a second is dropped; the zone is Z or an offset.
    if (used < text.size() && text[used] == '.') {
        ++used;
        while (used < text.size() && std::isdigit(static_cast<unsigned char>(text[used]))) ++used;
    }
    int64_t offset = 0;
    if (used < text.size()) {
        const char sign = text[used];
        if (sign == 'Z' || sign == 'z') {
            ++used;
        } else if (sign == '+' || sign == '-') {
            int oh = 0, om = 0, k = 0;
            if (std::sscanf(text.c_str() + used + 1, "%2d:%2d%n", &oh, &om, &k) != 2) return std::nullopt;
            used += 1 + static_cast<size_t>(k);
            offset = (sign == '+' ? 1 : -1) * (oh * 3600 + om * 60);
        }
    }
    if (used != text.size()) return std::nullopt;
    const int64_t seconds = DaysFromCivil(y, static_cast<unsigned>(mo), static_cast<unsigned>(d)) * 86400 + h * 3600 + mi * 60 + s - offset;
    return static_cast<std::time_t>(seconds);
}

std::string FormatIsoUtc(std::time_t when) {
    std::tm tm{};
    if (!UtcTm(when, tm)) return {};
    char out[32];
    std::strftime(out, sizeof out, "%Y-%m-%dT%H:%M:%SZ", &tm);
    return out;
}

std::string LocalFieldOf(const std::string& iso) {
    const std::optional<std::time_t> when = ParseIsoUtc(iso);
    if (!when) return Trimmed(iso);
    std::tm tm{};
    if (!LocalTm(*when, tm)) return Trimmed(iso);
    char out[32];
    std::strftime(out, sizeof out, "%Y-%m-%d %H:%M", &tm);
    return out;
}

std::optional<std::string> IsoOfLocalField(const std::string& field) {
    const std::string text = Trimmed(field);
    if (text.empty()) return std::string();
    int y, mo, d, h, mi, s;
    size_t used = 0;
    if (!ReadDateTime(text, y, mo, d, h, mi, s, used) || used != text.size()) return std::nullopt;
    std::tm tm{};
    tm.tm_year = y - 1900;
    tm.tm_mon = mo - 1;
    tm.tm_mday = d;
    tm.tm_hour = h;
    tm.tm_min = mi;
    tm.tm_sec = s;
    tm.tm_isdst = -1;   // the zone's own rule for that day
    const std::time_t when = std::mktime(&tm);
    if (when == static_cast<std::time_t>(-1)) return std::nullopt;
    return FormatIsoUtc(when);
}

// ===========================================================================
// The settings
// ===========================================================================
std::string NewsAdminSettings::DefaultPath() {
    return UltraCanvas::PathToUtf8(UltraCanvas::UltraCanvasDataFolder("UltraNewsAdmin") / "settings.json");
}

NewsAdminSettings NewsAdminSettings::Load(const std::string& pathUtf8) {
    NewsAdminSettings s;
    std::error_code ec;
    if (!fs::exists(UltraCanvas::PathFromUtf8(pathUtf8), ec)) return s;
    UltraCanvas::JSONParseResult parse;
    const JSONValue v = UltraCanvas::JSON::ParseFile(pathUtf8, &parse);
    if (!parse.success || !v.IsObject()) return s;
    if (!v.Get("url").GetString().empty()) s.url = TrimSlash(v.Get("url").GetString());
    if (!v.Get("signin_url").GetString().empty()) s.signInUrl = TrimSlash(v.Get("signin_url").GetString());
    s.token = v.Get("token").GetString();
    s.email = v.Get("email").GetString();
    return s;
}

bool NewsAdminSettings::Save(const std::string& pathUtf8) const {
    const fs::path file = UltraCanvas::PathFromUtf8(pathUtf8);
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    JSONValue v = JSONValue::MakeObject();
    v.Set("url", JSONValue(TrimSlash(url)));
    v.Set("signin_url", JSONValue(TrimSlash(signInUrl)));
    v.Set("token", JSONValue(token));
    v.Set("email", JSONValue(email));
    const fs::path temporary = UltraCanvas::PathFromUtf8(pathUtf8 + ".tmp");
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        // The user's alone before the token is in it.
        fs::permissions(temporary, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace, ec);
        const std::string text = Serialize(v) + "\n";
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!out) return false;
    }
    fs::rename(temporary, file, ec);
    return !ec;
}

NewsAdminSettings NewsAdminSettings::WithEnvironment() const {
    NewsAdminSettings s = *this;
    const std::string url = UltraCanvas::GetEnvUtf8("ULTRANEWS_ADMIN_URL");
    const std::string signIn = UltraCanvas::GetEnvUtf8("ULTRANEWS_ADMIN_SIGNIN_URL");
    const std::string token = UltraCanvas::GetEnvUtf8("ULTRANEWS_ADMIN_TOKEN");
    if (!url.empty()) s.url = TrimSlash(url);
    if (!signIn.empty()) s.signInUrl = TrimSlash(signIn);
    if (!token.empty()) s.token = token;
    return s;
}

} // namespace UltraNewsAdmin
