// Adapted from mirante-core src/ui/DetachedWindow.h.
#pragma once

#include <QMainWindow>

class QCloseEvent;

namespace mirantepages {

class TabArea;
struct PageServices;

// A window of open tab groups without the sidebar: a TabArea and nothing
// else. Views moved into it keep their pages. Closing the window closes its
// tab groups: their pages are dropped and nothing in the workspace changes.
// When its last tab closes or moves away, the window closes. See decision
// 0027 and docs/ui.md#open-tab-groups.
class DetachedWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit DetachedWindow(PageServices &services, QWidget *parent = nullptr);
    ~DetachedWindow() override;
    TabArea *tabArea() const;
signals:
    void closed();   // the window closed; the main window forgets it and saves the open tabs
protected:
    void closeEvent(QCloseEvent *event) override;
private:
    TabArea *m_area = nullptr;
};

} // namespace mirantepages
