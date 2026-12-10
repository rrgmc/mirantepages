#pragma once

#include "plugins/PluginLibrary.h"

#include <QFrame>

#include <memory>
#include <vector>

class QEvent;

namespace mirantepages {

// The bar that says, once per opening of a workspace, which of its plugins
// are missing or out of date on this computer: "This workspace uses plugins
// that are missing or out of date on this computer: Notes board." It has
// Plugins… and a close button, and looks like UpdateBar. See
// docs/research/plugin-system.md#what-it-is-used-for.
class PluginNoticeBar : public QFrame {
    Q_OBJECT
public:
    explicit PluginNoticeBar(QWidget *parent = nullptr);
    ~PluginNoticeBar() override;

    // Shows the bar when any use is Not installed or Older, naming them in
    // the list's order; hides it otherwise.
    void showFor(const std::vector<PluginLibrary::WorkspaceUse> &uses);
    QString text() const;

signals:
    void pluginsRequested();

protected:
    void changeEvent(QEvent *event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
