#include "kinds/plugin/PluginPlaceholder.h"

namespace mirantepages {

// Part D fills this in.

struct PluginPlaceholder::Private {
    QString name, reason, actionText;
    std::function<void()> action;
};

PluginPlaceholder::PluginPlaceholder(QWidget *parent) : QWidget(parent), d(new Private) {}
PluginPlaceholder::~PluginPlaceholder() = default;
void PluginPlaceholder::setName(const QString &name) { d->name = name; }
void PluginPlaceholder::setReason(const QString &reason) { d->reason = reason; }

void PluginPlaceholder::setAction(const QString &text, std::function<void()> action)
{
    d->actionText = text;
    d->action = std::move(action);
}

QString PluginPlaceholder::name() const { return d->name; }
QString PluginPlaceholder::reason() const { return d->reason; }
QString PluginPlaceholder::actionText() const { return d->actionText; }

void PluginPlaceholder::trigger()
{
    if (d->action)
        d->action();
}

} // namespace mirantepages
