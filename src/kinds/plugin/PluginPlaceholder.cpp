#include "kinds/plugin/PluginPlaceholder.h"

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace mirantepages {

namespace {

// As ItemPlaceholder's labels: centred, wrapped, plain text and selectable.
// mp_kinds cannot include mp_ui, so the look is copied, not shared.
QLabel *addLabel(QVBoxLayout *layout, const QString &name)
{
    auto *label = new QLabel;
    label->setObjectName(name);
    label->setAlignment(Qt::AlignCenter);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(label);
    return label;
}

} // namespace

struct PluginPlaceholder::Private {
    QLabel *name = nullptr;
    QLabel *reason = nullptr;
    QPushButton *button = nullptr;
    std::function<void()> action;
};

// Centred lines as ItemPlaceholder's: the name, larger and bold, the
// reason, and the button below them. The labels are named "pluginName" and
// "pluginReason", and the button "pluginAction", for tests.
PluginPlaceholder::PluginPlaceholder(QWidget *parent) : QWidget(parent), d(new Private)
{
    setObjectName(QStringLiteral("pluginPlaceholder"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->addStretch(1);
    d->name = addLabel(layout, QStringLiteral("pluginName"));
    QFont font = d->name->font();
    font.setBold(true);
    font.setPointSizeF(font.pointSizeF() * 1.25);
    d->name->setFont(font);
    d->reason = addLabel(layout, QStringLiteral("pluginReason"));

    d->button = new QPushButton(this);
    d->button->setObjectName(QStringLiteral("pluginAction"));
    d->button->setAutoDefault(false);
    d->button->hide();
    connect(d->button, &QPushButton::clicked, this, [this] { trigger(); });
    auto *row = new QHBoxLayout;
    row->addStretch(1);
    row->addWidget(d->button);
    row->addStretch(1);
    layout->addSpacing(8);
    layout->addLayout(row);
    layout->addStretch(1);
}

PluginPlaceholder::~PluginPlaceholder() = default;

void PluginPlaceholder::setName(const QString &name) { d->name->setText(name); }

void PluginPlaceholder::setReason(const QString &reason)
{
    d->reason->setText(reason);
    d->reason->setVisible(!reason.isEmpty());
}

void PluginPlaceholder::setAction(const QString &text, std::function<void()> action)
{
    d->button->setText(text);
    d->button->setVisible(!text.isEmpty());
    d->action = text.isEmpty() ? std::function<void()>() : std::move(action);
}

QString PluginPlaceholder::name() const { return d->name->text(); }
QString PluginPlaceholder::reason() const { return d->reason->text(); }
QString PluginPlaceholder::actionText() const { return d->button->text(); }

void PluginPlaceholder::trigger()
{
    // A copy: the action may change the placeholder, and with it d->action.
    if (const std::function<void()> action = d->action)
        action();
}

} // namespace mirantepages
