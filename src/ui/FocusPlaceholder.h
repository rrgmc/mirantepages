#pragma once

#include <QString>
#include <QWidget>

class QLabel;
class QPushButton;

namespace mirantepages {

// What a tab group shows in the tab of an item whose page is in a focus tab
// group: "Open in Focus › Name" and a Show in Focus button, centred. The
// tab keeps the item's title and icon. See docs/ui.md#focus and decision 0055.
class FocusPlaceholder : public QWidget {
    Q_OBJECT
public:
    FocusPlaceholder(const QString &focusGroupId, const QString &name, QWidget *parent = nullptr);

    QString focusGroupId() const;
    // The item moved to another focus tab group, or it was renamed.
    void setFocusGroup(const QString &focusGroupId, const QString &name);
    QString text() const;   // as the label shows it

signals:
    void showInFocusRequested(const QString &focusGroupId);

private:
    QString m_focusGroupId;
    QLabel *m_label = nullptr;
    QPushButton *m_button = nullptr;
};

} // namespace mirantepages
