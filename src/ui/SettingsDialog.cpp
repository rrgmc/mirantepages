#include "ui/SettingsDialog.h"

#include "Version.h"
#include "bridge/ExtensionServer.h"
#include "core/DeviceSettings.h"
#include "platform/base/AppFolders.h"
#include "platform/Shortcuts.h"
#include "platform/base/HostRegistration.h"
#include "plugins/PluginLibrary.h"
#include "ui/ColourChooser.h"
#include "ui/FrameColour.h"
#include "ui/InstallExtensionDialog.h"
#include "web/ProfileManager.h"

#include <QCoreApplication>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QResizeEvent>
#include <QShowEvent>
#include <QSpinBox>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

// A short line under a field that tells what to do in its present state.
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

// The form of a tab's page, at the page's top.
QFormLayout *formOn(QWidget *page)
{
    auto *layout = new QVBoxLayout(page);
    auto *form = new QFormLayout;
    layout->addLayout(form);
    layout->addStretch(1);
    return form;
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
    QTabWidget *tabs = nullptr;
    QSpinBox *loadAtOnce = nullptr;
    QSpinBox *hiddenPageLimit = nullptr;
    QSpinBox *unloadHiddenAfter = nullptr;
    QCheckBox *pageIcons = nullptr;
    QComboBox *markdownFontSize = nullptr;
    QCheckBox *checkForUpdates = nullptr;
    QCheckBox *askWhereToSave = nullptr;
    // The chosen download folder; empty for the system's.
    QString downloadFolder;
    QLineEdit *downloadFolderField = nullptr;
    QPushButton *defaultFolder = nullptr;
    std::function<QString(const QString &)> chooseFolder;

    // The field shows the folder downloads go to, the system's when none
    // is chosen.
    void showDownloadFolder()
    {
        const QString shown = downloadFolder.isEmpty() ? systemDownloadFolder() : downloadFolder;
        downloadFolderField->setText(QDir::toNativeSeparators(shown));
        downloadFolderField->setToolTip(QDir::toNativeSeparators(shown));
        defaultFolder->setEnabled(!downloadFolder.isEmpty());
    }

    // The Appearance and General tabs.
    QComboBox *appearance = nullptr;
    ColourChooser *windowColour = nullptr;
    QCheckBox *windowColourOnTree = nullptr;
    QKeySequenceEdit *hotkey = nullptr;
    QLabel *hotkeyError = nullptr;
    QCheckBox *closeToTray = nullptr;
    QCheckBox *startAtSignIn = nullptr;
    bool offersStartAtSignIn = false;
    QCheckBox *dockClickHides = nullptr;
    bool offersDockClickHides = false;

    // The Extension tab; all null without it.
    QLabel *hostState = nullptr;
    QPushButton *registerButton = nullptr;
    QPushButton *unregisterButton = nullptr;
    QLabel *hostError = nullptr;
    QLabel *extensionState = nullptr;
    QLabel *reloadExtension = nullptr;
    QLabel *otherServer = nullptr;
    QPushButton *installButton = nullptr;

    // The Plugins tab; all null without the library.
    QWidget *pluginsPage = nullptr;
    PluginLibrary *plugins = nullptr;
    QCheckBox *pluginsEnabled = nullptr;
    QCheckBox *developerMode = nullptr;

    bool hasExtension() const { return registration && server; }
    // Only the instance that serves the extension changes the registration,
    // so another copy cannot point Chrome to a helper that reaches nothing.
    bool serves() const { return hasExtension() && server->isListening(); }

    // Sets the minimum size to what the layout needs: the width of its
    // widest word, and the height of the tallest tab at the dialog's width. A
    // smaller dialog grows; a larger one keeps its size. A path can be one
    // long word, as a Windows path is, whose backslashes allow no line break.
    // Returns the height needed at the given width.
    int fitSize(int dialogWidth)
    {
        QLayout *layout = q->layout();
        if (!layout)
            return 0;
        const int layoutWidth = layout->totalMinimumSize().width();
        const int width = qMax(kMinimumWidth, layoutWidth);
        if (q->minimumWidth() != width)
            q->setMinimumWidth(width);
        // A tab widget does not count the height that wrapped text needs on a
        // page that is not shown, so each page is given its height here.
        int widest = 0;
        for (int i = 0; i < tabs->count(); ++i)
            widest = qMax(widest, tabs->widget(i)->minimumSizeHint().width());
        const int pageWidth = qMax(dialogWidth, width) - (layoutWidth - widest);
        for (int i = 0; i < tabs->count(); ++i) {
            QWidget *page = tabs->widget(i);
            QLayout *form = page->layout();
            page->setMinimumHeight(form->hasHeightForWidth() ? form->totalHeightForWidth(pageWidth)
                                                             : form->totalSizeHint().height());
        }
        tabs->updateGeometry();
        const int needed = layout->totalMinimumSize().height();
        if (q->minimumHeight() != needed)
            q->setMinimumHeight(needed);
        return needed;
    }

    void fitSize() { fitSize(q->width()); }

    // A page of the tabs. Its object name is for tests.
    QWidget *addPage(const QString &objectName, const QString &title)
    {
        auto *page = new QWidget;
        page->setObjectName(objectName);
        tabs->addTab(page, title);
        return page;
    }

    // The app itself: its hotkey, the tray, starting and updates. Adapted from
    // mirante-core src/ui/SettingsDialog.cpp, its Window section.
    void buildGeneral()
    {
        QWidget *box = addPage(QStringLiteral("generalPage"), SettingsDialog::tr("General"));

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
        hotkey->setToolTip(SettingsDialog::tr("Shows or hides Mirante Pages from any application."));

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

        dockClickHides = new QCheckBox(
            SettingsDialog::tr("Clicking the Dock icon hides Mirante Pages when it is in front"), box);
        dockClickHides->setObjectName(QStringLiteral("dockClickHides"));
        dockClickHides->setToolTip(SettingsDialog::tr("Another click on the Dock icon shows it again."));
        dockClickHides->setChecked(settings->dockClickHides());
        dockClickHides->hide();

        checkForUpdates = new QCheckBox(SettingsDialog::tr("Check for a newer version once a day"), box);
        checkForUpdates->setObjectName(QStringLiteral("checkForUpdates"));
        checkForUpdates->setChecked(settings->checkForUpdates());
        checkForUpdates->setToolTip(SettingsDialog::tr("Mirante Pages asks GitHub whether a newer version is out, "
                                                       "and says so above the tabs. It downloads nothing. Help > "
                                                       "Check for Updates… asks at once."));

        QFormLayout *form = formOn(box);
        form->addRow(SettingsDialog::tr("Global hotkey:"), hotkeyRow);
        form->addRow(QString(), hotkeyError);
        form->addRow(closeToTray);
        form->addRow(dockClickHides);
        form->addRow(startAtSignIn);
        form->addRow(checkForUpdates);
    }

    // How the app looks. The appearance is adapted from mirante-core
    // src/ui/SettingsDialog.cpp, its Window section.
    void buildAppearance()
    {
        QWidget *box = addPage(QStringLiteral("appearancePage"), SettingsDialog::tr("Appearance"));

        appearance = new QComboBox(box);
        appearance->setObjectName(QStringLiteral("appearance"));
        appearance->addItem(SettingsDialog::tr("Same as the system"), int(Qt::ColorScheme::Unknown));
        appearance->addItem(SettingsDialog::tr("Light"), int(Qt::ColorScheme::Light));
        appearance->addItem(SettingsDialog::tr("Dark"), int(Qt::ColorScheme::Dark));
        appearance->setCurrentIndex(qMax(0, appearance->findData(int(settings->appearance()))));

        windowColour = new ColourChooser(true, SettingsDialog::tr("Window color"), framecolour::presets(), box);
        windowColour->setObjectName(QStringLiteral("windowColour"));
        windowColour->setColour(settings->windowColour());
        windowColour->setToolTip(SettingsDialog::tr("Colors the window's title bar, toolbar and sidebar, to tell "
                                                    "Mirante Pages from other windows. None keeps the system's "
                                                    "color."));

        windowColourOnTree = new QCheckBox(SettingsDialog::tr("Color the sidebar's tree too"), box);
        windowColourOnTree->setObjectName(QStringLiteral("windowColourOnTree"));
        windowColourOnTree->setToolTip(SettingsDialog::tr("Off, the tree of groups, projects and tasks keeps the "
                                                          "system's colors."));
        windowColourOnTree->setChecked(settings->windowColourOnTree());
        windowColourOnTree->setEnabled(!windowColour->colour().isEmpty());
        QObject::connect(windowColour, &ColourChooser::colourChosen, windowColourOnTree,
                         [this](const QString &colour) { windowColourOnTree->setEnabled(!colour.isEmpty()); });

        pageIcons = new QCheckBox(SettingsDialog::tr("Show the pages' own icons"), box);
        pageIcons->setObjectName(QStringLiteral("pageIcons"));
        pageIcons->setChecked(settings->pageIcons());

        // A list and not a number field, whose first step up from Default would
        // be its smallest size.
        markdownFontSize = new QComboBox(box);
        markdownFontSize->setObjectName(QStringLiteral("markdownFontSize"));
        markdownFontSize->addItem(SettingsDialog::tr("Default"), 0);
        for (const int points : {9, 10, 11, 12, 13, 14, 15, 16, 18, 20, 22, 24, 28, 32})
            markdownFontSize->addItem(SettingsDialog::tr("%1 pt").arg(points), points);
        q->setMarkdownFontSize(settings->markdownFontSize());
        pageIcons->setToolTip(SettingsDialog::tr("Off, pages show the app's icon for their kind, unless they have "
                                                 "an icon of their own or of their host."));
        markdownFontSize->setToolTip(SettingsDialog::tr("The size of the text of Markdown notes, in Edit and in "
                                                        "Preview. Headings in Preview grow with it."));

        QFormLayout *form = formOn(box);
        form->addRow(SettingsDialog::tr("Appearance:"), appearance);
        form->addRow(SettingsDialog::tr("Window color:"), windowColour);
        form->addRow(QString(), windowColourOnTree);
        form->addRow(SettingsDialog::tr("Icons:"), pageIcons);
        form->addRow(SettingsDialog::tr("Markdown text size:"), markdownFontSize);
    }

    // How many pages load and stay loaded.
    void buildPages()
    {
        QWidget *box = addPage(QStringLiteral("pagesPage"), SettingsDialog::tr("Pages"));

        loadAtOnce = new QSpinBox(box);
        loadAtOnce->setObjectName(QStringLiteral("loadAtOnce"));
        loadAtOnce->setRange(1, 10);
        loadAtOnce->setValue(settings->loadAtOnce());

        hiddenPageLimit = new QSpinBox(box);
        hiddenPageLimit->setObjectName(QStringLiteral("hiddenPageLimit"));
        hiddenPageLimit->setRange(0, 100);
        hiddenPageLimit->setValue(settings->hiddenPageLimit());

        unloadHiddenAfter = new QSpinBox(box);
        unloadHiddenAfter->setObjectName(QStringLiteral("unloadHiddenAfter"));
        unloadHiddenAfter->setRange(0, 240);
        unloadHiddenAfter->setSuffix(SettingsDialog::tr(" min"));
        unloadHiddenAfter->setSpecialValueText(SettingsDialog::tr("Never"));
        unloadHiddenAfter->setValue(settings->unloadHiddenAfter());
        loadAtOnce->setToolTip(SettingsDialog::tr("When a tab group opens, its current page loads first. The other "
                                                  "pages then load this many at a time, in tab order."));
        hiddenPageLimit->setToolTip(SettingsDialog::tr("Pages not on screen stay loaded up to this number. Above "
                                                       "it, the page hidden longest is unloaded, and loads again "
                                                       "when it is shown."));
        unloadHiddenAfter->setToolTip(SettingsDialog::tr("When the window stays hidden in the tray, minimized or "
                                                         "with the app this long, every page is unloaded, those of "
                                                         "focus tab groups too, to free memory. They load again "
                                                         "when the window shows."));

        QFormLayout *form = formOn(box);
        form->addRow(SettingsDialog::tr("Pages that load at once:"), loadAtOnce);
        form->addRow(SettingsDialog::tr("Hidden pages kept loaded:"), hiddenPageLimit);
        form->addRow(SettingsDialog::tr("Unload pages when hidden after:"), unloadHiddenAfter);
    }

    // Where downloads go, and whether each asks.
    void buildDownloads()
    {
        QWidget *box = addPage(QStringLiteral("downloadsPage"), SettingsDialog::tr("Downloads"));

        // The download folder, as Chrome's Location: the path, Change… and Use
        // Default.
        downloadFolder = settings->downloadFolder();
        downloadFolderField = new QLineEdit(box);
        downloadFolderField->setObjectName(QStringLiteral("downloadFolder"));
        downloadFolderField->setReadOnly(true);
        auto *changeFolder = new QPushButton(SettingsDialog::tr("Change…"), box);
        changeFolder->setObjectName(QStringLiteral("changeDownloadFolder"));
        defaultFolder = new QPushButton(SettingsDialog::tr("Use Default"), box);
        defaultFolder->setObjectName(QStringLiteral("defaultDownloadFolder"));
        defaultFolder->setToolTip(SettingsDialog::tr("Save downloads in the system's download folder."));
        chooseFolder = [this](const QString &start) {
            return QFileDialog::getExistingDirectory(q, SettingsDialog::tr("Download Folder"), start);
        };
        QObject::connect(changeFolder, &QPushButton::clicked, q, [this] {
            const QString start = downloadFolder.isEmpty() ? systemDownloadFolder() : downloadFolder;
            const QString chosen = chooseFolder ? chooseFolder(start) : QString();
            if (!chosen.isEmpty())
                q->setDownloadFolder(chosen);
        });
        QObject::connect(defaultFolder, &QPushButton::clicked, q, [this] { q->setDownloadFolder(QString()); });
        showDownloadFolder();
        auto *folderRow = new QHBoxLayout;
        folderRow->addWidget(downloadFolderField, 1);
        folderRow->addWidget(changeFolder);
        folderRow->addWidget(defaultFolder);

        askWhereToSave = new QCheckBox(SettingsDialog::tr("Ask where to save each file"), box);
        askWhereToSave->setObjectName(QStringLiteral("askWhereToSave"));
        askWhereToSave->setChecked(settings->askWhereToSave());
        askWhereToSave->setToolTip(SettingsDialog::tr("Off, downloads go straight to the download folder, as in "
                                                      "Chrome. View > Downloads lists them."));
        downloadFolderField->setToolTip(SettingsDialog::tr("Downloads are saved here. A folder that cannot be "
                                                           "used, such as one on a disk that is not there, gives "
                                                           "way to the system's download folder."));

        QFormLayout *form = formOn(box);
        form->addRow(SettingsDialog::tr("Download folder:"), folderRow);
        form->addRow(QString(), askWhereToSave);
    }

    void buildExtension()
    {
        QWidget *box = addPage(QStringLiteral("extensionPage"), SettingsDialog::tr("Extension"));

        hostState = stateLabel(QStringLiteral("hostState"), box);
        hostState->setToolTip(SettingsDialog::tr("Chrome starts the helper program mirantepages-host to reach "
                                                 "Mirante Pages. Registering tells Chrome where it is."));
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
        reloadExtension = help(
            SettingsDialog::tr("The extension has another version than the app. It updates itself when it is not in "
                               "use. If this message stays, reload the extension at chrome://extensions."),
            box);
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

        QFormLayout *form = formOn(box);
        form->addRow(SettingsDialog::tr("Host:"), hostState);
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
    }

    // The plugins. The box takes effect on OK, as the other
    // options do; File > Plugins… opens the Plugins dialog.
    void buildPlugins()
    {
        QWidget *box = addPage(QStringLiteral("pluginsPage"), SettingsDialog::tr("Plugins"));
        pluginsPage = box;

        pluginsEnabled = new QCheckBox(SettingsDialog::tr("Turn on plugins"), box);
        pluginsEnabled->setObjectName(QStringLiteral("pluginsEnabled"));
        pluginsEnabled->setChecked(settings->pluginsEnabled());
        // An explanation, so a tooltip, as the other options have.
        pluginsEnabled->setToolTip(
            SettingsDialog::tr("Plugins are web pages in zip files, installed on each computer. Install only plugins "
                               "you trust."));

        developerMode = new QCheckBox(SettingsDialog::tr("Plugin developer mode"), box);
        developerMode->setObjectName(QStringLiteral("pluginDeveloperMode"));
        developerMode->setChecked(plugins->isDeveloperMode());
        developerMode->setEnabled(pluginsEnabled->isChecked());
        developerMode->setToolTip(
            SettingsDialog::tr("For writing plugins: runs plugins from debugging folders, and offers Pack and "
                               "Inspect. Leave it off to use plugins."));
        QObject::connect(pluginsEnabled, &QCheckBox::toggled, developerMode, &QWidget::setEnabled);

        auto *layout = new QVBoxLayout(box);
        layout->addWidget(pluginsEnabled);
        layout->addWidget(developerMode);
        layout->addStretch(1);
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

    // The explanations are tooltips, so the tabs stay short.
    d->tabs = new QTabWidget(this);
    d->tabs->setObjectName(QStringLiteral("tabs"));
    d->buildGeneral();
    d->buildAppearance();
    d->buildPages();
    d->buildDownloads();
    if (d->hasExtension())
        d->buildExtension();
    if (d->plugins)
        d->buildPlugins();

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    // The wrapped state and help lines need more height in a narrower dialog,
    // which a layout's minimum size does not count. So the dialog sets its
    // own minimum height from its width, when it is resized and when a text
    // changes (Private::fitSize()).
    layout->setSizeConstraint(QLayout::SetNoConstraint);
    layout->addWidget(d->tabs);
    layout->addWidget(buttons);
    // Not in the hotkey's field, the first one, which would take the next
    // key pressed as the new hotkey.
    d->tabs->tabBar()->setFocus();

    const int height = d->fitSize(kDefaultWidth);
    resize(kDefaultWidth, height);
}

void SettingsDialog::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    d->fitSize();
}

