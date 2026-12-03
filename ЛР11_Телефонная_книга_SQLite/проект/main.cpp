#include <QApplication>
#include <QDebug>
#include <QString>

#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // Имена определяют каталог данных, а значит и путь к файлу базы.
    // Задаются ДО создания окна: конструктор уже обращается к каталогу.
    QCoreApplication::setOrganizationName(QStringLiteral("University"));
    QCoreApplication::setApplicationName(QStringLiteral("PhoneBook"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0"));
    QApplication::setStyle(QStringLiteral("Fusion"));

    qDebug().noquote() << QStringLiteral("[APP] запуск PhoneBook, Qt %1")
                              .arg(QString::fromLatin1(qVersion()));

    MainWindow window;
    window.show();

    // Цикл событий необходим для работы представления и обработки действий.
    return app.exec();
}
