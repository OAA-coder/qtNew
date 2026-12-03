#include <QApplication>
#include <QByteArray>
#include <QLocale>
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

// Точка входа GUI: QApplication обязателен для цикла событий, а Fusion
// даёт одинаковый вид на Linux и Windows (важно для скриншотов).
int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    qInstallMessageHandler(utf8MessageHandler);
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    QApplication app(argc, argv);
    QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Russia));
    QApplication::setApplicationName(QStringLiteral("FinanceTracker"));
    QApplication::setOrganizationName(QStringLiteral("Student"));
    QApplication::setStyle(QStringLiteral("Fusion"));

    MainWindow window;
    window.show();
    return app.exec();
}
