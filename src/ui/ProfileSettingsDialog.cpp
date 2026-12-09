#include "ui/ProfileSettingsDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

namespace mirantepages {

namespace {

// The highest version the spin box offers.
constexpr int kHighestChromeVersion = 999;

} // namespace

struct ProfileSettingsDialog::Private {
    Profile profile;
    int engineMajor = 0;
    QCheckBox *reportNewer = nullptr;
    QSpinBox *version = nullptr;
};

ProfileSettingsDialog::ProfileSettingsDialog(const Profile &profile, int engineMajor, int suggested, QWidget *parent)
    : QDialog(parent)
    , d(std::make_unique<Private>())
{
    d->profile = profile;
    d->engineMajor = engineMajor;

    setWindowTitle(tr("Settings of %1").arg(profile.name));

    auto *box = new QGroupBox(tr("Sites"), this);

    d->reportNewer = new QCheckBox(tr("Report a newer Chrome version:"), box);
    d->reportNewer->setObjectName(QStringLiteral("reportNewerChrome"));

    // Only versions newer than the engine's change anything.
    const int lowest = std::min(engineMajor + 1, kHighestChromeVersion);
    d->version = new QSpinBox(box);
    d->version->setObjectName(QStringLiteral("chromeVersion"));
    d->version->setRange(lowest, kHighestChromeVersion);
    d->version->setValue(std::clamp(profile.chromeVersion > engineMajor ? profile.chromeVersion : suggested, lowest,
                                    kHighestChromeVersion));

    auto *row = new QHBoxLayout;
    row->addWidget(d->reportNewer);
    row->addWidget(d->version);
    row->addStretch(1);

    auto *help = new QLabel(tr("Some sites refuse browsers older than the ones they support. The pages of this "
                               "profile run on Chrome %1, and can tell those sites a newer version instead. A site "
                               "may then use features that Chrome %1 lacks. Each page takes the change on its next "
                               "load. To use it for some sites only, make another profile for them.")
                                .arg(engineMajor),
                            box);
    help->setObjectName(QStringLiteral("help"));
    help->setWordWrap(true);

    auto *boxLayout = new QVBoxLayout(box);
    boxLayout->addLayout(row);
    boxLayout->addWidget(help);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(box);
    layout->addStretch(1);
    layout->addWidget(buttons);

    connect(d->reportNewer, &QCheckBox::toggled, d->version, &QWidget::setEnabled);
    d->reportNewer->setChecked(profile.chromeVersion > engineMajor);
    d->version->setEnabled(d->reportNewer->isChecked());
    resize(460, sizeHint().height());
}

ProfileSettingsDialog::~ProfileSettingsDialog() = default;

Profile ProfileSettingsDialog::value() const
{
    Profile profile = d->profile;
    // Unchecked keeps a stored version that is not newer than the engine's,
    // as from a computer with a newer app, since it changes nothing here.
    if (d->reportNewer->isChecked())
        profile.chromeVersion = d->version->value();
    else if (profile.chromeVersion > d->engineMajor)
        profile.chromeVersion = 0;
    return profile;
}

void ProfileSettingsDialog::setReportNewerChrome(bool on) { d->reportNewer->setChecked(on); }

void ProfileSettingsDialog::setChromeVersion(int major) { d->version->setValue(major); }

} // namespace mirantepages
