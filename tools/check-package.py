#!/usr/bin/env python3
# Adapted from mirante-core tools/check-package.py.
"""Checks that an installed Mirante Pages holds what a package needs.

    python3 tools/check-package.py <install prefix>

The prefix is the one given to
`cmake --install <build> --component MirantePages --prefix <prefix>`. The
script finds the layout from what is there: "Mirante Pages.app" on macOS,
bin/mirantepages.exe on Windows, or opt/mirantepages on Linux. It fails,
naming each missing file, if the install lacks the app, the native messaging
host, Qt's libraries, plugins or Qt WebEngine's helper and resources, the
license, the built Chrome extension or the icons. It also checks that the
extension's manifest carries its key and the version in VERSION, which
catches a stale extension/dist, and on macOS the bundle's Info.plist. See
docs/plans/m5-finishing-and-release.md#checking-the-layout.
"""

from __future__ import annotations

import json
import plistlib
import sys
from pathlib import Path

BUNDLE = "Mirante Pages.app"
BUNDLE_IDENTIFIER = "com.rrgmc.mirantepages"
ICON_FILE = "mirantepages.icns"
LINUX_ICON_SIZES = [16, 24, 32, 48, 64, 128, 256, 512]
EXTENSION_FILES = [
    "manifest.json",
    "background.js",
    "popup/popup.html",
    "import/import.html",
    "icons/icon-128.png",
]
VERSION_FILE = Path(__file__).resolve().parent.parent / "VERSION"


def extension(folder: str) -> list[str]:
    return [f"{folder}/{name}" for name in EXTENSION_FILES]


def windows() -> tuple[list[str], str]:
    return [
        "bin/mirantepages.exe",
        "bin/mirantepages-host.exe",
        "bin/qt.conf",
        "bin/Qt6Core.dll",
        "bin/Qt6Network.dll",
        "bin/Qt6WebEngineCore.dll",
        "bin/QtWebEngineProcess.exe",
        "bin/vcruntime140.dll",
        "plugins/platforms/qwindows.dll",
        "plugins/imageformats/qsvg.dll",
        "plugins/imageformats/qwebp.dll",
        "plugins/iconengines/qsvgicon.dll",
        "resources/qtwebengine_resources.pak",
        "translations/qtwebengine_locales/en-US.pak",
        "LICENSE",
        *extension("extension"),
    ], "extension"


def macos() -> tuple[list[str], str]:
    contents = f"{BUNDLE}/Contents"
    frameworks = f"{contents}/Frameworks"
    webengine = f"{frameworks}/QtWebEngineCore.framework/Versions/A"
    return [
        f"{contents}/MacOS/Mirante Pages",
        f"{contents}/MacOS/mirantepages-host",
        f"{contents}/Info.plist",
        f"{contents}/Resources/qt.conf",
        f"{contents}/Resources/{ICON_FILE}",
        f"{frameworks}/QtCore.framework",
        f"{frameworks}/QtNetwork.framework",
        f"{frameworks}/QtWebEngineCore.framework",
        f"{webengine}/Helpers/QtWebEngineProcess.app/Contents/MacOS/QtWebEngineProcess",
        f"{webengine}/Resources/qtwebengine_resources.pak",
        f"{contents}/PlugIns/platforms/libqcocoa.dylib",
        f"{contents}/PlugIns/imageformats/libqsvg.dylib",
        f"{contents}/PlugIns/imageformats/libqwebp.dylib",
        f"{contents}/PlugIns/iconengines/libqsvgicon.dylib",
        "LICENSE",
        *extension(f"{contents}/Resources/extension"),
    ], f"{contents}/Resources/extension"


