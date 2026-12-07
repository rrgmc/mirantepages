#pragma once

#include <QWidget>

#include <memory>

namespace mirantepages {

class KindRegistry;
class Model;

// The Inbox entries, read-only in M1.
class InboxView : public QWidget {
    Q_OBJECT
public:
    InboxView(const Model &model, const KindRegistry &kinds, QWidget *parent = nullptr);
    ~InboxView() override;
    int rowCount() const;
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
