// Adapted from mirante-core src/ui/DetachedWindow.cpp.
#include "ui/DetachedWindow.h"

#include "ui/TabArea.h"

#include <QCloseEvent>

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
DetachedWindow::DetachedWindow(PageServices &services, QWidget *parent)
    : QMainWindow(parent)
{
    m_area = new TabArea(services, false, this);
    setCentralWidget(m_area);
}

DetachedWindow::~DetachedWindow() = default;

TabArea *DetachedWindow::tabArea() const { return m_area; }

void DetachedWindow::closeEvent(QCloseEvent *event)
{
    emit closed();
    QMainWindow::closeEvent(event);
}

} // namespace mirantepages
