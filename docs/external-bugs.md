# Bugs in external libraries

This document lists bugs found in the libraries and tools that the app uses, such as Qt, Qt WebEngine, Chromium, QHotkey or the systems' own frameworks. Each entry says how the bug shows, its cause, what the app does about it, and how to tell when it is fixed. It is written so that a later crash or odd behaviour can be found here by searching for a function name, an error message or a symptom.

Bugs of a web site, which the app does not work around, are in the known site problems of [web views](web-views.md#known-site-problems) instead ([decision 0062](decisions/0062-no-workarounds-for-one-site.md)).

## Adding an entry

Add a section under [Entries](#entries), newest first, with these parts:

- **Found.** The date, the app's version, the library's version and the system.
- **Symptom.** What the user sees, in their words.
- **Signature.** The text to search for: the crash's top frames, an error message, a log line. Copy names exactly.
- **Cause.** What goes wrong, with the file and lines of the library's source.
- **Upstream.** The bug report, the fix and the first version that has it. Write "Not reported" if there is none yet.
- **In the app.** The workaround and where its code is, or "None".
- **Remove when.** What to check after upgrading the library before the workaround can go.

## Entries

### Qt WebEngine: headers set on a request after a redirect are ignored

- **Found.** 2026-12-29, app 1.18.1, Qt 6.10.3, macOS 27.3. Not tried on Windows and Linux.
- **Symptom.** None that the user sees. A server gets the user agent of the request before the redirect.
- **Signature.** `QWebEngineUrlRequestInterceptor::interceptRequest()` runs for the request that follows a redirect, and `QWebEngineUrlRequestInfo::setHttpHeader()` has no effect on it. The request carries the headers that were set on the one before it.
- **Cause.** Not looked up in Qt's source. A small program with two local servers showed it: the interceptor set `User-Agent` and a header of its own by server, and the second server got the first one's values. The page's next requests had the right ones.
- **Upstream.** Not reported.
- **In the app.** None. The [engine identity](web-views.md#engine-identity) and the [reported Chrome version](web-views.md#reported-chrome-version) document what it means for them.
- **Remove when.** Nothing to remove. If an upgrade fixes it, make `EngineIdentityInterceptor` also set the usual user agent on a request that a redirect takes away from its origins, and correct both sections.

### Qt: a double-click in a QLineEdit selects only part of a word

- **Found.** 2026-12-24, Mirante Pages 1.15.0, Qt 6.10.3, on macOS 27.3.
- **Symptom.** A double-click on a word of the address field often selects the word only up to the pointer, such as "helmch" of "helmcharts".
- **Signature.** The selection starts at the word's start and ends at the pointer. It needs a mouse move, of a pixel or more, between the second press and its release.
- **Cause.** `QLineEdit::mouseDoubleClickEvent` selects the word, but `QLineEdit::mouseMoveEvent` does not know that the drag began with a double-click: it moves the cursor to the pointer and keeps the selection's start. A move after a triple click cuts the selection the same way. Found from the behaviour of the events, not from reading Qt's source.
- **Upstream.** Not reported. Qt's bug reports were not searched.
- **In the app.** `WordLineEdit` in `src/kinds/web/` selects by whole words during such a drag. The address fields use it; the app's other line edits keep Qt's behaviour.
- **Remove when.** `doubleClickSelectsWholeWords()` in `tests/kinds/tst_web_view.cpp` passes with a plain `QLineEdit`.

### AppKit: showing a tooltip unhides a hidden app

- **Found.** 2026-12-22, Mirante Pages 1.13.0, Qt 6.10.3, on macOS 27.3.
- **Symptom.** The hidden app comes to the front by itself, with no key pressed and no click on its Dock icon. It happens when the app is kept in the Dock and the pointer rests on its menu bar icon for about a second and a half, as after a click on another menu bar icon.
- **Signature.** In the system's log (`/usr/bin/log show --info --debug`), `PostShowProcess: pid=<the app> processToShow=0x0-0x2 (ourselves)` with no `SETFRONT` or `aevt,rapp` for the app before it. Within 30 ms, WindowServer logs `order window` for a small window of the app, 88 by 21 points at layer 103. Only then does `window-places.log` say "bringing to the front". With the global hotkey, that line comes first.
- **Cause.** An app hidden with `-[NSApplication hide:]` is unhidden when it orders any window to the front. The tooltip of an `NSStatusItem`'s button is such a window, and the button stays in the menu bar, and shows its tooltip, while the app is hidden. The app then took the unhide for Command-Tab and brought its window back ([decision 0063](decisions/0063-a-pinned-app-stays-in-the-dock-while-hidden.md)). An accessory app is not hidden in this sense. Since [decision 0116](decisions/0116-a-hidden-app-leaves-command-tab.md) the app hides to the tray only as an accessory, so this is left for an app hidden with Command-H. Qt's tooltips do the same: in a test program, `QToolTip::showText()` in a hidden app unhid it, as a plain `NSPanel` ordered front did. So nothing in the app may show a tooltip, or any other window, while the app is hidden.
- **Upstream.** Not reported.
- **In the app.** `Tray` in `src/platform/Tray_macos.mm` removes the status item's tooltip when the app hides and puts it back when the app is unhidden. This also covers Command-H.
- **Remove when.** After upgrading macOS, a build without the workaround stays hidden while the pointer rests on its menu bar icon.

### Qt: the deploy script ignores EXCLUDE_PLUGINS on Linux

- **Found.** 2026-12-21, releasing Mirante Pages 1.12.0, Qt 6.10.3, on the ubuntu-24.04 runner.
- **Symptom.** The .deb package is not made: a plugin passed to `EXCLUDE_PLUGINS` is still installed, and here it needed a library the system lacks.
- **Signature.** `dpkg-shlibdeps: error: cannot find library libtiff.so.5 needed by ./opt/mirantepages/plugins/imageformats/libqtiff.so`, with `qt_deploy_runtime_dependencies(... EXCLUDE_PLUGINS qtiff)` in the deploy script.
- **Cause.** In `Qt6CoreDeploySupport.cmake` (qtbase `src/corelib/Qt6CoreDeploySupport.cmake`), `_qt_internal_get_qt_plugins_to_deploy` parses the keyword `EXCLUDE` but tests `arg_EXCLUDED` when it collects the plugins of a type, so no plugin is ever excluded. `_qt_internal_generic_deployqt`, which Linux uses, passes `EXCLUDE_PLUGINS` there. Windows and macOS hand it to windeployqt and macdeployqt, which honour it.
- **Upstream.** Not reported.
- **In the app.** `_mp_install_after_deploy` in `cmake/MpInstall_linux.cmake` removes `libqtiff.so`, as it removes `libqtposition_nmea.so`, after the deploy script runs.
- **Remove when.** After upgrading Qt, `_qt_internal_get_qt_plugins_to_deploy` tests `arg_EXCLUDE`; then `EXCLUDE_PLUGINS` can replace the removals.

### Qt WebEngine: the app ends at start when the working folder is System32

- **Found.** 2026-12-11, after installing Mirante Pages 1.6.0, Qt 6.10.3 and Qt WebEngine 6.10.3, on Windows 11. It happened with every version from 1.0.0.
- **Symptom.** The setup's "Run Mirante Pages" shows a busy cursor for a few seconds, and the app never appears. Starting it from the Start menu works.
- **Signature.** Windows' Application log: "Application Error", module `Qt6WebEngineCore.dll`, exception code `0x80000003`, about seven seconds after the start. The crash dump's main thread is in `QWebEngineProfile::defaultProfile` (or the `QWebEngineProfile` constructor) → `QtWebEngineCore::ProfileAdapter::ProfileAdapter` → an `int 3` in `Qt6WebEngineCore`: a failed Chromium check while Qt WebEngine starts. No check message is left in memory.
- **Cause.** The working folder is `C:\Windows\System32`, which Explorer gives an app it starts by its path, as the setup's `Exec '"$WINDIR\explorer.exe" "$INSTDIR\bin\mirantepages.exe"'` does. Starting the installed app directly in that folder ends it the same way; in `C:\Windows`, the install folder or the user's folder it starts. No DLL comes from System32 in place of the app's own. Which Chromium check fails is not known without Qt WebEngine's debug symbols.
- **Upstream.** Not reported.
- **In the app.** `platform::moveToAppFolder()` in `src/platform/WorkingFolder_windows.cpp` makes the app's folder the working folder at start, in `src/main.cpp`, after the command line's paths are made absolute and before Qt WebEngine starts.
- **Remove when.** After upgrading Qt WebEngine, a build without the call starts with `Start-Process mirantepages.exe -WorkingDirectory C:\Windows\System32` and stays running.

### Qt Widgets: the window blinks when its first web view is added

- **Found.** 2026-12-11, while checking milestone M7 of Mirante Pages 1.5.0 by hand, Qt 6.10.3 and Qt WebEngine 6.10.3, on Windows 11.
- **Symptom.** The first time a web page or a plugin page opens after the app starts, the whole window blinks, as if it closed and opened again. Later pages do not.
- **Signature.** None in the log. A `QWebEngineView` is added to a top-level window that is already shown and has no `QQuickWidget`, `QOpenGLWidget` or `QRhiWidget` yet.
- **Cause.** `QWebEngineView` draws through a `QQuickWidget`, which needs the window's surface to be the graphics API of `QQuickWindow::graphicsApi()`: Direct3D 11 on Windows, Metal on macOS, OpenGL on Linux. In `QWidget::setParent` (`src/widgets/kernel/qwidget.cpp` in qtbase 6.10), when the added widget's RHI configuration does not match the window's `surfaceType()`, Qt calls `destroy()` and `create()` on the native window and restores its state. It applies to every system since Qt 6.4.
- **Upstream.** [QTBUG-136743](https://bugreports.qt.io/browse/QTBUG-136743), open, called unlikely to be fixed; [QTBUG-119221](https://bugreports.qt.io/browse/QTBUG-119221), closed as by design.
- **In the app.** None. The known workaround is a hidden `QQuickWidget` child, not native, in each window that shows web views, made before the window is first shown, so the window is created with the right surface. Its cost is that those windows are always drawn through the GPU. `QT_WIDGETS_RHI=1` does it for every window, menus and dialogs included, and QTBUG-140895 reports a crash on exit with it.
- **Remove when.** After upgrading Qt, opening the first web page in a shown window no longer blinks.

### Qt Network: a broken compressed body after an HTTP error status is not reported

- **Found.** 2026-12-10, while fixing the plugins' `fetch` of Mirante Pages 1.4.2 (milestone M8), Qt 6.10.3, on macOS 27.2.
- **Symptom.** A plugin's `fetch` gets a 404 whose `Content-Encoding: gzip` body is not valid gzip. It resolves with status 404 and whatever body Qt delivered, instead of rejecting with `network`. With a status below 400, the same body rejects with `network`, as it should.
- **Signature.** The log shows "QNetworkReplyImplPrivate::error: Internal problem, this method must only be called once." `QNetworkReply::error()` keeps the status's error, such as `ContentNotFoundError`, and never becomes `ProtocolFailure`.
- **Cause.** Not studied in Qt's source. The reply already has an error from its status, and Qt refuses to set a second one, so the decompression failure is lost.
- **Upstream.** Not reported.
- **In the app.** None. `PluginNetwork` cannot tell such an answer from a whole one; an error status's body is rarely read for more than a message. Comments in `src/web/PluginNetwork.cpp` and `tests/web/tst_plugin_network.cpp` (`badGzipIsNetwork`) record it.
- **Remove when.** After upgrading Qt, a 404 with a broken gzip body gives `ProtocolFailure`. Then add that row to `badGzipIsNetwork`.

### Qt Network: a refused connection never finishes a QNetworkAccessManager request on macOS

- **Found.** 2026-12-10, while writing the plugins' `fetch` of Mirante Pages 1.4.2 (milestone M8), Qt 6.10.3, on macOS 27.2.
- **Symptom.** A plugin's `fetch` to a server that refuses the connection ends with `timeout` after its time limit, not at once with `network`. A request to `localhost`, when nothing listens on `::1`, takes about 29 seconds before it reaches the IPv4 address.
- **Signature.** A plain `QTcpSocket` connecting to a closed local port reports `QAbstractSocket::NetworkError` after about 13 ms, where the system returns "connection refused" (`ECONNREFUSED`). A `QNetworkReply` for the same address emits neither `errorOccurred` nor `finished`.
- **Cause.** Not studied in Qt's source. Qt's socket engine probably maps the refused connection to the wrong error, and the HTTP layer then neither fails the request nor tries the next address soon.
- **Upstream.** Not reported.
- **In the app.** `PluginNetwork`'s own timer ends such a request with `timeout`. `tests/web/tst_plugin_network.cpp` listens on both `127.0.0.1` and `::1`, and tests the `network` code with a server that closes the connection without answering instead of a refused port.
- **Remove when.** After upgrading Qt, a `QNetworkAccessManager` request to a closed local port finishes at once with `ConnectionRefusedError`. Then a test of a refused port can be added.

### Qt WebEngine: a failed scheme request gives fetch() a body that never ends

- **Found.** 2026-12-10, while writing the plugin scheme of Mirante Pages 1.4.1 (milestone M7), Qt 6.10.3 and Qt WebEngine 6.10.3, on macOS.
- **Symptom.** A plugin page asks for a file its plugin does not have, with the browser's `fetch()`. The promise resolves with status 404, but `response.text()` or `response.json()` never resolves, so the page waits forever.
- **Signature.** A `QWebEngineUrlSchemeHandler` calls `QWebEngineUrlRequestJob::fail()`. The page's `fetch()` resolves with a status that follows the error: 404 for `UrlNotFound`, 400 for `UrlInvalid`, 403 for `RequestDenied`, 503 for `RequestAborted`. Reading the body hangs. `XMLHttpRequest` gets `onerror` instead, as expected. Failing the job later, from a timer, behaves the same.
- **Cause.** Not studied in Qt's source. The status arrives, so Qt WebEngine turns the failed job into a response; its body is probably never closed. This is not proven.
- **Upstream.** Not reported.
- **In the app.** None. The [plugin authors' guide](plugins.md#a-missing-file-never-finishes) tells authors to check `response.ok` before reading the body. `tests/web/tst_plugin_scheme.cpp`, case `failedBodyEnds`, records whether the body ends, in a log line, without failing.
- **Remove when.** After upgrading Qt, `failedBodyEnds` logs "A failed job's body ends for fetch()." Then the guide's warning can go.

### Qt: crash in macOS accessibility on a web table cell without its table

- **Found.** 2026-12-10, Mirante Pages 1.2.0, Qt 6.10.3 and Qt WebEngine 6.10.3, macOS 27.2.1, Apple silicon.
- **Symptom.** The app quits at once when the user clicks in a web page. macOS shows its crash report. It happens rarely, and only while another app reads windows through accessibility, such as a window manager, a clipboard or password tool, or a screen reader. The page probably changed a table or grid at that moment; this is not proven.
- **Signature.** `EXC_BAD_ACCESS (SIGSEGV)`, `KERN_INVALID_ADDRESS at 0x0000000000000000`, on the main thread (`CrBrowserMain`). The top frames are three in `libqcocoa.dylib`, then AppKit's `-[NSAccessibilityAttributeAccessorInfo getAttributeValue:forObject:]`, `accessibilityPresenterProcessIdentifier` and `NSAccessibilityPostNotificationForObservedElementWithUserInfo`, then `QtWebEngineCore`. Qt's binaries have no symbols. The three `libqcocoa.dylib` frames are `-[QMacAccessibilityElement initWithId:role:]`, `+[QMacAccessibilityElement elementWithId:]` and `-[QMacAccessibilityElement accessibilityParent]`. In Qt 6.10.3's arm64 build their offsets are `0x865ac`, `0x86e48` and `0x88404`.
- **Cause.** After a change on the page, Chromium posts an accessibility notification. AppKit asks Qt for the parent of the element, and Qt makes the element of the parent, which is a table cell. In `initWithId:role:` (`src/plugins/platforms/cocoa/qcocoaaccessibilityelement.mm`, lines 127 to 134 in 6.10.3), Qt reads the cell's table without checking it:

  ```objc
  QAccessibleInterface *table = cell->table();
  Q_ASSERT(table);
  QAccessibleTableInterface *tableInterface = table->tableInterface();
  ```

  `Q_ASSERT` does nothing in a release build. The machine code shows the crash on the last line: `table()` returned null, and Qt read address 0. Qt WebEngine's cell (`src/core/browser_accessibility_qt.cpp`, `BrowserAccessibilityInterface::table()`) only claims to be a cell when it finds its table's node, so the null is that node's Qt interface. That interface is probably missing because the page was removing or rebuilding the table; this is not proven. Qt's `dev` branch had the same code in December 2026.

  The code after these lines has a second weakness of the same kind. It indexes the table element's rows and the row's cells with the cell's row and column, also checked only by `Q_ASSERT`. A position outside the table, such as the -1 that a collapsed cell or a pending relayout reports, throws `NSRangeException` and the app aborts. Qt's `dev` branch skips a position of -1, but Qt 6.10.3 does not. This second crash has not been seen in the app.
- **Upstream.** Not reported. No matching Qt bug report was found in December 2026.
- **In the app.** `src/platform/AccessibilityGuard_macos.cpp` replaces `+[QMacAccessibilityElement elementWithId:]` with a function that returns no element for a table cell whose `table()` is null or whose position is outside its table, and calls Qt's for every other element. It checks what Qt's code checks, in the same order. While a cell is in that state, an element Qt made for it earlier is not returned either. `main.cpp` installs it after the `QApplication` exists. `tests/platform/tst_accessibility_guard_macos.cpp` reproduces both crashes with fake cells and a fake table. See [decision 0066](decisions/0066-guard-qt-accessibility-on-macos.md).
- **Remove when.** Qt checks `table` for null, and the cell's row and column against the table, in `initWithId:role:` in a release build. After upgrading Qt, read that function. If the guard can no longer find the method, it logs "Qt's QMacAccessibilityElement has changed" and does nothing; read the function then too.
