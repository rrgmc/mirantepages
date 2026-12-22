#include "ui/PluginInstallDialog.h"

#include "ui/DialogHeight.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

// A label for a text that came from the plugin's file: never rich text,
// as decided in docs/research/plugin-system.md#what-the-design-does.
QLabel *plainLabel(const QString &text, const QString &objectName, QWidget *parent)
{
    auto *label = new QLabel(parent);
    label->setObjectName(objectName);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    label->setText(text);
    return label;
}

} // namespace

struct PluginInstallDialog::Private {
    PluginInstallDialog *q = nullptr;
    InstallCheck check;
    std::function<bool()> confirmDowngrade;
    QListWidget *hosts = nullptr;
    QListWidget *permissions = nullptr;
    PluginSnapshotPtr installed;

    const PluginManifest &manifest() const { return check.snapshot->manifest; }
    bool hasError() const { return !check.error.isEmpty() || !check.snapshot; }

    QString actionText() const
    {
        if (hasError())
            return {};
        const QString version = manifest().version.toString();
        const QString before = check.installedVersion ? check.installedVersion->toString() : QString();
        switch (check.action) {
        case InstallCheck::Action::Install:
            return PluginInstallDialog::tr("Install");
        case InstallCheck::Action::Update:
            return PluginInstallDialog::tr("Update from %1 to %2").arg(before, version);
        case InstallCheck::Action::Reinstall:
            return PluginInstallDialog::tr("Reinstall %1").arg(version);
        case InstallCheck::Action::Downgrade:
            return PluginInstallDialog::tr("Downgrade from %1 to %2").arg(before, version);
        }
        return {};
    }

    // What a permission lets the plugin do, shown beside its name; empty
    // for a name this version does not know.
    static QString meaning(const QString &permission)
    {
        if (permission == QLatin1String("fetch"))
            return PluginInstallDialog::tr("requests to the hosts above, made by the app");
        if (permission == QLatin1String("secrets"))
            return PluginInstallDialog::tr("values kept in this computer's key store");
        if (permission == QLatin1String("tabs"))
            return PluginInstallDialog::tr("the titles and addresses of the tabs in its tab group");
        if (permission == QLatin1String("accounts"))
            return PluginInstallDialog::tr("your accounts for the hosts above, without seeing their tokens");
        return {};
    }

    // A line of a list: the value with its mark, if any, then its meaning,
    // if any, as "fetch (new): requests to …".
    static QString line(const QString &value, const QString &marked, QString (*describe)(const QString &))
    {
        const QString shown = marked.isEmpty() ? value : marked;
        const QString about = describe ? describe(value) : QString();
        return about.isEmpty() ? shown : PluginInstallDialog::tr("%1: %2").arg(shown, about);
    }

    // The values asked for, each marked when it differs from the installed
    // manifest's, then the installed ones no longer asked for.
    static void fill(QListWidget *list, const QStringList &asked, const QStringList *before,
                     QString (*describe)(const QString &) = nullptr)
    {
        list->clear();
        for (const QString &value : asked) {
            const bool added = before && !before->contains(value);
            list->addItem(line(value, added ? PluginInstallDialog::tr("%1 (new)").arg(value) : QString(), describe));
        }
        if (before) {
            for (const QString &value : *before) {
                if (!asked.contains(value))
                    list->addItem(line(value, PluginInstallDialog::tr("%1 (removed)").arg(value), describe));
            }
        }
        if (list->count() == 0)
            list->addItem(PluginInstallDialog::tr("None"));
        // Short lists: as tall as their lines, up to a few.
        const int rows = qMin(list->count(), 5);
        list->setFixedHeight(list->sizeHintForRow(0) * rows + 2 * list->frameWidth() + 4);
    }

    void fillLists()
    {
        if (hasError())
            return;
        const bool compare = installed && installed->error.isEmpty() && check.action != InstallCheck::Action::Install;
        fill(hosts, manifest().hosts, compare ? &installed->manifest.hosts : nullptr);
        fill(permissions, manifest().permissions, compare ? &installed->manifest.permissions : nullptr, meaning);
    }

    static QStringList lines(const QListWidget *list)
    {
        QStringList result;
        if (!list)
            return result;
        for (int i = 0; i < list->count(); ++i)
            result << list->item(i)->text();
        return result;
    }
};

