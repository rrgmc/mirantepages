#include "kinds/web/WordLineEdit.h"

#include <QMouseEvent>
#include <QTextBoundaryFinder>

#include <algorithm>

namespace mirantepages {

namespace {

// The word boundary at index or before it.
int boundaryBefore(const QString &text, int index)
{
    QTextBoundaryFinder finder(QTextBoundaryFinder::Word, text);
    finder.setPosition(index);
    if (finder.isAtBoundary())
        return index;
    return std::max(0, int(finder.toPreviousBoundary()));
}

// The word boundary at index or after it.
int boundaryAfter(const QString &text, int index)
{
    QTextBoundaryFinder finder(QTextBoundaryFinder::Word, text);
    finder.setPosition(index);
    if (finder.isAtBoundary())
        return index;
    const int next = int(finder.toNextBoundary());
    return next < 0 ? int(text.size()) : next;
}

} // namespace

WordLineEdit::WordLineEdit(QWidget *parent)
    : QLineEdit(parent)
{
}

void WordLineEdit::mousePressEvent(QMouseEvent *event)
{
    m_drag = Drag::Characters;
    QLineEdit::mousePressEvent(event);
    // A plain press clears the selection, unless it is a triple click, which
    // selects everything.
    if (event->button() == Qt::LeftButton && !(event->modifiers() & Qt::ShiftModifier) && hasSelectedText())
        m_drag = Drag::Everything;
}

void WordLineEdit::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || text().isEmpty()) {
        QLineEdit::mouseDoubleClickEvent(event);
        return;
    }
    const int character = characterAt(event->position().toPoint());
    // Qt's own handling also starts the wait for a triple click.
    QLineEdit::mouseDoubleClickEvent(event);
    m_wordStart = boundaryBefore(text(), character);
    m_wordEnd = boundaryAfter(text(), character + 1);
    m_drag = Drag::Words;
    setSelection(m_wordStart, m_wordEnd - m_wordStart);
}

void WordLineEdit::mouseMoveEvent(QMouseEvent *event)
{
    if (!(event->buttons() & Qt::LeftButton) || m_drag == Drag::Characters) {
        QLineEdit::mouseMoveEvent(event);
        return;
    }
    event->accept();
    if (m_drag == Drag::Everything)
        return;
    // The cursor goes to the end that moves, so the field scrolls to it.
    const int position = cursorPositionAt(event->position().toPoint());
    if (position < m_wordStart) {
        const int start = boundaryBefore(text(), position);
        setSelection(m_wordEnd, start - m_wordEnd);
    } else {
        const int end = std::max(m_wordEnd, boundaryAfter(text(), position));
        setSelection(m_wordStart, end - m_wordStart);
    }
}

void WordLineEdit::mouseReleaseEvent(QMouseEvent *event)
{
    QLineEdit::mouseReleaseEvent(event);
    m_drag = Drag::Characters;
}

// cursorPositionAt() gives the nearest gap between characters, which is the
// one after the character when the point is on its right half.
int WordLineEdit::characterAt(const QPoint &pos)
{
    const int position = cursorPositionAt(pos);
    setCursorPosition(position);
    const bool rightHalf = pos.x() < cursorRect().center().x();
    return std::clamp(rightHalf ? position - 1 : position, 0, std::max(0, int(text().size()) - 1));
}

} // namespace mirantepages