def linux() -> tuple[list[str], str]:
    app = "opt/mirantepages"
    return [
        f"{app}/bin/mirantepages",
        f"{app}/bin/mirantepages-host",
        f"{app}/bin/qt.conf",
        f"{app}/lib/libQt6Core.so.6",
        f"{app}/lib/libQt6Network.so.6",
        # QtKeychain's KWallet backend; see docs/plans/m8-plugins-network.md.
        f"{app}/lib/libQt6DBus.so.6",
        f"{app}/lib/libQt6WebEngineCore.so.6",
        f"{app}/libexec/QtWebEngineProcess",
        f"{app}/plugins/platforms/libqxcb.so",
        f"{app}/plugins/imageformats/libqsvg.so",
        f"{app}/plugins/imageformats/libqwebp.so",
        f"{app}/plugins/iconengines/libqsvgicon.so",
        f"{app}/resources/qtwebengine_resources.pak",
        f"{app}/translations/qtwebengine_locales/en-US.pak",
        f"{app}/LICENSE",
        *extension(f"{app}/extension"),
        "usr/bin/mirantepages",
        "usr/share/applications/mirantepages.desktop",
        *[f"usr/share/icons/hicolor/{n}x{n}/apps/mirantepages.png" for n in LINUX_ICON_SIZES],
        "etc/apparmor.d/mirantepages",
    ], f"{app}/extension"


def check_manifest(path: Path) -> list[str]:
    """Problems with the extension's manifest.json, which must exist."""
    try:
        manifest = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        return [f"{path} cannot be read: {error}"]
    problems = []
    if not manifest.get("key"):
        problems.append(f"{path} has no key, so Chrome would give the extension another id")
    try:
        version = VERSION_FILE.read_text(encoding="utf-8").strip()
    except OSError as error:
        return problems + [f"{VERSION_FILE} cannot be read: {error}"]
    if manifest.get("version") != version:
        problems.append(
            f"{path} has version {manifest.get('version')!r}, not {version!r} from VERSION; "
            "build the extension again"
        )
    return problems


def check_info_plist(path: Path) -> list[str]:
    """Problems with the macOS bundle's Info.plist, which must exist."""
    try:
        with path.open("rb") as file:
            info = plistlib.load(file)
    except (OSError, plistlib.InvalidFileException, ValueError) as error:
        return [f"{path} cannot be read: {error}"]
    problems = []
    if info.get("CFBundleIdentifier") != BUNDLE_IDENTIFIER:
        problems.append(
            f"{path} has CFBundleIdentifier {info.get('CFBundleIdentifier')!r}, not {BUNDLE_IDENTIFIER!r}"
        )
    if info.get("CFBundleIconFile") not in (ICON_FILE, Path(ICON_FILE).stem):
        problems.append(f"{path} has CFBundleIconFile {info.get('CFBundleIconFile')!r}, not {ICON_FILE!r}")
    return problems


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    root = Path(sys.argv[1])
    if (root / BUNDLE).is_dir():
        layout, (expected, extension_dir) = "macOS", macos()
    elif (root / "bin/mirantepages.exe").is_file():
        layout, (expected, extension_dir) = "Windows", windows()
    elif (root / "opt/mirantepages").is_dir():
        layout, (expected, extension_dir) = "Linux", linux()
    else:
        print(f"{root} holds no installed Mirante Pages", file=sys.stderr)
        return 1

    missing = [path for path in expected if not (root / path).exists()]
    for path in missing:
        print(f"missing: {path}", file=sys.stderr)

    problems = []
    manifest = root / extension_dir / "manifest.json"
    if manifest.is_file():
        problems += check_manifest(manifest)
    info_plist = root / BUNDLE / "Contents/Info.plist"
    if layout == "macOS" and info_plist.is_file():
        problems += check_info_plist(info_plist)
    for problem in problems:
        print(f"wrong: {problem}", file=sys.stderr)

    if missing or problems:
        print(
            f"The {layout} install in {root} lacks {len(missing)} files and has {len(problems)} other problems.",
            file=sys.stderr,
        )
        return 1
    print(f"The {layout} install in {root} has all {len(expected)} files checked.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
