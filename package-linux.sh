#!/bin/bash
# package-linux.sh - Create a portable, self-contained Linux distribution that
# bundles every UltraCanvas app together with a shared lib/ directory holding all
# dependent .so files. Unlike an AppImage (one app per bundle) this ships all the
# apps in a single relocatable tree, so the heavy dependency set is paid for once.
#
# Resulting layout:
#   UltraCanvas-Linux-<ver>-<arch>/            <- arch: x86_64 or arm64
#     UltraCanvasDemo  Texter  UltraFiler ...   <- wrapper scripts
#     add-to-menu.sh                            <- the apps in the desktop's menu (scripts/)
#     THIRD_PARTY_LICENSES.md                   <- the notices of what the package carries
#     bin/                                                 <- real ELF executables
#     lib/                                                 <- libUltraCanvas.so + all deps
#         ImageMagick-<ver>/                               <- ImageMagick coder modules
#         gstreamer-1.0/                                   <- GStreamer's plug-ins (audio and video codecs)
#     etc/ImageMagick-6/                                   <- ImageMagick config
#     share/{media,Docs,DemoApp}/                          <- runtime resources
#     share/applications/                                  <- desktop entries, for add-to-menu.sh
#
# Usage: ./package-linux.sh
# Env overrides:
#   BUILDDIR=<dir>   build tree to package (default: cmake-build-release)
#   OUTPUTDIR=<dir>  where the package/tarball is written (default: dist)
#   SKIP_BUILD=1     package an existing build without reconfiguring/rebuilding
#   ARCH=<name>      architecture label in the package name (default: derived
#                    from `uname -m`, x86_64 or arm64)

set -euo pipefail

PROJECTDIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILDDIR="${BUILDDIR:-$PROJECTDIR/cmake-build-release}"
OUTPUTDIR="${OUTPUTDIR:-$PROJECTDIR/dist}"
SKIP_BUILD="${SKIP_BUILD:-0}"

# Architecture label for the package name, and the Debian multiarch triplet the
# host's libraries live under. Both are derived from the running machine: this
# packager bundles the host's own .so files, so it only ever produces a native
# package (no cross-packaging). The labels match the ones the CI matrix uses for
# the macOS/Windows arm64 artifacts.
case "$(uname -m)" in
    x86_64|amd64)   ARCH="${ARCH:-x86_64}" ;;
    aarch64|arm64)  ARCH="${ARCH:-arm64}"  ;;
    *)              ARCH="${ARCH:-$(uname -m)}" ;;
esac
MULTIARCH="$(dpkg-architecture -qDEB_HOST_MULTIARCH 2>/dev/null \
    || gcc -print-multiarch 2>/dev/null \
    || echo "$(uname -m)-linux-gnu")"

# Apps to include (executable target names, output to the build root).
# UltraFIBU and UltraClaude are left out of the package for the moment
# (BUILD_ULTRAFIBU and BUILD_ULTRACLAUDE are off); add them back to APPS when
# they return.
# `ultramsg` is the UltraMessage command line (Apps/UltraMessageCli): post to,
# follow and query the per-user message channel.
# UltraAuthenticator and UltraPassword are built only when libsodium is found
# (UltraCrypt); without it they are skipped here like any app not built.
# UltraClipboard shows the clipboard history UltraDesktop records, and
# records it itself while it is open on another desktop.
# UltraNotifications keeps the notifications after their toast has gone and
# counts the unread for UltraDesktop's bell.
# UltraToDo is the task list, with reminders and alarms.
# UltraAlbum shows the photos and videos of a phone; here, of folders.
# FontFinder offers openly licensed fonts from the ULTRA OS font mirror and
# installs them for the user; built only with UltraCrypt (libsodium) and UltraNet.
# UltraCharMap is the character map: every character of any font, inserted
# into a text or copied.
# QRreader reads the QR code in a picture and opens its link; built only with
# the QR decoder (zbar).
# UltraAccount is the ULTRA OS account: sign-up, email and phone, subscription.
# UltraAffiliates is the store's affiliate programme: links, numbers, payouts.
# UltraWeb carries its WebAssembly engine (wasmtime) linked in statically.
# UltraCanvasStart, the setup application, is in the bundle like every app;
# scripts/package-ultracanvasstart.sh cuts it out of the bundle on its own.
# `UltraPress` is one program too (Apps/UltraPress): the commands - a
# starter site, the check, a page's HTML shadow, the static publish, the
# WordPress import - and, given a site folder, the editor window. Outputs
# to bin/.
APPS=(UltraCanvasDemo Texter UltraFiler UltraMail UltraAIApp UltraViewer UltraPaint ArtCreator
      UltraNetMonitor DeviceExplorer ultramsg UOS-Settings UOS-Localisation
      UltraAuthenticator UltraAccount UltraAffiliates UltraPassword UltraClipboard UltraNotifications UltraToDo UltraAlbum UltraWeb UltraCanvasStart UltraPress
      SmartHomeCenter UltraDBAdmin FontFinder UltraCharMap QRreader)

