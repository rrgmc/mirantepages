// Adapted from mirante-core src/ui/RootTabBar.h.
#pragma once

#include <QString>
#include <QTabBar>

class QMouseEvent;
class QPaintEvent;

namespace mirantepages {

// The bar of open tab groups, the Inbox and the Trash. Each tab holds a tab
// group id, kInboxId or kTrashId.
class TopTabBar : public QTabBar {
    Q_OBJECT
public:
    explicit TopTabBar(QWidget *parent = nullptr);
    int indexOfTab(const QString &id) const;   // tab group id, kInboxId or kTrashId; -1 if absent
    QString idAt(int index) const;
signals:
    void tabPressed(int index);
protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;   // middle click: tabCloseRequested
    void paintEvent(QPaintEvent *event) override;
};

} // namespace mirantepages
