#pragma once

#include <QColor>
#include <QToolBar>

#include <functional>
#include <memory>

class QComboBox;
class QLineEdit;
class QMenu;
class QToolButton;

namespace mirantepages {

class GroupFilter;
class Model;

// The toolbar across the top of the main window: Sidebar, Back, Forward, New, Inbox, the
// group filter, the search field of Go To… in the middle, Downloads and Settings. New and Inbox show
// their names beside their icons; Sidebar and Settings show only icons. Each control asks the
// window through a signal or a filler; the toolbar changes nothing itself.
// See docs/ui.md#toolbar and decision 0055.
class MainToolBar : public QToolBar {
    Q_OBJECT
public:
    // The filter's choice shows in the group box, and the Inbox counts only
    // the entries it shows.
    MainToolBar(const Model &model, const GroupFilter &filter, QWidget *parent = nullptr);
    ~MainToolBar() override;

    // Fills the New menu each time it opens, so it follows what is shown.
    void setNewMenuFiller(std::function<void(QMenu *menu)> filler);
    // Checks the Sidebar button, without emitting sidebarToggled.
    void setSidebarShown(bool shown);
    // The Downloads button, hidden until a download starts in this run.
    // active downloads draw a ring around its icon: progress from 0 to 1,
    // or -1 when their sizes are unknown.
    void setDownloads(bool shown, int active, double progress);
    // The window colour of Settings, behind the toolbar; invalid for the
    // system's. The group box and the search field keep the system's look.
    void setFrameColour(const QColor &colour);
    // Enables Back and Forward, which move through what the page area
    // showed. See docs/ui.md#back-and-forward.
    void setHistory(bool canGoBack, bool canGoForward);

    // For tests.
    QToolButton *sidebarButton() const;
    QToolButton *backButton() const;
    QToolButton *forwardButton() const;
    QToolButton *newButton() const;
    QToolButton *inboxButton() const;
    QToolButton *settingsButton() const;
    QToolButton *downloadsButton() const;
    QLineEdit *searchField() const;
    QComboBox *groupBox() const;

signals:
    void sidebarToggled(bool shown);
    void backRequested();
    void forwardRequested();
    void goToRequested();   // a click on the search field
    void inboxRequested();
    void settingsRequested();
    void downloadsRequested();
    // A choice in the group box: a group id, or empty for all groups.
    void groupFilterChosen(const QString &groupId);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
