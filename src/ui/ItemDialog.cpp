#include "ui/ItemDialog.h"

#include "kinds/KindRegistry.h"
#include "ui/DialogHeight.h"
#include "ui/ImageIcons.h"
#include "ui/ItemIcons.h"
#include "ui/ItemShortcuts.h"
#include "ui/LogoPicker.h"
#include "ui/ProfileChooser.h"
#include "web/ChromeVersion.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabWidget>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

// Whether items of the kind have an address the user types. ItemKind has no
// member that says so, so this asks whether the kind accepts a web address,
// or the item already has one.
bool kindHasAddress(const ItemKind *kind, const QJsonObject &config)
{
    if (!kind)
        return false;
    return !kind->address(config).isEmpty() || kind->acceptsUrl(QUrl(QStringLiteral("https://example.com/")))
        || kind->acceptsUrl(QUrl(QStringLiteral("http://example.com/")));
}

// Return and Enter accept the dialog, and Escape rejects it, before the
// field it watches records them.
class DialogKeys : public QObject {
public:
    explicit DialogKeys(QDialog *dialog) : QObject(dialog), dialog(dialog) {}

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() != QEvent::KeyPress && event->type() != QEvent::ShortcutOverride)
            return QObject::eventFilter(watched, event);
        const auto *key = static_cast<QKeyEvent *>(event);
        if (key->modifiers() & ~Qt::KeypadModifier)
            return false;
        const bool accept = key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter;
        if (!accept && key->key() != Qt::Key_Escape)
            return false;
        if (event->type() == QEvent::KeyPress) {
            if (accept)
                dialog->accept();
            else
                dialog->reject();
        }
        event->accept();
        return true;
    }

private:
    QDialog *dialog;
};

// Brings the sizes of the widgets from `from` up to its window up to date at
// once, after rows were added to a layout of `from`. Otherwise a window
// shown next lays out with the sizes it had without those rows, squeezing
// its fields, and grows only as posted layout requests climb from the tab
// page to the window, which macOS never shows.
void updateSizes(QWidget *from)
{
    for (QWidget *widget = from; widget; widget = widget->parentWidget()) {
        if (QLayout *layout = widget->layout())
            layout->activate();
        widget->updateGeometry();
        if (widget->isWindow())
            break;
    }
}

} // namespace

struct ItemDialog::Private
{
    Item item;
    const ItemKind *kind = nullptr;   // nullptr for a kind this build does not know
    bool isNew = false;
    QString originalAddress;

    QLineEdit *title = nullptr;
    QLineEdit *prefix = nullptr;
    // The Shortcut row, after setShortcutCheck().
    QKeySequenceEdit *shortcut = nullptr;
    std::function<QString(const QKeySequence &)> shortcutUsedBy;
    QLineEdit *address = nullptr;   // only for a kind with addresses
    ProfileChooser *profile = nullptr;   // only for a kind that uses a profile, when profiles are given
    QCheckBox *mobile = nullptr;    // only for a kind with a mobile version
    QCheckBox *newerChrome = nullptr;   // only for a kind that can report a newer Chrome version
    QCheckBox *browserOnly = nullptr;   // only for a kind that can open only in the browser
    // The Reload row, only for a kind with hasAutoRefresh(): "Every", a
    // number, and seconds or minutes.
    QCheckBox *refresh = nullptr;
    QSpinBox *refreshCount = nullptr;
    QComboBox *refreshUnit = nullptr;   // data: seconds per unit
    QLabel *message = nullptr;      // why OK was refused
    QFormLayout *form = nullptr;    // the General rows
    QTabWidget *tabs = nullptr;     // General and Advanced, only when there are advanced rows
    int iconRow = 0;                // where the Icon row goes

    // The Icon row, after setItemIcons().
    ItemIcons *icons = nullptr;
    QToolButton *iconButton = nullptr;
    QCheckBox *forHost = nullptr;
    QJsonObject hostIcons;          // as given
    QString icon;                   // the choice, as stored; empty for Default Icon
    QString startHost;              // the host whose icon the choice came from
    bool iconTouched = false;       // the Icon row was changed by hand
    std::function<QString(const QString &)> chooseLogo;
    std::function<QString()> chooseImage;

