#pragma once

#include <QWidget>

namespace mirantepages {

class ItemKind;
struct Item;

// Shows an item's title, its kind's name and its address, until M3 shows the item itself.
class ItemPlaceholder : public QWidget {
    Q_OBJECT
public:
    ItemPlaceholder(const Item &item, const ItemKind *kind, QWidget *parent = nullptr);
    void setItem(const Item &item, const ItemKind *kind);
};

} // namespace mirantepages
