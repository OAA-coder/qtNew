#include <QApplication>
#include <QByteArray>
#include <QDebug>
#include <QString>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

#include "mainwindow.h"

#ifdef Q_OS_WIN
static void utf8MessageHandler(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    QByteArray utf8 = msg.toUtf8();
    utf8.append('\n');
    HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD written = 0;
    WriteConsoleA(handle, utf8.constData(), static_cast<DWORD>(utf8.size()), &written, nullptr);
    if (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg)
        OutputDebugStringA(utf8.constData());
}
#endif

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    qInstallMessageHandler(utf8MessageHandler);
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("ShapeEditor"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0"));
    QCoreApplication::setOrganizationName(QStringLiteral("Lab6"));
    QApplication::setStyle(QStringLiteral("Fusion"));

    qDebug().noquote() << QStringLiteral("[APP] запуск ShapeEditor, Qt %1").arg(qVersion());

    MainWindow window;
    window.show();

    // Цикл событий обязателен: именно он доставляет mouse-события
    // и выполняет запланированные update() -> paintEvent().
    return app.exec();
}
