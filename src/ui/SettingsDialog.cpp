#include "ui/SettingsDialog.h"

#include "Version.h"
#include "bridge/ExtensionServer.h"
#include "core/DeviceSettings.h"
#include "platform/base/AppFolders.h"
#include "platform/Shortcuts.h"
#include "platform/base/HostRegistration.h"
#include "plugins/PluginLibrary.h"
#include "ui/InstallExtensionDialog.h"
#include "ui/PluginsDialog.h"

#include <QCoreApplication>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>
#include <QSpinBox>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

// A line under a field that explains it.
QLabel *help(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setWordWrap(true);
    QFont font = label->font();
    font.setPointSizeF(font.pointSizeF() * 0.9);
    label->setFont(font);
    label->setForegroundRole(QPalette::PlaceholderText);
    return label;
}

// A label for a state. It wraps and can be selected, since a path in it may
// be long.
QLabel *stateLabel(const QString &objectName, QWidget *parent)
{
    auto *label = new QLabel(parent);
    label->setObjectName(objectName);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

} // namespace

// The dialog's width when it opens, and the narrowest it may be.
constexpr int kDefaultWidth = 560;
constexpr int kMinimumWidth = 420;

struct SettingsDialog::Private {
    SettingsDialog *q = nullptr;
    DeviceSettings *settings = nullptr;
    platform::HostRegistration *registration = nullptr;
    ExtensionServer *server = nullptr;
    QSpinBox *loadAtOnce = nullptr;
    QSpinBox *hiddenPageLimit = nullptr;
    QSpinBox *unloadHiddenAfter = nullptr;
    QCheckBox *pageIcons = nullptr;
    QCheckBox *checkForUpdates = nullptr;

    // The Window section.
    QComboBox *appearance = nullptr;
    QKeySequenceEdit *hotkey = nullptr;
    QLabel *hotkeyError = nullptr;
    QCheckBox *closeToTray = nullptr;
    QCheckBox *startAtSignIn = nullptr;
    bool offersStartAtSignIn = false;

    // The extension's section; all null without it.
    QLabel *hostState = nullptr;
    QPushButton *registerButton = nullptr;
    QPushButton *unregisterButton = nullptr;
    QLabel *hostError = nullptr;
    QLabel *extensionState = nullptr;
    QLabel *reloadExtension = nullptr;
    QLabel *otherServer = nullptr;
    QPushButton *installButton = nullptr;

    // The Plugins section; all null without the library.
    PluginLibrary *plugins = nullptr;
    QCheckBox *pluginsEnabled = nullptr;
    QPushButton *pluginsButton = nullptr;
    EntityActions *pluginActions = nullptr;
    std::function<void(const QUrl &)> openUntrustedUrl;
    std::function<void(QDialog &)> pluginsExec = [](QDialog &dialog) { dialog.exec(); };

    bool hasExtension() const { return registration && server; }
    // Only the instance that serves the extension changes the registration,
    // so another copy cannot point Chrome to a helper that reaches nothing.
    bool serves() const { return hasExtension() && server->isListening(); }

    // Sets the minimum size to what the layout needs: the width of its
    // widest word, and the height at the dialog's width. A smaller dialog
    // grows; a larger one keeps its size. A path can be one long word, as a
    // Windows path is, whose backslashes allow no line break.
    void fitSize()
    {
        QLayout *layout = q->layout();
        if (!layout)
            return;
        const int width = qMax(kMinimumWidth, layout->minimumSize().width());
        if (q->minimumWidth() != width)
            q->setMinimumWidth(width);
        const int needed = layout->totalHeightForWidth(qMax(q->width(), width));
        if (needed > 0 && q->minimumHeight() != needed)
            q->setMinimumHeight(needed);
    }

