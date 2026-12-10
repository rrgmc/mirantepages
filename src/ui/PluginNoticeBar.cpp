#include "ui/PluginNoticeBar.h"

#include <QEvent>

namespace mirantepages {

// Part E fills this in.

struct PluginNoticeBar::Private {
    QString text;
};

PluginNoticeBar::PluginNoticeBar(QWidget *parent) : QFrame(parent), d(new Private) { hide(); }
PluginNoticeBar::~PluginNoticeBar() = default;
void PluginNoticeBar::showFor(const std::vector<PluginLibrary::WorkspaceUse> &uses) { (void)uses; }
QString PluginNoticeBar::text() const { return d->text; }
void PluginNoticeBar::changeEvent(QEvent *event) { QFrame::changeEvent(event); }

} // namespace mirantepages