    // The typed address as a URL, or an invalid URL if there is none.
    QUrl typedUrl() const
    {
        const QString text = address->text().trimmed();
        return text.isEmpty() ? QUrl() : QUrl::fromUserInput(text);
    }

    bool addressChanged() const { return address && address->text().trimmed() != originalAddress; }

    // Whether the typed address is one the kind accepts.
    bool addressAccepted() const
    {
        const QUrl url = typedUrl();
        return url.isValid() && kind->acceptsUrl(url);
    }

    // The configuration with the typed address, if it changed and is
    // accepted, and the mobile version, the newer Chrome version and Open
    // only in the browser as checked.
    QJsonObject config() const
    {
        QJsonObject config = item.config;
        if (mobile && mobile->isChecked() != showsMobileVersion(config))
            config = withMobileVersion(config, mobile->isChecked());
        if (newerChrome && newerChrome->isChecked() != reportsNewerChrome(config))
            config = withNewerChrome(config, newerChrome->isChecked());
        if (browserOnly && browserOnly->isChecked() != opensOnlyInBrowser(config))
            config = withBrowserOnly(config, browserOnly->isChecked());
        if (refresh && refreshSeconds() != autoRefreshSeconds(config))
            config = withAutoRefresh(config, refreshSeconds());
        if (addressChanged() && addressAccepted()) {
            const QJsonObject fromUrl = kind->configFromUrl(typedUrl());
            for (auto it = fromUrl.begin(); it != fromUrl.end(); ++it)
                config.insert(it.key(), it.value());
        }
        return config;
    }

    // The Reload row's choice, in seconds; 0 when off.
    int refreshSeconds() const
    {
        return refresh->isChecked() ? refreshCount->value() * refreshUnit->currentData().toInt() : 0;
    }

    // Shows seconds in minutes when they are whole minutes. Off shows the
    // default, every 5 minutes.
    void setRefreshSeconds(int seconds)
    {
        refresh->setChecked(seconds > 0);
        const bool minutes = seconds <= 0 || seconds % 60 == 0;
        refreshUnit->setCurrentIndex(minutes ? 1 : 0);
        updateRefreshRange();
        refreshCount->setValue(seconds <= 0 ? 5 : (minutes ? seconds / 60 : seconds));
        refreshCount->setEnabled(seconds > 0);
        refreshUnit->setEnabled(seconds > 0);
    }

    // Up to a day, as autoRefreshSeconds() reads.
    void updateRefreshRange() { refreshCount->setMaximum(24 * 60 * 60 / refreshUnit->currentData().toInt()); }

    void updatePlaceholder()
    {
        if (isNew && kind)
            title->setPlaceholderText(kind->defaultTitle(config()));
    }

    // The host of the address typed, else of the saved one, in lower case.
    QString host() const
    {
        if (address) {
            const QUrl url = typedUrl();
            if (url.isValid() && kind->acceptsUrl(url))
                return url.host().toLower();
        }
        return kind ? QUrl(kind->address(item.config)).host().toLower() : QString();
    }

    // The choice the dialog opens with, for the host typed: the item's own
    // icon; else its host's, with the box on.
    void startIcon()
    {
        icon = item.icon;
        startHost.clear();
        bool hostIcon = false;
        if (icon.isEmpty()) {
            const QString h = host();
            const QString value = h.isEmpty() ? QString() : hostIcons.value(h).toString();
            if (!value.isEmpty()) {
                icon = value;
                startHost = h;
                hostIcon = true;
            }
        }
        const QSignalBlocker blocker(forHost);
        forHost->setChecked(hostIcon);
    }

