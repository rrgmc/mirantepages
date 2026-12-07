// Adapted from mirante-modules notes/NotesView.cpp.
#include "kinds/markdown/MarkdownView.h"

#include "kinds/ItemContext.h"

namespace mirantepages {

// Stubs from task T0 of the M3 plan.
struct MarkdownView::Private {
    explicit Private(ItemContext &context)
        : context(context)
    {
    }
    ItemContext &context;
};

MarkdownView::MarkdownView(ItemContext &context, QWidget *parent)
    : ItemView(parent), d(std::make_unique<Private>(context))
{
}

MarkdownView::~MarkdownView() = default;

QWidget *MarkdownView::toolbar() const { return nullptr; }

void MarkdownView::configChanged() {}

bool MarkdownView::isEditing() const { return false; }

void MarkdownView::setEditing(bool) {}

void MarkdownView::flush() {}

QPlainTextEdit *MarkdownView::editor() const { return nullptr; }

QTextBrowser *MarkdownView::preview() const { return nullptr; }

} // namespace mirantepages
