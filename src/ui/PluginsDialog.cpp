#include "ui/PluginsDialog.h"

#include "platform/base/RealPath.h"
#include "plugins/PluginFolder.h"
#include "plugins/PluginLibrary.h"
#include "plugins/PluginPacker.h"
#include "ui/AccountsDialog.h"
#include "ui/EntityActions.h"
#include "ui/LineIcons.h"
#include "ui/PluginInstallDialog.h"
#include "web/PluginAccounts.h"
#include "web/PluginSecrets.h"

#include <QCheckBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QTextDocument>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <optional>

namespace mirantepages {

namespace {

enum Column { NameColumn, IdColumn, VersionColumn, SourceColumn, StateColumn };
enum WorkspaceColumn { UseNameColumn, UseIdColumn, UseVersionColumn, UseStateColumn };

constexpr int kPathRole = Qt::UserRole;
constexpr int kIdRole = Qt::UserRole + 1;

QLabel *heading(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    QFont font = label->font();
    font.setBold(true);
    label->setFont(font);
    return label;
}

QTreeWidget *table(const QString &objectName, const QStringList &headers, QWidget *parent)
{
    auto *tree = new QTreeWidget(parent);
    tree->setObjectName(objectName);
    tree->setRootIsDecorated(false);
    tree->setUniformRowHeights(true);
    tree->setSelectionMode(QAbstractItemView::SingleSelection);
    tree->setHeaderLabels(headers);
    tree->header()->setStretchLastSection(true);
    return tree;
}

QPushButton *button(const QString &text, const QString &objectName, QWidget *parent)
{
    auto *result = new QPushButton(text, parent);
    result->setObjectName(objectName);
    result->setAutoDefault(false);
    return result;
}

// A snapshot that was read without error, so its manifest holds.
bool readWell(const PluginSnapshotPtr &snapshot) { return snapshot && snapshot->error.isEmpty(); }

QString stateText(PluginState state)
{
    switch (state) {
    case PluginState::Runs:
        return PluginsDialog::tr("Runs");
    case PluginState::Refused:
        return PluginsDialog::tr("Refused");
    case PluginState::Duplicate:
        return PluginsDialog::tr("Duplicate");
    case PluginState::InsideWorkspace:
        return PluginsDialog::tr("Inside a workspace");
    }
    return {};
}

QString useStateText(PluginLibrary::UseState state)
{
    switch (state) {
    case PluginLibrary::UseState::Installed:
        return PluginsDialog::tr("Installed");
    case PluginLibrary::UseState::NotInstalled:
        return PluginsDialog::tr("Not installed");
    case PluginLibrary::UseState::Older:
        return PluginsDialog::tr("Older");
    }
    return {};
}

} // namespace

struct PluginsDialog::Private {
    PluginsDialog *q = nullptr;
    PluginLibrary &library;
    PluginSecrets *secrets = nullptr;
    PluginAccounts *accounts = nullptr;
    EntityActions *actions = nullptr;
    std::function<void(const QUrl &)> openUntrustedUrl;

    std::function<QString()> chooseFile;
    std::function<QString()> chooseFolder;
    std::function<QString(const QString &)> chooseTarget;
    std::function<bool(const QString &)> confirm;
    std::function<std::optional<bool>(const QString &, const QString &)> confirmWithCheck;
    std::function<void(const QString &)> inform;
    std::function<bool(QDialog &)> exec = [](QDialog &dialog) { return dialog.exec() == QDialog::Accepted; };
    std::function<void(const QUrl &)> openUrl = [](const QUrl &url) { QDesktopServices::openUrl(url); };

    QTreeWidget *plugins = nullptr;
    QLabel *reason = nullptr;
    QPushButton *getNewVersion = nullptr;
    QPushButton *uninstall = nullptr;
    QPushButton *forgetSecrets = nullptr;
    QPushButton *showInFolder = nullptr;
    QPushButton *pack = nullptr;
    QPushButton *accountsButton = nullptr;
    QPushButton *addFolder = nullptr;
    QPushButton *removeFolder = nullptr;
    QTreeWidget *uses = nullptr;
    QPushButton *useNewVersion = nullptr;
    QPushButton *removeFromWorkspace = nullptr;