    void updateIcon()
    {
        if (!icons)
            return;
        QIcon shown = icons->customIcon(icon);
        QString text = icons->customIconName(icon);
        if (shown.isNull()) {
            // What the item shows without an icon of its own: its host's
            // icon, unless OK removes it, else its page's or kind's.
            const QString h = host();
            const bool removed = !forHost->isChecked() && h == startHost;
            if (!h.isEmpty() && !removed)
                shown = icons->customIcon(hostIcons.value(h).toString());
            if (shown.isNull())
                shown = icons->pageIcon(item.kind, QUrl(address ? typedUrl() : QUrl()));
            text = ItemDialog::tr("Default Icon");
        }
        iconButton->setIcon(shown);
        iconButton->setText(text);
        const QString h = host();
        forHost->setText(ItemDialog::tr("Use for every page of %1").arg(h));
        forHost->setVisible(!h.isEmpty());
    }
};

ItemDialog::ItemDialog(const Item &item, const KindRegistry &kinds, bool isNew, const std::vector<Profile> &profiles,
                       const QString &inheritedText, QWidget *parent)
    : QDialog(parent)
    , d(std::make_unique<Private>())
{
    d->item = item;
    d->kind = kinds.find(item.kind);
    d->isNew = isNew;

    if (d->kind)
        setWindowTitle(isNew ? tr("New %1").arg(d->kind->name()) : tr("Edit %1").arg(d->kind->name()));
    else
        setWindowTitle(isNew ? tr("New item") : tr("Edit item"));
    resize(560, 160);

    d->title = new QLineEdit(item.title, this);
    d->title->setObjectName(QStringLiteral("title"));

    auto *form = new QFormLayout;
    d->form = form;
    form->addRow(tr("Title:"), d->title);

    d->prefix = new QLineEdit(item.titlePrefix, this);
    d->prefix->setObjectName(QStringLiteral("titlePrefix"));
    d->prefix->setPlaceholderText(tr("None, such as REVIEW"));
    d->prefix->setToolTip(tr("Shown before the title. Changing it does not rename the item, so a title that "
                             "follows its page goes on following it."));
    form->addRow(tr("Title prefix:"), d->prefix);

    if (kindHasAddress(d->kind, item.config)) {
        d->originalAddress = d->kind->address(item.config);
        d->address = new QLineEdit(d->originalAddress, this);
        d->address->setObjectName(QStringLiteral("address"));
        form->addRow(tr("Address:"), d->address);
        connect(d->address, &QLineEdit::textChanged, this, [this] { d->updatePlaceholder(); });
    }
    d->updatePlaceholder();
    d->iconRow = form->rowCount();

    if (d->kind && d->kind->usesProfile() && !profiles.empty()) {
        d->profile = new ProfileChooser(profiles, inheritedText, this);
        d->profile->setObjectName(QStringLiteral("profile"));
        d->profile->setProfile(item.profile);
        form->addRow(tr("Profile:"), d->profile);
    }

    // Settings that few pages need go on the Advanced tab, so the General
    // tab keeps what most items change. See docs/ui.md#item-dialog.
    auto *advanced = new QFormLayout;

    if (d->kind && d->kind->hasMobileVersion()) {
        d->mobile = new QCheckBox(tr("Show the site's mobile version"), this);
        d->mobile->setObjectName(QStringLiteral("mobileVersion"));
        d->mobile->setChecked(showsMobileVersion(item.config));
        advanced->addRow(QString(), d->mobile);
    }

    if (d->kind && d->kind->hasNewerChrome()) {
        d->newerChrome = new QCheckBox(
            tr("Report a newer Chrome version (%1)").arg(estimatedStableChromeMajor(QDate::currentDate())), this);
        d->newerChrome->setObjectName(QStringLiteral("newerChrome"));
        d->newerChrome->setToolTip(tr("For sites that refuse the engine's Chrome %1. Other sites may then use "
                                      "features that the engine lacks, so turn it on only where it is needed.")
                                       .arg(engineChromeMajor()));
        d->newerChrome->setChecked(reportsNewerChrome(item.config));
        advanced->addRow(QString(), d->newerChrome);
    }

    if (d->kind && d->kind->hasBrowserOnly()) {
        d->browserOnly = new QCheckBox(tr("Open only in the browser"), this);
        d->browserOnly->setObjectName(QStringLiteral("browserOnly"));
        d->browserOnly->setToolTip(tr("For sites that do not work in this app, such as a Google sign-in. "
                                      "The tab then shows a button that opens the page in the browser."));
        d->browserOnly->setChecked(opensOnlyInBrowser(item.config));
        advanced->addRow(QString(), d->browserOnly);
    }

    if (d->kind && d->kind->hasAutoRefresh()) {
        d->refresh = new QCheckBox(tr("Every"), this);
        d->refresh->setObjectName(QStringLiteral("autoRefresh"));
        d->refreshCount = new QSpinBox(this);
        d->refreshCount->setObjectName(QStringLiteral("autoRefreshCount"));
        d->refreshCount->setMinimum(1);
        d->refreshUnit = new QComboBox(this);
        d->refreshUnit->setObjectName(QStringLiteral("autoRefreshUnit"));
        d->refreshUnit->addItem(tr("seconds"), 1);
        d->refreshUnit->addItem(tr("minutes"), 60);
        d->setRefreshSeconds(autoRefreshSeconds(item.config));
        connect(d->refreshUnit, &QComboBox::currentIndexChanged, this, [this] { d->updateRefreshRange(); });
        connect(d->refresh, &QCheckBox::toggled, this, [this](bool on) {
            d->refreshCount->setEnabled(on);
            d->refreshUnit->setEnabled(on);
        });
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->addWidget(d->refresh);
        row->addWidget(d->refreshCount);
        row->addWidget(d->refreshUnit);
        row->addStretch(1);
        const QString tip = tr("Reloads the page on its own while it is loaded. A page that is not loaded "
                               "does not load for it.");
        d->refresh->setToolTip(tip);
        advanced->addRow(tr("Reload:"), row);
    }

    d->message = new QLabel(this);
    d->message->setObjectName(QStringLiteral("message"));
    d->message->setWordWrap(true);
    d->message->hide();

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &ItemDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    if (advanced->rowCount() > 0) {
        auto *general = new QWidget;
        auto *generalLayout = new QVBoxLayout(general);
        generalLayout->addLayout(form);
        generalLayout->addStretch(1);
        auto *advancedPage = new QWidget;
        advancedPage->setObjectName(QStringLiteral("advancedPage"));
        auto *advancedLayout = new QVBoxLayout(advancedPage);
        advancedLayout->addLayout(advanced);
        advancedLayout->addStretch(1);
        d->tabs = new QTabWidget(this);
        d->tabs->setObjectName(QStringLiteral("tabs"));
        d->tabs->addTab(general, tr("General"));
        d->tabs->addTab(advancedPage, tr("Advanced"));
        layout->addWidget(d->tabs);
    } else {
        delete advanced;
        layout->addLayout(form);
        layout->addStretch(1);
    }
    layout->addWidget(d->message);
    layout->addWidget(buttons);

    // A new item with an address starts there, since the title can follow it.
    if (isNew && d->address)
        d->address->setFocus();
    else
        d->title->setFocus();
    // Wrapped text, such as the message shown later, keeps its room.
    fitHeightToWidth(this);
}

