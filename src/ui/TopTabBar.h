// Adapted from mirante-core src/ui/RootTabBar.h.
#pragma once

#include <QString>
#include <QTabBar>

class QMouseEvent;
class QPaintEvent;

namespace mirantepages {

// The bar of open tab groups and the Inbox. Each tab holds a tab group id, or
// kInboxId.
class TopTabBar : public QTabBar {
    Q_OBJECT
public:
    explicit TopTabBar(QWidget *parent = nullptr);
    int indexOfTab(const QString &id) const;   // tab group id or kInboxId; -1 if absent
    QString idAt(int index) const;
signals:
    void tabPressed(int index);
protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;   // middle click: tabCloseRequested
    void paintEvent(QPaintEvent *event) override;
};

} // namespace mirantepages
