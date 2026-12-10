# 0064. Guard Qt's accessibility on macOS

- Status: Proposed
- Date: 2026-12-10

## Context

The installed app crashed when the user clicked in a web page. The crash is in Qt's Cocoa plugin: `-[QMacAccessibilityElement initWithId:role:]` reads a web table cell's table without checking it, and Qt WebEngine can return none. The same code also uses the cell's row and column without checking them against the table. It happens only while another app reads windows through accessibility. [Bugs in external libraries](../external-bugs.md#qt-crash-in-macos-accessibility-on-a-web-table-cell-without-its-table) describes it. Qt 6.10.3 has the bug, and so did Qt's `dev` branch in December 2026, so upgrading Qt does not fix it.

## Decision

On macOS, `platform::installAccessibilityGuard()` replaces the class method `+[QMacAccessibilityElement elementWithId:]` of Qt's Cocoa plugin, through the Objective-C runtime. The replacement returns no element for a table cell whose `table()` is null or whose position is outside its table, and calls Qt's method for every other element. `main.cpp` installs it after the `QApplication` exists. It checks the method's arguments first and does nothing, with a warning, if Qt has changed them.

Bugs found in external libraries, with their workarounds, are written in [Bugs in external libraries](../external-bugs.md).

## Alternatives

- **Turn off web page accessibility**, with Chromium's `--disable-renderer-accessibility` switch. It is simpler and uses no private Qt names, but screen readers and other assistive apps could no longer read pages in the app.
- **Ship a patched Qt Cocoa plugin.** It fixes the cause, but the app would need its own Qt build on macOS, instead of Qt as aqtinstall installs it ([decision 0024](0024-qt-from-qt-root-dir-and-modules-when-used.md)).
- **Wait for Qt.** The crash stays until a Qt release fixes it, and no report exists yet.

## Consequences

- The app no longer crashes on such a cell. Assistive apps get no element for such a cell, as if it were not there, until the page settles.
- The guard depends on a private class and method name of Qt. Each Qt upgrade checks the entry in [Bugs in external libraries](../external-bugs.md) and the guard's test.
- [Decision 0062](0062-no-workarounds-for-one-site.md) is about sites; this is a library's bug, which affects any site with tables.