# AnchorPoint is peer-to-peer file sharing: the window, and `anchorpoint-cli`,
# the same transfers from a terminal. Both output to bin/.
APPS+=(AnchorPoint anchorpoint-cli)

# ChatCube, the messenger; its networks are the UltraIM provider modules
# copied to bin/Plugins/UltraIM below.
APPS+=(ChatCube)

# UltraFeedback is the report window behind "Report a problem" in Texter,
# ArtCreator, UltraPaint, UltraClipboard and UltraOffice: they start it by
# name from their own folder (bin/ here), so it travels with them. Outputs
# to bin/.
APPS+=(UltraFeedback)

# Built by every CI run and in the Windows package, which takes every .exe of
# the build, but in no Linux one up to 0.9.733: this list did not name them.
# UltraDesktop starts UltraSnip (its screenshot button).
APPS+=(EmailCleaner UltraCleaner UltraDesktop UltraOffice UltraSnip UltraSocial
       UltraStore UltraVideo)

# Programs an app starts by name that this package leaves out on purpose,
# each with its reason; the check after the executables are copied refuses
# every other one that was built and is not in the package. None today.
STARTED_BUT_NOT_PACKAGED=()

# Packaged programs without a desktop entry (Apps/*/*.desktop): command lines
# that have no place in a menu. Every other one must have an entry, or
# add-to-menu.sh would leave it out without a word.
NO_MENU_ENTRY=(ultramsg)

# Shared libraries that must come from the host, NOT be bundled: the glibc/loader
# core, and the GPU/GL/driver + display stack that has to match the running system.
# libstdc++ / libgcc_s ARE bundled on purpose so the package runs on older distros.
EXCLUDE_PATTERNS=(
    'ld-linux' 'libc.so' 'libm.so' 'libdl.so' 'libpthread.so' 'librt.so'
    'libresolv.so' 'libutil.so' 'libnsl.so' 'libnss_' 'libpthread' 'libmvec.so'
    'libanl.so' 'libBrokenLocale.so' 'libcrypt.so' 'libthread_db'
    'libGL.so' 'libGLX' 'libGLdispatch' 'libEGL' 'libGLESv1' 'libGLESv2'
    'libOpenGL' 'libglapi' 'libgbm' 'libdrm'
    'libX11' 'libxcb' 'libX11-xcb' 'libwayland'
    # libudev reads the running udev's database under /run/udev, so it has to
    # be the host's own (systemd's, or eudev's on non-systemd distros); every
    # desktop distro ships libudev.so.1.
    'libudev.so'
)

# --- helpers -----------------------------------------------------------------

log() { printf '%s\n' "$*"; }

is_excluded() {
    local name="$1" pat
    for pat in "${EXCLUDE_PATTERNS[@]}"; do
        [[ "$name" == "$pat"* ]] && return 0
    done
    return 1
}

# --- version -----------------------------------------------------------------

VERSION=$(sed -nE '1s/^#### [0-9-]+ \*([0-9]+\.[0-9]+\.[0-9]+)\*.*/\1/p' \
    "$PROJECTDIR/Docs/UltraCanvas/CHANGELOG.md")
if [ -z "$VERSION" ]; then
    echo "Error: could not parse version from Docs/UltraCanvas/CHANGELOG.md" >&2
    exit 1
fi
log "=== UltraCanvas portable Linux packager (v$VERSION, $ARCH) ==="

