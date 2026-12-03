#include <QApplication>
#include <QString>

#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // Имена задаются ДО создания окна: от них зависит путь
    // QStandardPaths::AppDataLocation, куда сохраняется session.txt.
    QCoreApplication::setOrganizationName(QStringLiteral("University"));
    QCoreApplication::setApplicationName(QStringLiteral("EventFilterDemo"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0"));
    QApplication::setStyle(QStringLiteral("Fusion"));

    qDebug().noquote() << QStringLiteral("[APP] запуск EventFilterDemo, Qt %1")
                              .arg(QString::fromLatin1(qVersion()));

    MainWindow window;
    window.show();

    // Цикл событий обязателен: именно он доставляет события фильтрам,
    // event() и обработчикам, а также активирует QShortcut.
    return app.exec();
}
