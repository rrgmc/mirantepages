// Adapted from mirante-core src/core/Migrations.h.
#pragma once

#include <QJsonObject>
#include <QString>

#include <functional>
#include <vector>

namespace mirantepages::migrations {

// The kinds of file in a workspace, each with its own migration steps.
enum class FileKind { Workspace, Group, Project, Task, InboxEntry, FocusGroup };

constexpr int currentSchemaVersion = 1;

// One step brings a file from one schema version to the next.
using Step = std::function<void(FileKind, QJsonObject &)>;

// Brings json up to currentSchemaVersion. False, with *error set, for a newer file.
bool migrate(FileKind kind, QJsonObject &json, QString *error = nullptr);
bool migrate(FileKind kind, QJsonObject &json, const std::vector<Step> &steps, QString *error = nullptr);

} // namespace mirantepages::migrations
