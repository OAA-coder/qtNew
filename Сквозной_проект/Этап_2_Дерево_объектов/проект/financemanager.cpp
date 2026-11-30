#include "financemanager.h"

#include <QStringList>

#include "format.h"

#include <cmath>

FinanceManager::FinanceManager(QObject *parent)
    : QObject(parent)
{
    m_expenses.reserve(32);
}

double FinanceManager::spent() const
{
    double total = 0.0;
    for (const Expense &expense : m_expenses)
        total += expense.amount;
    return total;
}

const Expense *FinanceManager::findExpense(int id) const
{
    const int index = findIndexById(id);
    return index >= 0 ? &m_expenses.at(index) : nullptr;
}

void FinanceManager::setBudget(double budget)
{
    if (!std::isfinite(budget) || budget <= 0.0) {
        emit errorOccurred(QStringLiteral("Бюджет должен быть положительным числом."));
        return;
    }
    if (qFuzzyCompare(m_budget, budget))
        return;

    m_budget = budget;
    emit budgetChanged(m_budget);
}

void FinanceManager::addExpense(const QString &category, double amount)
{
    addExpense(category, amount, QString());
}

void FinanceManager::addExpense(const QString &category, double amount, const QString &note)
{
    const QString trimmed = category.trimmed();
    if (trimmed.isEmpty()) {
        emit errorOccurred(QStringLiteral("Категория не может быть пустой."));
        return;
    }
    if (!std::isfinite(amount) || amount <= 0.0) {
        emit errorOccurred(QStringLiteral("Сумма должна быть положительным числом."));
        return;
    }

    Expense expense;
    expense.id = m_nextId++;
    expense.category = trimmed;
    expense.amount = amount;
    expense.dateTime = QDateTime::currentDateTime();
    expense.note = note.trimmed();
    m_expenses.append(expense);

    emit expenseAdded(expense.id, expense.category, expense.amount, remaining());
    emit spentChanged(spent());
    emit expensesChanged(count());

    if (m_budget - spent() < 0.0) {
        emit errorOccurred(QStringLiteral("Внимание: расходы превысили бюджет на %1.")
                               .arg(formatMoney(-(m_budget - spent()))));
    }
}

bool FinanceManager::removeExpense(int id)
{
    const int index = findIndexById(id);
    if (index < 0) {
        emit errorOccurred(QStringLiteral("Операция с id=%1 не найдена.").arg(id));
        return false;
    }

    m_expenses.removeAt(index);
    emit expenseRemoved(id);
    emit spentChanged(spent());
    emit expensesChanged(count());
    return true;
}

bool FinanceManager::setArchived(int id, bool archived)
{
    const int index = findIndexById(id);
    if (index < 0) {
        emit errorOccurred(QStringLiteral("Операция с id=%1 не найдена.").arg(id));
        return false;
    }
    if (m_expenses.at(index).archived == archived)
        return true;

    m_expenses[index].archived = archived;
    emit expenseArchived(id, archived);
    return true;
}

void FinanceManager::clearExpenses()
{
    if (m_expenses.isEmpty())
        return;

    m_expenses.clear();
    emit expensesCleared();
    emit spentChanged(0.0);
    emit expensesChanged(0);
}

void FinanceManager::reset()
{
    m_expenses.clear();
    m_nextId = 1;
    m_budget = 10000.0;

    emit expensesCleared();
    emit budgetChanged(m_budget);
    emit spentChanged(0.0);
    emit expensesChanged(0);
}

void FinanceManager::requestReport()
{
    emit reportReady(report());
}

QString FinanceManager::report() const
{
    QStringList lines;
    lines << QStringLiteral("=== ФИНАНСОВЫЙ ОТЧЁТ ===");
    lines << QStringLiteral("Бюджет:    %1").arg(formatMoney(m_budget));
    lines << QStringLiteral("Потрачено: %1").arg(formatMoney(spent()));
    lines << QStringLiteral("Остаток:   %1").arg(formatMoney(remaining()));
    lines << QStringLiteral("Операций:  %1").arg(count());

    if (m_expenses.isEmpty()) {
        lines << QStringLiteral("(расходов пока нет)");
        return lines.join(QLatin1Char('\n'));
    }

    lines << QStringLiteral("---------------------------------------------------------------");
    lines << QStringLiteral("  ID  Дата              Категория       Сумма         Примечание");
    for (const Expense &expense : m_expenses) {
        lines << QStringLiteral("%1  %2  %3  %4  %5%6")
                     .arg(expense.id, 3)
                     .arg(formatDateTime(expense.dateTime))
                     .arg(expense.category.leftJustified(14, QLatin1Char(' '), true))
                     .arg(formatMoney(expense.amount).rightJustified(12, QLatin1Char(' ')))
                     .arg(expense.note)
                     .arg(expense.archived ? QStringLiteral("  [архив]") : QString());
    }
    return lines.join(QLatin1Char('\n'));
}

int FinanceManager::findIndexById(int id) const
{
    for (int i = 0; i < m_expenses.size(); ++i) {
        if (m_expenses.at(i).id == id)
            return i;
    }
    return -1;
}
