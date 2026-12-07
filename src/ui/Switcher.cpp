// Adapted from mirante-core src/ui/QuickSwitcher.cpp.
#include "ui/Switcher.h"

#include <QStringList>

namespace mirantepages {

// Stub for T0; T1 implements it.
struct Switcher::Private {
    const Model *model = nullptr;
    const KindRegistry *kinds = nullptr;
};

Switcher::Switcher(const Model &model, const KindRegistry &kinds, QWidget *parent)
    : QFrame(parent), d(std::make_unique<Private>())
{
    d->model = &model;
    d->kinds = &kinds;
    hide();
}

Switcher::~Switcher() = default;

void Switcher::popup(QWidget *window)
{
    if (window && parentWidget() != window)
        setParent(window);
    show();
}

std::vector<SwitcherEntry> Switcher::candidates(const Model &, const KindRegistry &) { return {}; }

std::vector<SwitcherEntry> Switcher::rank(const std::vector<SwitcherEntry> &entries, const QString &)
{
    return entries;
}

QStringList Switcher::shownLabels() const { return {}; }
void Switcher::setQuery(const QString &) {}
void Switcher::activateRow(int) {}

} // namespace mirantepages
