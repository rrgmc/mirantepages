#include "ui/UpdateChecks.h"

#include "Version.h"
#include "core/DeviceSettings.h"

#include <QTimer>

#include <utility>

namespace mirantepages {

namespace uc = shared::update_check;

struct UpdateChecks::Private {
    UpdateChecks *q = nullptr;
    DeviceSettings *settings = nullptr;
    uc::Checker *checker = nullptr;
    QTimer timer;
    bool running = false;
    bool runningManual = false;
    // checkNow() was asked while another check ran.
    bool manualWaiting = false;

    uc::State state() const
    {
        return {settings->checkForUpdates(), settings->lastUpdateCheck(), settings->skippedUpdate()};
    }

    void run(uc::Trigger trigger)
    {
        if (running) {
            if (trigger == uc::Trigger::Manual)
                manualWaiting = true;
            return;
        }
        running = true;
        runningManual = trigger == uc::Trigger::Manual;
        checker->check(state(), trigger);
    }

    void finished(const uc::Result &result)
    {
        running = false;
        const bool manual = std::exchange(runningManual, false);
        // Set only after a manifest was read: an app that was offline tries
        // again at the next check.
        if (result.state.lastCheck.isValid())
            settings->setLastUpdateCheck(result.state.lastCheck);
        switch (result.outcome) {
        case uc::Result::Outcome::UpdateAvailable:
            if (result.update)
                emit q->updateAvailable(*result.update, manual);
            break;
        case uc::Result::Outcome::UpToDate:
            if (manual)
                emit q->upToDate();
            break;
        case uc::Result::Outcome::Failed:
            // The module logged why, to the category shared.update_check.
            if (manual)
                emit q->checkFailed();
            break;
        case uc::Result::Outcome::NotDue:
            break;
        }
        if (std::exchange(manualWaiting, false))
            run(uc::Trigger::Manual);
    }
};

UpdateChecks::Options UpdateChecks::appOptions()
{
    Options options;
    options.appName = QStringLiteral("mirantepages");
    options.currentVersion = QStringLiteral(MP_VERSION);
    options.manifestUrl = uc::manifestUrl(u"rrgmc", u"mirantepages");
    return options;
}

UpdateChecks::UpdateChecks(DeviceSettings &settings, Options options, QObject *parent)
    : QObject(parent), d(std::make_unique<Private>())
{
    d->q = this;
    d->settings = &settings;
    d->checker = new uc::Checker(std::move(options), this);
    connect(d->checker, &uc::Checker::finished, this, [this](const uc::Result &result) { d->finished(result); });
    connect(&d->timer, &QTimer::timeout, this, &UpdateChecks::checkAutomatically);
}

UpdateChecks::~UpdateChecks() = default;

void UpdateChecks::start(std::chrono::milliseconds delay, std::chrono::milliseconds interval)
{
    d->timer.setInterval(interval);
    d->timer.start();
    QTimer::singleShot(delay, this, &UpdateChecks::checkAutomatically);
}

void UpdateChecks::checkAutomatically() { d->run(uc::Trigger::Automatic); }

void UpdateChecks::checkNow() { d->run(uc::Trigger::Manual); }

void UpdateChecks::skip(const QString &version) { d->settings->setSkippedUpdate(version); }

bool UpdateChecks::isChecking() const { return d->running; }

} // namespace mirantepages
