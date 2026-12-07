#include "ui/SettingsDialog.h"

#include "core/DeviceSettings.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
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

} // namespace

struct SettingsDialog::Private {
    DeviceSettings *settings = nullptr;
    QSpinBox *loadAtOnce = nullptr;
    QSpinBox *hiddenPageLimit = nullptr;
};

SettingsDialog::SettingsDialog(DeviceSettings &settings, QWidget *parent, platform::HostRegistration *,
                               ExtensionServer *)
    : QDialog(parent), d(std::make_unique<Private>())
{
    d->settings = &settings;
    setWindowTitle(tr("Settings"));
    resize(480, 220);

    d->loadAtOnce = new QSpinBox(this);
    d->loadAtOnce->setObjectName(QStringLiteral("loadAtOnce"));
    d->loadAtOnce->setRange(1, 10);
    d->loadAtOnce->setValue(settings.loadAtOnce());

    d->hiddenPageLimit = new QSpinBox(this);
    d->hiddenPageLimit->setObjectName(QStringLiteral("hiddenPageLimit"));
    d->hiddenPageLimit->setRange(0, 100);
    d->hiddenPageLimit->setValue(settings.hiddenPageLimit());

    auto *form = new QFormLayout;
    form->addRow(tr("Pages that load at once:"), d->loadAtOnce);
    form->addRow(QString(), help(tr("When a tab group opens, its current page loads first. The other pages then "
                                    "load this many at a time, in tab order."),
                                 this));
    form->addRow(tr("Hidden pages kept loaded:"), d->hiddenPageLimit);
    form->addRow(QString(), help(tr("Pages not on screen stay loaded up to this number. Above it, the page hidden "
                                    "longest is unloaded, and loads again when it is shown."),
                                 this));

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    // The dialog is never smaller than its content, the wrapped help included.
    layout->setSizeConstraint(QLayout::SetMinimumSize);
    layout->addLayout(form);
    layout->addStretch(1);
    layout->addWidget(buttons);
}

SettingsDialog::~SettingsDialog() = default;

int SettingsDialog::loadAtOnce() const { return d->loadAtOnce->value(); }

int SettingsDialog::hiddenPageLimit() const { return d->hiddenPageLimit->value(); }

void SettingsDialog::setLoadAtOnce(int pages) { d->loadAtOnce->setValue(pages); }

void SettingsDialog::setHiddenPageLimit(int pages) { d->hiddenPageLimit->setValue(pages); }

void SettingsDialog::accept()
{
    d->settings->setLoadAtOnce(loadAtOnce());
    d->settings->setHiddenPageLimit(hiddenPageLimit());
    QDialog::accept();
}

// T0 stub: task T3 implements the extension's section.
QString SettingsDialog::hostStateText() const { return {}; }
QString SettingsDialog::extensionStateText() const { return {}; }
void SettingsDialog::registerHost() {}
void SettingsDialog::unregisterHost() {}

} // namespace mirantepages
