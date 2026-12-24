#pragma once

#include <QLineEdit>

namespace mirantepages {

// A line edit that keeps whole words selected after a double-click, as Chrome
// does. QLineEdit selects the word on the second press, but cuts it at the
// pointer when the mouse then moves by even a pixel before the release. Here
// such a move extends the selection by whole words, and never cuts the word
// clicked. A move after a triple click keeps the whole text selected.
class WordLineEdit : public QLineEdit {
    Q_OBJECT
public:
    explicit WordLineEdit(QWidget *parent = nullptr);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    // What a move with the left button held selects by.
    enum class Drag { Characters, Words, Everything };

    // The index of the character under a point of the field.
    int characterAt(const QPoint &pos);

    Drag m_drag = Drag::Characters;
    // The word clicked, while m_drag is Words.
    int m_wordStart = 0;
    int m_wordEnd = 0;
};

} // namespace mirantepages
