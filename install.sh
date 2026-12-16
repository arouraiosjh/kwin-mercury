#!/bin/sh
# Installs mercury.so into the KWin effects plugin directory.
# The binary must match the KWin it runs on - build it here first (./build.sh).
set -e

if [ "$(id -u)" -ne 0 ]; then
    echo "Please run as root: sudo ./install.sh" >&2
    exit 1
fi

DEST=""
if command -v qtpaths6 >/dev/null 2>&1; then
    DEST="$(qtpaths6 --query QT_INSTALL_PLUGINS)/kwin/effects/plugins"
fi
if [ -z "$DEST" ] || [ ! -d "$DEST" ]; then
    for d in /usr/lib/*/qt6/plugins/kwin/effects/plugins \
             /usr/lib/qt6/plugins/kwin/effects/plugins \
             /usr/lib64/qt6/plugins/kwin/effects/plugins; do
        if [ -d "$d" ]; then
            DEST="$d"
            break
        fi
    done
fi
if [ -z "$DEST" ]; then
    echo "Could not find the KWin effects plugin directory." >&2
    exit 1
fi

HERE=$(dirname "$0")
SO=""
for candidate in "$HERE/mercury.so" "$HERE/build/bin/kwin/effects/plugins/mercury.so"; do
    if [ -f "$candidate" ]; then
        SO="$candidate"
        break
    fi
done
if [ -z "$SO" ]; then
    echo "mercury.so not found. Run ./build.sh first, or use the release tarball." >&2
    exit 1
fi

install -d "$DEST"
install -m 755 "$SO" "$DEST/mercury.so"
echo "Installed: $DEST/mercury.so"

echo
echo "Enable the effect with:"
echo "  kwriteconfig6 --file kwinrc --group Plugins --key mercuryEnabled true"
echo "  qdbus6 org.kde.KWin /KWin reconfigure"
echo "or: System Settings -> Desktop Effects -> Mercury"
