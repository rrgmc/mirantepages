// Adapted from mirante-core src/ui/DetachedWindow.cpp.
#include "ui/DetachedWindow.h"

#include "Version.h"
#include "ui/TabArea.h"

#include <QCloseEvent>
#include <QSignalBlocker>

namespace mirantepages {

namespace {

// The size of a window placed by nobody.
constexpr int defaultWidth = 1000;
constexpr int defaultHeight = 700;

} // namespace

DetachedWindow::DetachedWindow(PageServices &services, QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral(MP_APP_NAME));
    resize(defaultWidth, defaultHeight);
    setMinimumSize(480, 320);
    m_area = new TabArea(services, false, this);
    m_area->setObjectName(QStringLiteral("tabArea"));
    setCentralWidget(m_area);

    // The area's title is its current tab's text.
    connect(m_area, &QWidget::windowTitleChanged, this, [this](const QString &title) {
        setWindowTitle(title.isEmpty() ? QStringLiteral(MP_APP_NAME)
                                       : tr("%1 - %2").arg(title, QStringLiteral(MP_APP_NAME)));
    });
    // The last tab closed or moved away. Queued, since the tab may be leaving
    // from inside one of this window's own signals.
    connect(
        m_area, &TabArea::emptied, this,
        [this] {
            if (m_area->openTabs().isEmpty())
                close();
        },
        Qt::QueuedConnection);
}

DetachedWindow::~DetachedWindow() = default;

TabArea *DetachedWindow::tabArea() const { return m_area; }

// Closing the window closes its tab groups (decision 0027). The area's
// signals are blocked meanwhile: the main window saves once, on closed().
void DetachedWindow::closeEvent(QCloseEvent *event)
{
    {
        const QSignalBlocker blocker(m_area);
        m_area->closeAll();
    }
    event->accept();
    QMainWindow::closeEvent(event);
    emit closed();
}

} // namespace mirantepages
