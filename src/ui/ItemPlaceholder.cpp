#include "ui/ItemPlaceholder.h"

#include "core/Entities.h"
#include "kinds/ItemKind.h"
#include "ui/DisplayNames.h"

#include <QFont>
#include <QLabel>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

QLabel *addLabel(QVBoxLayout *layout, const QString &name)
{
    auto *label = new QLabel;
    label->setObjectName(name);
    label->setAlignment(Qt::AlignCenter);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(label);
    return label;
}

} // namespace

// Three centred lines: the title, the kind's name, and the address. The
// labels are named "title", "kind" and "address", for tests.
ItemPlaceholder::ItemPlaceholder(const Item &item, const ItemKind *kind, QWidget *parent)
    : ItemView(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->addStretch(1);
    QLabel *title = addLabel(layout, QStringLiteral("title"));
    QFont font = title->font();
    font.setBold(true);
    font.setPointSizeF(font.pointSizeF() * 1.25);
    title->setFont(font);
    addLabel(layout, QStringLiteral("kind"));
    addLabel(layout, QStringLiteral("address"));
    layout->addStretch(1);
    setItem(item, kind);
}

void ItemPlaceholder::setItem(const Item &item, const ItemKind *kind)
{
    auto *title = findChild<QLabel *>(QStringLiteral("title"), Qt::FindDirectChildrenOnly);
    auto *kindLabel = findChild<QLabel *>(QStringLiteral("kind"), Qt::FindDirectChildrenOnly);
    auto *address = findChild<QLabel *>(QStringLiteral("address"), Qt::FindDirectChildrenOnly);
    title->setText(displaynames::itemTitle(item, kind));
    // An item of a kind this build does not know keeps its kind and config
    // in the model; only its view is missing.
    kindLabel->setText(kind ? kind->name()
                            : tr("This item is of the kind '%1', which this version of Mirante Pages cannot show.")
                                  .arg(item.kind));
    const QString url = kind ? kind->address(item.config) : QString();
    address->setText(url);
    address->setVisible(!url.isEmpty());
}

} // namespace mirantepages
