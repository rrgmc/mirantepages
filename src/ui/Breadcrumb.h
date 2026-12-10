#pragma once

#include <QColor>
#include <QIcon>
#include <QList>
#include <QString>
#include <QStringList>
#include <QWidget>

class QContextMenuEvent;
class QHBoxLayout;
class QToolButton;

namespace mirantepages {

// The path of the shown tab group, above its item tabs: its group, project
// and task, then the tab group with its colour dot, as
// "Work › backend › SW-1234 › Review". The Inbox and the Trash show their
// own name. A focus tab group shows "Focus › Name" (setFocusPath()). Each segment is a flat button; the area decides what a click
// does. The text is larger than the window's; the places above the shown
// one are muted. See docs/ui.md#breadcrumb.
class Breadcrumb : public QWidget {
    Q_OBJECT
public:
    struct Segment {
        QString id;    // a group, project, task or tab group id, kInboxId or kTrashId
        QString text;
        QIcon icon;    // shown before the text; none for most segments
    };

    explicit Breadcrumb(QWidget *parent = nullptr);

    // The last segment is the shown place, in bold and the full text
    // colour. None empties the bar.
    void setSegments(const QList<Segment> &segments);
    // A focus tab group: a muted "Focus", whose segment's id is kFocusId,
    // then its name in bold after a dot in its colour, with the id given.
    void setFocusPath(const QString &id, const QString &name, const QColor &colour);
    QList<Segment> segments() const;
    QStringList texts() const;
    QToolButton *button(int index) const;   // nullptr if out of range

signals:
    void segmentClicked(int index);
    void menuRequested(const QPoint &globalPos);   // a right click on the bar

protected:
    void changeEvent(QEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;

private:
    void applyLook();

    QHBoxLayout *m_layout = nullptr;
    QList<Segment> m_segments;
    QList<QToolButton *> m_buttons;
    QList<QWidget *> m_parts;   // the buttons and the separators between them
};

} // namespace mirantepages
