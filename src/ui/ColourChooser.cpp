// Adapted from mirante-core src/ui/ColourChooser.cpp.
#include "ui/ColourChooser.h"

// T0 stubs. Task T3 implements these.

namespace mirantepages {

struct ColourChooser::Private {
};

ColourChooser::ColourChooser(bool, const QString &, QWidget *parent) : QWidget(parent), d(std::make_unique<Private>()) {}
ColourChooser::~ColourChooser() = default;
QString ColourChooser::colour() const { return {}; }
void ColourChooser::setColour(const QString &) {}

} // namespace mirantepages
