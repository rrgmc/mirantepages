#pragma once

#include <shared/update_check.h>

#include <QObject>
#include <QString>

#include <chrono>
#include <memory>

namespace mirantepages {

class DeviceSettings;

// Asks whether a newer Mirante Pages is out, from the update.json that each
// release on GitHub carries, through shared::update_check of
// personal-ai-shared. It never downloads anything: it tells, and the main
// window shows an UpdateBar. An automatic check runs when start() is called
// and every hour after, and reads the manifest at most once a day, unless
// "Check for updates" is off in Settings. Help > Check for Updates… checks at
// once. The device settings keep whether it is on, the last check and a
// skipped version. See docs/decisions/0052-check-for-updates-with-personal-ai-shared.md
// and docs/ui.md#updates.
class UpdateChecks : public QObject {
    Q_OBJECT
public:
    using Options = shared::update_check::Checker::Options;
    using Update = shared::update_check::Update;

    // The app's own: its version, and the manifest of the latest release of
    // rrgmc/mirantepages.
    static Options appOptions();

    UpdateChecks(DeviceSettings &settings, Options options, QObject *parent = nullptr);
    ~UpdateChecks() override;

    // The first automatic check after delay, then one every interval.
    void start(std::chrono::milliseconds delay = std::chrono::seconds(10),
               std::chrono::milliseconds interval = std::chrono::hours(1));
    // An automatic check: nothing is fetched while it is off or was done in
    // the last 24 hours. An update the user skipped is not told.
    void checkAutomatically();
    // Help > Check for Updates…: always fetches, and tells a skipped version
    // too. Asked while a check runs, it runs after that one.
    void checkNow();
    // Skip This Version: automatic checks no longer tell of it, nor of an
    // older one.
    void skip(const QString &version);
    bool isChecking() const;

signals:
    // A newer version than this one. manual is true for checkNow().
    void updateAvailable(const mirantepages::UpdateChecks::Update &update, bool manual);
    // checkNow() found nothing newer.
    void upToDate();
    // checkNow() could not read the manifest. The reason is logged only.
    void checkFailed();

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
