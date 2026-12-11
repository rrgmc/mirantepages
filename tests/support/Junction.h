#pragma once

#include <QString>

namespace mirantepages::test {

// Makes link a Windows directory junction to the folder target, as
// "mklink /J" does; no privilege is needed. Windows only: implemented in
// Junction_windows.cpp.
bool makeJunction(const QString &link, const QString &target);

} // namespace mirantepages::test
