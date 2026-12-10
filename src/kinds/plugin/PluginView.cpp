#include "kinds/plugin/PluginView.h"

#include "kinds/ItemContext.h"

namespace mirantepages {

// Part D fills this in.

struct PluginView::Private {
    ItemContext &context;
    PluginServices services;
    bool loaded = false;
};

PluginView::PluginView(ItemContext &context, const PluginServices &services, QWidget *parent)
    : ItemView(parent), d(new Private{context, services})
{
}

PluginView::~PluginView() = default;

bool PluginView::isLoaded() const { return d->loaded; }

void PluginView::load()
{
    d->loaded = true;
    emit loadedChanged(true);
    emit loadFinished();
}

void PluginView::unload()
{
    if (!d->loaded)
        return;
    d->loaded = false;
    emit loadedChanged(false);
}

void PluginView::reload() {}
void PluginView::configChanged() {}
void PluginView::fillTabMenu(QMenu *menu) { (void)menu; }

} // namespace mirantepages