    // Adapted from mirante-core src/ui/SettingsDialog.cpp, its Window section.
    QGroupBox *buildWindow()
    {
        auto *box = new QGroupBox(SettingsDialog::tr("Window"), q);
        box->setObjectName(QStringLiteral("windowSection"));

        appearance = new QComboBox(box);
        appearance->setObjectName(QStringLiteral("appearance"));
        appearance->addItem(SettingsDialog::tr("Same as the system"), int(Qt::ColorScheme::Unknown));
        appearance->addItem(SettingsDialog::tr("Light"), int(Qt::ColorScheme::Light));
        appearance->addItem(SettingsDialog::tr("Dark"), int(Qt::ColorScheme::Dark));
        appearance->setCurrentIndex(qMax(0, appearance->findData(int(settings->appearance()))));

        hotkey = new QKeySequenceEdit(box);
        hotkey->setObjectName(QStringLiteral("globalHotkey"));
        hotkey->setMaximumSequenceLength(1);
        hotkey->setKeySequence(QKeySequence::fromString(
            settings->globalHotkey(platform::defaultGlobalHotkey().toString(QKeySequence::PortableText)),
            QKeySequence::PortableText));
        auto *clear = new QPushButton(SettingsDialog::tr("Clear"), box);
        clear->setObjectName(QStringLiteral("clearGlobalHotkey"));
        clear->setAutoDefault(false);
        QObject::connect(clear, &QPushButton::clicked, hotkey, &QKeySequenceEdit::clear);
        auto *hotkeyRow = new QHBoxLayout;
        hotkeyRow->addWidget(hotkey, 1);
        hotkeyRow->addWidget(clear);

        hotkeyError = stateLabel(QStringLiteral("globalHotkeyError"), box);
        hotkeyError->hide();

        closeToTray = new QCheckBox(SettingsDialog::tr("Closing the window keeps Mirante Pages running in the tray"),
                                    box);
        closeToTray->setObjectName(QStringLiteral("closeToTray"));
        closeToTray->setChecked(settings->closeToTray());

        startAtSignIn = new QCheckBox(SettingsDialog::tr("Start Mirante Pages when I sign in"), box);
        startAtSignIn->setObjectName(QStringLiteral("startAtSignIn"));
        startAtSignIn->setToolTip(SettingsDialog::tr("Mirante Pages starts hidden in the tray."));
        startAtSignIn->hide();

        auto *form = new QFormLayout(box);
        form->addRow(SettingsDialog::tr("Appearance:"), appearance);
        form->addRow(SettingsDialog::tr("Global hotkey:"), hotkeyRow);
        form->addRow(QString(), help(SettingsDialog::tr("Shows or hides Mirante Pages from any application."), box));
        form->addRow(QString(), hotkeyError);
        form->addRow(closeToTray);
        form->addRow(startAtSignIn);
        return box;
    }

    QGroupBox *buildExtension()
    {
        auto *box = new QGroupBox(SettingsDialog::tr("Browser extension"), q);
        box->setObjectName(QStringLiteral("extensionSection"));

        hostState = stateLabel(QStringLiteral("hostState"), box);
        registerButton = new QPushButton(SettingsDialog::tr("Register"), box);
        registerButton->setObjectName(QStringLiteral("registerHost"));
        registerButton->setAutoDefault(false);
        unregisterButton = new QPushButton(SettingsDialog::tr("Unregister"), box);
        unregisterButton->setObjectName(QStringLiteral("unregisterHost"));
        unregisterButton->setAutoDefault(false);
        QObject::connect(registerButton, &QPushButton::clicked, q, &SettingsDialog::registerHost);
        QObject::connect(unregisterButton, &QPushButton::clicked, q, &SettingsDialog::unregisterHost);
        hostError = stateLabel(QStringLiteral("hostError"), box);
        hostError->hide();

        extensionState = stateLabel(QStringLiteral("extensionState"), box);
        reloadExtension = help(SettingsDialog::tr("Reload the extension at chrome://extensions"), box);
        reloadExtension->setObjectName(QStringLiteral("reloadExtension"));
        otherServer = help(SettingsDialog::tr("Another Mirante Pages on this computer serves the extension. Register "
                                              "and Unregister in its Settings."),
                           box);
        otherServer->setObjectName(QStringLiteral("otherServer"));

        installButton = new QPushButton(SettingsDialog::tr("Install the Extension…"), box);
        installButton->setObjectName(QStringLiteral("installExtension"));
        installButton->setAutoDefault(false);
        QObject::connect(installButton, &QPushButton::clicked, q, [this] { showInstallExtension(); });
        auto *installRow = new QHBoxLayout;
        installRow->addWidget(installButton);
        installRow->addStretch(1);

        auto *buttons = new QHBoxLayout;
        buttons->addWidget(registerButton);
        buttons->addWidget(unregisterButton);
        buttons->addStretch(1);

        auto *form = new QFormLayout(box);
        form->addRow(SettingsDialog::tr("Host:"), hostState);
        form->addRow(QString(), help(SettingsDialog::tr("Chrome starts the helper program mirantepages-host to "
                                                        "reach Mirante Pages. Registering tells Chrome where it is."),
                                     box));
        form->addRow(QString(), buttons);
        form->addRow(QString(), hostError);
        form->addRow(SettingsDialog::tr("Extension:"), extensionState);
        form->addRow(QString(), reloadExtension);
        form->addRow(QString(), otherServer);
        form->addRow(QString(), installRow);

        QObject::connect(server, &ExtensionServer::extensionConnectedChanged, q, [this] { updateExtension(); });
        QObject::connect(server, &ExtensionServer::extensionVersionChanged, q, [this] { updateExtension(); });
        updateHost();
        updateExtension();
        return box;
    }

