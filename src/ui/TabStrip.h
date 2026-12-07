#pragma once

#include <QString>
#include <QTabBar>

class QPaintEvent;

namespace mirantepages {

// The tabs of one tab group's items, in order, each with its kind's icon and title.
class TabStrip : public QTabBar {
    Q_OBJECT
public:
    explicit TabStrip(QWidget *parent = nullptr);
    int indexOfItem(const QString &itemId) const;
    QString itemAt(int index) const;
protected:
    void paintEvent(QPaintEvent *event) override;
};

} // namespace mirantepages
