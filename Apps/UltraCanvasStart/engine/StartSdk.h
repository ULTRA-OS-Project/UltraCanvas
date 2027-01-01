// Apps/UltraCanvasStart/engine/StartSdk.h
// The prebuilt SDK: the artifact CI publishes for each platform
// (Docs/UltraCanvasSDK.md), how it is named, where it is found, and how an
// archive of it is unpacked into a prefix an application's CMake can use.
// Version: 0.7.0 - DownloadSdk and CheckSdkUpdate ask again when the server does not
//                  answer; SdkUpdateCheck::ok only when it answered every question
// Version: 0.6.0 - SdkFitsSystem / SdkSystemWarning: the Linux SDK is for Ubuntu 22.04
// Version: 0.5.0 - an SDK is offered from the newest version that has this
//                  machine's archive (pub/LATEST-<OS>-<arch>) when the newest of
//                  all lacks it (SdkPlatformLatestUrl, SdkUpdateCheck::available,
//                  SdkVersionToOffer)
// Version: 0.4.0 - the update check: pub/LATEST names the newest version on the
//                  server (SdkLatestUrl, ParseLatestVersion, CheckSdkUpdate);
//                  SdkPrefixVersion reads an unpacked SDK's version;
//                  StartAppArchiveName / StartAppDownloadUrl for the matching
//                  UltraCanvasStart
// Version: 0.3.0 - DownloadSdk: the archive from start.ultraos.eu/pub, which CI's
//                  publish-sdk-website job fills, checked against its SHA256SUMS;
//                  SdkDownloadPage gone
// Version: 0.2.0 - the SDK is downloaded from the UltraOS download page in the
//                  browser; DownloadSdk and the direct asset URL are gone
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "StartTypes.h"

#include <cstdint>
#include <functional>
#include <string>

