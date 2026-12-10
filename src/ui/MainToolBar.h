#pragma once

#include <QToolBar>

#include <functional>
#include <memory>

class QLineEdit;
class QMenu;
class QToolButton;

namespace mirantepages {

class Model;

// The toolbar across the top of the main window: Sidebar, New, Inbox, the
// search field of Go To… in the middle, and Settings. New and Inbox show
// their names beside their icons; Sidebar and Settings show only icons. Each control asks the
// window through a signal or a filler; the toolbar changes nothing itself.
// See docs/ui.md#toolbar and decision 0055.
class MainToolBar : public QToolBar {
    Q_OBJECT
public:
    explicit MainToolBar(const Model &model, QWidget *parent = nullptr);
    ~MainToolBar() override;

    // Fills the New menu each time it opens, so it follows what is shown.
    void setNewMenuFiller(std::function<void(QMenu *menu)> filler);
    // Checks the Sidebar button, without emitting sidebarToggled.
    void setSidebarShown(bool shown);

    // For tests.
    QToolButton *sidebarButton() const;
    QToolButton *newButton() const;
    QToolButton *inboxButton() const;
    QToolButton *settingsButton() const;
    QLineEdit *searchField() const;

signals:
    void sidebarToggled(bool shown);
    void goToRequested();   // a click on the search field
    void inboxRequested();
    void settingsRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
