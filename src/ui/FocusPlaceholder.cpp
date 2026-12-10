#include "ui/FocusPlaceholder.h"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace mirantepages {

// The label is named "focusText" and the button "showInFocusButton", for tests.
FocusPlaceholder::FocusPlaceholder(const QString &focusGroupId, const QString &name, QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("focusPlaceholder"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(12);
    layout->addStretch(1);
    m_label = new QLabel(this);
    m_label->setObjectName(QStringLiteral("focusText"));
    m_label->setAlignment(Qt::AlignCenter);
    m_label->setWordWrap(true);
    m_label->setTextFormat(Qt::PlainText);
    m_label->setEnabled(false);   // dimmed, as the area's empty state
    layout->addWidget(m_label);
    m_button = new QPushButton(tr("Show in Focus"), this);
    m_button->setObjectName(QStringLiteral("showInFocusButton"));
    layout->addWidget(m_button, 0, Qt::AlignHCenter);
    layout->addStretch(1);
    connect(m_button, &QPushButton::clicked, this, [this] { emit showInFocusRequested(m_focusGroupId); });
    setFocusGroup(focusGroupId, name);
}

QString FocusPlaceholder::focusGroupId() const { return m_focusGroupId; }

void FocusPlaceholder::setFocusGroup(const QString &focusGroupId, const QString &name)
{
    m_focusGroupId = focusGroupId;
    m_label->setText(tr("Open in Focus › %1").arg(name));
}

QString FocusPlaceholder::text() const { return m_label->text(); }

} // namespace mirantepages