    // The experimental plugins. The box acts at once, as Register does, and
    // Cancel does not undo it: Plugins… in the same section needs plugins
    // on, and Settings is modal.
    QGroupBox *buildPlugins()
    {
        auto *box = new QGroupBox(q);
        box->setObjectName(QStringLiteral("pluginsSection"));

        auto *title = new QLabel(SettingsDialog::tr("Plugins"), box);
        title->setObjectName(QStringLiteral("pluginsTitle"));
        QFont bold = title->font();
        bold.setBold(true);
        title->setFont(bold);
        auto *experimental = new QLabel(SettingsDialog::tr("Experimental"), box);
        experimental->setObjectName(QStringLiteral("pluginsExperimental"));
        experimental->setForegroundRole(QPalette::PlaceholderText);
        auto *titleRow = new QHBoxLayout;
        titleRow->addWidget(title);
        titleRow->addWidget(experimental);
        titleRow->addStretch(1);

        pluginsEnabled = new QCheckBox(SettingsDialog::tr("Turn on plugins"), box);
        pluginsEnabled->setObjectName(QStringLiteral("pluginsEnabled"));
        pluginsEnabled->setChecked(settings->pluginsEnabled());

        auto *note = help(SettingsDialog::tr("Plugins are experimental. They may change, or be removed, in a later "
                                             "version."),
                          box);
        note->setObjectName(QStringLiteral("pluginsNote"));

        pluginsButton = new QPushButton(SettingsDialog::tr("Plugins…"), box);
        pluginsButton->setObjectName(QStringLiteral("showPlugins"));
        pluginsButton->setAutoDefault(false);
        pluginsButton->setEnabled(pluginsEnabled->isChecked());
        auto *buttonRow = new QHBoxLayout;
        buttonRow->addWidget(pluginsButton);
        buttonRow->addStretch(1);

        QObject::connect(pluginsEnabled, &QCheckBox::toggled, q, [this](bool on) {
            settings->setPluginsEnabled(on);
            plugins->setEnabled(on);
            pluginsButton->setEnabled(on);
        });
        QObject::connect(pluginsButton, &QPushButton::clicked, q, &SettingsDialog::showPlugins);

        auto *layout = new QVBoxLayout(box);
        layout->addLayout(titleRow);
        layout->addWidget(pluginsEnabled);
        layout->addWidget(note);
        layout->addLayout(buttonRow);
        return box;
    }

    void updateHost()
    {
        using State = platform::HostRegistration::State;
        const State state = registration->state();
        switch (state) {
        case State::NoHost:
            hostState->setText(SettingsDialog::tr("The helper program mirantepages-host is missing"));
            break;
        case State::NotRegistered:
            hostState->setText(SettingsDialog::tr("Not registered"));
            break;
        case State::Registered:
            hostState->setText(SettingsDialog::tr("Registered"));
            break;
        case State::OtherPath:
            hostState->setText(SettingsDialog::tr("Registered for another copy of Mirante Pages at %1")
                                   .arg(QDir::toNativeSeparators(registration->registeredPath())));
            break;
        }
        registerButton->setEnabled(serves() && (state == State::NotRegistered || state == State::OtherPath));
        unregisterButton->setEnabled(serves() && (state == State::Registered || state == State::OtherPath));
        fitSize();
    }

    void updateExtension()
    {
        const bool connected = server->extensionConnected();
        const QString version = server->extensionVersion();
        extensionState->setText(connected ? SettingsDialog::tr("Connected (version %1)").arg(version)
                                          : SettingsDialog::tr("Not connected"));
        reloadExtension->setVisible(connected && version != QStringLiteral(MP_VERSION));
        otherServer->setVisible(!server->isListening());
        fitSize();
    }

    // Install the Extension…: the steps, over Settings, for the extension
    // folder of this app.
    void showInstallExtension()
    {
        const QString appDir = QCoreApplication::applicationDirPath();
        InstallExtensionDialog dialog(platform::extensionFolder(appDir), platform::runsFromTemporaryPlace(appDir), q);
        dialog.exec();
    }

    void showError(const QString &error)
    {
        hostError->setText(error);
        hostError->setVisible(!error.isEmpty());
        fitSize();
    }
};

