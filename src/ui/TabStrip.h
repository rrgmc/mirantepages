#pragma once

#include <QList>
#include <QString>
#include <QTabBar>
#include <QUrl>

#include <memory>

class QContextMenuEvent;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QKeyEvent;
class QMimeData;
class QMouseEvent;
class QPaintEvent;

namespace mirantepages {

// The tabs of one tab group: its items in order, each with its icon and
// title, and its temporary tabs in italics. Each tab's data is its item id,
// or an id made by temporaryId() for a temporary tab. See docs/ui.md#tabs.
//
// Tabs can be dragged to reorder them; a tab dragged well below the strip
// starts a drag of its item, as a sidebar item row (dragdata::makeRow), to
// drop on a top tab or a sidebar tab group. Tabs are closable: the close
// button and a middle click ask for closeRequested(). A temporary tab shows
// a Keep button. Links dropped on the strip, or pasted with Ctrl+V while it
// has focus, are reported with the index they go to. A click on a tab gives
// the strip focus.
class TabStrip : public QTabBar {
    Q_OBJECT
public:
    explicit TabStrip(QWidget *parent = nullptr);
    ~TabStrip() override;

    int indexOfItem(const QString &id) const;   // an item id or a temporary id; -1 if absent
    QString itemAt(int index) const;
    bool isTemporary(int index) const;
    static QString temporaryId();                // a new "temporary:<n>"
    static bool isTemporaryId(const QString &id);
    // Shows or hides the Keep button of a temporary tab. TabGroupView calls it
    // when it adds one.
    void setKeepButton(int index, bool shown);
    // The addresses of dropped or pasted data: its URLs that are not local
    // files, else each line of its text that has a scheme and a host.
    static QList<QUrl> addressesOf(const QMimeData *data);

signals:
    void closeRequested(int index);
    void keepRequested(int index);
    void urlsDropped(int index, const QList<QUrl> &urls);   // also pasted, at the current tab + 1
    void menuRequested(int index, const QPoint &globalPos); // index -1 on the empty part of the strip

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