    Private(PluginsDialog *dialog, PluginLibrary &plugins, PluginSecrets *pluginSecrets, EntityActions *entityActions,
            std::function<void(const QUrl &)> openUntrusted)
        : q(dialog),
          library(plugins),
          secrets(pluginSecrets),
          actions(entityActions),
          openUntrustedUrl(std::move(openUntrusted))
    {
    }

    std::optional<PluginEntry> entry(const QString &id) const { return library.find(id); }

    bool keepsSecrets(const QString &id) const { return secrets && !id.isEmpty() && secrets->hasSecrets(id); }

    // The selected row's plugin id, also for a row of kept secrets, which
    // has no entry.
    QString selectedId() const
    {
        const QTreeWidgetItem *row = plugins->currentItem();
        return row ? row->data(NameColumn, kIdRole).toString() : QString();
    }

    // The plugin's name for questions: from its manifest when installed and
    // read well, else its id, all that is known of a plugin not installed.
    QString nameOf(const QString &id) const
    {
        const std::optional<PluginEntry> current = entry(id);
        if (current && readWell(current->installed))
            return current->installed->manifest.name;
        if (current && readWell(current->snapshot))
            return current->snapshot->manifest.name;
        return id;
    }

    // The snapshots an entry shows as rows: every folder of a duplicate,
    // so each can be removed by itself, else the one that runs.
    static QList<PluginSnapshotPtr> shownSnapshots(const PluginEntry &entry)
    {
        if (entry.state == PluginState::Duplicate && !entry.duplicates.isEmpty())
            return entry.duplicates;
        return {entry.snapshot};
    }

    // The selected row's entry, matched by id and by the path of one of its
    // rows, since a refused file and a folder may share an id.
    std::optional<PluginEntry> selectedEntry() const
    {
        const QTreeWidgetItem *row = plugins->currentItem();
        if (!row)
            return std::nullopt;
        const QString id = row->data(NameColumn, kIdRole).toString();
        const QString path = row->data(NameColumn, kPathRole).toString();
        for (const PluginEntry &each : library.all()) {
            if (each.id != id)
                continue;
            for (const PluginSnapshotPtr &shown : shownSnapshots(each)) {
                if ((shown ? shown->path : QString()) == path)
                    return each;
            }
        }
        return std::nullopt;
    }

    // The snapshot of the selected row: for a duplicate, that row's folder.
    PluginSnapshotPtr selectedSnapshot() const
    {
        const std::optional<PluginEntry> selected = selectedEntry();
        if (!selected)
            return {};
        const QString path = plugins->currentItem()->data(NameColumn, kPathRole).toString();
        for (const PluginSnapshotPtr &shown : shownSnapshots(*selected)) {
            if (shown && shown->path == path)
                return shown;
        }
        return {};
    }

    QString selectedUseId() const
    {
        const QTreeWidgetItem *row = uses->currentItem();
        return row ? row->data(UseNameColumn, kIdRole).toString() : QString();
    }

    // The updateUrl of the plugin as it runs, else as installed.
    static QUrl updateUrlOf(const PluginEntry &entry)
    {
        if (readWell(entry.snapshot) && !entry.snapshot->manifest.updateUrl.isEmpty())
            return entry.snapshot->manifest.updateUrl;
        if (readWell(entry.installed))
            return entry.installed->manifest.updateUrl;
        return {};
    }

    // The debugging folder as the settings keep it, which removing needs.
    QString storedFolder(const QString &path) const
    {
        const QStringList folders = library.debugFolders();
        if (folders.contains(path))
            return path;
        const QString canonical = platform::realPath(path);
        for (const QString &folder : folders) {
            if (!canonical.isEmpty() && platform::realPath(folder) == canonical)
                return folder;
        }
        return {};
    }