# --- build (shared) ----------------------------------------------------------

if [ "$SKIP_BUILD" != "1" ]; then
    log "Configuring + building (shared) into $BUILDDIR ..."
    # UltraMail signs in through the ULTRA OS OAuth sign-in service
    # (Server/OAuthCallback; the address is Apps/UltraMail/CMakeLists.txt's
    # ULTRAMAIL_OAUTH_SERVICE_URL default), so no client credentials are
    # baked into a release. See Docs/UltraMail/AccountSetup.md section 3.
    cmake -S "$PROJECTDIR" -B "$BUILDDIR" \
        -DCMAKE_BUILD_TYPE=Release \
        -DULTRACANVAS_BUILD_SHARED=ON
    cmake --build "$BUILDDIR" -j"$(nproc)"
else
    log "SKIP_BUILD=1 -> packaging existing build in $BUILDDIR"
fi

# --- skeleton ----------------------------------------------------------------

PKGNAME="UltraCanvas-Linux-$VERSION-$ARCH"
PKG="$OUTPUTDIR/$PKGNAME"
rm -rf "$PKG"
mkdir -p "$PKG"/{bin,lib,etc,share}

# --- executables -------------------------------------------------------------

# Most targets land in the build root; some set RUNTIME_OUTPUT_DIRECTORY to
# `bin/` (UltraFIBU does). Looking in only one of the two is why an app can be
# built by CI, pass its tests, and still be missing from the package with
# nothing but a "skip ... (not built)" line to say so.
FOUND_APPS=()
for app in "${APPS[@]}"; do
    src=""
    for cand in "$BUILDDIR/$app" "$BUILDDIR/bin/$app"; do
        if [ -x "$cand" ]; then src="$cand"; break; fi
    done
    if [ -n "$src" ]; then
        cp "$src" "$PKG/bin/"
        FOUND_APPS+=("$app")
        log "  exe  $app"
    else
        log "  skip $app (not built)"
    fi
done
if [ "${#FOUND_APPS[@]}" -eq 0 ]; then
    echo "Error: no executables found in $BUILDDIR" >&2
    exit 1
fi

# A program one app starts by name has to be in the package with it:
# UltraCanvasDesktopShell::LaunchProgram looks beside the running executable
# (bin/ here) and then on the PATH. Being built is not enough - UltraFeedback
# was built by every CI run and was in no Linux archive, because APPS did not
# name it and the "skip" line above is all that said so; "Report a problem"
# then answered "UltraFeedback could not be started" in each of them. So every
# name the sources start that this build produced is in bin/ by now, or is
# listed in STARTED_BUT_NOT_PACKAGED with its reason.
MISSING_COMPANIONS=()
while IFS= read -r name; do
    [ -n "$name" ] || continue
    [ -e "$PKG/bin/$name" ] && continue
    # Not something this build made (cmake, sudo, pkg-config ...): the
    # system's own program, nothing to package.
    [ -f "$BUILDDIR/$name" ] || [ -f "$BUILDDIR/bin/$name" ] || continue
    case " ${STARTED_BUT_NOT_PACKAGED[*]} " in *" $name "*) continue ;; esac
    MISSING_COMPANIONS+=("$name")
done < <(grep -rhoE '(LaunchProgram|FindProgram)\("[A-Za-z0-9_.-]+"' \
             --include='*.cpp' --include='*.h' --include='*.mm' \
             "$PROJECTDIR/Apps" "$PROJECTDIR/UltraCanvas" \
         | sed -E 's/.*\("([^"]+)"/\1/' | sort -u)
if [ "${#MISSING_COMPANIONS[@]}" -gt 0 ]; then
    echo "Error: built, started by name from another app, and not in the package: ${MISSING_COMPANIONS[*]}" >&2
    echo "       Add each to APPS in package-linux.sh, or to STARTED_BUT_NOT_PACKAGED with the reason." >&2
    exit 1
fi

# --- desktop entries, for the application menu --------------------------------

