#pragma once

#include "ui/UpdateChecks.h"

#include <QFrame>
#include <QString>
#include <QUrl>

#include <functional>
#include <memory>

class QEvent;

namespace mirantepages {

// The bar that tells of a newer version: "Mirante Pages 0.14.0 is out.", with
// Download, What's New, Skip This Version and a close button. Download opens
// the release's package for this system in the browser, or the release page
// when it has none; What's New opens the release page. It stays until it is
// closed or skipped. It sits on a light tint of the highlight colour, so it
// does not look like a warning. See docs/ui.md#updates.
class UpdateBar : public QFrame {
    Q_OBJECT
public:
    explicit UpdateBar(QWidget *parent = nullptr);
    ~UpdateBar() override;

    void showUpdate(const UpdateChecks::Update &update);
    QString text() const;
    QString version() const;     // the version shown; empty before any
    QUrl downloadUrl() const;    // the package for this system, else the release page
    QUrl releaseUrl() const;
    // Opens the addresses of Download and What's New. The default asks the
    // system's browser; tests record them instead.
    void setUrlOpener(std::function<void(const QUrl &url)> opener);

signals:
    // Skip This Version was clicked; the bar hides.
    void skipRequested(const QString &version);

protected:
    // The tint is mixed again when the system switches between light and dark.
    void changeEvent(QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
