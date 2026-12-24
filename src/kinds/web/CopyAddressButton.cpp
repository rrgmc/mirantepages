#include "kinds/web/CopyAddressButton.h"

#include "kinds/ItemContext.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QToolTip>

#include <utility>

namespace mirantepages {

CopyAddressButton::CopyAddressButton(ItemContext &context, std::function<QUrl()> address, QWidget *parent)
    : QToolButton(parent), m_address(std::move(address))
{
    setObjectName(QStringLiteral("copyAddressButton"));
    setText(tr("Copy Address"));
    setToolTip(tr("Copy Address"));
    setAutoRaise(true);
    setIcon(context.lineIcon(QStringLiteral("copy")));
    connect(this, &QToolButton::clicked, this, &CopyAddressButton::copy);
}

void CopyAddressButton::copy()
{
    const QUrl url = m_address();
    if (url.isEmpty())
        return;
    QGuiApplication::clipboard()->setText(url.toString(QUrl::FullyEncoded));
    QToolTip::showText(mapToGlobal(QPoint(0, height())), tr("Address copied"), this);
}

} // namespace mirantepages