# Unpacking an archive runs nothing, so the package cannot put itself into the
# menu: it carries each program's entry and add-to-menu.sh, which writes them
# to the user's applications folder with this folder's paths. package-store-app.sh
# takes the entries from here too.
mkdir -p "$PKG/share/applications"
cp "$PROJECTDIR/scripts/add-to-menu.sh" "$PKG/add-to-menu.sh"
chmod 755 "$PKG/add-to-menu.sh"
WITHOUT_ENTRY=()
for app in "${FOUND_APPS[@]}"; do
    entry="$(grep -lxF "TryExec=$app" "$PROJECTDIR"/Apps/*/*.desktop | head -1 || true)"
    if [ -n "$entry" ]; then
        cp "$entry" "$PKG/share/applications/"
        continue
    fi
    case " ${NO_MENU_ENTRY[*]} " in *" $app "*) continue ;; esac
    WITHOUT_ENTRY+=("$app")
done
if [ "${#WITHOUT_ENTRY[@]}" -gt 0 ]; then
    echo "Error: packaged without a desktop entry (Apps/<App>/<App>.desktop with TryExec=<program>): ${WITHOUT_ENTRY[*]}" >&2
    echo "       Add one for each, or name it in NO_MENU_ENTRY in package-linux.sh if it is a command line." >&2
    exit 1
fi
log "  menu $(ls -1 "$PKG/share/applications"/*.desktop | wc -l) desktop entries (add-to-menu.sh)"

# --- UltraCanvas + plugin libs ----------------------------------------------

