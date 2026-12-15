// Tests/FilerRemoteCacheTest.cpp
// The server-free half of UltraFiler's remote listing cache
// (Apps/UltraFiler/UltraFilerRemoteCache.h): which drives fetch subfolders
// ahead, which subfolders are picked, and the file listings are kept in
// between runs.
//
// The file is read at every start-up of a filer with an FTP drive, and it
// holds names a server chose - so a name with a tab or a newline in it must
// come back as itself, and a damaged file must cost the listing it damaged,
// never the start-up.
// Version: 1.3.0 - the drives' thumbnails: which local file an upload came from
//                  (UltraFilerRemoteThumbnails.h), kept between runs; a preview copy found
// Version: 1.2.0 - when a listing is asked for again (RemoteListingOutdated)
// Version: 1.1.0 - which partial preview copies the cache's sweep removes
// Version: 1.0.0
// Last Modified: 2026-11-10
// Author: UltraCanvas Framework
#include "UltraFilerRemoteCache.h"
#include "UltraFilerRemoteThumbnails.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

int failures = 0;

void Check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "  ok  " : " FAIL ", what);
    if (!ok) ++failures;
}

RemoteCachedEntry Dir(const std::string& folder, const std::string& name) {
    RemoteCachedEntry e;
    e.name = name;
    e.path = RemoteFilerChild(folder, name);
    e.isDirectory = true;
    return e;
}

RemoteCachedEntry File(const std::string& folder, const std::string& name,
                       uint64_t size, std::time_t modified) {
    RemoteCachedEntry e;
    e.name = name;
    e.path = RemoteFilerChild(folder, name);
    e.size = size;
    e.modifiedTime = modified;
    return e;
}

} // namespace

