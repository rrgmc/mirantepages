#include "ui/DestinationPicker.h"

// T0 stubs. Task T3 implements these.

namespace mirantepages {

struct DestinationPicker::Private {
};

DestinationPicker::DestinationPicker(const Model &, Mode, const QStringList &, QWidget *parent) : QDialog(parent), d(std::make_unique<Private>()) {}
DestinationPicker::~DestinationPicker() = default;
QString DestinationPicker::chosenId() const { return {}; }
bool DestinationPicker::wantsNewTabGroup() const { return false; }
void DestinationPicker::setExcluded(const QString &) {}
void DestinationPicker::setFilter(const QString &) {}
void DestinationPicker::choose(const QString &, bool) {}
QStringList DestinationPicker::shownIds() const { return {}; }

} // namespace mirantepages
