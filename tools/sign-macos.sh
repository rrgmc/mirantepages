#!/bin/sh
# Adapted from mirante-core tools/sign-macos.sh.
#
# Signs an installed Mirante Pages.app. The install runs it after macdeployqt,
# which leaves the bundle's binaries unsigned, and the signing job of the
# release workflow runs it with a Developer ID. Each build also runs it ad hoc
# on the copy in <build>/bin (cmake/MpDeploy_macos.cmake). See
# docs/decisions/0030-packages-from-cmake-install-and-cpack.md and
# docs/decisions/0031-releases-from-a-version-tag.md.
#
#   sh tools/sign-macos.sh <app bundle> <identity> <entitlements of QtWebEngineProcess>
#
# With the identity "-", it signs ad hoc, which is enough to start the app on
# the Mac that made it. With a certificate, it signs every piece from the
# inside out, with the hardened runtime and a secure timestamp, as
# notarisation requires, and gives QtWebEngineProcess its entitlements.
#
# The bundle also holds the native messaging host, Contents/MacOS/
# mirantepages-host, which Chrome starts. It is signed on its own, before the
# app, with the identifier com.rrgmc.mirantepages.host and no entitlements.

set -eu

[ $# -eq 3 ] || { echo "usage: sh tools/sign-macos.sh <app bundle> <identity> <entitlements>" >&2; exit 2; }
APP=$1
IDENTITY=$2
ENTITLEMENTS=$3

HOST="$APP/Contents/MacOS/mirantepages-host"
HOST_IDENTIFIER=com.rrgmc.mirantepages.host

[ -f "$HOST" ] || { echo "$HOST is missing" >&2; exit 1; }

if [ "$IDENTITY" = "-" ]; then
    # --deep signs every nested piece, the host among them with its file name
    # as identifier. The host then gets its own identifier, and the app is
    # sealed again over it. Ad hoc signatures get no timestamp.
    codesign --force --deep --sign - "$APP"
    codesign --force --sign - --identifier "$HOST_IDENTIFIER" "$HOST"
    codesign --force --sign - "$APP"
    codesign --verify --deep --strict "$APP"
    exit 0
fi

sign() {
    codesign --force --options runtime --timestamp --sign "$IDENTITY" "$@"
}

FRAMEWORKS="$APP/Contents/Frameworks"
HELPER="$FRAMEWORKS/QtWebEngineCore.framework/Versions/A/Helpers/QtWebEngineProcess.app"

# Loose libraries and plugins first.
find "$APP/Contents" -type f \( -name '*.dylib' -o -name '*.so' \) -print0 | xargs -0 -n 1 sh -c '
    codesign --force --options runtime --timestamp --sign "$0" "$1"' "$IDENTITY"

# The helper, with its entitlements, before the framework that holds it.
if [ -d "$HELPER" ]; then
    sign --entitlements "$ENTITLEMENTS" "$HELPER"
fi

# Each framework, after what it holds.
for framework in "$FRAMEWORKS"/*.framework; do
    [ -d "$framework" ] && sign "$framework"
done

# The host, with its own identifier and no entitlements, before the app that
# holds it.
sign --identifier "$HOST_IDENTIFIER" "$HOST"

# The app last.
sign "$APP"

codesign --verify --deep --strict --verbose=2 "$APP"
