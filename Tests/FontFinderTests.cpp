// Tests/FontFinderTests.cpp
// FontFinder's core (Apps/FontFinder/core), headless: a small font mirror
// built here from the repository's own fonts and signed with a key made
// here, laid out as Server/FontMirror lays one out.
//
//   - the catalogue: a family that names a path outside the mirror, a
//     second family of one id, a family without its licence are left out;
//     a catalogue of another format or a newer schema is refused;
//   - the signature: the right key accepts it; a changed byte, another
//     key and no key at all are refused;
//   - the mirror client on a folder: the catalogue fetched, kept and read
//     back from the cache, a cache changed behind its back refused; a file
//     fetched and checked, a damaged one refused and never kept;
//   - the mirror client over "HTTP" (a fetcher of the test's own): an
//     unchanged catalogue is not sent again (If-None-Match, 304);
//   - the filters, the order and the labels;
//   - on Linux, in a font folder of its own (XDG_DATA_HOME), a family
//     installed, installed again, refused over a font of the user's, and
//     taken away again with the user's font left alone; the manifest.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS

#include "FontCatalog.h"
#include "FontFinderSettings.h"
#include "FontInstaller.h"
#include "FontPairing.h"
#include "FontQuery.h"
#include "FontVerify.h"
#include "MirrorClient.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUserFonts.h"
#include "UltraCrypt/UltraCryptCore.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

using namespace FontFinder;
using UltraCanvas::JSONValue;
using UltraCanvas::PathFromUtf8;
using UltraCanvas::PathToUtf8;
namespace fs = std::filesystem;

static int checks = 0, failures = 0;
#define CHECK(cond)                                                                              \
    do {                                                                                         \
        ++checks;                                                                                \
        if (!(cond)) {                                                                           \
            ++failures;                                                                          \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                          \
        }                                                                                        \
    } while (0)

#ifndef ULTRACANVAS_TEST_FONTS_DIR
#error "ULTRACANVAS_TEST_FONTS_DIR must name media/fonts"
#endif

static const fs::path kFonts = PathFromUtf8(ULTRACANVAS_TEST_FONTS_DIR);

