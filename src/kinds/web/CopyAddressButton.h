#pragma once

#include <QToolButton>
#include <QUrl>

#include <functional>

namespace mirantepages {

class ItemContext;

// The page toolbar's Copy Address button. It copies the address that the
// callback gives, percent-encoded so it can be pasted anywhere, and says so
// in a short tooltip.
class CopyAddressButton : public QToolButton {
    Q_OBJECT
public:
    CopyAddressButton(ItemContext &context, std::function<QUrl()> address, QWidget *parent);

private:
    void copy();

    std::function<QUrl()> m_address;
};

} // namespace mirantepages