    static QIcon iconOf(const PluginEntry &entry)
    {
        if (readWell(entry.snapshot) && !entry.snapshot->iconData.isEmpty()) {
            QPixmap pixmap;
            if (pixmap.loadFromData(entry.snapshot->iconData))
                return QIcon(pixmap);
        }
        return lineIcon(QStringLiteral("plugin"));
    }

    void refresh()
    {
        // Turning plugins off closes the dialog.
        if (!library.isEnabled()) {
            q->reject();
            return;
        }
        const QString selectedId = plugins->currentItem() ? plugins->currentItem()->data(NameColumn, kIdRole).toString()
                                                          : QString();
        const QString selectedPath =
            plugins->currentItem() ? plugins->currentItem()->data(NameColumn, kPathRole).toString() : QString();
        plugins->clear();
        // Item views show their texts as plain text, so names from files
        // stay text.
        for (const PluginEntry &each : library.all()) {
            for (const PluginSnapshotPtr &shown : shownSnapshots(each)) {
                const bool good = readWell(shown);
                const QString path = shown ? shown->path : QString();
                const bool debugging = shown && shown->source == PluginSnapshot::Source::Debugging;
                auto *row = new QTreeWidgetItem(plugins);
                row->setText(NameColumn, good ? shown->manifest.name : each.id);
                row->setIcon(NameColumn, iconOf(each));
                row->setText(IdColumn, each.id);
                row->setText(VersionColumn, good ? shown->manifest.version.toString() : QString());
                row->setText(SourceColumn,
                             debugging ? PluginsDialog::tr("Debugging: %1").arg(QDir::toNativeSeparators(path))
                                       : PluginsDialog::tr("Installed"));
                row->setText(StateColumn, stateText(each.state));
                // Reasons quote names from the plugin's files: plain text, as
                // tooltips would otherwise guess rich text.
                const QString why = pluginStateReason(each);
                row->setToolTip(StateColumn, why.isEmpty() ? QString() : Qt::convertFromPlainText(why));
                row->setData(NameColumn, kIdRole, each.id);
                row->setData(NameColumn, kPathRole, path);
                if (each.id == selectedId && path == selectedPath)
                    plugins->setCurrentItem(row);
            }
        }
        // Plugins gone from this computer whose secrets stay: a row each,
        // or they could never be forgotten. Named by id, the only thing
        // known of them here.
        if (secrets) {
            for (const QString &id : secrets->pluginsWithSecrets()) {
                if (entry(id))
                    continue;
                auto *row = new QTreeWidgetItem(plugins);
                row->setText(NameColumn, id);
                row->setIcon(NameColumn, lineIcon(QStringLiteral("plugin")));
                row->setText(IdColumn, id);
                row->setText(StateColumn, PluginsDialog::tr("Not installed; secrets kept"));
                row->setData(NameColumn, kIdRole, id);
                row->setData(NameColumn, kPathRole, QString());
                if (id == selectedId && selectedPath.isEmpty())
                    plugins->setCurrentItem(row);
            }
        }
        if (!plugins->currentItem() && plugins->topLevelItemCount() > 0)
            plugins->setCurrentItem(plugins->topLevelItem(0));
        for (int column = 0; column < StateColumn; ++column)
            plugins->resizeColumnToContents(column);

        const QString useId = selectedUseId();
        uses->clear();
        for (const PluginLibrary::WorkspaceUse &use : library.workspaceUses()) {
            auto *row = new QTreeWidgetItem(uses);
            row->setText(UseNameColumn, use.entry.name);
            row->setText(UseIdColumn, use.entry.id);
            row->setText(UseVersionColumn, use.entry.version);
            row->setText(UseStateColumn, useStateText(use.state));
            row->setData(UseNameColumn, kIdRole, use.entry.id);
            if (use.entry.id == useId)
                uses->setCurrentItem(row);
        }
        if (!uses->currentItem() && uses->topLevelItemCount() > 0)
            uses->setCurrentItem(uses->topLevelItem(0));
        for (int column = 0; column < UseStateColumn; ++column)
            uses->resizeColumnToContents(column);
        updateButtons();
    }

