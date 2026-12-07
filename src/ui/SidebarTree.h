// Adapted from mirante-core src/ui/SidebarTree.h.
#pragma once

#include <QTreeView>

class QEvent;
class QKeyEvent;

namespace mirantepages {

// The sidebar's tree view: the rounded selection and the tinted project rows.
// AppStyle knows it by its class name, "mirantepages::SidebarTree".
class SidebarTree : public QTreeView {
    Q_OBJECT
public:
    explicit SidebarTree(QWidget *parent = nullptr);
    // The rounded selection's distance from each side of the viewport.
    static constexpr int selectionInset = 6;
signals:
    void enterPressed(const QModelIndex &index);   // Enter or Return, on every platform
protected:
    void drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    void keyPressEvent(QKeyEvent *event) override;
    void changeEvent(QEvent *event) override;
};

} // namespace mirantepages
