#pragma once

#include <QString>
#include <QWidget>

#include <memory>

namespace mirantepages {

// The nine Chrome tab group colours as checkable ColourDot swatches, in the
// order of tabgroupcolours::names(), then a swatch for a "#rrggbb" colour
// and "Other…", which opens QColorDialog. One is always chosen, except for an
// unknown colour name, which shows none chosen and is kept until the user
// chooses one.
class TabGroupColourChooser : public QWidget {
    Q_OBJECT
public:
    explicit TabGroupColourChooser(QWidget *parent = nullptr);
    ~TabGroupColourChooser() override;
    QString colour() const;                 // a name, such as "blue", "#rrggbb", or the unknown name given
    void setColour(const QString &colour);  // as if chosen; any name or "#rrggbb"
signals:
    void colourChosen(const QString &colour);
private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mirantepages