    void updateButtons()
    {
        const std::optional<PluginEntry> selected = selectedEntry();
        const PluginSnapshotPtr shown = selectedSnapshot();
        const bool debugging = shown && shown->source == PluginSnapshot::Source::Debugging;
        reason->setText(selected ? pluginStateReason(*selected) : QString());
        reason->setVisible(!reason->text().isEmpty());
        getNewVersion->setEnabled(selected && !updateUrlOf(*selected).isEmpty());
        uninstall->setEnabled(selected && selected->installed != nullptr);
        forgetSecrets->setEnabled(keepsSecrets(selectedId()));
        showInFolder->setEnabled(shown && !shown->path.isEmpty());
        pack->setEnabled(debugging && readWell(shown));
        removeFolder->setEnabled(debugging && !storedFolder(shown->path).isEmpty());
        // Debugging folders are for plugin developer mode only (decision
        // 0079).
        const bool developer = library.isDeveloperMode();
        addFolder->setVisible(developer);
        removeFolder->setVisible(developer);
        pack->setVisible(developer);

        const QString useId = selectedUseId();
        const auto use = useEntry(useId);
        useNewVersion->setEnabled(use && !workspaceUpdateUrl(*use).isEmpty());
        removeFromWorkspace->setEnabled(!useId.isEmpty());
    }

    std::optional<WorkspacePlugin> useEntry(const QString &id) const
    {
        for (const PluginLibrary::WorkspaceUse &use : library.workspaceUses()) {
            if (use.entry.id == id)
                return use.entry;
        }
        return std::nullopt;
    }