if compgen -G "$BUILDDIR/lib/*.so*" > /dev/null; then
    cp -a "$BUILDDIR"/lib/*.so* "$PKG/lib/"
fi
# libVideoFX ships with the rest: UltraVideo links it (and FFmpeg through it),
# so the package carries the engine since UltraVideo 0.1.0.

# --- UltraNet plug-ins (dlopened by UltraMail, EmailCleaner, and the printer and scanner discovery of every app) ---

# These are MODULE libraries built to $BUILDDIR/Plugins/UltraNet, not lib/, so
# the glob above misses them - which is why a CI archive could ship every app
# yet leave UltraMail reporting "the IMAP plug-in was not found". UltraMail's
# ResolvePluginDirectory() looks first at <exe>/Plugins/UltraNet, i.e.
# bin/Plugins/UltraNet in this layout, so land them there: the strip and
# transitive-dependency passes below both recurse into bin/, so the plug-ins
# get stripped and their own deps (libcurl/libssl for imap/smtp, …) bundled.
if compgen -G "$BUILDDIR/Plugins/UltraNet/*.so" > /dev/null; then
    mkdir -p "$PKG/bin/Plugins/UltraNet"
    cp -a "$BUILDDIR"/Plugins/UltraNet/*.so "$PKG/bin/Plugins/UltraNet/"
    log "  plugins UltraNet ($(ls -1 "$PKG/bin/Plugins/UltraNet"/*.so | wc -l) DSOs)"
fi

# --- UltraIM provider modules (loaded by ChatCube) ---------------------------

# Likewise MODULE libraries, in $BUILDDIR/Plugins/UltraIM; ChatCube looks in
# <exe>/Plugins/UltraIM. Without ultraim_direct it can only report "The
# ChatCube Direct module was not found", so a ChatCube without it fails here.
if compgen -G "$BUILDDIR/Plugins/UltraIM/*.so" > /dev/null; then
    mkdir -p "$PKG/bin/Plugins/UltraIM"
    cp -a "$BUILDDIR"/Plugins/UltraIM/*.so "$PKG/bin/Plugins/UltraIM/"
    log "  plugins UltraIM ($(ls -1 "$PKG/bin/Plugins/UltraIM"/*.so | wc -l) DSOs)"
fi
# TDLib for the Telegram provider (fetched at configure time by
# cmake/UltraCanvasTdlib.cmake): loaded from <exe>/Plugins/UltraIM/tdlib at
# run time, not linked, so the bundler below never sees it - copied as is.
if [ -f "$BUILDDIR/Plugins/UltraIM/tdlib/libtdjson.so" ]; then
    mkdir -p "$PKG/bin/Plugins/UltraIM/tdlib"
    cp -a "$BUILDDIR"/Plugins/UltraIM/tdlib/. "$PKG/bin/Plugins/UltraIM/tdlib/"
    log "  TDLib (Plugins/UltraIM/tdlib/libtdjson.so)"
fi
if [ -x "$PKG/bin/ChatCube" ] && [ ! -f "$PKG/bin/Plugins/UltraIM/ultraim_direct.so" ]; then
    echo "Error: ChatCube is packaged without bin/Plugins/UltraIM/ultraim_direct.so, its ChatCube Direct provider" >&2
    exit 1
fi

# --- strip our own binaries --------------------------------------------------

# Only what this build produced: bin/ and the libraries copied from the build
# tree just above. The host libraries collected below come from distro
# packages, which are already stripped. --strip-unneeded drops the static
# symbol table and any DWARF but keeps .dynsym, so the executables built with
# ENABLE_EXPORTS still export the core symbols the dlopen()ed plug-ins bind to.
# A build carrying -g (Debug, RelWithDebInfo, or the -gdwarf-4 that sat in the
# top-level CMakeLists.txt) otherwise ships its DWARF: 907 MB of binaries that
# are 100 MB stripped.
log "Stripping executables and UltraCanvas libraries ..."
while IFS= read -r -d '' f; do
    if [ "$(head -c4 "$f" | tr -d '\0')" = $'\x7fELF' ]; then
        strip --strip-unneeded "$f"
    fi
done < <(find "$PKG/bin" "$PKG/lib" -type f -print0)

# --- libvips' loader modules and libheif's codec plug-ins ---------------------
# Both are opened at run time (g_module_open / dlopen), so ldd below never
# sees them: without this a package built on a system whose libvips keeps
# HEIF and JPEG XL in modules (8.13 on, Ubuntu 24.04) or whose libheif keeps
# its decoders in plug-ins would read neither HEIC, AVIF nor JXL. Copied
# under lib/ with their layout; the launcher points libvips (VIPSHOME) and
# libheif (LIBHEIF_PLUGIN_PATH) at them, and the closure pass picks up what
# they link.

log "Bundling libvips modules and libheif plug-ins ..."
for moddir in "/usr/lib/$MULTIARCH"/vips-modules-*; do
    if [ -d "$moddir" ]; then
        mkdir -p "$PKG/lib/$MULTIARCH"
        cp -a "$moddir" "$PKG/lib/$MULTIARCH/"
        log "  $(basename "$moddir") ($(ls -1 "$moddir"/*.so 2>/dev/null | wc -l) modules)"
    fi
done
if [ -d "/usr/lib/$MULTIARCH/libheif/plugins" ]; then
    mkdir -p "$PKG/lib/libheif"
    cp -a "/usr/lib/$MULTIARCH/libheif/plugins" "$PKG/lib/libheif/"
    log "  libheif plug-ins ($(ls -1 "$PKG/lib/libheif/plugins"/*.so 2>/dev/null | wc -l))"
fi

# --- GStreamer's plug-ins ------------------------------------------------------
# Also opened at run time. They load only into a GStreamer of their own version
# or a newer one, so on a distribution newer than the build machine none of the
# installed ones fitted the GStreamer in lib/: no .m4a and no video played, and
# installing gst-libav there changed nothing. scripts/gstreamer-env.sh, which
# the launchers read, points GStreamer at these.
#
# By name, so that a build machine with more installed makes the same package:
# what the players and the recorder's pipelines are built from, then the
# containers and codecs. libav is FFmpeg (AAC, ALAC, H.264, ...), whose
# libraries VideoFX brings anyway. Not soup (http): it opens libsoup by itself,
# the host's, which does not fit the GLib in lib/. "a|b" is one plug-in under
# the names of different versions: b from GStreamer 1.22 on.
GST_PLUGINS=(
    coreelements typefindfunctions playback app pbtypes audioconvert audioresample audiorate
    volume autodetect pulseaudio alsa videorate videofilter
    'videoconvert|videoconvertscale' 'videoscale|videoconvertscale'
    deinterlace overlaycomposition subparse video4linux2
    isomp4 matroska avi flv ogg wavparse id3demux apetag audioparsers
    libav vorbis opus theora flac mpg123 vpx jpeg
)
# No `ldd | grep -q`: under pipefail that reads the status of an ldd grep cut short.
CORE_LINKS="$(ldd "$PKG"/lib/libUltraCanvas.so* 2>/dev/null || true)"
if [[ "$CORE_LINKS" == *libgstreamer-1.0.so* ]]; then
    log "Bundling GStreamer's plug-ins ..."
    GST_FROM="$(pkg-config --variable=pluginsdir gstreamer-1.0 2>/dev/null || true)"
    GST_FROM="${GST_FROM:-/usr/lib/$MULTIARCH/gstreamer-1.0}"
    GST_SCANNER="$(pkg-config --variable=pluginscannerdir gstreamer-1.0 2>/dev/null || true)/gst-plugin-scanner"
    # libgstreamer-1.0.so.0.2003.0 is 1.20.3
    GST_CORE="$(readlink -f "$(awk '$1 == "libgstreamer-1.0.so.0" { print $3; exit }' <<< "$CORE_LINKS")")"
    GST_MINOR="$(sed -nE 's/.*\.so\.0\.([0-9]+)[0-9]{2}\.[0-9]+$/\1/p' <<< "$GST_CORE")"
    if [ -z "$GST_MINOR" ]; then
        echo "Error: no GStreamer version in the name of $GST_CORE" >&2
        exit 1
    fi
    mkdir -p "$PKG/lib/gstreamer-1.0"
    GST_MISSING=()
    for plugin in "${GST_PLUGINS[@]}"; do
        found=false
        for name in ${plugin//|/ }; do
            [ -f "$GST_FROM/libgst$name.so" ] || continue
            cp -L "$GST_FROM/libgst$name.so" "$PKG/lib/gstreamer-1.0/"
            found=true
            break
        done
        $found || GST_MISSING+=("$plugin")
    done
    if [ -x "$GST_SCANNER" ]; then
        cp -L "$GST_SCANNER" "$PKG/lib/gstreamer-1.0/gst-plugin-scanner"
    else
        log "  Warning: no gst-plugin-scanner - a plug-in that crashes takes the application with it"
    fi
    sed -e "s|@MULTIARCH@|$MULTIARCH|g" -e "s|@GST_MINOR@|$GST_MINOR|g" \
        "$PROJECTDIR/scripts/gstreamer-env.sh" > "$PKG/lib/gstreamer-1.0/env.sh"
    log "  GStreamer 1.$GST_MINOR: $(ls -1 "$PKG/lib/gstreamer-1.0"/*.so 2>/dev/null | wc -l) plug-ins"
    if [ "${#GST_MISSING[@]}" -gt 0 ]; then
        log "  Warning: not on this machine, so what they play the package does not: ${GST_MISSING[*]}"
        log "           (gstreamer1.0-plugins-base, -plugins-good, -pulseaudio, -alsa and -libav have them)"
    fi
fi

# --- collect dependent .so (transitive closure) ------------------------------

log "Collecting dependent shared libraries ..."
declare -A SKIPPED
copy_deps_once() {
    local added=0 target dep resolved base
    while IFS= read -r -d '' target; do
        # ldd lines:  libfoo.so.1 => /path/libfoo.so.1 (0x..)
        while read -r base _arrow resolved _addr; do
            [ "$_arrow" = "=>" ] || continue
            [ -f "$resolved" ] || continue
            if is_excluded "$base"; then
                SKIPPED["$base"]=1
                continue
            fi
            [ -e "$PKG/lib/$base" ] && continue
            cp -L "$resolved" "$PKG/lib/$base"
            log "    + $base"
            added=1
        done < <(ldd "$target" 2>/dev/null)
    done < <(find "$PKG/bin" "$PKG/lib" -type f \( -name '*.so*' -o -perm -u+x \) -print0)
    # return 0 (success -> keep looping) if we added a new lib this pass
    [ "$added" -eq 1 ]
}
# Repeat until a full pass adds nothing new.
while copy_deps_once; do :; done

if [ "${#SKIPPED[@]}" -gt 0 ]; then
    log "  (left to host: ${!SKIPPED[*]})"
fi

# --- ImageMagick delegate (used by libvips) ----------------------------------

log "Bundling ImageMagick delegate ..."
IM_LIBDIR=$(ls -d "/usr/lib/$MULTIARCH"/ImageMagick-* 2>/dev/null | head -1 || true)
if [ -n "$IM_LIBDIR" ]; then
    cp -a "/usr/lib/$MULTIARCH"/libMagickCore-*.so* "$PKG/lib/" 2>/dev/null || true
    cp -a "/usr/lib/$MULTIARCH"/libMagickWand-*.so* "$PKG/lib/" 2>/dev/null || true
    cp -a "$IM_LIBDIR" "$PKG/lib/"
    log "  modules: $(basename "$IM_LIBDIR")"
fi
if [ -d /etc/ImageMagick-6 ]; then
    cp -a /etc/ImageMagick-6 "$PKG/etc/"
fi

# --- wrapper launcher scripts ------------------------------------------------

log "Writing wrapper launchers ..."
for app in "${FOUND_APPS[@]}"; do
    cat > "$PKG/$app" <<'WRAP'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
export LD_LIBRARY_PATH="$HERE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
IM_LIB="$(ls -d "$HERE"/lib/ImageMagick-* 2>/dev/null | head -1)"
# libvips finds its loader modules under $VIPSHOME/lib/<multiarch>/vips-modules-*
# and libheif its codec plug-ins in LIBHEIF_PLUGIN_PATH (see the bundling
# step): nothing is set where the package carries none.
if ls -d "$HERE"/lib/*/vips-modules-* >/dev/null 2>&1; then
    export VIPSHOME="$HERE"
