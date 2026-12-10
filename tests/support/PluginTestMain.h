// The main() of a test that makes plugin pages, and a snapshot read from a
// test folder. A header only: tests/support/*.cpp files are compiled into
// every test, and most tests do not link mp_web.
#pragma once

#include "plugins/PluginSnapshot.h"
#include "web/PluginScheme.h"

#include "WebTestMain.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QTest>

#include <memory>

// A snapshot of every file under dir, by its name relative to dir, without
// the archive rules. The tests build snapshots so, since they do not test
// the readers.
inline mirantepages::PluginSnapshotPtr mpPluginTestSnapshot(const QString &dir, const QString &id,
                                                            const QString &entry = QStringLiteral("index.html"))
{
    auto snapshot = std::make_shared<mirantepages::PluginSnapshot>();
    snapshot->source = mirantepages::PluginSnapshot::Source::Debugging;
    snapshot->path = dir;
    snapshot->manifest.id = id;
    snapshot->manifest.name = id;
    snapshot->manifest.entry = entry;
    const QDir root(dir);
    QDirIterator it(dir, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        QFile file(path);
        if (file.open(QIODevice::ReadOnly))
            snapshot->files[root.relativeFilePath(path)] = file.readAll();
    }
    return snapshot;
}

// As MP_WEB_TEST_MAIN, and registers the scheme mirante-plugin before the
// application exists, as QWebEngineUrlScheme requires.
#define MP_PLUGIN_TEST_MAIN(TestClass)                                              \
    int main(int argc, char *argv[])                                                \
    {                                                                               \
        mirantepages::plugins::registerScheme();                                    \
        QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);                 \
        if (qEnvironmentVariableIsEmpty("QTWEBENGINE_CHROMIUM_FLAGS"))              \
            qputenv("QTWEBENGINE_CHROMIUM_FLAGS", mpWebTestChromiumFlags());        \
        QApplication app(argc, argv);                                               \
        TestClass test;                                                             \
        return QTest::qExec(&test, argc, argv);                                     \
    }
