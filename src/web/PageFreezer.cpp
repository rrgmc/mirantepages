// Adapted from mirante-core src/web/PageFreezer.cpp.
#include "web/PageFreezer.h"

namespace mirantepages {

// Stub for T0; T2 implements it.
struct PageFreezer::Private {};

PageFreezer::PageFreezer(QObject *parent) : QObject(parent), d(std::make_unique<Private>()) {}
PageFreezer::~PageFreezer() = default;
void PageFreezer::freeze(QWidget *) {}
void PageFreezer::thaw(QWidget *) {}
bool PageFreezer::isFrozen(QWidget *) const { return false; }

} // namespace mirantepages
