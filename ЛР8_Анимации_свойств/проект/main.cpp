#include <QApplication>
#include <QDebug>
#include <QString>

#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName(QStringLiteral("University"));
    QCoreApplication::setApplicationName(QStringLiteral("AnimationDemo"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0"));
    QApplication::setStyle(QStringLiteral("Fusion"));

    qDebug().noquote() << QStringLiteral("[APP] запуск AnimationDemo, Qt %1")
                              .arg(QString::fromLatin1(qVersion()));

    MainWindow window;
    window.show();

    // Цикл событий обязателен: именно в нём живёт единый таймер анимаций.
    // Без app.exec() не тикнет ни одна QPropertyAnimation.
    return app.exec();
}