static std::string ReadAll(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

static void WriteAll(const fs::path& path, const std::string& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

// ===== The test mirror =====

struct Signer {
    std::vector<uint8_t> publicKey;
    UltraCryptSecureBuffer secretKey;
    bool Make() {
        return static_cast<bool>(
            UltraCrypt_GenerateSignatureKeyPair(UltraCryptSignatureAlgorithm::Ed25519, publicKey, secretKey));
    }
    std::string SignHex(const std::string& bytes) const {
        std::vector<uint8_t> signature;
        UltraCrypt_Sign(UltraCryptSignatureAlgorithm::Ed25519, secretKey, bytes.data(), bytes.size(), signature);
        return UltraCrypt_ToHex(signature) + "\n";
    }
};

// A file stored the mirror's way: under its hash. Returns the catalogue's entry.
static JSONValue StoreFont(const fs::path& mirror, const std::string& source, const std::string& name, int weight,
                           const std::string& style) {
    const std::string bytes = ReadAll(kFonts / source);
    const std::string sha = Sha256Hex(bytes);
    const std::string path = "files/" + sha.substr(0, 2) + "/" + sha + ".ttf";
    WriteAll(mirror / PathFromUtf8(path), bytes);
    JSONValue f = JSONValue::MakeObject();
    f.Set("name", name);
    f.Set("style", style);
    f.Set("weight", weight);
    f.Set("fullName", name);
    f.Set("postScriptName", name);
    f.Set("outlines", "TrueType");
    f.Set("path", path);
    f.Set("sha256", sha);
    f.Set("size", static_cast<int64_t>(bytes.size()));
    f.Set("upstreamUrl", "https://example.invalid/" + name);
    return f;
}

static JSONValue StoreLicence(const fs::path& mirror) {
    const std::string bytes = ReadAll(kFonts / "Inter-OFL.txt");
    const std::string sha = Sha256Hex(bytes);
    const std::string path = "licenses/" + sha + ".txt";
    WriteAll(mirror / PathFromUtf8(path), bytes);
    JSONValue l = JSONValue::MakeObject();
    l.Set("name", "OFL.txt");
    l.Set("path", path);
    l.Set("sha256", sha);
    JSONValue list = JSONValue::MakeArray();
    list.Append(std::move(l));
    return list;
}

static JSONValue Family(const std::string& id, const std::string& name, const std::string& category,
                        std::vector<std::string> subsets, const std::string& date, bool variable,
                        JSONValue licences, JSONValue files) {
    JSONValue f = JSONValue::MakeObject();
    f.Set("id", id);
    f.Set("name", name);
    JSONValue categories = JSONValue::MakeArray();
    categories.Append(category);
    f.Set("category", std::move(categories));
    JSONValue designers = JSONValue::MakeArray();
    designers.Append("Dalton Maag");
    f.Set("designers", std::move(designers));
    f.Set("license", "OFL-1.1");
    f.Set("licenseFiles", std::move(licences));
    f.Set("dateAdded", date);
    JSONValue s = JSONValue::MakeArray();
    for (const auto& subset : subsets) s.Append(subset);
    f.Set("subsets", std::move(s));
    f.Set("primaryScript", "");
    f.Set("variable", variable);
    JSONValue axes = JSONValue::MakeArray();
    if (variable) {
        JSONValue axis = JSONValue::MakeObject();
        axis.Set("tag", "wght");
        axis.Set("min", 100.0);
        axis.Set("max", 900.0);
        axes.Append(std::move(axis));
    }
    f.Set("axes", std::move(axes));
    f.Set("description", "A test family.");
    f.Set("preview", JSONValue());
    f.Set("size", 1000);
    f.Set("files", std::move(files));
    return f;
}

// The catalogue's bytes for a mirror folder: three good families and three
// that are left out.
static std::string BuildMirror(const fs::path& mirror) {
    const JSONValue licences = StoreLicence(mirror);
    JSONValue families = JSONValue::MakeArray();

    JSONValue inter = JSONValue::MakeArray();
    inter.Append(StoreFont(mirror, "Inter-Variable.ttf", "Inter[wght].ttf", 400, "normal"));
    families.Append(Family("inter", "Inter", "sans-serif", {"latin", "greek"}, "2020-01-01", true, licences,
                           std::move(inter)));

    JSONValue ubuntu = JSONValue::MakeArray();
    ubuntu.Append(StoreFont(mirror, "Ubuntu-R.ttf", "Ubuntu-Regular.ttf", 400, "normal"));
    ubuntu.Append(StoreFont(mirror, "Ubuntu-B.ttf", "Ubuntu-Bold.ttf", 700, "normal"));
    families.Append(Family("ubuntu", "Ubuntu", "sans-serif", {"latin", "cyrillic"}, "2010-12-01", false,
                           licences, std::move(ubuntu)));

    JSONValue mono = JSONValue::MakeArray();
    mono.Append(StoreFont(mirror, "UbuntuMono-R.ttf", "UbuntuMono-Regular.ttf", 400, "normal"));
    families.Append(Family("ubuntu-mono", "Ubuntu Mono", "monospace", {"latin"}, "2011-06-01", false, licences,
                           std::move(mono)));

    // Left out: a path outside the mirror ...
    JSONValue escape = JSONValue::MakeArray();
    JSONValue evil = StoreFont(mirror, "Ubuntu-L.ttf", "Ubuntu-Light.ttf", 300, "normal");
    evil.Set("path", "../" + evil.Get("sha256").GetString() + ".ttf");
    escape.Append(std::move(evil));
    families.Append(Family("escape", "Escape", "serif", {"latin"}, "2020-01-01", false, licences,
                           std::move(escape)));
    // ... a second family of one id ...
    JSONValue again = JSONValue::MakeArray();
    again.Append(StoreFont(mirror, "Ubuntu-R.ttf", "Ubuntu-Regular.ttf", 400, "normal"));
    families.Append(Family("ubuntu", "Ubuntu Again", "serif", {"latin"}, "2020-01-01", false, licences,
                           std::move(again)));
    // ... and one without its licence.
    JSONValue unlicensed = JSONValue::MakeArray();
    unlicensed.Append(StoreFont(mirror, "Ubuntu-Th.ttf", "Ubuntu-Thin.ttf", 100, "normal"));
    families.Append(Family("unlicensed", "Unlicensed", "serif", {"latin"}, "2020-01-01", false,
                           JSONValue::MakeArray(), std::move(unlicensed)));

    JSONValue root = JSONValue::MakeObject();
    root.Set("format", "ultraos-font-catalog");
    root.Set("schemaVersion", 1);
    root.Set("generatedAt", "2026-12-05T00:00:00Z");
    root.Set("previewScale", 2);
    root.Set("families", std::move(families));
    UltraCanvas::JSONSerializeOptions options;
    options.pretty = true;
    return UltraCanvas::JSON::Serialize(root, options);
}

// ===== The tests =====

static void TestCatalogue(const std::string& bytes) {
    FontCatalog catalog;
    std::string error;
    CHECK(ParseFontCatalog(bytes, catalog, error));
    CHECK(error.empty());
    CHECK(catalog.schemaVersion == 1);
    CHECK(catalog.families.size() == 3);
    CHECK(catalog.skippedFamilies == 3);
    const FontFamilyEntry* ubuntu = catalog.Find("ubuntu");
    CHECK(ubuntu && ubuntu->name == "Ubuntu" && ubuntu->files.size() == 2);
    CHECK(ubuntu && ubuntu->RegularFile() && ubuntu->RegularFile()->name == "Ubuntu-Regular.ttf");
    CHECK(ubuntu && ubuntu->Weights() == std::vector<int>({400, 700}));
    CHECK(ubuntu && !ubuntu->HasItalic());
    const FontFamilyEntry* inter = catalog.Find("inter");
    CHECK(inter && inter->variable && inter->Weights().size() == 9);
    CHECK(!catalog.Find("escape") && !catalog.Find("unlicensed"));

    CHECK(!ParseFontCatalog("{\"format\":\"something-else\",\"schemaVersion\":1}", catalog, error));
    CHECK(!error.empty());
    std::string newer = bytes;
    newer.replace(newer.find("\"schemaVersion\": 1"), 18, "\"schemaVersion\": 2");
    CHECK(!ParseFontCatalog(newer, catalog, error));
    CHECK(error.find("newer FontFinder") != std::string::npos);
    CHECK(!ParseFontCatalog("not json", catalog, error));

    const std::string sha(64, 'a');
    CHECK(IsMirrorPathOf("files/aa/" + sha + ".ttf", sha));
    CHECK(IsMirrorPathOf("licenses/" + sha + ".txt", sha));
    CHECK(!IsMirrorPathOf("files/../" + sha + ".ttf", sha));
    CHECK(!IsMirrorPathOf("/files/aa/" + sha + ".ttf", sha));
    CHECK(!IsMirrorPathOf("other/aa/" + sha + ".ttf", sha));
    CHECK(!IsMirrorPathOf("files/aa/" + std::string(64, 'b') + ".ttf", sha));
    CHECK(!IsMirrorPathOf("files\\aa\\" + sha + ".ttf", sha));
    CHECK(!IsSha256Hex(std::string(64, 'A')));
}

static void TestSignature(const std::string& bytes, const Signer& signer) {
    std::string error;
    const std::string signature = signer.SignHex(bytes);
    CHECK(VerifyCatalogSignature(bytes, signature, {signer.publicKey}, error));
    std::string changed = bytes;
    changed[changed.size() / 2] ^= 1;
    CHECK(!VerifyCatalogSignature(changed, signature, {signer.publicKey}, error));
    CHECK(!error.empty());
    Signer other;
    CHECK(other.Make());
    CHECK(!VerifyCatalogSignature(bytes, signature, {other.publicKey}, error));
    CHECK(VerifyCatalogSignature(bytes, signature, {other.publicKey, signer.publicKey}, error));
    CHECK(!VerifyCatalogSignature(bytes, signature, {}, error));
    CHECK(!VerifyCatalogSignature(bytes, "zz", {signer.publicKey}, error));

    std::vector<uint8_t> key;
    CHECK(ParsePublicKeyHex(UltraCrypt_ToHex(signer.publicKey) + "\n", key) && key == signer.publicKey);
    CHECK(!ParsePublicKeyHex("abc", key));
    CHECK(HashMatches(std::string(64, 'a'), std::string(64, 'A')));
    CHECK(!HashMatches(std::string(64, 'a'), std::string(64, 'b')));
}

static void TestMirrorFolder(const fs::path& root, const fs::path& mirror, const Signer& signer) {
    const fs::path cache = root / "cache-folder";
    MirrorConfig config;
    config.sources = {PathToUtf8(root / "missing"), PathToUtf8(mirror)};
    config.keys = {signer.publicKey};
    config.cacheDir = PathToUtf8(cache);

    FontCatalog catalog;
    std::string error;
    {
        MirrorClient client(config);
        CHECK(!client.LoadCached(catalog, error));   // nothing yet
        bool changed = false;
        CHECK(client.Refresh(catalog, error, &changed));
        CHECK(error.empty() && changed);
        CHECK(catalog.families.size() == 3);
        CHECK(client.Source() == PathToUtf8(mirror));
        CHECK(!client.FetchedAt().empty());

        const FontFileEntry& file = catalog.Find("ubuntu")->files[0];
        std::string local;
        CHECK(client.FetchAsset(file.path, file.sha256, local, error));
        CHECK(local == PathToUtf8(cache / "mirror" / PathFromUtf8(file.path)));
        CHECK(Sha256HexOfFile(local) == file.sha256);
        CHECK(client.CachedAssetPath(file.path) == local);
        // A path the catalogue could not have named is not fetched.
        CHECK(!client.FetchAsset("../" + file.sha256 + ".ttf", file.sha256, local, error));

        // A damaged copy in the cache is fetched again.
        WriteAll(cache / "mirror" / PathFromUtf8(file.path), "damaged");
        CHECK(client.FetchAsset(file.path, file.sha256, local, error));
        CHECK(Sha256HexOfFile(local) == file.sha256);
    }
    {
        // The next start: from the cache, the source remembered.
        MirrorClient client(config);
        CHECK(client.LoadCached(catalog, error));
        CHECK(catalog.families.size() == 3);
        CHECK(client.Source() == PathToUtf8(mirror));
    }
    {
        // A cache changed behind FontFinder's back is refused.
        std::string bytes = ReadAll(cache / "catalog.json");
        WriteAll(cache / "catalog.json", bytes + " ");
        MirrorClient client(config);
        CHECK(!client.LoadCached(catalog, error));
        CHECK(!error.empty());
        WriteAll(cache / "catalog.json", bytes);
    }
    {
        // A mirror whose file is not what the catalogue says: refused, not kept.
        const fs::path bad = root / "bad-mirror";
        fs::copy(mirror, bad, fs::copy_options::recursive);
        const FontFileEntry file = catalog.Find("ubuntu-mono")->files[0];   // a copy: Refresh replaces the catalogue
        WriteAll(bad / PathFromUtf8(file.path), ReadAll(kFonts / "Ubuntu-B.ttf"));
        MirrorConfig badConfig = config;
        badConfig.sources = {PathToUtf8(bad)};
        badConfig.cacheDir = PathToUtf8(root / "cache-bad");
        MirrorClient client(badConfig);
        CHECK(client.Refresh(catalog, error));
        std::string local;
        CHECK(!client.FetchAsset(file.path, file.sha256, local, error));
        CHECK(error.find("damaged") != std::string::npos);
        CHECK(local.empty());
        CHECK(!fs::exists(root / "cache-bad" / "mirror" / PathFromUtf8(file.path)));
        // Nothing left over from the download either.
        size_t left = 0;
        std::error_code ec;
        for (auto it = fs::recursive_directory_iterator(root / "cache-bad" / "mirror", ec);
             !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
            if (it->is_regular_file()) ++left;
        CHECK(left == 0);
    }
    {
        // Signed by a key this FontFinder does not trust.
        Signer other;
        other.Make();
        MirrorConfig untrusted = config;
        untrusted.keys = {other.publicKey};
        untrusted.cacheDir = PathToUtf8(root / "cache-untrusted");
        MirrorClient client(untrusted);
        CHECK(!client.Refresh(catalog, error));
        CHECK(error.find("not signed by a key") != std::string::npos);
        CHECK(!fs::exists(root / "cache-untrusted" / "catalog.json"));
    }
}

static void TestMirrorHttp(const fs::path& root, const fs::path& mirror, const Signer& signer) {
    std::map<std::string, int> asked;
    int notModified = 0;
    const std::string base = "https://fonts.test/v1";
    Fetcher fetcher = [&](const FetchRequest& request) {
        FetchResult result;
        ++asked[request.url];
        const std::string path = request.url.substr(base.size() + 1);
        const fs::path file = mirror / PathFromUtf8(path);
        if (!fs::exists(file)) {
            result.status = 404;
            return result;
        }
        const std::string etag = "\"" + Sha256Hex(ReadAll(file)).substr(0, 16) + "\"";
        if (!request.etag.empty() && request.etag == etag) {
            ++notModified;
            result.status = 304;
            result.etag = etag;
            return result;
        }
        result.status = 200;
        result.etag = etag;
        if (request.outputFile.empty()) result.body = ReadAll(file);
        else WriteAll(PathFromUtf8(request.outputFile), ReadAll(file));
        return result;
    };
    MirrorConfig config;
    config.sources = {base + "/"};
    config.keys = {signer.publicKey};
    config.cacheDir = PathToUtf8(root / "cache-http");
    MirrorClient client(config, fetcher);
    FontCatalog catalog;
    std::string error;
    bool changed = false;
    CHECK(client.Refresh(catalog, error, &changed) && changed);
    CHECK(asked[base + "/catalog.json"] == 1 && asked[base + "/catalog.json.sig"] == 1);
    CHECK(client.Refresh(catalog, error, &changed));
    CHECK(!changed && notModified == 1);
    CHECK(asked[base + "/catalog.json.sig"] == 1);   // not asked again for an unchanged list
    CHECK(catalog.families.size() == 3);

    const FontFileEntry& file = catalog.Find("inter")->files[0];
    std::string local;
    CHECK(client.FetchAsset(file.path, file.sha256, local, error));
    CHECK(asked[base + "/" + file.path] == 1);
    CHECK(client.FetchAsset(file.path, file.sha256, local, error));
    CHECK(asked[base + "/" + file.path] == 1);   // from the cache the second time

    // A server that does not answer.
    MirrorConfig down = config;
    down.sources = {"https://down.test/v1"};
    down.cacheDir = PathToUtf8(root / "cache-down");
    MirrorClient dead(down, [](const FetchRequest&) {
        FetchResult r;
        r.error = "Could not resolve host";
        return r;
    });
    CHECK(!dead.Refresh(catalog, error));
    CHECK(error.find("down.test") != std::string::npos);
}

static void TestFilters(const std::string& bytes) {
    FontCatalog catalog;
    std::string error;
    ParseFontCatalog(bytes, catalog, error);
    InstallState none;
    auto names = [&](const FontFilter& filter, const InstallState& state) {
        std::string out;
        for (const FontFamilyEntry* f : FilterFamilies(catalog, filter, state)) out += (out.empty() ? "" : ",") + f->name;
        return out;
    };
    FontFilter filter;
    CHECK(names(filter, none) == "Inter,Ubuntu,Ubuntu Mono");
    filter.sort = FontSort::Newest;
    CHECK(names(filter, none) == "Inter,Ubuntu Mono,Ubuntu");
    filter = FontFilter{};
    filter.search = "MONO";
    CHECK(names(filter, none) == "Ubuntu Mono");
    filter.search = "dalton ubuntu";
    CHECK(names(filter, none) == "Ubuntu,Ubuntu Mono");
    filter = FontFilter{};
    filter.category = "monospace";
    CHECK(names(filter, none) == "Ubuntu Mono");
    filter = FontFilter{};
    filter.variableOnly = true;
    CHECK(names(filter, none) == "Inter");
    filter = FontFilter{};
    filter.subset = "cyrillic";
    CHECK(names(filter, none) == "Ubuntu");

    InstallState installed;
    installed.ownedIds = {"inter"};
    installed.systemFamilies = {"ubuntu"};
    filter = FontFilter{};
    filter.view = FontView::Installed;
    CHECK(names(filter, installed) == "Inter,Ubuntu");
    filter = FontFilter{};
    filter.hideInstalled = true;
    CHECK(names(filter, installed) == "Ubuntu Mono");

    const auto subsets = SubsetsByCount(catalog);
    CHECK(!subsets.empty() && subsets[0].first == "latin" && subsets[0].second == 3);
    CHECK(SubsetLabel("latin-ext") == "Latin Extended");
    CHECK(SubsetLabel("old-north_arabian") == "Old North Arabian");
    CHECK(CategoryLabel("sans-serif") == "Sans serif");
    CHECK(LicenseLabel("OFL-1.1") == "SIL Open Font License 1.1");
    CHECK(WeightLabel(700) == "Bold" && WeightLabel(380) == "Regular");
    CHECK(SizeLabel(1536) == "2 KB");
    CHECK(SizeLabel(3 * 1024 * 1024 / 2) == "1.5 MB");
}

static void TestSettings(const fs::path& root) {
    const std::string folder = PathToUtf8(root / "settings");
    FontFinderSettings settings = FontFinderSettings::Load(folder);
    CHECK(settings.sampleSize == 36 && settings.sampleText.empty());
    settings.sampleText = "Über Ångström ภาษาไทย";
    settings.sampleSize = 500;   // clamped on load
    settings.sort = FontSort::Newest;
    settings.subset = "thai";
    settings.hideInstalled = true;
    settings.sources = {"/srv/fonts"};
    CHECK(settings.Save(folder));
    const FontFinderSettings back = FontFinderSettings::Load(folder);
    CHECK(back.sampleText == settings.sampleText);
    CHECK(back.sampleSize == kMaxSampleSize);
    CHECK(back.sort == FontSort::Newest && back.subset == "thai" && back.hideInstalled && !back.variableOnly);
    CHECK(back.sources == settings.sources);
}

#if defined(__linux__)
#include <unistd.h>

static void TestInstall(const fs::path& root, const fs::path& mirror, const Signer& signer) {
    const fs::path data = root / "data";
    setenv("XDG_DATA_HOME", PathToUtf8(data).c_str(), 1);
    setenv("XDG_CACHE_HOME", PathToUtf8(root / "xdg-cache").c_str(), 1);
    unsetenv("FLATPAK_ID");
    unsetenv("SNAP_NAME");
    CHECK(UltraCanvas::UserFontInstallAvailable());
    const fs::path fonts = data / "fonts";

    MirrorConfig config;
    config.sources = {PathToUtf8(mirror)};
    config.keys = {signer.publicKey};
    config.cacheDir = PathToUtf8(root / "cache-install");
    MirrorClient client(config);
    FontCatalog catalog;
    std::string error;
    CHECK(client.Refresh(catalog, error));
    const FontFamilyEntry& ubuntu = *catalog.Find("ubuntu");

    InstallManifest manifest(PathToUtf8(root / "fontfinder"));
    CHECK(manifest.Load(error) && manifest.Families().empty());

    std::vector<std::pair<int, int>> steps;
    InstallOutcome outcome = InstallFamily(client, ubuntu, nullptr, [&](int done, int total) {
        steps.emplace_back(done, total);
    });
    CHECK(outcome.ok);
    CHECK(steps == (std::vector<std::pair<int, int>>{{1, 2}, {2, 2}}));
    CHECK(outcome.record.files.size() == 2 && outcome.paths.size() == 2);
    CHECK(fs::exists(fonts / "Ubuntu-Regular.ttf") && fs::exists(fonts / "Ubuntu-Bold.ttf"));
    CHECK(ReadAll(fonts / "Ubuntu-Bold.ttf") == ReadAll(kFonts / "Ubuntu-B.ttf"));
    manifest.Put(outcome.record);
    CHECK(manifest.Save(error));

    InstallManifest reread(PathToUtf8(root / "fontfinder"));
    CHECK(reread.Load(error));
    CHECK(reread.Find("ubuntu") && reread.Find("ubuntu")->files.size() == 2);
    CHECK(reread.Find("ubuntu")->files[0].path == PathToUtf8(fonts / "Ubuntu-Regular.ttf"));

    // The list's version is the one installed; another file's content, or
    // a file more, is an update.
    CHECK(!NeedsUpdate(*manifest.Find("ubuntu"), ubuntu));
    {
        FontFamilyEntry newer = ubuntu;
        newer.files[1].sha256 = std::string(64, 'a');
        CHECK(NeedsUpdate(*manifest.Find("ubuntu"), newer));
        newer = ubuntu;
        newer.files.push_back(newer.files[0]);
        newer.files.back().name = "Ubuntu-Italic.ttf";
        CHECK(NeedsUpdate(*manifest.Find("ubuntu"), newer));
    }

    // Installed again: the same files, nothing changed.
    outcome = InstallFamily(client, ubuntu, manifest.Find("ubuntu"));
    CHECK(outcome.ok && outcome.record.files.size() == 2);

    // A font of the user's own under a name the family wants: left alone,
    // the install refused, nothing of the family's left behind.
    WriteAll(fonts / "UbuntuMono-Regular.ttf", ReadAll(kFonts / "Ubuntu-C.ttf"));
    const FontFamilyEntry& mono = *catalog.Find("ubuntu-mono");
    outcome = InstallFamily(client, mono, nullptr);
    CHECK(!outcome.ok);
    CHECK(outcome.error.find("UbuntuMono-Regular.ttf") != std::string::npos);
    CHECK(ReadAll(fonts / "UbuntuMono-Regular.ttf") == ReadAll(kFonts / "Ubuntu-C.ttf"));

    // A failure halfway: the files installed before it are taken away again.
    FontFamilyEntry half = ubuntu;
    half.id = "half";
    half.files[0].name = "Half-Regular.ttf";
    half.files[1].name = "UbuntuMono-Regular.ttf";   // the user's
    outcome = InstallFamily(client, half, nullptr);
    CHECK(!outcome.ok);
    CHECK(!fs::exists(fonts / "Half-Regular.ttf"));

    // Removed: exactly FontFinder's files.
    std::vector<InstalledFontFile> remaining;
    CHECK(UninstallFamily(*manifest.Find("ubuntu"), remaining, error));
    CHECK(remaining.empty());
    CHECK(!fs::exists(fonts / "Ubuntu-Regular.ttf") && !fs::exists(fonts / "Ubuntu-Bold.ttf"));
    CHECK(fs::exists(fonts / "UbuntuMono-Regular.ttf"));

    // The manifest forgets a family whose files are gone.
    CHECK(manifest.Prune());
    CHECK(manifest.Families().empty());
    CHECK(!manifest.Prune());
}
#endif

// ----- Pairings: a catalogue made by hand, with the answers known -----
static FontFamilyEntry PairingFamily(const std::string& name, const std::string& category,
                                     std::vector<std::string> subsets, std::vector<int> weights, bool italic,
                                     const std::string& designer) {
    FontFamilyEntry family;
    family.id = LowerAscii(name);
    family.id.erase(std::remove(family.id.begin(), family.id.end(), ' '), family.id.end());
    family.name = name;
    family.categories = {category};
    family.subsets = std::move(subsets);
    family.designers = {designer};
    for (int weight : weights) {
        FontFileEntry file;
        file.weight = weight;
        file.style = "normal";
        family.files.push_back(file);
        if (italic) {
            file.style = "italic";
            family.files.push_back(file);
        }
    }
    return family;
}

static std::vector<std::string> PairingNames(const std::vector<FontPairing>& pairings) {
    std::vector<std::string> names;
    for (const FontPairing& p : pairings) names.push_back(p.family->name);
    return names;
}

static bool Contains(const std::vector<std::string>& names, const std::string& name) {
    return std::find(names.begin(), names.end(), name) != names.end();
}

static void TestPairings() {
    CHECK(SuperfamilyStem("Merriweather Sans") == "merriweather");
    CHECK(SuperfamilyStem("Noto Serif JP") == "noto jp");
    CHECK(SuperfamilyStem("Source Serif 4") == "source");
    CHECK(SuperfamilyStem("Roboto Slab") == "roboto");
    CHECK(SuperfamilyStem("Sans") == "");

    const std::vector<int> four = {300, 400, 700, 900};
    FontCatalog catalog;
    catalog.families = {
        PairingFamily("Merriweather", "serif", {"latin", "cyrillic"}, four, true, "Sorkin Type"),
        PairingFamily("Merriweather Sans", "sans-serif", {"latin", "cyrillic"}, four, true, "Sorkin Type"),
        PairingFamily("Open Sans", "sans-serif", {"latin", "cyrillic", "greek"}, four, true, "Steve Matteson"),
        PairingFamily("Lato", "sans-serif", {"latin", "latin-ext"}, four, true, "Lukasz Dziedzic"),
        PairingFamily("Lobster", "display", {"latin", "cyrillic"}, {400}, false, "Pablo Impallari"),
        PairingFamily("Abril Fatface", "display", {"latin"}, {400}, false, "TypeTogether"),
        PairingFamily("Pacifico", "handwriting", {"latin", "cyrillic"}, {400}, false, "Vernon Adams"),
        PairingFamily("Noto Serif JP", "serif", {"latin", "japanese"}, {400, 700}, false, "Google"),
        PairingFamily("Noto Sans JP", "sans-serif", {"latin", "japanese"}, {400, 700}, false, "Google"),
        PairingFamily("Noto Sans", "sans-serif", {"latin", "cyrillic", "greek"}, four, true, "Google"),
        PairingFamily("Fira Code", "monospace", {"latin", "cyrillic"}, {400, 700}, false, "Nikita Prokopov"),
    };
    auto find = [&catalog](const std::string& id) { return *catalog.Find(id); };

    // A serif: its own sans first, never another serif, nothing without
    // Cyrillic, one display face at most, for the headings.
    auto serif = SuggestPairings(catalog, find("merriweather"), 4);
    CHECK(!serif.empty() && serif[0].family->name == "Merriweather Sans");
    CHECK(!serif.empty() && serif[0].reason == PairingReason::Superfamily);
    CHECK(!serif.empty() && serif[0].role == PairingRole::Companion);
    const auto serifNames = PairingNames(serif);
    CHECK(serif.size() == 4);
    CHECK(!Contains(serifNames, "Lato") && !Contains(serifNames, "Abril Fatface"));
    CHECK(!Contains(serifNames, "Noto Serif JP") && !Contains(serifNames, "Merriweather"));
    CHECK(Contains(serifNames, "Lobster"));
    int headings = 0;
    for (const FontPairing& p : serif) headings += p.role == PairingRole::Headings;
    CHECK(headings == 1);

    // A display face: text faces for the body, never another display or a
    // handwriting face.
    auto display = SuggestPairings(catalog, find("lobster"), 10);
    const auto displayNames = PairingNames(display);
    CHECK(!display.empty());
    for (const FontPairing& p : display) CHECK(p.role == PairingRole::BodyText);
    CHECK(!Contains(displayNames, "Pacifico") && !Contains(displayNames, "Abril Fatface"));
    CHECK(!Contains(displayNames, "Lato") && !Contains(displayNames, "Fira Code"));
    CHECK(Contains(displayNames, "Open Sans") && Contains(displayNames, "Merriweather"));

    // Japanese: only what sets Japanese, its superfamily first.
    auto japanese = SuggestPairings(catalog, find("notoserifjp"), 4);
    CHECK(japanese.size() == 1 && japanese[0].family->name == "Noto Sans JP");

    // A monospace face gets text faces, sans serif or serif.
    auto mono = SuggestPairings(catalog, find("firacode"), 10);
    for (const FontPairing& p : mono) CHECK(p.family->categories[0] == "serif" || p.family->categories[0] == "sans-serif");
    CHECK(Contains(PairingNames(mono), "Noto Sans"));

    // The same designer, when there is no superfamily.
    catalog.families.push_back(
        PairingFamily("Pacifico Sans", "sans-serif", {"latin", "cyrillic"}, {400}, false, "Somebody Else"));
    catalog.families.push_back(
        PairingFamily("Vernon Text", "serif", {"latin", "cyrillic"}, {400}, false, "Vernon Adams"));
    auto hand = SuggestPairings(catalog, find("pacifico"), 4);
    CHECK(hand.size() >= 2);
    CHECK(hand.size() >= 2 && hand[0].family->name == "Pacifico Sans" && hand[0].reason == PairingReason::Superfamily);
    CHECK(hand.size() >= 2 && hand[1].family->name == "Vernon Text" && hand[1].reason == PairingReason::SameDesigner);

    // The same answer every time, and the count kept.
    CHECK(PairingNames(SuggestPairings(catalog, find("lato"), 3)) == PairingNames(SuggestPairings(catalog, find("lato"), 3)));
    CHECK(SuggestPairings(catalog, find("lato"), 2).size() == 2);
    CHECK(SuggestPairings(catalog, find("lato"), 0).empty());
    CHECK(!PairingRoleLabel(PairingRole::BodyText).empty() && PairingReasonLabel(PairingReason::Contrast).empty());
}

int main() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path root = fs::temp_directory_path() / PathFromUtf8("FontFinderTests-" + std::to_string(stamp) +
                                                                   " шрифт");
    fs::create_directories(root);
    const fs::path mirror = root / "mirror";

    if (!UltraCrypt_IsAvailable()) {
        std::printf("UltraCrypt has no backend: nothing to test\n");
        return 1;
    }
    Signer signer;
    CHECK(signer.Make());
    const std::string bytes = BuildMirror(mirror);
    WriteAll(mirror / "catalog.json", bytes);
    WriteAll(mirror / "catalog.json.sig", signer.SignHex(bytes));

    TestCatalogue(bytes);
    TestSignature(bytes, signer);
    TestMirrorFolder(root, mirror, signer);
    TestMirrorHttp(root, mirror, signer);
    TestFilters(bytes);
    TestSettings(root);
    TestPairings();
#if defined(__linux__)
    TestInstall(root, mirror, signer);
#endif

    std::error_code ec;
    fs::remove_all(root, ec);
    std::printf("FontFinderTests: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
