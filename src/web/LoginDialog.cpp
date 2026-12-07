// Adapted from mirante-core src/web/LoginDialog.cpp.
#include "web/LoginDialog.h"

#include "web/WebPage.h"

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
struct LoginDialog::Private {
    WebPage *page = nullptr;
};

LoginDialog::LoginDialog(QWebEngineProfile *, const QSize &, QWidget *parent)
    : QDialog(parent), d(std::make_unique<Private>())
{
}

LoginDialog::~LoginDialog() = default;

WebPage *LoginDialog::page() const { return d->page; }

QSize loginDialogSize(const QSize &requested, const QSize &) { return requested; }

} // namespace mirantepages
