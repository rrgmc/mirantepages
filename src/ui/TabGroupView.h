#pragma once

#include <QString>
#include <QWidget>

#include <memory>

class QEvent;

namespace mirantepages {

class KindRegistry;
class Model;
class TabStrip;

// One open tab group: its TabStrip in a tinted header, then one view per item.
class TabGroupView : public QWidget {
    Q_OBJECT
public:
    TabGroupView(const Model &model, const KindRegistry &kinds, const QString &tabGroupId,
                 QWidget *parent = nullptr);
    ~TabGroupView() override;
    QString tabGroupId() const;
    QString currentItemId() const;
    void setCurrentItem(const QString &itemId);
    TabStrip *strip() const;
    QWidget *header() const;
    QWidget *viewOf(const QString &itemId) const;   // nullptr if absent
signals:
    void currentItemChanged(const QString &itemId);
    void tabGroupChanged();   // name or colour: the window updates the top tab
    void tabGroupRemoved();   // gone from the model: the window closes the top tab
protected:
    void changeEvent(QEvent *event) override;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