// Some fields are taller once the style has polished them, which happens as
// the dialog shows.
void SettingsDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    d->fitSize();
}

SettingsDialog::~SettingsDialog() = default;

int SettingsDialog::loadAtOnce() const { return d->loadAtOnce->value(); }

int SettingsDialog::hiddenPageLimit() const { return d->hiddenPageLimit->value(); }

int SettingsDialog::unloadHiddenAfter() const { return d->unloadHiddenAfter->value(); }

void SettingsDialog::setUnloadHiddenAfter(int minutes) { d->unloadHiddenAfter->setValue(minutes); }

bool SettingsDialog::pageIcons() const { return d->pageIcons->isChecked(); }

void SettingsDialog::setPageIcons(bool on) { d->pageIcons->setChecked(on); }

int SettingsDialog::markdownFontSize() const { return d->markdownFontSize->currentData().toInt(); }

void SettingsDialog::setMarkdownFontSize(int points)
{
    // A size written by hand in the settings file may not be in the list.
    if (d->markdownFontSize->findData(points) < 0)
        d->markdownFontSize->addItem(tr("%1 pt").arg(points), points);
    d->markdownFontSize->setCurrentIndex(d->markdownFontSize->findData(points));
}

QString SettingsDialog::downloadFolder() const { return d->downloadFolder; }

