// Adapted from mirante-core src/ui/ColourChooser.h.
#pragma once

#include <QString>
#include <QStringList>
#include <QWidget>

#include <memory>

namespace mirantepages {

// A row of colour swatches: a palette, the group colours by default, a swatch for a colour
// outside it, and "Other…", which opens QColorDialog. With allowNone it also
// offers "None" first, for no colour. Used by GroupDialog, TaskDialog and
// SettingsDialog.
class ColourChooser : public QWidget {
    Q_OBJECT
public:
    ColourChooser(bool allowNone, const QString &dialogTitle, QWidget *parent = nullptr);
    // palette holds at least one "#rrggbb" in lower case.
    ColourChooser(bool allowNone, const QString &dialogTitle, const QStringList &palette, QWidget *parent = nullptr);
    ~ColourChooser() override;
    // The chosen colour as "#rrggbb" in lower case, or empty for none.
    QString colour() const;
    // Shows colour as chosen. Empty means none, if allowed; an invalid colour is ignored.
    void setColour(const QString &colour);
signals:
    void colourChosen(const QString &colour);   // the user chose a colour, or none
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
