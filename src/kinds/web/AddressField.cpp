// Adapted from mirante-core src/web/AddressField.cpp.
#include "kinds/web/AddressField.h"

#include <QFocusEvent>
#include <QKeyEvent>
#include <QTimer>

#include <algorithm>

namespace mirantepages {

namespace {

// QLineEdit keeps a few pixels beside its text, and the text must fit
// between them or it scrolls.
constexpr int kInnerMargin = 6;
constexpr int kPreferredWidth = 320;
constexpr int kMinimumWidth = 80;

} // namespace

AddressField::AddressField(QWidget *parent)
    : WordLineEdit(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setPlaceholderText(tr("Type an address"));
}

void AddressField::setAddress(const QString &address)
{
    m_address = address;
    setToolTip(address);
    updateText();
}

QString AddressField::address() const { return m_address; }

QSize AddressField::sizeHint() const
{
    QSize size = WordLineEdit::sizeHint();
    size.setWidth(kPreferredWidth);
    return size;
}

QSize AddressField::minimumSizeHint() const
{
    QSize size = WordLineEdit::minimumSizeHint();
    size.setWidth(kMinimumWidth);
    return size;
}

void AddressField::focusInEvent(QFocusEvent *event)
{
    WordLineEdit::focusInEvent(event);
    // Back from the context menu, the text and its selection stay as they
    // were.
    if (event->reason() == Qt::PopupFocusReason)
        return;
    updateText();
    // A click that gives focus would clear a selection made now, so select
    // after it.
    QTimer::singleShot(0, this, [this] {
        if (hasFocus())
            selectAll();
    });
}

// Text typed but not entered is dropped, except while the field's context
// menu, or another popup, is open.
void AddressField::focusOutEvent(QFocusEvent *event)
{
    WordLineEdit::focusOutEvent(event);
    if (event->reason() == Qt::PopupFocusReason)
        return;
    setModified(false);
    updateText();
}

void AddressField::resizeEvent(QResizeEvent *event)
{
    WordLineEdit::resizeEvent(event);
    updateText();
}

void AddressField::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter: {
        const QString typed = text();
        setModified(false);
        emit addressEntered(typed);
        event->accept();
        return;
    }
    case Qt::Key_Escape:
        setModified(false);
        setText(m_address);
        selectAll();
        event->accept();
        return;
    default:
        WordLineEdit::keyPressEvent(event);
    }
}

// The text the user is typing stays until it is entered, put back or left.
void AddressField::updateText()
{
    if (hasFocus()) {
        if (!isModified() && text() != m_address)
            setText(m_address);
        return;
    }
    const QMargins margins = textMargins();
    const int width = contentsRect().width() - margins.left() - margins.right() - kInnerMargin;
    setText(fontMetrics().elidedText(m_address, Qt::ElideMiddle, std::max(width, 0)));
    setCursorPosition(0);
}

} // namespace mirantepages
