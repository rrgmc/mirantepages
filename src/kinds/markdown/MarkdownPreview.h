// Adapted from mirante-core src/module_api/mirante/widgets/MarkdownView.h.
#pragma once

#include <QTextBrowser>
#include <QUrl>

#include <functional>

namespace mirantepages {

// The read-only view of a note's Markdown, with GitHub's tables, task lists,
// strikethrough and autolinks. It loads nothing: an image shows as nothing,
// so a note cannot call out or read a local file. A link to an anchor
// scrolls to it; any other link goes to linkClicked.
//
// Unlike Mirante's, it has no image fetcher and opens no link itself.
class MarkdownPreview : public QTextBrowser {
public:
    explicit MarkdownPreview(QWidget *parent = nullptr);

    // Shows markdown. The scroll position is kept when the text is the same
    // as before.
    void setMarkdownText(const QString &markdown);
    QString markdownText() const { return m_text; }
    // Sets the font and shows the text again: Qt gives code the size of the
    // font at the time it reads the Markdown. The scroll position is kept.
    void setTextFont(const QFont &font);

    // Called with each clicked link that is not an anchor in the note.
    std::function<void(const QUrl &link)> linkClicked;

protected:
    QVariant loadResource(int type, const QUrl &name) override;

private:
    void openLink(const QUrl &link);
    void render();

    QString m_text;
    QString m_prepared;   // m_text as given to Qt
};

} // namespace mirantepages
