#pragma once

#include <QString>

// What the app, the native messaging host and the extension agree on. See
// docs/plans/m4-browser-extension.md#names.
namespace mirantepages::extension {

// The native messaging host's name, as the extension passes it to
// chrome.runtime.connectNative().
inline constexpr char kHostName[] = "com.rrgmc.mirantepages";
// The extension's id. It follows from the "key" in extension/manifest.json,
// so the unpacked extension has it on every computer.
inline constexpr char kExtensionId[] = "dnhfgobemfcoaoakclcnjdgeiiilgkgg";
// The protocol's version, sent in hello. See docs/browser-extension.md#protocol.
inline constexpr int kProtocol = 1;

// The app's QLocalServer name: "mirantepages-" and the user name from USER,
// else USERNAME, with each character other than a letter, digit, ".", "_"
// or "-" replaced by "_"; "user" when both are empty.
QString serverName();
// The same, from a given user name. Pure, for tests.
QString serverNameFor(const QString &userName);

// "mirantepages-host", with ".exe" on Windows.
QString hostExecutableName();

} // namespace mirantepages::extension
