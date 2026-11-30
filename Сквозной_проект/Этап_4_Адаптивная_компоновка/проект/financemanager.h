#ifndef FINANCEMANAGER_H
#define FINANCEMANAGER_H

#include <QList>
#include <QObject>
#include <QString>

#include "expense.h"

// Ядро проекта: хранит бюджет и список расходов, не зная ничего про UI.
// Этап 1 (ЛР1): QObject + Q_OBJECT + собственные сигналы и слоты,
// Q_PROPERTY и вызов слотов через QMetaObject::invokeMethod().
class FinanceManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(double budget READ budget WRITE setBudget NOTIFY budgetChanged)
    Q_PROPERTY(double spent READ spent NOTIFY spentChanged)
    Q_PROPERTY(int expenseCount READ count NOTIFY expensesChanged)

public:
    explicit FinanceManager(QObject *parent = nullptr);

    double budget() const { return m_budget; }
    double spent() const;
    double remaining() const { return m_budget - spent(); }
    int count() const { return static_cast<int>(m_expenses.size()); }

    const QList<Expense> &expenses() const { return m_expenses; }
    const Expense *findExpense(int id) const;

    QString report() const;

    // Сохранение/загрузка в JSON. Ошибка возвращается через errorMessage,
    // чтобы UI мог показать её пользователю, а не падать.
    bool saveToFile(const QString &filePath, QString *errorMessage = nullptr) const;
    bool loadFromFile(const QString &filePath, QString *errorMessage = nullptr);


public slots:
    void setBudget(double budget);
    void addExpense(const QString &category, double amount);
    void addExpense(const QString &category, double amount, const QString &note);
    void addExpenseAt(const QString &category, double amount,
                      const QDateTime &dateTime, const QString &note);
    bool removeExpense(int id);
    bool setArchived(int id, bool archived);
    void clearExpenses();
    void reset();
    void requestReport();

signals:
    void budgetChanged(double budget);
    void spentChanged(double spent);
    void expensesChanged(int count);
    void expenseAdded(int id, const QString &category, double amount, double remaining);
    void expenseRemoved(int id);
    void expenseArchived(int id, bool archived);
    void expensesCleared();
    void errorOccurred(const QString &message);
    void reportReady(const QString &text);

private:
    int findIndexById(int id) const;

    double m_budget = 10000.0;
    QList<Expense> m_expenses;
    int m_nextId = 1;
};

#endif // FINANCEMANAGER_H