ItemDialog::~ItemDialog() = default;

Item ItemDialog::value() const
{
    Item item = d->item;
    item.config = d->config();
    const QString title = d->title->text().trimmed();
    if (title.isEmpty() && d->isNew && d->kind) {
        item.title = d->kind->defaultTitle(item.config);
    } else if (title != d->item.title) {
        // A title the user typed no longer follows the page.
        item.title = title;
        item.titleFromPage = false;
    }
    item.titlePrefix = d->prefix->text().trimmed();
    if (d->shortcut)
        item.shortcut = itemshortcuts::stored(d->shortcut->keySequence());
    if (d->profile)
        item.profile = d->profile->profile();
    if (d->icons)
        item.icon = iconForHost() ? QString() : d->icon;
    return item;
}

void ItemDialog::setItemIcons(ItemIcons *icons, const QJsonObject &hostIcons)
{
    if (d->icons || !icons)
        return;
    d->icons = icons;
    d->hostIcons = hostIcons;
    d->chooseLogo = [this](const QString &current) {
        LogoPicker picker(current, this);
        return picker.exec() == QDialog::Accepted ? picker.slug() : QString();
    };
    d->chooseImage = [this] {
        QStringList patterns;
        const QStringList formats = ImageIcons::fileFormats();
        for (const QString &format : formats)
            patterns << QStringLiteral("*.") + format;
        return QFileDialog::getOpenFileName(this, tr("Choose Image"), QString(),
                                            tr("Images (%1)").arg(patterns.join(QLatin1Char(' '))));
    };

    d->iconButton = new QToolButton(this);
    d->iconButton->setObjectName(QStringLiteral("icon"));
    d->iconButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    d->iconButton->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(d->iconButton);
    menu->addAction(tr("Default Icon"), this, [this] { chooseDefaultIcon(); });
    menu->addAction(tr("Logo…"), this, [this] { chooseLogo(); });
    QAction *image = menu->addAction(tr("Image File…"), this, [this] { chooseImage(); });
    image->setEnabled(icons->images().canImport());
    d->iconButton->setMenu(menu);

    d->forHost = new QCheckBox(this);
    d->forHost->setObjectName(QStringLiteral("iconForHost"));

    d->startIcon();

    d->form->insertRow(d->iconRow, tr("Icon:"), d->iconButton);
    d->form->insertRow(d->iconRow + 1, QString(), d->forHost);
    // Until the Icon row is changed by hand, it follows the typed host, so
    // correcting an address never moves one host's icon to another.
    if (d->address) {
        connect(d->address, &QLineEdit::textChanged, this, [this] {
            if (!d->iconTouched)
                d->startIcon();
            d->updateIcon();
        });
    }
    connect(d->forHost, &QCheckBox::toggled, this, [this] {
        d->iconTouched = true;
        d->updateIcon();
    });
    d->updateIcon();
    updateSizes(d->form->parentWidget());
}