SettingsDialog::SettingsDialog(DeviceSettings &settings, QWidget *parent, platform::HostRegistration *registration,
                               ExtensionServer *server, PluginLibrary *plugins)
    : QDialog(parent), d(std::make_unique<Private>())
{
    d->q = this;
    d->settings = &settings;
    d->registration = registration;
    d->server = server;
    d->plugins = plugins;
    setWindowTitle(tr("Settings"));

    d->loadAtOnce = new QSpinBox(this);
    d->loadAtOnce->setObjectName(QStringLiteral("loadAtOnce"));
    d->loadAtOnce->setRange(1, 10);
    d->loadAtOnce->setValue(settings.loadAtOnce());

    d->hiddenPageLimit = new QSpinBox(this);
    d->hiddenPageLimit->setObjectName(QStringLiteral("hiddenPageLimit"));
    d->hiddenPageLimit->setRange(0, 100);
    d->hiddenPageLimit->setValue(settings.hiddenPageLimit());

    d->unloadHiddenAfter = new QSpinBox(this);
    d->unloadHiddenAfter->setObjectName(QStringLiteral("unloadHiddenAfter"));
    d->unloadHiddenAfter->setRange(0, 240);
    d->unloadHiddenAfter->setSuffix(tr(" min"));
    d->unloadHiddenAfter->setSpecialValueText(tr("Never"));
    d->unloadHiddenAfter->setValue(settings.unloadHiddenAfter());

    d->pageIcons = new QCheckBox(tr("Show the pages' own icons"), this);
    d->pageIcons->setObjectName(QStringLiteral("pageIcons"));
    d->pageIcons->setChecked(settings.pageIcons());

    d->checkForUpdates = new QCheckBox(tr("Check for a newer version once a day"), this);
    d->checkForUpdates->setObjectName(QStringLiteral("checkForUpdates"));
    d->checkForUpdates->setChecked(settings.checkForUpdates());

    auto *form = new QFormLayout;
    form->addRow(tr("Pages that load at once:"), d->loadAtOnce);
    form->addRow(QString(), help(tr("When a tab group opens, its current page loads first. The other pages then "
                                    "load this many at a time, in tab order."),
                                 this));
    form->addRow(tr("Hidden pages kept loaded:"), d->hiddenPageLimit);
    form->addRow(QString(), help(tr("Pages not on screen stay loaded up to this number. Above it, the page hidden "
                                    "longest is unloaded, and loads again when it is shown."),
                                 this));
    form->addRow(tr("Unload pages when hidden after:"), d->unloadHiddenAfter);
    form->addRow(QString(), help(tr("When the window stays hidden in the tray, minimised or with the app this "
                                    "long, every page is unloaded, those of focus tab groups too, to free "
                                    "memory. They load again when the window shows."),
                                 this));
    form->addRow(tr("Icons:"), d->pageIcons);
    form->addRow(QString(), help(tr("Off, pages show the app's icon for their kind, unless they have an icon of "
                                    "their own or of their host."),
                                 this));
    form->addRow(tr("Updates:"), d->checkForUpdates);
    form->addRow(QString(), help(tr("Mirante Pages asks GitHub whether a newer version is out, and says so above "
                                    "the tabs. It downloads nothing. Help > Check for Updates… asks at once."),
                                 this));

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    // The wrapped help lines need more height in a narrower dialog, which a
    // layout's minimum size does not count. So the dialog sets its own
    // minimum height from its width, when it is resized and when a text
    // changes (Private::fitSize()).
    layout->setSizeConstraint(QLayout::SetNoConstraint);
    layout->addLayout(form);
    layout->addWidget(d->buildWindow());
    if (d->hasExtension())
        layout->addWidget(d->buildExtension());
    if (d->plugins)
        layout->addWidget(d->buildPlugins());
    layout->addStretch(1);
    layout->addWidget(buttons);

    setMinimumWidth(qMax(kMinimumWidth, layout->minimumSize().width()));
    resize(kDefaultWidth, layout->totalHeightForWidth(kDefaultWidth));
}

void SettingsDialog::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    d->fitSize();
}

SettingsDialog::~SettingsDialog() = default;

int SettingsDialog::loadAtOnce() const { return d->loadAtOnce->value(); }

int SettingsDialog::hiddenPageLimit() const { return d->hiddenPageLimit->value(); }

int SettingsDialog::unloadHiddenAfter() const { return d->unloadHiddenAfter->value(); }

void SettingsDialog::setUnloadHiddenAfter(int minutes) { d->unloadHiddenAfter->setValue(minutes); }

bool SettingsDialog::pageIcons() const { return d->pageIcons->isChecked(); }

