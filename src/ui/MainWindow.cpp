// Stub from task T0. Task T7 implements it.
#include "ui/MainWindow.h"

#include "core/DeviceSettings.h"
#include "core/Model.h"
#include "core/Store.h"
#include "kinds/KindRegistry.h"

#include <QWidget>

namespace mirantepages {

struct MainWindow::Private {
    Private(Model &model, Store &store, DeviceSettings &settings, const KindRegistry &kinds)
        : model(model), store(store), settings(settings), kinds(kinds)
    {
    }
    Model &model;
    Store &store;
    DeviceSettings &settings;
    const KindRegistry &kinds;
};

MainWindow::MainWindow(Model &model, Store &store, DeviceSettings &settings, const KindRegistry &kinds,
                       QWidget *parent)
    : QMainWindow(parent), d(std::make_unique<Private>(model, store, settings, kinds))
{
    setWindowTitle(tr("Mirante Pages"));
    setCentralWidget(new QWidget(this));
}

MainWindow::~MainWindow() = default;

bool MainWindow::openWorkspace(const QString &path) { return d->store.open(path).opened; }
void MainWindow::openSampleWorkspace() { d->store.open(QStringLiteral(":/sample")); }
QString MainWindow::workspace() const { return d->store.dir(); }

void MainWindow::openTabGroup(const QString &, const QString &) {}
void MainWindow::openInbox() {}
void MainWindow::closeTab(const QString &) {}
QStringList MainWindow::openTabs() const { return {}; }
QString MainWindow::currentTab() const { return {}; }

Sidebar *MainWindow::sidebar() const { return nullptr; }
TopTabBar *MainWindow::topTabBar() const { return nullptr; }
TabGroupView *MainWindow::tabGroupView(const QString &) const { return nullptr; }
QString MainWindow::warningText() const { return {}; }

void MainWindow::closeEvent(QCloseEvent *event) { QMainWindow::closeEvent(event); }
void MainWindow::changeEvent(QEvent *event) { QMainWindow::changeEvent(event); }

} // namespace mirantepages
