#include <QApplication>
#include <QDebug>
#include <QString>

#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // Имена задаются ДО создания окна: от них зависит путь AppDataLocation,
    // а конструктор окна уже обращается к каталогу данных.
    QCoreApplication::setOrganizationName(QStringLiteral("University"));
    QCoreApplication::setApplicationName(QStringLiteral("FileManagerDemo"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0"));
    QApplication::setStyle(QStringLiteral("Fusion"));

    qDebug().noquote() << QStringLiteral("[APP] запуск FileManagerDemo, Qt %1")
                              .arg(QString::fromLatin1(qVersion()));

    MainWindow window;
    window.show();

    // Цикл событий необходим: без него не доставляются ни сигналы
    // наблюдателя, ни события интерфейса.
    return app.exec();
}
