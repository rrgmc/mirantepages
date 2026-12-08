// Adapted from mirante-core src/web/PageFreezer.h.
#pragma once

#include <QObject>

#include <memory>

class QWebEnginePage;
class QWidget;

namespace mirantepages {

// Freezes the web pages of hidden windows, so that they run no scripts and
// load nothing until their window shows again. A window is hidden while it is
// minimised, and every window is hidden while the app is hidden (Hide on
// macOS). A page is frozen only when Chromium recommends it, so a page that
// plays sound or has its developer tools open stays active until that ends.
// Pages are never discarded, so none loses what the user typed. See
// docs/web-views.md#memory-policy and decision 0028.
//
// Qt refuses to freeze a visible page. Mirante hides its windows to the
// tray, which tells the pages they are hidden, and so does minimising a
// window. A hidden app does not, so the freezer marks each page not visible
// before it freezes it, and visible again when it thaws it, if its view is
// shown.
class PageFreezer : public QObject {
    Q_OBJECT
public:
    explicit PageFreezer(QObject *parent = nullptr);
    ~PageFreezer() override;

    // Freezes the pages of the web views in window, and follows them, so that
    // a page Chromium keeps active now is frozen once it allows it. A second
    // call for the same window adds the views made since.
    void freeze(QWidget *window);
    // Makes the pages that freeze(window) saw active and visible again, and
    // stops following them. Does nothing for a window not frozen.
    void thaw(QWidget *window);
    bool isFrozen(QWidget *window) const;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