void SettingsDialog::setDownloadFolder(const QString &folder)
{
    // The system's folder, chosen by hand, is the default.
    const bool isDefault = folder.isEmpty()
        || QDir(folder).absolutePath() == QDir(systemDownloadFolder()).absolutePath();
    d->downloadFolder = isDefault ? QString() : QDir(folder).absolutePath();
    d->showDownloadFolder();
}

void SettingsDialog::setFolderChooser(std::function<QString(const QString &)> choose)
{
    d->chooseFolder = std::move(choose);
}

bool SettingsDialog::askWhereToSave() const { return d->askWhereToSave->isChecked(); }

void SettingsDialog::setAskWhereToSave(bool on) { d->askWhereToSave->setChecked(on); }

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

QString SettingsDialog::windowColour() const { return d->windowColour->colour(); }

void SettingsDialog::setWindowColour(const QString &colour) 
{
    d->windowColour->setColour(colour);
    d->windowColourOnTree->setEnabled(!windowColour().isEmpty());
}

bool SettingsDialog::windowColourOnTree() const { return d->windowColourOnTree->isChecked(); }

void SettingsDialog::setWindowColourOnTree(bool on) { d->windowColourOnTree->setChecked(on); }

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

void SettingsDialog::offerDockClickHides()
{
    d->offersDockClickHides = true;
    d->dockClickHides->show();
    d->fitSize();
}