PluginInstallDialog::PluginInstallDialog(const InstallCheck &check, QWidget *parent)
    : QDialog(parent), d(std::make_unique<Private>())
{
    d->q = this;
    d->check = check;
    d->confirmDowngrade = [this] {
        // The name comes from the file: plain text, never rich text.
        QMessageBox box(QMessageBox::Question, tr("Downgrade Plugin"),
                        tr("Install the older version %1 of %2? Data that the newer version saved "
                           "may not work with it.")
                            .arg(d->manifest().version.toString(), d->manifest().name),
                        QMessageBox::Yes | QMessageBox::No, this);
        box.setTextFormat(Qt::PlainText);
        return box.exec() == QMessageBox::Yes;
    };

    auto *layout = new QVBoxLayout(this);
    if (d->hasError()) {
        setWindowTitle(tr("Cannot Install Plugin"));
        layout->addWidget(plainLabel(tr("This file cannot be installed."), QStringLiteral("pluginHeading"), this));
        layout->addWidget(plainLabel(check.error.isEmpty() ? tr("The file could not be read.") : check.error,
                                     QStringLiteral("pluginError"), this));
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        layout->addWidget(buttons);
        resize(440, sizeHint().height());
        fitHeightToWidth(this);
        return;
    }

    const PluginManifest &manifest = d->manifest();
    setWindowTitle(tr("Install Plugin"));

    d->hosts = new QListWidget(this);
    d->hosts->setObjectName(QStringLiteral("pluginHosts"));
    d->hosts->setSelectionMode(QAbstractItemView::NoSelection);
    d->permissions = new QListWidget(this);
    d->permissions->setObjectName(QStringLiteral("pluginPermissions"));
    d->permissions->setSelectionMode(QAbstractItemView::NoSelection);

    auto *form = new QFormLayout;
    form->addRow(tr("Name:"), plainLabel(manifest.name, QStringLiteral("pluginName"), this));
    form->addRow(tr("Id:"), plainLabel(manifest.id, QStringLiteral("pluginId"), this));
    form->addRow(tr("Version:"), plainLabel(manifest.version.toString(), QStringLiteral("pluginVersion"), this));
    if (!manifest.updateUrl.isEmpty())
        form->addRow(tr("New versions:"),
                     plainLabel(manifest.updateUrl.toString(), QStringLiteral("pluginUpdateUrl"), this));
    form->addRow(tr("Hosts it may reach:"), d->hosts);
    // Without a host, fetch has nowhere to go: said, so the permission does
    // not read as access to everything.
    if (manifest.permissions.contains(QLatin1String("fetch")) && manifest.hosts.isEmpty())
        form->addRow(QString(), plainLabel(tr("It asks for fetch but names no host, so it cannot reach any."),
                                           QStringLiteral("pluginNoHosts"), this));
    form->addRow(tr("Permissions:"), d->permissions);

    auto *note = new QLabel(tr("A plugin runs on this computer with the access listed here. Install only plugins "
                               "you trust."),
                            this);
    note->setWordWrap(true);
    note->setForegroundRole(QPalette::PlaceholderText);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    QPushButton *confirm = buttons->addButton(d->actionText(), QDialogButtonBox::AcceptRole);
    confirm->setObjectName(QStringLiteral("confirm"));
    confirm->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, &PluginInstallDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    layout->addLayout(form);
    layout->addWidget(note);
    layout->addWidget(buttons);
    d->fillLists();
    // sizeHint() ignores the wrapping of the note and of long values.
    resize(480, sizeHint().height());
    fitHeightToWidth(this);
}

PluginInstallDialog::~PluginInstallDialog() = default;

void PluginInstallDialog::setInstalled(const PluginSnapshotPtr &installed)
{
    d->installed = installed;
    d->fillLists();
}

QString PluginInstallDialog::actionText() const { return d->actionText(); }

QStringList PluginInstallDialog::hostLines() const { return Private::lines(d->hosts); }

QStringList PluginInstallDialog::permissionLines() const { return Private::lines(d->permissions); }

void PluginInstallDialog::setDowngradeConfirmer(std::function<bool()> confirm)
{
    d->confirmDowngrade = std::move(confirm);
}

void PluginInstallDialog::accept()
{
    if (d->hasError())
        return;
    if (d->check.action == InstallCheck::Action::Downgrade && d->confirmDowngrade && !d->confirmDowngrade())
        return;
    QDialog::accept();
}

} // namespace mirantepages
