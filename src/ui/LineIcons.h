#pragma once

#include <QIcon>
#include <QString>

namespace mirantepages {

// A line icon of resources/icons: ":/icons/<name>.svg". One place for a later
// dark-mode change.
QIcon lineIcon(const QString &name);

} // namespace mirantepages
