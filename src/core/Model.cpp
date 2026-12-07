// Stub from task T0. Task T3 implements it.
#include "core/Model.h"

namespace mirantepages {

struct Model::Private {
    ModelData data;
};

Model::Model(QObject *parent) : QObject(parent), d(std::make_unique<Private>()) {}
Model::~Model() = default;

void Model::reset(ModelData data)
{
    d->data = std::move(data);
    emit modelReset();
}

const WorkspaceInfo &Model::workspace() const { return d->data.workspace; }

const std::vector<Profile> &Model::profiles() const
{
    static const std::vector<Profile> defaults{Profile{QStringLiteral("default"), tr("Default"), {}}};
    return defaults;
}

const Group *Model::group(const QString &) const { return nullptr; }
const Project *Model::project(const QString &) const { return nullptr; }
const Task *Model::task(const QString &) const { return nullptr; }
const TabGroup *Model::tabGroup(const QString &) const { return nullptr; }
const Task *Model::taskOfTabGroup(const QString &) const { return nullptr; }
const Item *Model::item(const QString &) const { return nullptr; }
const TabGroup *Model::tabGroupOfItem(const QString &) const { return nullptr; }
const InboxEntry *Model::inboxEntry(const QString &) const { return nullptr; }

std::vector<const Group *> Model::groups() const { return {}; }
std::vector<const Project *> Model::projectsOfGroup(const QString &) const { return {}; }
std::vector<const Task *> Model::tasksOfProject(const QString &) const { return {}; }
std::vector<const InboxEntry *> Model::inboxEntries() const { return {}; }

bool Model::taskInTrash(const QString &) const { return false; }

void Model::setWorkspace(const WorkspaceInfo &) {}
void Model::setGroup(const Group &) {}
void Model::setProject(const Project &) {}
void Model::setTask(const Task &) {}
void Model::setTabGroup(const QString &, const TabGroup &) {}
void Model::setItem(const QString &, const Item &) {}
void Model::setInboxEntry(const InboxEntry &) {}
void Model::removeGroup(const QString &) {}
void Model::removeProject(const QString &) {}
void Model::removeTask(const QString &) {}
void Model::removeInboxEntry(const QString &) {}

} // namespace mirantepages
