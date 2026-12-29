# scripts/vcpkg-install.sh - vcpkg_install, for the sysroot scripts to source
# (android-bootstrap-sysroot.sh, ios-bootstrap-sysroot.sh).
#
# vcpkg tries a download three times within half a minute and gives it up, and
# a server that has had too many requests refuses for longer than that:
# gitlab.freedesktop.org answered 429 for pixman on pull request #1622 and for
# freetype on #1693, and each time ended a run whose other libraries built. So
# a run that lacked only sources is started again after a wait; what is
# installed stays, and only the rest is built.

# Whether every port the run logged in $1 could not build lacked only its
# source: a later try can fetch that, and cannot mend a compiler's error.
only_downloads_failed() {
    awk '
        /^Building [a-z0-9]/                         { download = 0 }
        /Download failed, halting portfile/          { download = 1 }
        /^error: building .* failed with: CASCADED_/ { next }
        /^error: building .* failed with: /          { if (download) missing++; else broken++; download = 0 }
        END                                          { exit !(missing > 0 && broken == 0) }
    ' "$1"
}

# vcpkg_install NAME VCPKG_ROOT ARGUMENTS...
# Runs vcpkg with the arguments; NAME is the script, for the messages. All
# output goes to stderr. When it fails for good, the logs of the ports that
# did not build are printed and named, and the status is 1.
#   UC_NET_ATTEMPTS (4)      how often it is run, when only downloads fail
#   UC_NET_RETRY_DELAY (60)  the seconds before the second run, doubled after
vcpkg_install() {
    local name="$1" root="$2" log failed port file
    shift 2
    log="$(mktemp "${TMPDIR:-/tmp}/$name.XXXXXX")"
    local attempts=${UC_NET_ATTEMPTS:-4} delay=${UC_NET_RETRY_DELAY:-60} n=1
    # pipefail is the caller's: without it tee's status would be the answer.
    until VCPKG_ROOT="$root" "$root/vcpkg" "$@" 2>&1 | tee "$log" >&2; do
        if [ "$n" -lt "$attempts" ] && only_downloads_failed "$log"; then
            echo "$name: sources did not download (try $n of $attempts), trying again in ${delay}s" >&2
            sleep "$delay"
            n=$((n + 1))
            delay=$((delay * 2))
            continue
        fi
        failed=$(grep -oE '[a-z0-9][a-z0-9-]*:[a-z0-9-]+( failed with)?: [A-Z_]+' "$log" \
            | grep -vE ': (SUCCEEDED|CASCADED_[A-Z_]*)$' | cut -d: -f1 | sort -u | tr '\n' ' ' || true)
        for port in $failed; do
            for file in "$root/buildtrees/$port"/*.log; do
                [ -f "$file" ] || continue
                echo "::group::$port/$(basename "$file") (last 80 lines)" >&2
                tail -n 80 "$file" >&2
                echo "::endgroup::" >&2
            done
        done
        echo "$name: vcpkg failed; ports that failed to build: ${failed:-none named - see the vcpkg output above}" >&2
        rm -f "$log"
        return 1
    done
    rm -f "$log"
}
