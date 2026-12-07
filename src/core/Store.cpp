// Stub from task T0. Task T5 implements it.
#include "core/Store.h"

#include "core/Model.h"

namespace mirantepages {

namespace store {
QString workspaceFileName() { return QStringLiteral("workspace.mirantepages"); }
bool isWorkspace(const QString &) { return false; }
QStringList newerFiles(const QString &) { return {}; }
QStringList conflictCopies(const QString &) { return {}; }
LoadResult load(const QString &, Model &) { return {}; }
std::map<QString, QJsonObject> serialise(const Model &) { return {}; }
QByteArray toBytes(const QJsonObject &) { return {}; }
} // namespace store

struct Store::Private {
    explicit Private(Model &model) : model(model) {}
    Model &model;
    QString dir;
    LoadResult lastResult;
};

Store::Store(Model &model, QObject *parent) : QObject(parent), d(std::make_unique<Private>(model)) {}
Store::~Store() = default;

LoadResult Store::open(const QString &)
{
    d->lastResult = {};
    d->lastResult.error = tr("Opening a workspace is not implemented yet.");
    return d->lastResult;
}

void Store::close() { d->dir.clear(); }
QString Store::dir() const { return d->dir; }
bool Store::isReadOnly() const { return true; }
const LoadResult &Store::lastResult() const { return d->lastResult; }

} // namespace mirantepages
