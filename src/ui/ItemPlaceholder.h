#pragma once

#include "kinds/ItemView.h"

namespace mirantepages {

class ItemKind;
struct Item;

// The view of an item whose kind this build does not know: its title, its
// kind and its address. The item's kind and config stay as they are.
class ItemPlaceholder : public ItemView {
    Q_OBJECT
public:
    ItemPlaceholder(const Item &item, const ItemKind *kind, QWidget *parent = nullptr);
    void setItem(const Item &item, const ItemKind *kind);
};

} // namespace mirantepages
