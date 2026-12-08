#pragma once

#include <QDialog>

#include <memory>

namespace mirantepages {

// Picks a brand logo of BrandIcons: a search field above a list of logos with
// their names. Typing filters the list by name and slug, ignoring case and
// accents; the first match is selected. Return or a double click accepts the
// selected logo; OK is disabled while none is selected. See
// docs/ui.md#item-icons.
class LogoPicker : public QDialog {
    Q_OBJECT
public:
    // current, a slug, is selected and scrolled to when known.
    explicit LogoPicker(const QString &current = {}, QWidget *parent = nullptr);
    ~LogoPicker() override;

    QString slug() const;                    // the selected logo; empty for none
    void setFilter(const QString &text);     // for tests: types into the search field
    int shownCount() const;                  // for tests: the logos the filter shows

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
