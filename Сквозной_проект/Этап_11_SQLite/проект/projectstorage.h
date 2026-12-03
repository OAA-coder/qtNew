#ifndef PROJECTSTORAGE_H
#define PROJECTSTORAGE_H

#include <QList>
#include <QString>

#include "expense.h"

// Хранилище проекта (этап 10, по мотивам ЛР10).
//
// Сериализация вынесена из TransactionModel: модель отвечает за строки и
// сигналы, а файлы — за это класс. Три формата: JSON (основной), текст
// (читаемый отчёт) и бинарный (резервная копия с магическим числом).
class ProjectStorage
{
public:
    struct Snapshot
    {
        QList<Expense> expenses;
        double budget = 10000.0;
        int nextId = 1;
    };

    static QString storageDirectory();       // QStandardPaths::AppDataLocation
    static QString defaultProjectPath();     // …/finance_project.json
    static QString reportsDirectory();       // …/reports
    static QString timestampedPath(const QString &directory,
                                   const QString &prefix,
                                   const QString &suffix);

    static bool saveJson(const QString &path, const Snapshot &data,
                         QString *error = nullptr);
    static bool loadJson(const QString &path, Snapshot *data,
                         QString *error = nullptr);

    static bool exportText(const QString &path, const Snapshot &data,
                           QString *error = nullptr);

    static bool saveBinary(const QString &path, const Snapshot &data,
                           QString *error = nullptr);
    static bool loadBinary(const QString &path, Snapshot *data,
                           QString *error = nullptr);

private:
    static void setError(QString *error, const QString &text);
};

#endif // PROJECTSTORAGE_H
