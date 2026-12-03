#ifndef DATABASE_H
#define DATABASE_H

#include <QList>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>

#include "expense.h"

// Слой доступа к SQLite (этап 11, по мотивам ЛР11).
//
// Именованное соединение: модель и диалог SQL получают его по имени.
// Класс не QObject: сигналов/слотов/свойств не вводит.
class Database
{
public:
    explicit Database(const QString &connectionName = QStringLiteral("financetracker"));
    ~Database();

    bool open(QString *error = nullptr);
    bool ensureSchema(QString *error = nullptr);

    bool loadAll(QList<Expense> *expenses, double *budget, QString *error = nullptr) const;
    int expenseCount() const;

    bool addExpense(const Expense &expense, QString *error = nullptr);
    bool updateExpense(const Expense &expense, QString *error = nullptr);
    bool removeExpenses(const QList<int> &ids, QString *error = nullptr);
    bool clearExpenses(QString *error = nullptr);

    // Пакетная вставка в одной транзакции: либо все строки, либо ни одной.
    // Используется импортом CSV и миграцией из JSON.
    bool bulkInsert(const QList<Expense> &expenses, QString *error = nullptr);

    // Полная замена содержимого (загрузка BIN-копии) в транзакции.
    bool replaceAll(const QList<Expense> &expenses, double budget, QString *error = nullptr);

    bool saveBudget(double budget, QString *error = nullptr);

    QSqlDatabase connection() const;
    QString connectionName() const { return m_name; }
    QString path() const { return m_path; }
    static QString defaultPath();

private:
    Q_DISABLE_COPY(Database)

    static void setError(QString *error, const QString &text);
    bool writeSettings(double budget, QString *error);

    QString m_name;
    QString m_path;
};

#endif // DATABASE_H
