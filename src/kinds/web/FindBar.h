#pragma once

#include <QPointer>
#include <QWidget>

class QLabel;
class QLineEdit;
class QToolButton;
class QWebEnginePage;
class QWebEngineFindTextResult;

namespace mirantepages {

// The find bar above a web page, as Chrome's: a field, Previous, Next, the
// match count and a close button. Typing finds as the text changes; Enter
// finds the next match, Shift+Enter the previous one, and Escape closes the
// bar and clears the highlight.
class FindBar : public QWidget {
    Q_OBJECT
public:
    explicit FindBar(QWidget *parent = nullptr);

    // The page to search, or nullptr while the view is unloaded.
    void setPage(QWebEnginePage *page);

    // Shows the bar with its text selected and focused.
    void openBar();
    // Hides the bar and clears the highlight.
    void closeBar();

    void findNext();
    void findPrevious();

    // For tests.
    QLineEdit *field() const { return m_field; }
    QString countText() const;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void find(bool backward);
    void showResult(const QWebEngineFindTextResult &result);

    QPointer<QWebEnginePage> m_page;
    QMetaObject::Connection m_resultConnection;
    QLineEdit *m_field = nullptr;
    QToolButton *m_previous = nullptr;
    QToolButton *m_next = nullptr;
    QLabel *m_count = nullptr;
};

} // namespace mirantepages
