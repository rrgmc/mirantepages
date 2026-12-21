#!/bin/sh
# Installs the Qt that Mirante Pages builds with, on macOS or Linux, with
# aqtinstall through uvx (https://docs.astral.sh/uv/). Qt goes into $QT_ROOT,
# a Qt folder shared between projects and worktrees, or else .qt/ in this
# checkout, which Git ignores. Keep QT_VERSION in step with setup.ps1 and the
# workflows in .github/workflows. See BUILDING.md.
#
#   sh scripts/setup.sh
#
# On Linux, Qt also needs the system packages that BUILDING.md lists.
set -eu

QT_VERSION=6.10.3
QT_MODULES="qtwebengine qtwebchannel qtpositioning qtimageformats"

root=${QT_ROOT:-$(cd "$(dirname "$0")/.." && pwd)/.qt}

case "$(uname -s)" in
    Darwin) host=mac arch=clang_64 folder=macos ;;
    Linux) host=linux arch=linux_gcc_64 folder=gcc_64 ;;
    *) echo "setup.sh is for macOS and Linux; on Windows run scripts/setup.ps1." >&2; exit 1 ;;
esac

qt="$root/$QT_VERSION/$folder"
# Qt WebEngine, and the WebP plugin of qtimageformats, which older setups left
# out: without it WebP icons read as null images.
if [ -f "$qt/lib/cmake/Qt6WebEngineWidgets/Qt6WebEngineWidgetsConfig.cmake" ] \
    && ls "$qt"/plugins/imageformats/libqwebp.* > /dev/null 2>&1; then
    echo "Qt $QT_VERSION is already in $qt."
else
    if ! command -v uvx > /dev/null 2>&1; then
        echo "uvx is missing: install uv (https://docs.astral.sh/uv/), or Qt by hand as BUILDING.md says." >&2
        exit 1
    fi
    # The module list is one word per module.
    # shellcheck disable=SC2086
    uvx --from aqtinstall aqt install-qt "$host" desktop "$QT_VERSION" "$arch" \
        -O "$root" -m $QT_MODULES
fi

echo
echo "Set QT_ROOT_DIR before configuring, for example in your shell's profile:"
echo "    export QT_ROOT_DIR=\"$qt\""
echo "After a change of QT_ROOT_DIR, configure with --fresh: CMake keeps the Qt it found."
