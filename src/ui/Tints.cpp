// Stub from task T0. Task T4 implements it.
#include "ui/Tints.h"

#include <QPalette>
#include <QString>
#include <QWidget>

namespace mirantepages::tints {

QColor mix(const QColor &base, const QColor &, qreal) { return base; }
void tintHeader(QWidget *, qreal, const QColor &) {}
QColor problemFill() { return {}; }
QColor problemText() { return {}; }
QColor tabGroupColour(const QString &, const QPalette &) { return {}; }

} // namespace mirantepages::tints
