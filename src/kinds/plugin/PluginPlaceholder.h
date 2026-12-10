#pragma once

#include <QString>
#include <QWidget>

#include <functional>
#include <memory>

namespace mirantepages {

// What a plugin tab shows when its plugin does not run: the plugin's name, or
// its id, a line that says why, and at most one button, such as Plugins…,
// Settings… or Get New Version. It has ItemPlaceholder's look. Every label is
// plain text, since names come from plugins and synced files.
class PluginPlaceholder : public QWidget {
    Q_OBJECT
public:
    explicit PluginPlaceholder(QWidget *parent = nullptr);
    ~PluginPlaceholder() override;

    void setName(const QString &name);
    void setReason(const QString &reason);
    // The button's text and what it does; an empty text hides it.
    void setAction(const QString &text, std::function<void()> action);

    QString name() const;
    QString reason() const;
    QString actionText() const;   // empty when hidden
    void trigger();               // for tests: as a click on the button

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
