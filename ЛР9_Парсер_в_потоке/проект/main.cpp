#include <QApplication>
#include <QDebug>
#include <QString>

#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // Имена определяют каталог данных приложения (QStandardPaths).
    QCoreApplication::setOrganizationName(QStringLiteral("University"));
    QCoreApplication::setApplicationName(QStringLiteral("FileParserDemo"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0"));
    QApplication::setStyle(QStringLiteral("Fusion"));

    qDebug().noquote() << QStringLiteral("[APP] запуск FileParserDemo, Qt %1")
                              .arg(QString::fromLatin1(qVersion()));

    MainWindow window;
    window.show();

    // Цикл событий GUI-потока: без него не придут ни queued-сигналы
    // прогресса, ни события ввода. Рабочий поток имеет СВОЙ цикл —
    // его запускает QThread::start().
    return app.exec();
}
