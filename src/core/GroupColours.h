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

// Chrome's tab group colours, by name. A tab group's colour is one of these
// names or any "#rrggbb" colour chosen in the app.
namespace tabgroupcolours {
const QStringList &names();   // grey, blue, red, yellow, green, pink, purple, cyan, orange
bool isKnown(const QString &name);
// A name's colour, or a "#rrggbb" colour as given, in lower case. Any other
// text gives grey.
QString hex(const QString &colour, bool dark);
// The Chrome colour name for a tab group's colour: a known name as is, the
// nearest name for "#rrggbb", and grey for anything else. Chrome takes only names.
QString chromeName(const QString &colour);
} // namespace tabgroupcolours

} // namespace mirantepages
