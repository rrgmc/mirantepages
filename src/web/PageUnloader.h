#pragma once

#include <QObject>

#include <memory>

namespace mirantepages {

// Unloads every page while the app stays out of sight, so a Mirante Pages
// that always runs does not hold the memory of its pages for nothing. The
// main window calls setHidden(true) when it is hidden to the tray, minimised
// or hidden with the app (Hide on macOS). Once it has stayed hidden for the
// delay, unloadRequested() asks the views to drop every page, focus tab
// groups' and pages that play sound included. It asks again at each further
// delay, for a page that loaded meanwhile. Once the window shows again, the
// main window calls setHidden(false), and resumed() lets focus tab groups load
// their pages again; the others load as they are shown. See
// docs/web-views.md#memory-policy and decision 0064.
class PageUnloader : public QObject {
    Q_OBJECT
public:
    explicit PageUnloader(QObject *parent = nullptr);
    ~PageUnloader() override;

    // How long the window stays hidden before the pages unload, in
    // milliseconds. 0 never unloads them. 5 minutes by default.
    void setDelay(int ms);
    int delay() const;

    void setHidden(bool hidden);
    bool isHidden() const;
    // Whether the pages were unloaded since the window was hidden. Until
    // resumed(), no page loads.
    bool hasUnloaded() const;

signals:
    // Views drop every page they hold.
    void unloadRequested();
    // The window shows again after the pages were unloaded.
    void resumed();

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