QJsonObject ItemDialog::hostIcons() const
{
    QJsonObject result = d->hostIcons;
    if (!d->icons)
        return result;
    if (iconForHost()) {
        if (d->icon.isEmpty())
            result.remove(d->host());
        else
            result.insert(d->host(), d->icon);
    } else if (!d->startHost.isEmpty()) {
        result.remove(d->startHost);
    }
    return result;
}

void ItemDialog::setChooseLogo(std::function<QString(const QString &)> choose) { d->chooseLogo = std::move(choose); }

void ItemDialog::setChooseImage(std::function<QString()> choose) { d->chooseImage = std::move(choose); }

QString ItemDialog::iconChoice() const { return d->icon; }

QString ItemDialog::iconText() const { return d->iconButton ? d->iconButton->text() : QString(); }

void ItemDialog::chooseDefaultIcon()
{
    d->iconTouched = true;
    d->icon.clear();
    d->updateIcon();
}

void ItemDialog::chooseLogo()
{
    if (!d->icons || !d->chooseLogo)
        return;
    const QString prefix = ItemIcons::logoValue(QString());
    const QString current = d->icon.startsWith(prefix) ? d->icon.mid(prefix.size()) : QString();
    const QString slug = d->chooseLogo(current);
    if (slug.isEmpty())
        return;
    d->iconTouched = true;
    d->icon = ItemIcons::logoValue(slug);
    d->updateIcon();
}

void ItemDialog::chooseImage()
{
    if (!d->icons || !d->chooseImage || !d->icons->images().canImport())
        return;
    const QString path = d->chooseImage();
    if (path.isEmpty())
        return;
    QString error;
    const QString name = d->icons->images().import(path, &error);
    if (name.isEmpty()) {
        d->message->setText(error);
        d->message->show();
        return;
    }
    d->message->hide();
    d->iconTouched = true;
    d->icon = ItemIcons::imageValue(name);
    d->updateIcon();
}

