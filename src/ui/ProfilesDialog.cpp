// Adapted from mirante-core src/ui/ProfilesDialog.cpp.
#include "ui/ProfilesDialog.h"

#include "core/Edits.h"
#include "ui/ProfileSettingsDialog.h"
#include "web/ChromeVersion.h"

#include <QDate>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QVBoxLayout>

#include <algorithm>

namespace mirantepages {

struct ProfilesDialog::Private
{
    ProfilesDialog *q = nullptr;
    WorkspaceInfo workspace;
    QSet<QString> originalIds;   // the profiles the workspace had when the dialog opened
    QStringList removed;

    std::function<void(const QString &)> clear;
    std::function<bool(const QString &)> confirm;
    std::function<QString(const QString &, const QString &)> askName;
    std::function<std::optional<Profile>(const Profile &)> editSettings;

    QListWidget *list = nullptr;
    QLabel *message = nullptr;   // why a name was refused
    QPushButton *renameButton = nullptr;
    QPushButton *settingsButton = nullptr;
    QPushButton *deleteButton = nullptr;
    QPushButton *defaultButton = nullptr;
    QPushButton *clearButton = nullptr;

    std::vector<Profile>::iterator find(const QString &id)
    {
        return std::find_if(workspace.profiles.begin(), workspace.profiles.end(),
                            [&id](const Profile &profile) { return profile.id == id; });
    }

    const Profile *profile(const QString &id)
    {
        const auto it = find(id);
        return it == workspace.profiles.end() ? nullptr : &*it;
    }

    // The default in effect: the stored one when listed, else the first.
    QString effectiveDefault()
    {
        if (profile(workspace.defaultProfile))
            return workspace.defaultProfile;
        return workspace.profiles.empty() ? QString() : workspace.profiles.front().id;
    }

    QString selectedId() const
    {
        const QListWidgetItem *item = list->currentItem();
        return item ? item->data(Qt::UserRole).toString() : QString();
    }

    QString problemWith(const QString &name, const QString &id) const
    {
        if (name.isEmpty())
            return ProfilesDialog::tr("Enter a name.");
        for (const Profile &profile : workspace.profiles) {
            if (profile.id != id && profile.name.compare(name, Qt::CaseInsensitive) == 0)
                return ProfilesDialog::tr("A profile called \"%1\" already exists.").arg(profile.name);
        }
        return {};
    }

    // Shows why a name was refused, or hides the message.
    bool check(const QString &name, const QString &id)
    {
        const QString problem = problemWith(name, id);
        message->setText(problem);
        message->setVisible(!problem.isEmpty());
        return problem.isEmpty();
    }

    // Fills the list again in stored order, keeping the selection on selectId.
    void refresh(const QString &selectId)
    {
        const QString defaultId = effectiveDefault();
        list->clear();
        for (const Profile &profile : workspace.profiles) {
            const QString text = profile.id == defaultId
                ? ProfilesDialog::tr("%1 (default)").arg(profile.name)
                : profile.name;
            auto *item = new QListWidgetItem(text, list);
            item->setData(Qt::UserRole, profile.id);
            if (profile.id == selectId)
                list->setCurrentItem(item);
        }
        if (!list->currentItem() && list->count() > 0)
            list->setCurrentRow(0);
        updateButtons();
    }