namespace UltraCanvasStart {

// "UltraCanvas-SDK-Linux-0.9.147-x86_64", the way .github/workflows/build.yml
// names it: Linux / MacOS / Windows, the framework version, x86_64 / arm64.
std::string SdkArtifactName(Platform platform, const std::string& version,
                            const std::string& architecture);

// The archive's file name: .tar.xz on Linux, .tar.gz on macOS, .zip on Windows.
std::string SdkArchiveName(Platform platform, const std::string& version,
                           const std::string& architecture);

// The Ubuntu release the Linux SDK is built on: the ubuntu-22.04 rows of
// .github/workflows/build.yml (scripts/tests/test_build_rows.py holds the two
// together). The SDK links that release's libraries by their versions - ICU 70,
// fmt 8, tinyxml2 9, dav1d 5, OpenLDAP 2.5 - which no other release packages
// together: on Ubuntu 24.04 the skeleton does not link, and an application
// that does link does not start.
inline constexpr const char* kSdkUbuntuVersion  = "22.04";
inline constexpr const char* kSdkUbuntuCodename = "jammy";

// Whether an application can be built with the prebuilt SDK on this machine.
// False on a Linux other than that Ubuntu release and the distributions built
// on it; true where the distribution could not be read, and on the other
// platforms, whose SDKs carry the libraries they need.
bool SdkFitsSystem(const SystemProfile& profile);

// What to say before such an SDK is fetched, and what to do instead; empty
// where the SDK fits. Plain text, one paragraph.
std::string SdkSystemWarning(const SystemProfile& profile);

// Where the SDKs are published. Every release build of main uploads its six
// archives, with a SHA256SUMS beside them, to the UltraOS server
// (.github/workflows/build.yml, publish-sdk-website), which serves them as
//
//   https://start.ultraos.eu/pub/<version>/<archive>
//   https://start.ultraos.eu/pub/<version>/SHA256SUMS
//
// SdkDownloadBase is that address up to and with "pub/". SdkReleasePage is
// the GitHub release tagged v<version>, which carries the same archives
// (publish-sdk): the way in when the server cannot be reached.
std::string SdkDownloadBase();
std::string SdkDownloadUrl(Platform platform, const std::string& version,
                           const std::string& architecture,
                           const std::string& base = SdkDownloadBase());
std::string SdkChecksumsUrl(const std::string& version,
                            const std::string& base = SdkDownloadBase());
std::string SdkReleasePage(const std::string& version);

// The SHA-256 a SHA256SUMS file (sha256sum's output: "<64 hex>  <name>", a
// '*' before the name in binary mode) gives for `archiveName`, in lower
// case; empty when the file does not list it.
std::string ChecksumFor(const std::string& sha256sums, const std::string& archiveName);

// Whether this build can download: the core was built with UltraNet
// (ULTRACANVAS_HAS_NET). Without it the Framework step opens the address in
// the browser instead.
bool SdkDownloadAvailable();

struct SdkDownloadResult {
    bool ok = false;
    std::string archive;    // the downloaded archive (UTF-8), on success
    std::string sha256;     // its SHA-256, as SHA256SUMS gives it
    bool verified = false;  // false only when this build has no SHA-256
    std::string error;      // what went wrong, for a message box
};

// bytesNow, and bytesTotal or -1 when the server did not say. Called on the
// thread that runs DownloadSdk.
using SdkDownloadProgress = std::function<void(int64_t bytesNow, int64_t bytesTotal)>;

// Downloads this platform's archive of `version` into `folder` (UTF-8),
// blocking: SHA256SUMS first, then the archive into <archive>.part, whose
// SHA-256 must be the one SHA256SUMS lists before it is renamed to the
// archive's name. A version the server does not have, an archive the sums
// do not list, a transfer that fails and a checksum that differs each end
// with ok false, an error that says which, and no file left behind. Each
// request is made up to three times while the server does not answer or
// answers 5xx. `base` is SdkDownloadBase(); a test points it at a server of its own.
SdkDownloadResult DownloadSdk(Platform platform, const std::string& version,
                              const std::string& architecture, const std::string& folder,
                              const SdkDownloadProgress& progress = {},
                              const std::string& base = SdkDownloadBase());

// ===== UPDATES =====
// The newest version on the server: scripts/upload-sdk-website.sh writes
//
//   https://start.ultraos.eu/pub/LATEST
//
// after every release it uploads - one line, the version ("0.9.604"), and
// never older than the version it replaces. SdkLatestUrl is its address.
//
// A release can lack an archive: macOS is built after the others, and only
// for the newest version. So the script keeps the same line for each
// platform, the newest version that has an archive for it:
//
//   https://start.ultraos.eu/pub/LATEST-MacOS-arm64
std::string SdkLatestUrl(const std::string& base = SdkDownloadBase());
std::string SdkPlatformLatestUrl(Platform platform, const std::string& architecture,
                                 const std::string& base = SdkDownloadBase());

// The version a LATEST file names: its first line that is not blank, with
// spaces, a UTF-8 BOM and a CR taken off, if it is x.y.z (digits and two
// dots). Empty for anything else - an HTML error page, an empty file.
std::string ParseLatestVersion(const std::string& text);

// The version in an UltraCanvasConfigVersion.cmake
// (`set(PACKAGE_VERSION "0.9.604")`, what write_basic_package_version_file
// writes); empty when it has none.
std::string ParsePackageVersion(const std::string& configVersionCmake);

// The version of the SDK unpacked at `prefix` (UTF-8): ParsePackageVersion of
// its lib/cmake/UltraCanvas/UltraCanvasConfigVersion.cmake, or failing that
// the version in the folder's name (UltraCanvas-SDK-Linux-0.9.604-x86_64).
// Empty when neither says.
std::string SdkPrefixVersion(const std::string& prefix);

struct SdkUpdateCheck {
    // LATEST names a version, and the server answered whatever else was asked:
    // with !ok, an empty `available` does not mean that there is no archive.
    bool ok = false;
    std::string installed;       // the version compared against
    std::string latest;          // the version LATEST names
    bool newer = false;          // latest is newer than installed
    std::string archive;         // the archive's name for this machine, of `latest`
    // The newest version whose SHA256SUMS lists an archive for this machine:
    // `latest`, or an older one while `latest` lacks it. Empty when the
    // server names none.
    std::string available;
    std::string error;           // why the check failed, when !ok
};

// Reads LATEST and the SHA256SUMS of the version it names, blocking; when
// that lists no archive for this machine, LATEST-<OS>-<arch> and the
// SHA256SUMS of the version that names. A server without that file, and one
// that names a version newer than LATEST (which was set back), leave
// `available` empty. A request without an answer, or answered 5xx, is made up
// to three times; then the check is !ok and the error says so. A build without the network library answers ok false
// with an error that says so. `base` as for DownloadSdk.
SdkUpdateCheck CheckSdkUpdate(Platform platform, const std::string& installed,
                              const std::string& architecture,
                              const std::string& base = SdkDownloadBase());

// The version to download over `installed`: check.available when it is newer
// (an empty `installed` is older than all), otherwise empty. The window asks
// again with the SDK in use now, which can differ from check.installed.
std::string SdkVersionToOffer(const SdkUpdateCheck& check, const std::string& installed);

// UltraCanvasStart itself, on the same GitHub release as the SDK:
// UltraCanvasStart-<OS>-<version>-<arch> as a .tar.xz on Linux, a .zip on
// Windows and a .dmg on macOS. A newer SDK can need a package this build's
// checks do not know, so the update offers the matching UltraCanvasStart too.
std::string StartAppArchiveName(Platform platform, const std::string& version,
                                const std::string& architecture);
std::string StartAppDownloadUrl(Platform platform, const std::string& version,
                                const std::string& architecture);

// The step that unpacks `archive` into `destination` (both UTF-8): tar on
// Linux and macOS, tar as well on Windows 10 and later (bsdtar reads zip),
// run through RunProcessCaptured.
PlanStep UnpackStep(const std::string& archive, const std::string& destination);

// The folder an archive unpacks to beside itself (UTF-8): the archive's path
// without .zip, .tar.xz or .tar.gz - the artifact name, when the file kept it.
std::string SdkUnpackedFolder(const std::string& archive);

// The prefix an unpacked archive gives: destination/<artifact name>, where
// lib/cmake/UltraCanvas/UltraCanvasConfig.cmake lives. Empty if not found.
std::string FindSdkPrefix(const std::string& destination);

// The version of the framework this binary was built from, which is the SDK
// version that matches it.
std::string FrameworkVersion();

} // namespace UltraCanvasStart
