# scripts/gstreamer-env.sh - GStreamer's plug-ins for a portable Linux package.
#
# package-linux.sh puts this file into the package as lib/gstreamer-1.0/env.sh,
# beside the plug-ins it belongs to, with the two @...@ words filled in, and
# the launchers read it (". env.sh") with GST_DIR set to that folder.
#
# Every audio and video codec of GStreamer is a plug-in, and a plug-in only
# loads into a GStreamer of its own version or a newer one. The package brings
# the GStreamer it was built with, so on a newer distribution none of the
# system's plug-ins loaded and no .m4a and no video played, whatever was
# installed there - and on Fedora, Arch and openSUSE it did not even look in
# the right folder. The package therefore carries the matching plug-ins.
# Version: 1.0.0
# Author: UltraCanvas Framework / ULTRA OS

# A person who names folders of their own keeps them.
if [ -z "${GST_PLUGIN_SYSTEM_PATH_1_0:-}${GST_PLUGIN_SYSTEM_PATH:-}" ]; then
    GST_PLUGIN_SYSTEM_PATH_1_0="$GST_DIR"
    # The system's plug-ins after the package's (hardware decoders, more
    # codecs), where its GStreamer is of the same version (1.20.3 is
    # libgstreamer-1.0.so.0.2003.0): those load.
    for GST_SYSTEM in /usr/lib/@MULTIARCH@ /usr/lib64 /usr/lib; do
        case "$(readlink -f "$GST_SYSTEM/libgstreamer-1.0.so.0" 2>/dev/null)" in
            */libgstreamer-1.0.so.0.@GST_MINOR@[0-9][0-9].*)
                if [ -d "$GST_SYSTEM/gstreamer-1.0" ]; then
                    GST_PLUGIN_SYSTEM_PATH_1_0="$GST_PLUGIN_SYSTEM_PATH_1_0:$GST_SYSTEM/gstreamer-1.0"
                    break
                fi ;;
        esac
    done
    export GST_PLUGIN_SYSTEM_PATH_1_0
    unset GST_SYSTEM
fi
if [ -z "${GST_PLUGIN_SCANNER_1_0:-}${GST_PLUGIN_SCANNER:-}" ] && [ -x "$GST_DIR/gst-plugin-scanner" ]; then
    export GST_PLUGIN_SCANNER_1_0="$GST_DIR/gst-plugin-scanner"
fi
# The list of what each plug-in offers, apart from the system's: two
# GStreamer versions sharing one file rewrite it at every change between them.
if [ -z "${GST_REGISTRY_1_0:-}${GST_REGISTRY:-}" ] && [ -n "${XDG_CACHE_HOME:-}${HOME:-}" ]; then
    export GST_REGISTRY_1_0="${XDG_CACHE_HOME:-$HOME/.cache}/ultracanvas/gstreamer-1.@GST_MINOR@-$(uname -m).bin"
fi
