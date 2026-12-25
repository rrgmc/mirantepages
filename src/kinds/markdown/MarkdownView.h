// Adapted from mirante-modules notes/NotesView.h.
#pragma once

#include "kinds/ItemView.h"

#include <memory>

class QPlainTextEdit;
class QTextBrowser;

namespace mirantepages {

class ItemContext;

// The view of a Markdown item, copied from Mirante's Notes view: an Edit
// and a Preview button in the toolbar, Ctrl+E to switch, a plain text editor
// with a fixed-width font, and a preview that loads nothing remote and opens
// a clicked link in a temporary tab. It opens in Preview when the note has
// text, else in Edit. See docs/item-kinds.md#markdown.
//
// The text is saved, as config.text and missing when empty, 800 ms after the
// last change, when the editor loses focus, when switching to Preview, on
// savePending(), and when the view is destroyed. A change from elsewhere
// replaces the text only when the view has no unsaved change.
class MarkdownView : public ItemView {
    Q_OBJECT
public:
    explicit MarkdownView(ItemContext &context, QWidget *parent = nullptr);
    ~MarkdownView() override;

    QWidget *toolbar() const override;
    void configChanged() override;
    // Takes the text size again, in the editor and the preview.
    void settingsChanged() override;
    // Saves an unsaved change now, and stops the wait for it.
    void savePending() override;
    // The editor or the preview, whichever shows.
    void focusBody() override;

    bool isEditing() const;
    void setEditing(bool editing);

    // For tests.
    QPlainTextEdit *editor() const;
    QTextBrowser *preview() const;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