    // For an installed plugin, its own manifest's address; else the
    // entry's, from the synced list.
    QUrl workspaceUpdateUrl(const WorkspacePlugin &use) const
    {
        if (const std::optional<PluginEntry> here = entry(use.id)) {
            const QUrl url = updateUrlOf(*here);
            if (!url.isEmpty())
                return url;
        }
        // From synced data: offered only for an address openUntrustedUrl()
        // opens.
        const QUrl url(use.updateUrl);
        return url.scheme() == QLatin1String("https") && !url.host().isEmpty() ? url : QUrl();
    }
};

PluginsDialog::PluginsDialog(PluginLibrary &library, PluginSecrets *secrets, EntityActions *actions,
                             std::function<void(const QUrl &)> openUntrustedUrl, QWidget *parent)
    : QDialog(parent), d(std::make_unique<Private>(this, library, secrets, actions, std::move(openUntrustedUrl)))
{
    d->chooseFile = [this] {
        return QFileDialog::getOpenFileName(this, tr("Install Plugin"), QString(), tr("Plugins (*.mpplugin)"));
    };
    d->chooseFolder = [this] { return QFileDialog::getExistingDirectory(this, tr("Add Debugging Folder")); };
    d->chooseTarget = [this](const QString &suggested) {
        return QFileDialog::getSaveFileName(this, tr("Pack Plugin"), suggested, tr("Plugins (*.mpplugin)"));
    };
    // Questions name plugins, so they are plain text, never rich text.
    d->confirm = [this](const QString &question) {
        QMessageBox box(QMessageBox::Question, tr("Plugins"), question, QMessageBox::Yes | QMessageBox::No, this);
        box.setTextFormat(Qt::PlainText);
        return box.exec() == QMessageBox::Yes;
    };
    d->confirmWithCheck = [this](const QString &question, const QString &check) -> std::optional<bool> {
        QMessageBox box(QMessageBox::Question, tr("Plugins"), question, QMessageBox::Yes | QMessageBox::No, this);
        box.setTextFormat(Qt::PlainText);
        auto *checkBox = new QCheckBox(check, &box);
        checkBox->setChecked(false);
        box.setCheckBox(checkBox);
        if (box.exec() != QMessageBox::Yes)
            return std::nullopt;
        return checkBox->isChecked();
    };
    d->inform = [this](const QString &text) {
        QMessageBox box(QMessageBox::Information, tr("Plugins"), text, QMessageBox::Ok, this);
        box.setTextFormat(Qt::PlainText);
        box.exec();
    };

    setWindowTitle(tr("Plugins"));
    resize(720, 560);

    auto *installButton = button(tr("Install Plugin…"), QStringLiteral("installPlugin"), this);
    auto *top = new QHBoxLayout;
    top->addWidget(heading(tr("Plugins on this computer"), this));
    top->addStretch(1);
    top->addWidget(installButton);

    d->plugins = table(QStringLiteral("plugins"),
                       {tr("Name"), tr("Id"), tr("Version"), tr("Source"), tr("State")}, this);
    d->reason = new QLabel(this);
    d->reason->setObjectName(QStringLiteral("pluginReason"));
    d->reason->setTextFormat(Qt::PlainText);
    d->reason->setWordWrap(true);
    d->reason->setTextInteractionFlags(Qt::TextSelectableByMouse);
    d->reason->hide();

    d->getNewVersion = button(tr("Get New Version"), QStringLiteral("getNewVersion"), this);
    d->uninstall = button(tr("Uninstall…"), QStringLiteral("uninstall"), this);
    d->forgetSecrets = button(tr("Forget Secrets…"), QStringLiteral("forgetSecrets"), this);
    d->forgetSecrets->setVisible(secrets != nullptr);
    d->showInFolder = button(tr("Show in Folder"), QStringLiteral("showInFolder"), this);
    d->pack = button(tr("Pack…"), QStringLiteral("pack"), this);
    auto *side = new QVBoxLayout;
    side->addWidget(d->getNewVersion);
    side->addWidget(d->uninstall);
    side->addWidget(d->forgetSecrets);
    side->addWidget(d->showInFolder);
    side->addWidget(d->pack);
    side->addStretch(1);
    auto *listRow = new QHBoxLayout;
    listRow->addWidget(d->plugins, 1);
    listRow->addLayout(side);

    d->addFolder = button(tr("Add Debugging Folder…"), QStringLiteral("addDebugFolder"), this);
    d->removeFolder = button(tr("Remove Debugging Folder"), QStringLiteral("removeDebugFolder"), this);
    auto *folderRow = new QHBoxLayout;
    folderRow->addWidget(d->addFolder);
    folderRow->addWidget(d->removeFolder);
    folderRow->addStretch(1);
    d->accountsButton = button(tr("Accounts…"), QStringLiteral("accountsButton"), this);
    d->accountsButton->setToolTip(tr("Tokens that plugins share"));
    d->accountsButton->hide();
    folderRow->addWidget(d->accountsButton);

    d->uses = table(QStringLiteral("workspacePlugins"), {tr("Name"), tr("Id"), tr("Version"), tr("On this computer")},
                    this);
    d->useNewVersion = button(tr("Get New Version"), QStringLiteral("getWorkspaceVersion"), this);
    d->removeFromWorkspace = button(tr("Remove from Workspace…"), QStringLiteral("removeFromWorkspace"), this);
    d->removeFromWorkspace->setVisible(actions != nullptr);
    auto *useSide = new QVBoxLayout;
    useSide->addWidget(d->useNewVersion);
    useSide->addWidget(d->removeFromWorkspace);
    useSide->addStretch(1);
    auto *useRow = new QHBoxLayout;
    useRow->addWidget(d->uses, 1);
    useRow->addLayout(useSide);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addLayout(listRow, 2);
    layout->addWidget(d->reason);
    layout->addLayout(folderRow);
    layout->addSpacing(8);
    layout->addWidget(heading(tr("Used by this workspace"), this));
    layout->addLayout(useRow, 1);
    layout->addWidget(buttons);

    connect(installButton, &QPushButton::clicked, this, [this] { installPlugin(); });
    connect(d->accountsButton, &QPushButton::clicked, this, [this] { showAccounts(); });
    connect(d->addFolder, &QPushButton::clicked, this, [this] { addDebugFolder(); });
    connect(d->removeFolder, &QPushButton::clicked, this, [this] {
        if (const PluginSnapshotPtr shown = d->selectedSnapshot())
            removeDebugFolder(d->storedFolder(shown->path));
    });
    connect(d->getNewVersion, &QPushButton::clicked, this, [this] {
        if (const std::optional<PluginEntry> selected = d->selectedEntry())
            getNewVersion(selected->id);
    });
    connect(d->uninstall, &QPushButton::clicked, this, [this] {
        if (const std::optional<PluginEntry> selected = d->selectedEntry())
            uninstall(selected->id);
    });
    connect(d->forgetSecrets, &QPushButton::clicked, this, [this] { forgetSecrets(d->selectedId()); });
    connect(d->showInFolder, &QPushButton::clicked, this, [this] {
        if (const PluginSnapshotPtr shown = d->selectedSnapshot())
            showInFolder(shown->path);
    });
    connect(d->pack, &QPushButton::clicked, this, [this] {
        if (const PluginSnapshotPtr shown = d->selectedSnapshot())
            pack(shown->path);
    });
    connect(d->useNewVersion, &QPushButton::clicked, this, [this] { getWorkspaceVersion(d->selectedUseId()); });
    connect(d->removeFromWorkspace, &QPushButton::clicked, this,
            [this] { removeFromWorkspace(d->selectedUseId()); });
    connect(d->plugins, &QTreeWidget::currentItemChanged, this, [this] { d->updateButtons(); });
    connect(d->uses, &QTreeWidget::currentItemChanged, this, [this] { d->updateButtons(); });
    // Queued: a command's own changed() would otherwise clear the list
    // while the list still handles the click that ran it.
    connect(&library, &PluginLibrary::changed, this, [this] { d->refresh(); }, Qt::QueuedConnection);
    if (secrets)
        connect(secrets, &PluginSecrets::changed, this, [this] { d->refresh(); }, Qt::QueuedConnection);

    d->refresh();
}

PluginsDialog::~PluginsDialog()
{
    // The lists outlive d, so their signals must not reach it.
    d->plugins->disconnect(this);
    d->uses->disconnect(this);
}

void PluginsDialog::setChooseFile(std::function<QString()> choose) { d->chooseFile = std::move(choose); }

void PluginsDialog::setChooseFolder(std::function<QString()> choose) { d->chooseFolder = std::move(choose); }

void PluginsDialog::setChooseTarget(std::function<QString(const QString &)> choose)
{
    d->chooseTarget = std::move(choose);
}

void PluginsDialog::setConfirm(std::function<bool(const QString &)> confirm) { d->confirm = std::move(confirm); }

void PluginsDialog::setConfirmWithCheck(std::function<std::optional<bool>(const QString &, const QString &)> confirm)
{
    d->confirmWithCheck = std::move(confirm);
}

void PluginsDialog::setInform(std::function<void(const QString &)> inform) { d->inform = std::move(inform); }

void PluginsDialog::setExec(std::function<bool(QDialog &)> exec) { d->exec = std::move(exec); }

void PluginsDialog::setUrlOpener(std::function<void(const QUrl &)> open) { d->openUrl = std::move(open); }

void PluginsDialog::installPlugin()
{
    const QString file = d->chooseFile();
    if (file.isEmpty())
        return;
    const InstallCheck checked = d->library.check(file);
    PluginInstallDialog dialog(checked, this);
    if (checked.error.isEmpty() && checked.snapshot) {
        if (const std::optional<PluginEntry> current = d->entry(checked.snapshot->manifest.id))
            dialog.setInstalled(current->installed);
    }
    if (!d->exec(dialog) || !checked.error.isEmpty())
        return;
    const QString error = d->library.install(checked);
    if (!error.isEmpty())
        d->inform(error);
    d->refresh();
}

void PluginsDialog::setAccounts(PluginAccounts *accounts)
{
    d->accounts = accounts;
    d->accountsButton->setVisible(accounts != nullptr);
}

void PluginsDialog::showAccounts()
{
    // Accounts belong to a workspace, so there are none without one.
    if (!d->accounts || d->accounts->workspace().isEmpty())
        return;
    AccountsDialog dialog(*d->accounts, d->library, this);
    d->exec(dialog);
}

void PluginsDialog::addDebugFolder()
{
    const QString dir = d->chooseFolder();
    if (dir.isEmpty())
        return;
    const QString error = d->library.addDebugFolder(dir);
    if (!error.isEmpty())
        d->inform(error);
    d->refresh();
}

void PluginsDialog::removeDebugFolder(const QString &dir)
{
    if (dir.isEmpty())
        return;
    d->library.removeDebugFolder(dir);
    d->refresh();
}

void PluginsDialog::uninstall(const QString &id)
{
    const std::optional<PluginEntry> current = d->entry(id);
    if (!current || !current->installed)
        return;
    const QString name = readWell(current->installed) ? current->installed->manifest.name : id;
    const QString question =
        tr("Uninstall %1? Items that use it keep their data, and show that it is not installed.").arg(name);
    // The box is offered only when there is something to forget.
    bool forget = false;
    if (d->keepsSecrets(id)) {
        const std::optional<bool> answer =
            d->confirmWithCheck(question, tr("Also forget its secrets on this computer"));
        if (!answer)
            return;
        forget = *answer;
    } else if (!d->confirm(question)) {
        return;
    }
    const QString error = d->library.uninstall(id);
    if (!error.isEmpty()) {
        d->inform(error);
    } else if (forget) {
        d->secrets->forget(id, this, [this](const QString &forgetError) {
            if (!forgetError.isEmpty())
                d->inform(forgetError);
        });
    }
    d->refresh();
}

void PluginsDialog::forgetSecrets(const QString &id)
{
    if (!d->keepsSecrets(id))
        return;
    if (!d->confirm(tr("Forget the secrets that %1 keeps on this computer, for every workspace? It will ask for "
                       "them again.")
                        .arg(d->nameOf(id))))
        return;
    // With the dialog as owner, the answer is dropped when the dialog goes
    // first; the job still finishes, so the index stays right.
    d->secrets->forget(id, this, [this](const QString &error) {
        if (!error.isEmpty())
            d->inform(error);
    });
}

void PluginsDialog::pack(const QString &dir)
{
    const PluginSnapshotPtr snapshot = plugins::readFolder(dir, d->library.appVersion());
    QString suggested = QFileInfo(dir).absolutePath();
    if (readWell(snapshot))
        suggested = QDir(suggested).filePath(snapshot->manifest.id + QStringLiteral("-")
                                             + snapshot->manifest.version.toString() + QStringLiteral(".mpplugin"));
    const QString target = d->chooseTarget(suggested);
    if (target.isEmpty())
        return;
    const QString error = plugins::pack(dir, target, d->library.appVersion());
    d->inform(error.isEmpty() ? tr("Packed %1.").arg(QDir::toNativeSeparators(target)) : error);
}

void PluginsDialog::showInFolder(const QString &path)
{
    if (path.isEmpty())
        return;
    const QFileInfo info(path);
    d->openUrl(QUrl::fromLocalFile(info.isDir() ? info.absoluteFilePath() : info.absolutePath()));
}

void PluginsDialog::getNewVersion(const QString &id)
{
    // The address of a plugin the user installed: no question.
    if (const std::optional<PluginEntry> current = d->entry(id)) {
        const QUrl url = Private::updateUrlOf(*current);
        if (!url.isEmpty())
            d->openUrl(url);
    }
}

void PluginsDialog::getWorkspaceVersion(const QString &id)
{
    const std::optional<WorkspacePlugin> use = d->useEntry(id);
    if (!use)
        return;
    if (const std::optional<PluginEntry> current = d->entry(id)) {
        const QUrl url = Private::updateUrlOf(*current);
        if (!url.isEmpty()) {
            d->openUrl(url);
            return;
        }
    }
    // From the synced list: asked about before opening.
    if (!use->updateUrl.isEmpty() && d->openUntrustedUrl)
        d->openUntrustedUrl(QUrl(use->updateUrl));
}

void PluginsDialog::removeFromWorkspace(const QString &id)
{
    if (!d->actions || id.isEmpty())
        return;
    d->actions->removeWorkspacePlugin(id);
}

} // namespace mirantepages