    void updateButtons()
    {
        const QString id = selectedId();
        const bool selected = !id.isEmpty();
        renameButton->setEnabled(selected);
        settingsButton->setEnabled(selected);
        deleteButton->setEnabled(selected && workspace.profiles.size() > 1);
        defaultButton->setEnabled(selected && id != effectiveDefault());
        clearButton->setEnabled(selected && clear != nullptr);
    }
};

ProfilesDialog::ProfilesDialog(const WorkspaceInfo &workspace, QWidget *parent)
    : QDialog(parent)
    , d(std::make_unique<Private>())
{
    d->q = this;
    d->workspace = workspace;
    for (const Profile &profile : workspace.profiles)
        d->originalIds.insert(profile.id);
    d->askName = [this](const QString &title, const QString &text) {
        bool ok = false;
        const QString name = QInputDialog::getText(this, title, tr("Name:"), QLineEdit::Normal, text, &ok);
        return ok ? name : QString();
    };
    d->editSettings = [this](const Profile &profile) -> std::optional<Profile> {
        ProfileSettingsDialog dialog(profile, engineChromeMajor(),
                                     estimatedStableChromeMajor(QDate::currentDate()), this);
        if (dialog.exec() != QDialog::Accepted)
            return std::nullopt;
        return dialog.value();
    };
    d->confirm = [this](const QString &question) {
        return QMessageBox::question(this, tr("Profiles"), question) == QMessageBox::Yes;
    };

    setWindowTitle(tr("Profiles"));
    resize(520, 360);

    auto *help = new QLabel(tr("A profile holds web logins. Each group, tab group and web page can choose one; "
                               "those that choose none use their parent's, and in the end the default profile. "
                               "The list and each profile's settings are shared with the workspace; logins stay "
                               "on this computer."),
                            this);
    help->setObjectName(QStringLiteral("help"));
    help->setWordWrap(true);

    d->list = new QListWidget(this);
    d->list->setObjectName(QStringLiteral("profiles"));
    d->list->setSelectionMode(QAbstractItemView::SingleSelection);

    auto *addButton = new QPushButton(tr("Add…"), this);
    addButton->setObjectName(QStringLiteral("add"));
    d->renameButton = new QPushButton(tr("Rename…"), this);
    d->renameButton->setObjectName(QStringLiteral("rename"));
    d->settingsButton = new QPushButton(tr("Settings…"), this);
    d->settingsButton->setObjectName(QStringLiteral("settings"));
    d->deleteButton = new QPushButton(tr("Delete…"), this);
    d->deleteButton->setObjectName(QStringLiteral("delete"));
    d->defaultButton = new QPushButton(tr("Set as Default"), this);
    d->defaultButton->setObjectName(QStringLiteral("setDefault"));
    d->clearButton = new QPushButton(tr("Clear Data…"), this);
    d->clearButton->setObjectName(QStringLiteral("clearData"));

    auto *side = new QVBoxLayout;
    side->addWidget(addButton);
    side->addWidget(d->renameButton);
    side->addWidget(d->settingsButton);
    side->addWidget(d->deleteButton);
    side->addSpacing(8);
    side->addWidget(d->defaultButton);
    side->addWidget(d->clearButton);
    side->addStretch(1);

    auto *row = new QHBoxLayout;
    row->addWidget(d->list, 1);
    row->addLayout(side);

    d->message = new QLabel(this);
    d->message->setObjectName(QStringLiteral("message"));
    d->message->setWordWrap(true);
    d->message->hide();

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(help);
    layout->addLayout(row, 1);
    layout->addWidget(d->message);
    layout->addWidget(buttons);

    connect(addButton, &QPushButton::clicked, this, [this] { addProfile(); });
    connect(d->renameButton, &QPushButton::clicked, this, [this] { renameProfile(d->selectedId()); });
    connect(d->settingsButton, &QPushButton::clicked, this, [this] { editSettings(d->selectedId()); });
    connect(d->deleteButton, &QPushButton::clicked, this, [this] { deleteProfile(d->selectedId()); });
    connect(d->defaultButton, &QPushButton::clicked, this, [this] { setDefault(d->selectedId()); });
    connect(d->clearButton, &QPushButton::clicked, this, [this] { clearData(d->selectedId()); });
    connect(d->list, &QListWidget::currentItemChanged, this, [this] { d->updateButtons(); });
    // Queued: the rename fills the list again, which deletes the entry the
    // list is still handling the double-click on.
    connect(
        d->list, &QListWidget::itemDoubleClicked, this,
        [this](QListWidgetItem *item) { renameProfile(item->data(Qt::UserRole).toString()); },
        Qt::QueuedConnection);

    d->refresh(d->effectiveDefault());
}

ProfilesDialog::~ProfilesDialog()
{
    // The list outlives d, so its signals must not reach it.
    d->list->disconnect(this);
}

WorkspaceInfo ProfilesDialog::value() const { return d->workspace; }

QStringList ProfilesDialog::removedProfiles() const { return d->removed; }

void ProfilesDialog::setClearData(std::function<void(const QString &)> clear)
{
    d->clear = std::move(clear);
    d->updateButtons();
}

void ProfilesDialog::setConfirm(std::function<bool(const QString &)> confirm) { d->confirm = std::move(confirm); }

void ProfilesDialog::setAskName(std::function<QString(const QString &, const QString &)> ask)
{
    d->askName = std::move(ask);
}

QString ProfilesDialog::addProfile()
{
    const QString name = d->askName(tr("New profile"), QString()).trimmed();
    if (name.isEmpty() || !d->check(name, QString()))
        return {};
    Profile profile;
    profile.id = edits::newId();
    profile.name = name;
    d->workspace.profiles.push_back(profile);
    d->refresh(profile.id);
    return profile.id;
}

void ProfilesDialog::renameProfile(const QString &id)
{
    const Profile *current = d->profile(id);
    if (!current)
        return;
    const QString name = d->askName(tr("Rename profile"), current->name).trimmed();
    if (name.isEmpty() || name == current->name || !d->check(name, id))
        return;
    d->find(id)->name = name;
    d->refresh(id);
}

void ProfilesDialog::setEditSettings(std::function<std::optional<Profile>(const Profile &)> edit)
{
    d->editSettings = std::move(edit);
}

void ProfilesDialog::editSettings(const QString &id)
{
    const Profile *current = d->profile(id);
    if (!current)
        return;
    const std::optional<Profile> edited = d->editSettings(*current);
    if (!edited)
        return;
    // Only the settings change here; the id and name stay as the list has them.
    Profile &profile = *d->find(id);
    const QString name = profile.name;
    profile = *edited;
    profile.id = id;
    profile.name = name;
    d->refresh(id);
}

void ProfilesDialog::deleteProfile(const QString &id)
{
    const Profile *current = d->profile(id);
    if (!current || d->workspace.profiles.size() < 2)
        return;
    QString question = tr("Delete profile %1? Pages that use it will use the default profile, and its logins on "
                          "this computer are removed.")
                           .arg(current->name);
    const bool wasDefault = id == d->effectiveDefault();
    if (wasDefault) {
        // The first remaining profile becomes the default.
        const auto next = std::find_if(d->workspace.profiles.begin(), d->workspace.profiles.end(),
                                       [&id](const Profile &profile) { return profile.id != id; });
        question += QLatin1Char(' ') + tr("%1 becomes the default profile.").arg(next->name);
    }
    if (!d->confirm(question))
        return;
    d->message->hide();
    d->workspace.profiles.erase(d->find(id));
    if (wasDefault)
        d->workspace.defaultProfile = d->workspace.profiles.front().id;
    if (d->originalIds.contains(id) && !d->removed.contains(id))
        d->removed.append(id);
    d->refresh(d->workspace.defaultProfile);
}

void ProfilesDialog::setDefault(const QString &id)
{
    if (!d->profile(id))
        return;
    d->workspace.defaultProfile = id;
    d->refresh(id);
}

void ProfilesDialog::clearData(const QString &id)
{
    const Profile *current = d->profile(id);
    if (!current || !d->clear)
        return;
    const QString question = tr("Clear the data of profile %1? Its logins, cookies and cache on this computer are "
                                "removed, so its sites sign out. This cannot be undone.")
                                 .arg(current->name);
    if (!d->confirm(question))
        return;
    d->clear(id);
}

} // namespace mirantepages
