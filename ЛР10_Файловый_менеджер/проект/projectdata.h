#ifndef PROJECTDATA_H
#define PROJECTDATA_H

#include <QDateTime>
#include <QList>
#include <QString>

// Один элемент сквозного проекта (в этой работе — простая запись списка).
struct ProjectItem
{
    QString title;
    QString comment;
    int priority = 0;
    QDateTime created;
};

// Данные проекта и их сериализация в три формата: JSON, текст, бинарный.
//
// Это обычный класс данных: собственных сигналов, слотов и свойств нет,
// поэтому наследование от QObject и макрос Q_OBJECT не нужны.
class ProjectData
{
public:
    QList<ProjectItem> items;
    QString lastDirectory;

    // Каталог данных приложения (создаётся при необходимости).
    static QString storageDirectory();
    static QString defaultJsonPath();

    bool saveJson(const QString &path, QString *error = nullptr) const;
    bool loadJson(const QString &path, QString *error = nullptr);

    bool exportText(const QString &path, QString *error = nullptr) const;
    bool importText(const QString &path, QString *error = nullptr);

    bool saveBinary(const QString &path, QString *error = nullptr) const;
    bool loadBinary(const QString &path, QString *error = nullptr);

private:
    static void setError(QString *error, const QString &text);
};

#endif // PROJECTDATA_H
