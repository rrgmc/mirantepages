#include "ui/ItemDialog.h"

#include "kinds/KindRegistry.h"
#include "ui/ProfileChooser.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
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

} // namespace

struct ItemDialog::Private
{
    Item item;
    const ItemKind *kind = nullptr;   // nullptr for a kind this build does not know
    bool isNew = false;
    QString originalAddress;

    QLineEdit *title = nullptr;
    QLineEdit *address = nullptr;   // only for a kind with addresses
    ProfileChooser *profile = nullptr;   // only for a kind that uses a profile, when profiles are given
    QCheckBox *mobile = nullptr;    // only for a kind with a mobile version
    QLabel *message = nullptr;      // why OK was refused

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
    // accepted, and the mobile version as checked.
    QJsonObject config() const
    {
        QJsonObject config = item.config;
        if (mobile && mobile->isChecked() != showsMobileVersion(config))
            config = withMobileVersion(config, mobile->isChecked());
        if (addressChanged() && addressAccepted()) {
            const QJsonObject fromUrl = kind->configFromUrl(typedUrl());
            for (auto it = fromUrl.begin(); it != fromUrl.end(); ++it)
                config.insert(it.key(), it.value());
        }
        return config;
    }

    void updatePlaceholder()
    {
        if (isNew && kind)
            title->setPlaceholderText(kind->defaultTitle(config()));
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
    form->addRow(tr("Title:"), d->title);

    if (kindHasAddress(d->kind, item.config)) {
        d->originalAddress = d->kind->address(item.config);
        d->address = new QLineEdit(d->originalAddress, this);
        d->address->setObjectName(QStringLiteral("address"));
        form->addRow(tr("Address:"), d->address);
        connect(d->address, &QLineEdit::textChanged, this, [this] { d->updatePlaceholder(); });
    }
    d->updatePlaceholder();

    if (d->kind && d->kind->usesProfile() && !profiles.empty()) {
        d->profile = new ProfileChooser(profiles, inheritedText, this);
        d->profile->setObjectName(QStringLiteral("profile"));
        d->profile->setProfile(item.profile);
        form->addRow(tr("Profile:"), d->profile);
    }

    if (d->kind && d->kind->hasMobileVersion()) {
        d->mobile = new QCheckBox(tr("Show the site's mobile version"), this);
        d->mobile->setObjectName(QStringLiteral("mobileVersion"));
        d->mobile->setChecked(showsMobileVersion(item.config));
        form->addRow(QString(), d->mobile);
    }

    d->message = new QLabel(this);
    d->message->setObjectName(QStringLiteral("message"));
    d->message->setWordWrap(true);
    d->message->hide();

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &ItemDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addStretch(1);
    layout->addWidget(d->message);
    layout->addWidget(buttons);

    // A new item with an address starts there, since the title can follow it.
    if (isNew && d->address)
        d->address->setFocus();
    else
        d->title->setFocus();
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
    if (d->profile)
        item.profile = d->profile->profile();
    return item;
}

bool ItemDialog::hasAddress() const { return d->address != nullptr; }
void ItemDialog::setTitle(const QString &title) { d->title->setText(title); }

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
    QDialog::accept();
}

bool ItemDialog::hasProfile() const { return d->profile != nullptr; }

bool ItemDialog::hasMobileVersion() const { return d->mobile != nullptr; }

void ItemDialog::setMobileVersion(bool on)
{
    if (d->mobile)
        d->mobile->setChecked(on);
}

void ItemDialog::setProfile(const QString &id)
{
    if (d->profile)
        d->profile->setProfile(id);
}

} // namespace mirantepages
