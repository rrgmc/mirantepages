#include "ui/TabGroupColourChooser.h"

// T0 stubs. Task T3 implements these.

namespace mirantepages {

struct TabGroupColourChooser::Private {
};

TabGroupColourChooser::TabGroupColourChooser(QWidget *parent) : QWidget(parent), d(std::make_unique<Private>()) {}
TabGroupColourChooser::~TabGroupColourChooser() = default;
QString TabGroupColourChooser::colour() const { return {}; }
void TabGroupColourChooser::setColour(const QString &) {}

} // namespace mirantepages
