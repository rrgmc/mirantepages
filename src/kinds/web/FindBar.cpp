#include "kinds/web/FindBar.h"

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QStyle>
#include <QToolButton>
#include <QWebEngineFindTextResult>
#include <QWebEnginePage>

namespace mirantepages {

namespace {

QToolButton *barButton(QWidget *parent, const QString &objectName, const QString &toolTip)
{
    auto *button = new QToolButton(parent);
    button->setObjectName(objectName);
    button->setToolTip(toolTip);
    button->setAutoRaise(true);
    return button;
}

} // namespace

FindBar::FindBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("findBar"));

    m_field = new QLineEdit(this);
    m_field->setObjectName(QStringLiteral("findField"));
    m_field->setPlaceholderText(tr("Find in page"));
    m_field->setClearButtonEnabled(true);
    m_field->installEventFilter(this);

    m_count = new QLabel(this);
    m_count->setObjectName(QStringLiteral("findCount"));

    m_previous = barButton(this, QStringLiteral("findPrevious"), tr("Previous match (Shift+Enter)"));
    m_previous->setArrowType(Qt::UpArrow);
    m_next = barButton(this, QStringLiteral("findNext"), tr("Next match (Enter)"));
    m_next->setArrowType(Qt::DownArrow);
    QToolButton *closeButton = barButton(this, QStringLiteral("findClose"), tr("Close (Escape)"));
    closeButton->setIcon(style()->standardIcon(QStyle::SP_TitleBarCloseButton, nullptr, this));

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(6, 2, 6, 2);
    layout->setSpacing(2);
    layout->addStretch(1);
    layout->addWidget(m_field);
    layout->addWidget(m_count);
    layout->addWidget(m_previous);
    layout->addWidget(m_next);
    layout->addWidget(closeButton);
    m_field->setMinimumWidth(200);

    connect(m_field, &QLineEdit::textChanged, this, [this] { find(false); });
    connect(m_previous, &QToolButton::clicked, this, &FindBar::findPrevious);
    connect(m_next, &QToolButton::clicked, this, &FindBar::findNext);
    connect(closeButton, &QToolButton::clicked, this, &FindBar::closeBar);

    hide();
}

void FindBar::setPage(QWebEnginePage *page)
{
    if (m_page == page)
        return;
    QObject::disconnect(m_resultConnection);
    m_page = page;
    m_count->clear();
    if (!page)
        return;
    m_resultConnection = connect(page, &QWebEnginePage::findTextFinished, this,
                                 [this](const QWebEngineFindTextResult &result) { showResult(result); });
    if (!isHidden() && !m_field->text().isEmpty())
        find(false);
}

void FindBar::openBar()
{
    show();
    m_field->setFocus(Qt::ShortcutFocusReason);
    m_field->selectAll();
    if (!m_field->text().isEmpty())
        find(false);
}

void FindBar::closeBar()
{
    hide();
    m_count->clear();
    // An empty text clears the highlight.
    if (m_page)
        m_page->findText(QString());
}

void FindBar::findNext() { find(false); }

void FindBar::findPrevious() { find(true); }

QString FindBar::countText() const { return m_count->text(); }

bool FindBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_field && event->type() == QEvent::KeyPress) {
        const auto *key = static_cast<QKeyEvent *>(event);
        switch (key->key()) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            find(key->modifiers().testFlag(Qt::ShiftModifier));
            return true;
        case Qt::Key_Escape:
            closeBar();
            return true;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void FindBar::find(bool backward)
{
    if (!m_page)
        return;
    const QString text = m_field->text();
    if (text.isEmpty()) {
        m_count->clear();
        m_page->findText(QString());
        return;
    }
    m_page->findText(text, backward ? QWebEnginePage::FindBackward : QWebEnginePage::FindFlags());
}

void FindBar::showResult(const QWebEngineFindTextResult &result)
{
    // Clearing the highlight also reports a result.
    if (isHidden() || m_field->text().isEmpty()) {
        m_count->clear();
        return;
    }
    if (result.numberOfMatches() == 0)
        m_count->setText(tr("No matches"));
    else
        m_count->setText(tr("%1 of %2").arg(result.activeMatch()).arg(result.numberOfMatches()));
}

} // namespace mirantepages
