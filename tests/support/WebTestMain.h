// Adapted from mirante-core tests/web/tst_profile_manager.cpp, its main().
#pragma once

#include <QApplication>
#include <QByteArray>
#include <QCoreApplication>
#include <QLibraryInfo>
#include <QTest>
#include <QtGlobal>

// The Chromium flags of a test that makes web pages, unless
// QTWEBENGINE_CHROMIUM_FLAGS gives others. Tests run without a GPU. A debug
// build of Qt WebEngine, which a Debug build links on Windows, fails its own
// checks with either --disable-gpu (gpuInfo.IsInitialized()) or the GPU on
// (m_scopedOverlayReadAccess) once a page is shown offscreen, so it gets the
// GPU process with software compositing instead.
inline QByteArray mpWebTestChromiumFlags()
{
    return QLibraryInfo::isDebugBuild() ? QByteArrayLiteral("--disable-gpu-compositing")
                                        : QByteArrayLiteral("--disable-gpu");
}

// The main() of a test that makes web pages. Qt WebEngine needs shared
// OpenGL contexts before the application exists. Use it instead of
// QTEST_MAIN, as MP_WEB_TEST_MAIN(TestClass).
#define MP_WEB_TEST_MAIN(TestClass)                                                 \
    int main(int argc, char *argv[])                                                \
    {                                                                               \
        QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);                 \
        if (qEnvironmentVariableIsEmpty("QTWEBENGINE_CHROMIUM_FLAGS"))              \
            qputenv("QTWEBENGINE_CHROMIUM_FLAGS", mpWebTestChromiumFlags());        \
        QApplication app(argc, argv);                                               \
        TestClass test;                                                             \
        return QTest::qExec(&test, argc, argv);                                     \
    }