int main() {
    const std::string root = MakeRemoteFilerPath("nas", "/");
    const std::string pub = MakeRemoteFilerPath("nas", "/pub");

    std::printf("Which drives prefetch\n");
    Check(RemoteProviderPrefetches("ftp"), "ftp prefetches");
    Check(!RemoteProviderPrefetches("nextcloud"), "nextcloud does not");
    Check(!RemoteProviderPrefetches("googledrive"), "a metered cloud does not");
    Check(!RemoteProviderPrefetches(""), "no provider does not");

    std::printf("Picking the subfolders to fetch ahead\n");
    {
        std::vector<RemoteCachedEntry> entries = {
            Dir(root, "docs"), Dir(root, ".ssh"), File(root, "a.txt", 3, 0),
            Dir(root, "pub"), Dir(root, "www"),
        };
        auto t = SelectRemotePrefetchTargets(entries, {});
        Check(t.size() == 3, "folders only, hidden ones left out");
        Check(t.size() == 3 && t[0] == RemoteFilerChild(root, "docs") &&
              t[1] == pub && t[2] == RemoteFilerChild(root, "www"),
              "in listing order");

        t = SelectRemotePrefetchTargets(entries, {pub});
        Check(t.size() == 2 && t[1] == RemoteFilerChild(root, "www"),
              "a folder already known is not fetched again");

        t = SelectRemotePrefetchTargets(entries, {}, 2);
        Check(t.size() == 2, "the limit holds");

        std::vector<RemoteCachedEntry> many;
        for (int i = 0; i < 100; ++i) many.push_back(Dir(root, "d" + std::to_string(i)));
        Check(SelectRemotePrefetchTargets(many, {}).size() == kRemotePrefetchPerFolder,
              "a big folder is not fetched whole");
        Check(SelectRemotePrefetchTargets({}, {}).empty(), "an empty folder picks nothing");
    }

    std::printf("The file, round trip\n");
    {
        std::vector<RemoteCachedListing> in(2);
        in[0].folderPath = root;
        in[0].entries = {Dir(root, "pub"), File(root, "tab\there", 12345, 1700000000),
                         File(root, "line\nbreak\\slash\r", 0, 0)};
        in[1].folderPath = pub;   // an empty folder is a listing too
        std::vector<RemoteCachedListing> out;
        Check(ParseRemoteListings(SerializeRemoteListings(in), out), "parses");
        Check(out.size() == 2, "both listings come back");
        if (out.size() == 2) {
            Check(out[0].folderPath == root && out[1].folderPath == pub, "folder paths");
            Check(out[0].entries.size() == 3, "all entries");
            Check(out[1].entries.empty(), "the empty folder is still there");
            if (out[0].entries.size() == 3) {
                const auto& d = out[0].entries[0];
                const auto& f = out[0].entries[1];
                const auto& g = out[0].entries[2];
                Check(d.isDirectory && d.name == "pub" && d.path == pub, "a folder entry");
                Check(!f.isDirectory && f.name == "tab\there" && f.size == 12345 &&
                      f.modifiedTime == 1700000000, "a tab in a name, size and time");
                Check(g.name == "line\nbreak\\slash\r" && g.path == in[0].entries[2].path,
                      "newline, backslash and CR in a name");
            }
        }
    }

    std::printf("A damaged file\n");
    {
        std::vector<RemoteCachedListing> out;
        Check(!ParseRemoteListings("", out), "empty text is not the file");
        Check(!ParseRemoteListings("UltraFilerRemoteCache 2\n", out),
              "another version is not read");

        std::vector<RemoteCachedListing> in(2);
        in[0].folderPath = root;
        in[0].entries = {Dir(root, "pub")};
        in[1].folderPath = pub;
        in[1].entries = {File(pub, "x", 1, 1)};
        std::string text = SerializeRemoteListings(in);
        // Break the size of the entry in the first listing.
        const auto at = text.find("E\td\t0\t");
        text.replace(at, 6, "E\td\tx\t");
        Check(ParseRemoteListings(text, out), "still read");
        Check(out.size() == 1 && out[0].folderPath == pub,
              "only the damaged listing is dropped");

        Check(ParseRemoteListings(std::string(kRemoteCacheHeader) +
                                  "\nL\tnot-a-drive\nE\tf\t1\t1\tx\tultracloud://nas/x\n", out) &&
              out.empty(), "a listing outside any drive is dropped with its entries");
        Check(ParseRemoteListings(std::string(kRemoteCacheHeader) +
                                  "\nL\tultracloud://nas/\nE\tf\t1\t1\tbad\\q\tultracloud://nas/x\n",
                                  out) && out.empty(), "an unknown escape drops the listing");
        Check(ParseRemoteListings(std::string(kRemoteCacheHeader) +
                                  "\nL\tultracloud://nas/\nE\tf\t99999999999999999999999\t1\tx\tultracloud://nas/x\n",
                                  out) && out.empty(), "an overflowing size drops the listing");
        Check(ParseRemoteListings(std::string(kRemoteCacheHeader) +
                                  "\r\nL\tultracloud://nas/\r\nE\tf\t1\t2\tx\tultracloud://nas/x\r\n",
                                  out) && out.size() == 1 && out[0].entries.size() == 1,
              "CRLF line ends are read");
    }

    std::printf("Preview copies\n");
    {
        const std::string photo = MakeRemoteFilerPath("nas", "/pub/photo.jpg");
        const std::string k = RemotePreviewCacheKey(photo, 1000, 1700000000);
        Check(k.size() == 16 && k.find_first_not_of("0123456789abcdef") == std::string::npos,
              "the key is 16 hex digits");
        Check(k == RemotePreviewCacheKey(photo, 1000, 1700000000), "the key is stable");
        Check(k != RemotePreviewCacheKey(photo, 1001, 1700000000), "a new size, a new key");
        Check(k != RemotePreviewCacheKey(photo, 1000, 1700000001), "a new date, a new key");
        Check(k != RemotePreviewCacheKey(MakeRemoteFilerPath("nas2", "/pub/photo.jpg"),
                                         1000, 1700000000), "another drive, another key");
        // Fixed across runs and platforms: the copies of the last run are
        // found again only if this never changes.
        Check(RemotePreviewCacheKey("", 0, 0) == RemotePreviewCacheKey("", 0, 0) &&
              RemotePreviewCacheKey("a", 1, 2) != RemotePreviewCacheKey("a1", 0, 2),
              "fields cannot run into each other");

        Check(RemotePreviewLocalName("photo.jpg") == "photo.jpg", "a plain name is kept");
        Check(RemotePreviewLocalName("a:b?c*.png") == "a_b_c_.png",
              "characters Windows refuses are replaced, the extension kept");
        Check(RemotePreviewLocalName("..") == "preview", "'..' is not a name");
        Check(RemotePreviewLocalName("x/../y.svg") == "x_.._y.svg", "no path gets through");
        Check(RemotePreviewLocalName("name. ") == "name", "trailing dots and blanks go");
        Check(RemotePreviewLocalName("tab\there.stl") == "tab_here.stl",
              "control characters are replaced");
        Check(kRemotePreviewMaxBytes == 64ull * 1024 * 1024, "the preview size limit");
    }

    std::printf("\nPartial preview copies a sweep removes\n");
    {
        using std::chrono::hours;
        using std::chrono::seconds;
        auto partial = [](const char* path, uint64_t mb, hours age) {
            RemotePreviewPartial p;
            p.path = path;
            p.size = mb * 1024 * 1024;
            p.age = std::chrono::duration_cast<seconds>(age);
            return p;
        };
        auto removes = [](const std::vector<std::string>& stale, const char* path) {
            for (const std::string& s : stale)
                if (s == path) return true;
            return false;
        };
        Check(StaleRemotePreviewPartials({}).empty(), "nothing to sweep, nothing removed");

        const std::vector<std::string> byAge = StaleRemotePreviewPartials(
                {partial("fresh", 10, hours(2)), partial("old", 10, hours(30))});
        Check(byAge.size() == 1 && removes(byAge, "old"),
              "a partial copy older than a day goes, a younger one stays");

        // 3 x 100 MB, all young: the newest two fit in 256 MB, the oldest not.
        const std::vector<std::string> bySize = StaleRemotePreviewPartials(
                {partial("oldest", 100, hours(5)), partial("newest", 100, hours(1)),
                 partial("middle", 100, hours(3))});
        Check(bySize.size() == 1 && removes(bySize, "oldest"),
              "over 256 MB together, the oldest go first");

        // A stamp in the future (a clock set back) counts as now.
        const std::vector<std::string> future = StaleRemotePreviewPartials(
                {partial("ahead", 1, hours(0))});
        Check(future.empty(), "a partial copy written just now stays");

        // One alone larger than the cap is not kept, however young.
        const std::vector<std::string> huge = StaleRemotePreviewPartials(
                {partial("huge", 300, hours(1))});
        Check(huge.size() == 1, "one partial copy over the cap on its own goes");
        Check(kRemotePreviewPartialMaxAge == hours(24) &&
              kRemotePreviewPartialMaxBytes == 256ull * 1024 * 1024,
              "a day, and 256 MB");
    }

    // ---- A listing fetched a while ago is asked for again ----------------
    {
        using std::chrono::seconds;
        const auto now = std::chrono::steady_clock::now();
        const std::chrono::steady_clock::time_point never{};
        Check(!RemoteListingOutdated(now - seconds(5), now),
              "a listing fetched seconds ago stands");
        Check(!RemoteListingOutdated(now - kRemoteListingFreshFor + seconds(1), now),
              "one just under the limit stands");
        Check(RemoteListingOutdated(now - kRemoteListingFreshFor, now),
              "one at the limit is asked for again");
        Check(RemoteListingOutdated(now - std::chrono::hours(1), now),
              "one fetched an hour ago is asked for again");
        Check(!RemoteListingOutdated(never, now),
              "one with no fetch time (from the disk cache) is left to its own rule");
        Check(kRemoteListingFreshFor == seconds(120), "two minutes");
    }

    std::printf("\nThumbnails from the file an upload came from\n");
    {
        namespace fs = std::filesystem;
        std::error_code ec;
        const fs::path dir = fs::temp_directory_path(ec) / "UltraFilerRemoteThumbnailsTest";
        fs::remove_all(dir, ec);
        fs::create_directories(dir, ec);
        const fs::path local = dir / "photo.jpg";
        { std::ofstream(local, std::ios::binary) << "0123456789"; }   // 10 bytes
        const std::string remote = RemoteFilerChild(pub, "photo.jpg");

        RemoteThumbnailSources sources;
        sources.Record(remote, local.string(), 10);
        Check(sources.Find(remote, 10) == local.string(), "the uploaded file is found by its remote path");
        Check(sources.Find(remote, 11).empty(), "not when the drive's file is another size");
        Check(sources.Find(RemoteFilerChild(pub, "other.jpg"), 10).empty(), "nor for another file");

        const std::string renamed = RemoteFilerChild(pub, "holiday.jpg");
        Check(sources.Rename(remote, renamed) && sources.Find(renamed, 10) == local.string() &&
              sources.Find(remote, 10).empty(),
              "a rename on the drive takes it along");
        Check(!sources.Rename(remote, renamed), "a rename of a file not recorded changes nothing");

        const std::string tabbed = RemoteFilerChild(pub, "tab\there.jpg");
        sources.Record(tabbed, local.string(), 10);
        const std::string file = (dir / "sources.txt").string();
        Check(sources.Save(file), "the record is saved");
        RemoteThumbnailSources again;
        Check(again.Load(file) && again.Size() == 2 && again.Find(tabbed, 10) == local.string(),
              "and read back, a name with a tab in it as itself");

        { std::ofstream(local, std::ios::binary) << "changed"; }
        Check(again.Find(renamed, 10).empty(), "a local file that changed size since is not used");

        RemoteThumbnailSources many;
        for (std::size_t i = 0; i < kRemoteThumbnailSourcesMax + 5; ++i)
            many.Record(RemoteFilerChild(pub, "f" + std::to_string(i)), local.string(), 7);
        Check(many.Size() == kRemoteThumbnailSourcesMax &&
              many.Find(RemoteFilerChild(pub, "f0"), 7).empty() &&
              !many.Find(RemoteFilerChild(pub, "f" + std::to_string(kRemoteThumbnailSourcesMax + 4)), 7).empty(),
              "the oldest are dropped past the limit");

        { std::ofstream(file, std::ios::binary) << "Something else 1\n7\tx\ty\n"; }
        RemoteThumbnailSources foreign;
        Check(!foreign.Load(file) && foreign.Size() == 0, "a file of another format is not read");

        // A preview copy where RequestPreviewCopy puts it.
        const std::string previewDir = (dir / "previews").string();
        const std::string picture = RemoteFilerChild(pub, "scan.png");
        Check(RemotePreviewCopyPath(previewDir, picture, "scan.png", 42, 1700000000).empty(),
              "no preview copy, no thumbnail source");
        const fs::path copy = fs::path(previewDir) / RemotePreviewCacheKey(picture, 42, 1700000000) /
                              RemotePreviewLocalName("scan.png");
        fs::create_directories(copy.parent_path(), ec);
        { std::ofstream(copy, std::ios::binary) << "png"; }
        Check(RemotePreviewCopyPath(previewDir, picture, "scan.png", 42, 1700000000) == copy.string(),
              "a preview copy fetched before is found");
        Check(RemotePreviewCopyPath(previewDir, picture, "scan.png", 43, 1700000000).empty(),
              "not for the file changed on the server since");
        fs::remove_all(dir, ec);
    }

    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "PASSED", failures,
                failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
