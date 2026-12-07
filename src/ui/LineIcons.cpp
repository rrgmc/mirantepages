#include "ui/LineIcons.h"

namespace mirantepages {

QIcon lineIcon(const QString &name) { return QIcon(QStringLiteral(":/icons/%1.svg").arg(name)); }

} // namespace mirantepages