bool ItemDialog::hasIconForHost() const { return d->forHost && !d->forHost->isHidden(); }

bool ItemDialog::iconForHost() const { return hasIconForHost() && d->forHost->isChecked(); }

void ItemDialog::setIconForHost(bool on)
{
    if (d->forHost)
        d->forHost->setChecked(on);
}

bool ItemDialog::hasAddress() const { return d->address != nullptr; }
void ItemDialog::setTitle(const QString &title) { d->title->setText(title); }
void ItemDialog::setTitlePrefix(const QString &prefix) { d->prefix->setText(prefix); }

void ItemDialog::setShortcutCheck(std::function<QString(const QKeySequence &)> usedBy)
{
    d->shortcutUsedBy = std::move(usedBy);
    if (d->shortcut)
        return;
    d->shortcut = new QKeySequenceEdit(itemshortcuts::keysOf(d->item), this);
    d->shortcut->setObjectName(QStringLiteral("shortcut"));
    d->shortcut->setMaximumSequenceLength(1);
    d->shortcut->setClearButtonEnabled(true);
    d->shortcut->setToolTip(tr("Keys that open this item from any window of the app."));
    // Escape and Return alone go to the dialog, not into the field: OK and
    // Cancel stay at their keys.
    d->shortcut->installEventFilter(new DialogKeys(this));
    d->form->addRow(tr("Shortcut:"), d->shortcut);
    updateSizes(d->form->parentWidget());
}

bool ItemDialog::hasShortcut() const { return d->shortcut != nullptr; }

void ItemDialog::setShortcut(const QKeySequence &keys)
{
    if (d->shortcut)
        d->shortcut->setKeySequence(keys);
}

QString ItemDialog::message() const { return d->message->isHidden() ? QString() : d->message->text(); }

void ItemDialog::setAddress(const QString &address)
{
    if (d->address)
        d->address->setText(address);
}

void ItemDialog::accept()
{
    const auto refuse = [this](const QString &text, QWidget *focus) {
        d->message->setText(text);
        d->message->show();
        focus->setFocus();
    };
    if (d->address) {
        if (d->address->text().trimmed().isEmpty()) {
            refuse(tr("Enter an address."), d->address);
            return;
        }
        if (d->addressChanged() && !d->addressAccepted()) {
            refuse(tr("A %1 cannot use this address.").arg(d->kind->name()), d->address);
            return;
        }
    }
    if (d->title->text().trimmed().isEmpty() && !(d->isNew && d->kind)) {
        refuse(tr("Enter a title."), d->title);
        return;
    }
    if (d->shortcut) {
        const QKeySequence keys = d->shortcut->keySequence();
        if (!keys.isEmpty() && keys != itemshortcuts::keysOf(d->item)) {
            QString why = itemshortcuts::refusal(keys);
            if (why.isEmpty() && d->shortcutUsedBy)
                why = d->shortcutUsedBy(keys);
            if (!why.isEmpty()) {
                refuse(why, d->shortcut);
                return;
            }
        }
    }
    QDialog::accept();
}

bool ItemDialog::hasProfile() const { return d->profile != nullptr; }

bool ItemDialog::hasMobileVersion() const { return d->mobile != nullptr; }

void ItemDialog::setMobileVersion(bool on)
{
    if (d->mobile)
        d->mobile->setChecked(on);
}

bool ItemDialog::hasAutoRefresh() const { return d->refresh != nullptr; }

void ItemDialog::setAutoRefresh(int seconds)
{
    if (d->refresh)
        d->setRefreshSeconds(seconds);
}

bool ItemDialog::hasNewerChrome() const { return d->newerChrome != nullptr; }

void ItemDialog::setNewerChrome(bool on)
{
    if (d->newerChrome)
        d->newerChrome->setChecked(on);
}

void ItemDialog::setProfile(const QString &id)
{
    if (d->profile)
        d->profile->setProfile(id);
}

} // namespace mirantepages
