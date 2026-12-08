#include "TestRegistry.h"

#include <QDir>
#include <QSettings>

namespace mirantepages::test {

namespace {

const QString parentKey = QStringLiteral("HKEY_CURRENT_USER\\Software");
const QString testsKeyName = QStringLiteral("rrgmc-mirantepages-tests");

QString testsKey() { return parentKey + QLatin1Char('\\') + testsKeyName; }

} // namespace

QString testRegistryKey(const QString &name) { return testsKey() + QLatin1Char('\\') + name; }

void removeTestRegistryKey(const QString &name)
{
    bool empty = false;
    {
        QSettings tests(testsKey(), QSettings::NativeFormat);
        tests.remove(name);
        tests.sync();
        empty = tests.childGroups().isEmpty() && tests.childKeys().isEmpty();
    }
    if (empty) {
        QSettings parent(parentKey, QSettings::NativeFormat);
        parent.remove(testsKeyName);
        parent.sync();
    }
}

bool pointRegistryKeyAt(const QString &key, const QString &manifestPath)
{
    QSettings settings(key, QSettings::NativeFormat);
    settings.setValue(QStringLiteral("Default"), QDir::toNativeSeparators(manifestPath));
    settings.sync();
    return settings.status() == QSettings::NoError;
}

} // namespace mirantepages::test
