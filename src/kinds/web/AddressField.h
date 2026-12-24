// Adapted from mirante-core src/web/AddressField.h.
#pragma once

#include "kinds/web/WordLineEdit.h"

namespace mirantepages {

// The address field of the page toolbar. It shows the current address, cut
// in the middle with an ellipsis to fit its width. With focus it shows the
// whole address, selected. Unlike Mirante's, it can be edited: Enter emits
// addressEntered() with the text, and Escape puts the current address back.
// While the user edits, a new current address does not replace the text.
class AddressField : public WordLineEdit {
    Q_OBJECT
public:
    explicit AddressField(QWidget *parent = nullptr);

    void setAddress(const QString &address);
    QString address() const;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void addressEntered(const QString &text);

protected:
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void updateText();

    QString m_address;
};

} // namespace mirantepages