fi
if [ -d "$HERE/lib/libheif/plugins" ]; then
    export LIBHEIF_PLUGIN_PATH="$HERE/lib/libheif/plugins"
fi
# GStreamer's codecs: the package's own (scripts/gstreamer-env.sh).
GST_DIR="$HERE/lib/gstreamer-1.0"
if [ -f "$GST_DIR/env.sh" ]; then
    . "$GST_DIR/env.sh"
fi
if [ -n "$IM_LIB" ]; then
    export MAGICK_HOME="$HERE"
    export MAGICK_CONFIGURE_PATH="$HERE/etc/ImageMagick-6:$IM_LIB/config-Q16"
    export MAGICK_CODER_MODULE_PATH="$IM_LIB/modules-Q16/coders"
    export MAGICK_FILTER_MODULE_PATH="$IM_LIB/modules-Q16/filters"
fi
# UltraFIBU reads its chart of accounts and tax keys from data files. It finds
# them next to its own binary as well, but the packaged layout puts them under
# share/, so point at that directly. Harmless for every other app.
if [ -d "$HERE/share/UltraFIBU/data" ]; then
    export ULTRAFIBU_DATA_DIR="$HERE/share/UltraFIBU/data"
fi
exec "$HERE/bin/__APP__" "$@"
WRAP
    sed -i "s/__APP__/$app/" "$PKG/$app"
    chmod +x "$PKG/$app"
