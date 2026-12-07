#pragma once

#include <QFrame>
#include <QString>

#include <memory>

namespace mirantepages {

// The bar that offers to undo a removal: the text, such as "Removed
// 'Notes'.", an Undo button and a close button. Dark text on amber, with no
// frame, as docs/ui.md#look says. It hides itself after ten seconds. See
// decision 0016.
class UndoBar : public QFrame {
    Q_OBJECT
public:
    explicit UndoBar(QWidget *parent = nullptr);
    ~UndoBar() override;
    void showMessage(const QString &text);   // shows the bar and restarts the time
    QString text() const;
    void setTimeout(int ms);                 // 10000 by default; for tests
signals:
    void undoRequested();                    // Undo was clicked; the bar hides
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
