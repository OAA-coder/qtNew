#ifndef TRANSACTIONMODEL_H
#define TRANSACTIONMODEL_H

#include <QAbstractListModel>
#include <QDateTime>
#include <QList>
#include <QString>

#include "expense.h"

class Database;

// Единственный источник данных о расходах. Модель ничего не знает про
// пиксели: представление и делегат запрашивают у неё роли и слушают сигналы.
class TransactionModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        CategoryRole = Qt::UserRole + 1,
        AmountRole,
        DateTimeRole,
        NoteRole,
        ArchivedRole
    };
    Q_ENUM(Role)

    explicit TransactionModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value,
                 int role = Qt::EditRole) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    bool removeRows(int row, int count, const QModelIndex &parent = QModelIndex()) override;

    double budget() const { return m_budget; }
    void setBudget(double budget);

    double total() const;
    double remaining() const { return m_budget - total(); }
    int archivedCount() const;
    int activeCount() const { return rowCount() - archivedCount(); }

    const Expense &expenseAt(int row) const;

    bool addExpense(const QString &category, double amount,
                    const QDateTime &dateTime, const QString &note);
    // Пакетная вставка: импорт из CSV добавляет тысячи строк одним
    // beginInsertRows, а не по одной — иначе view и прокси захлебнутся.
    bool addExpenses(const QList<Expense> &expenses);
    void setArchived(int row, bool archived);
    void clear();

    // Сериализация переехала в ProjectStorage (этап 10): модель больше не
    // знает про JSON/файлы, а отдаёт данные и принимает готовый список.
    const QList<Expense> &expenses() const { return m_expenses; }
    int nextId() const { return m_nextId; }

    // Этап 11: источник истины — SQLite. Модель держит кэш строк для
    // представления, но каждая правка пишется в базу.
    void setDatabase(Database *database);
    bool loadFromDatabase();
    Database *database() const { return m_db; }

    void replaceAll(const QList<Expense> &expenses, double budget, int nextId);

signals:
    void budgetChanged(double budget);
    void totalsChanged(double spent, double remaining);
    void expenseAdded(const QString &category, double amount, double remaining);
    void expensesImported(int count);
    void errorOccurred(const QString &message);

private:
    double m_budget = 10000.0;
    QList<Expense> m_expenses;
    int m_nextId = 1;
    Database *m_db = nullptr;
};

#endif // TRANSACTIONMODEL_H