done

# --- resources ---------------------------------------------------------------

log "Copying resources ..."
mkdir -p "$PKG/share"
cp -r "$PROJECTDIR/media" "$PKG/share/media"
cp -r "$PROJECTDIR/Docs"  "$PKG/share/Docs"
mkdir -p "$PKG/share/DemoApp"
cp "$PROJECTDIR"/Apps/DemoApp/*.cpp "$PKG/share/DemoApp/" 2>/dev/null || true
# The third-party notices, at the top where a person sees them: the licences
# of the bundled code and fonts ask for them beside every copy.
cp "$PROJECTDIR/THIRD_PARTY_LICENSES.md" "$PKG/THIRD_PARTY_LICENSES.md"

# No UltraFIBU data files in the package: UltraFIBU is not distributed for
# the moment. When it returns, copy Apps/UltraFIBU/data to
# "$PKG/share/UltraFIBU/data" and "$PKG/bin/data" again.

# --- archive -----------------------------------------------------------------

log "Creating tarball ..."
tar -C "$OUTPUTDIR" -czf "$OUTPUTDIR/$PKGNAME.tar.gz" "$PKGNAME"

TOTAL_SIZE=$(du -sh "$PKG" | cut -f1)
log ""
log "=== Package complete ==="
log "  Apps:     ${FOUND_APPS[*]}"
log "  Size:     $TOTAL_SIZE"
log "  Dir:      $PKG"
log "  Tarball:  $OUTPUTDIR/$PKGNAME.tar.gz"
log "  Menu:     ./add-to-menu.sh in the unpacked folder"
