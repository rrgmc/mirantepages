// Adapted from mirante-core tests/web/tst_profile_manager.cpp, its main().
#pragma once

#include <QApplication>
#include <QByteArray>
#include <QCoreApplication>
#include <QTest>
#include <QtGlobal>

// The main() of a test that makes web pages. Qt WebEngine needs shared
// OpenGL contexts before the application exists, and tests run without a
// GPU. Use it instead of QTEST_MAIN, as MP_WEB_TEST_MAIN(TestClass).
#define MP_WEB_TEST_MAIN(TestClass)                                                   \
    int main(int argc, char *argv[])                                                  \
    {                                                                                 \
        QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);                   \
        if (qEnvironmentVariableIsEmpty("QTWEBENGINE_CHROMIUM_FLAGS"))                \
            qputenv("QTWEBENGINE_CHROMIUM_FLAGS", QByteArrayLiteral("--disable-gpu")); \
        QApplication app(argc, argv);                                                 \
        TestClass test;                                                               \
        return QTest::qExec(&test, argc, argv);                                       \
    }
