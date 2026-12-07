// Adapted from mirante-core src/core/GroupColours.h.
#pragma once

#include <QString>
#include <QStringList>

namespace mirantepages {

struct Group;
class Model;

namespace groupcolours {
const QStringList &palette();
bool isValid(const QString &colour);           // "#rrggbb"
QString fallback(const QString &groupId);      // palette colour by hash of the id
QString of(const Group &group);                // its colour if valid, else fallback
QString ofTabGroup(const Model &model, const QString &tabGroupId);  // its group's colour; empty if unknown
} // namespace groupcolours

// Chrome's tab group colours, by name.
namespace tabgroupcolours {
const QStringList &names();   // grey, blue, red, yellow, green, pink, purple, cyan, orange
bool isKnown(const QString &name);
QString hex(const QString &name, bool dark);   // an unknown name gives grey
} // namespace tabgroupcolours

} // namespace mirantepages