void SettingsDialog::setPageIcons(bool on) { d->pageIcons->setChecked(on); }

bool SettingsDialog::checkForUpdates() const { return d->checkForUpdates->isChecked(); }

void SettingsDialog::setCheckForUpdates(bool on) { d->checkForUpdates->setChecked(on); }

void SettingsDialog::setLoadAtOnce(int pages) { d->loadAtOnce->setValue(pages); }

void SettingsDialog::setHiddenPageLimit(int pages) { d->hiddenPageLimit->setValue(pages); }

Qt::ColorScheme SettingsDialog::appearance() const
{
    return Qt::ColorScheme(d->appearance->currentData().toInt());
}

void SettingsDialog::setAppearance(Qt::ColorScheme scheme)
{
    d->appearance->setCurrentIndex(qMax(0, d->appearance->findData(int(scheme))));
}

QKeySequence SettingsDialog::globalHotkey() const { return d->hotkey->keySequence(); }

void SettingsDialog::setGlobalHotkey(const QKeySequence &sequence) { d->hotkey->setKeySequence(sequence); }

bool SettingsDialog::closeToTray() const { return d->closeToTray->isChecked(); }

void SettingsDialog::setCloseToTray(bool on) { d->closeToTray->setChecked(on); }

void SettingsDialog::setHotkeyError(const QString &error)
{
    d->hotkeyError->setText(error);
    d->hotkeyError->setVisible(!error.isEmpty());
    d->fitSize();
}

void SettingsDialog::setTrayAvailable(bool available)
{
    d->closeToTray->setChecked(available && d->settings->closeToTray());
    d->closeToTray->setEnabled(available);
}

void SettingsDialog::setStartAtSignIn(bool on)
{
    d->offersStartAtSignIn = true;
    d->startAtSignIn->setChecked(on);
    d->startAtSignIn->show();
    d->fitSize();
}

bool SettingsDialog::startAtSignIn() const { return d->startAtSignIn->isChecked(); }

bool SettingsDialog::offersStartAtSignIn() const { return d->offersStartAtSignIn; }

void SettingsDialog::accept()
{
    d->settings->setLoadAtOnce(loadAtOnce());
    d->settings->setHiddenPageLimit(hiddenPageLimit());
    d->settings->setUnloadHiddenAfter(unloadHiddenAfter());
    d->settings->setPageIcons(pageIcons());
    d->settings->setCheckForUpdates(checkForUpdates());
    d->settings->setAppearance(appearance());
    d->settings->setGlobalHotkey(globalHotkey().toString(QKeySequence::PortableText));
    // Without a tray the box is off and disabled; the stored choice stays.
    if (d->closeToTray->isEnabled())
        d->settings->setCloseToTray(closeToTray());
    QDialog::accept();
}

void SettingsDialog::setPluginActions(EntityActions *actions) { d->pluginActions = actions; }

void SettingsDialog::setOpenUntrustedUrl(std::function<void(const QUrl &)> open)
{
    d->openUntrustedUrl = std::move(open);
}

void SettingsDialog::setPluginsExec(std::function<void(QDialog &)> exec) { d->pluginsExec = std::move(exec); }

bool SettingsDialog::pluginsEnabled() const { return d->pluginsEnabled && d->pluginsEnabled->isChecked(); }

void SettingsDialog::setPluginsEnabled(bool on)
{
    if (d->pluginsEnabled)
        d->pluginsEnabled->setChecked(on);
}

void SettingsDialog::showPlugins()
{
    if (!d->plugins || !d->pluginsEnabled->isChecked() || !d->plugins->isEnabled())
        return;
    PluginsDialog dialog(*d->plugins, d->pluginActions, d->openUntrustedUrl, this);
    d->pluginsExec(dialog);
}

QString SettingsDialog::hostStateText() const { return d->hostState ? d->hostState->text() : QString(); }

QString SettingsDialog::extensionStateText() const
{
    return d->extensionState ? d->extensionState->text() : QString();
}

void SettingsDialog::registerHost()
{
    if (!d->serves())
        return;
    QString error;
    if (d->registration->registerHost(&error)) {
        d->settings->setHostRegistrationOff(false);
        error.clear();
    }
    d->showError(error);
    d->updateHost();
}

void SettingsDialog::unregisterHost()
{
    if (!d->serves())
        return;
    QString error;
    if (d->registration->unregisterHost(&error)) {
        d->settings->setHostRegistrationOff(true);
        error.clear();
    }
    d->showError(error);
    d->updateHost();
}

} // namespace mirantepages
