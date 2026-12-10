#pragma once

#include <QColor>
#include <QIcon>
#include <QList>
#include <QString>
#include <QStringList>
#include <QWidget>

class QContextMenuEvent;
class QHBoxLayout;
class QPaintEvent;
class QToolButton;

namespace mirantepages {

// The path of the shown tab group, above its item tabs: its group, project
// and task, then the tab group with its colour dot, as
// "Work › backend › SW-1234 › Review". The Inbox and the Trash show their
// own name. A focus tab group shows "Focus › Name" (setFocusPath()). Each segment is a flat button; the area decides what a click
// does. The text is larger than the window's; the places above the shown
// one are muted. The bar sits on a band of the group's colour, and the shown
// place on a chip of the tab group's colour. See docs/ui.md#breadcrumb.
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

    // The band behind the bar: colour mixed into the window colour at
    // tints::breadcrumbStrength. An invalid colour shows no band.
    void setBandColour(const QColor &colour);
    QColor bandColour() const;
    // The chip behind the shown place: a light fill and an outline of
    // colour. An invalid colour shows no chip.
    void setChipColour(const QColor &colour);
    QColor chipColour() const;
    QRect chipRect() const;   // empty when there is no chip

signals:
    void segmentClicked(int index);
    void menuRequested(const QPoint &globalPos);   // a right click on the bar

protected:
    void changeEvent(QEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    void applyBand();
    void applyLook();

    QHBoxLayout *m_layout = nullptr;
    QList<Segment> m_segments;
    QList<QToolButton *> m_buttons;
    QList<QWidget *> m_parts;   // the buttons and the separators between them
    QColor m_band;
    QColor m_chip;
};

} // namespace mirantepages