bool SettingsDialog::dockClickHides() const { return d->dockClickHides->isChecked(); }

void SettingsDialog::setDockClickHides(bool on) { d->dockClickHides->setChecked(on); }

bool SettingsDialog::offersDockClickHides() const { return d->offersDockClickHides; }

void SettingsDialog::accept()
{
    d->settings->setLoadAtOnce(loadAtOnce());
    d->settings->setHiddenPageLimit(hiddenPageLimit());
    d->settings->setUnloadHiddenAfter(unloadHiddenAfter());
    d->settings->setPageIcons(pageIcons());
    d->settings->setMarkdownFontSize(markdownFontSize());
    d->settings->setCheckForUpdates(checkForUpdates());
    d->settings->setAskWhereToSave(askWhereToSave());
    d->settings->setDownloadFolder(downloadFolder());
    d->settings->setAppearance(appearance());
    d->settings->setWindowColour(windowColour());
    d->settings->setWindowColourOnTree(windowColourOnTree());
    d->settings->setGlobalHotkey(globalHotkey().toString(QKeySequence::PortableText));
    // Without a tray the box is off and disabled; the stored choice stays.
    if (d->closeToTray->isEnabled())
        d->settings->setCloseToTray(closeToTray());
    // Not offered, the box is hidden; the stored choice stays.
    if (d->offersDockClickHides)
        d->settings->setDockClickHides(dockClickHides());
    // Plugins turn on or off without a restart. An unchanged box reads
    // nothing again.
    if (d->plugins) {
        d->settings->setPluginsEnabled(pluginsEnabled());
        // Before turning plugins on, so the first read knows the mode.
        d->plugins->setDeveloperMode(pluginDeveloperMode());
        if (d->plugins->isEnabled() != pluginsEnabled())
            d->plugins->setEnabled(pluginsEnabled());
    }
    QDialog::accept();
}

void SettingsDialog::showPluginsTab()
{
    if (d->pluginsPage)
        d->tabs->setCurrentWidget(d->pluginsPage);
}

bool SettingsDialog::pluginsEnabled() const { return d->pluginsEnabled && d->pluginsEnabled->isChecked(); }

void SettingsDialog::setPluginsEnabled(bool on)
{
    if (d->pluginsEnabled)
        d->pluginsEnabled->setChecked(on);
}

bool SettingsDialog::pluginDeveloperMode() const { return d->developerMode && d->developerMode->isChecked(); }

void SettingsDialog::setPluginDeveloperMode(bool on)
{
    if (d->developerMode)
        d->developerMode->setChecked(on);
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
