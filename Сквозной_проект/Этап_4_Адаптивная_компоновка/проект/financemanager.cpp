#include "financemanager.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QStringList>

#include "format.h"

#include <cmath>
#include <utility>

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
    addExpenseAt(category, amount, QDateTime::currentDateTime(), note);
}

void FinanceManager::addExpenseAt(const QString &category, double amount,
                                  const QDateTime &dateTime, const QString &note)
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
    expense.dateTime = dateTime.isValid() ? dateTime : QDateTime::currentDateTime();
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

bool FinanceManager::saveToFile(const QString &filePath, QString *errorMessage) const
{
    QJsonArray expenses;
    for (const Expense &expense : m_expenses) {
        QJsonObject object;
        object.insert(QStringLiteral("id"), expense.id);
        object.insert(QStringLiteral("category"), expense.category);
        object.insert(QStringLiteral("amount"), expense.amount);
        object.insert(QStringLiteral("dateTime"), expense.dateTime.toString(Qt::ISODate));
        object.insert(QStringLiteral("note"), expense.note);
        object.insert(QStringLiteral("archived"), expense.archived);
        expenses.append(object);
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("budget"), m_budget);
    root.insert(QStringLiteral("nextId"), m_nextId);
    root.insert(QStringLiteral("expenses"), expenses);

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorMessage)
            *errorMessage = file.errorString();
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (errorMessage)
            *errorMessage = file.errorString();
        return false;
    }
    return true;
}

bool FinanceManager::loadFromFile(const QString &filePath, QString *errorMessage)
{
    QFile file(filePath);
    if (!file.exists())
        return false;
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorMessage)
            *errorMessage = file.errorString();
        return false;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Некорректный JSON: %1").arg(parseError.errorString());
        return false;
    }

    const QJsonObject root = document.object();
    const double budget = root.value(QStringLiteral("budget")).toDouble(m_budget);
    const QJsonArray array = root.value(QStringLiteral("expenses")).toArray();

    QList<Expense> loaded;
    loaded.reserve(array.size());
    int maxId = 0;
    for (const QJsonValue &value : array) {
        if (!value.isObject())
            continue;
        const QJsonObject object = value.toObject();
        Expense expense;
        expense.id = object.value(QStringLiteral("id")).toInt();
        expense.category = object.value(QStringLiteral("category")).toString().trimmed();
        expense.amount = object.value(QStringLiteral("amount")).toDouble();
        expense.dateTime = QDateTime::fromString(
            object.value(QStringLiteral("dateTime")).toString(), Qt::ISODate);
        expense.note = object.value(QStringLiteral("note")).toString();
        expense.archived = object.value(QStringLiteral("archived")).toBool(false);

        if (expense.id <= 0 || expense.category.isEmpty() || expense.amount <= 0.0)
            continue;
        if (!expense.dateTime.isValid())
            expense.dateTime = QDateTime::currentDateTime();
        loaded.append(expense);
        maxId = qMax(maxId, expense.id);
    }

    if (budget <= 0.0) {
        if (errorMessage)
            *errorMessage = QStringLiteral("В файле некорректный бюджет.");
        return false;
    }

    m_expenses = loaded;
    m_budget = budget;
    m_nextId = qMax(root.value(QStringLiteral("nextId")).toInt(0), maxId + 1);

    // Загруженные данные проходят через те же сигналы, что и обычные
    // изменения: UI перестроится без специального кода загрузки.
    emit budgetChanged(m_budget);
    emit expensesCleared();
    for (const Expense &expense : std::as_const(m_expenses))
        emit expenseAdded(expense.id, expense.category, expense.amount, remaining());
    emit spentChanged(spent());
    emit expensesChanged(count());
    return true;
}

int FinanceManager::findIndexById(int id) const
{
    for (int i = 0; i < m_expenses.size(); ++i) {
        if (m_expenses.at(i).id == id)
            return i;
    }
    return -1;
}
