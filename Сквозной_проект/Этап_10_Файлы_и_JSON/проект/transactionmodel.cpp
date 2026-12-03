#include "transactionmodel.h"

#include <QDebug>

#include <cmath>
#include <utility>

#include "format.h"

TransactionModel::TransactionModel(QObject *parent)
    : QAbstractListModel(parent)
{
    m_expenses.reserve(32);
}

// Плоская модель: у валидного родителя детей нет, иначе — число расходов.
int TransactionModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_expenses.size());
}

// Одна и та же строка отдаётся разным ролям: текст — списку, сумма/дата/
// примечание/архив — делегату и прокси. Модель не знает, кто и зачем просит.
QVariant TransactionModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_expenses.size())
        return {};

    const Expense &expense = m_expenses.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case Qt::EditRole:
    case CategoryRole:
        return expense.category;
    case AmountRole:
        return expense.amount;
    case DateTimeRole:
        return expense.dateTime;
    case NoteRole:
        return expense.note;
    case ArchivedRole:
        return expense.archived;
    case Qt::ToolTipRole:
        return QStringLiteral("%1\n%2\n%3\n%4")
            .arg(expense.category, formatMoney(expense.amount),
                 formatDateTime(expense.dateTime), expense.note);
    default:
        return {};
    }
}

// Запись в модель. После изменения обязательно dataChanged, иначе view
// не узнает о правке; при смене суммы дополнительно обновляются итоги.
bool TransactionModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_expenses.size())
        return false;

    Expense &expense = m_expenses[index.row()];
    switch (role) {
    case Qt::EditRole:
    case CategoryRole: {
        // Пустая категория запрещена: делегат не должен «стереть» строку.
        const QString category = value.toString().trimmed();
        if (category.isEmpty()) {
            emit errorOccurred(QStringLiteral("Категория не может быть пустой."));
            return false;
        }
        if (expense.category == category)
            return true;
        expense.category = category;
        emit dataChanged(index, index, {Qt::EditRole, CategoryRole});
        qDebug() << "[MODEL] setData category:" << category;
        return true;
    }
    case AmountRole: {
        bool ok = false;
        const double amount = value.toDouble(&ok);
        if (!ok || !std::isfinite(amount) || amount <= 0.0) {
            emit errorOccurred(QStringLiteral("Сумма должна быть положительным числом."));
            return false;
        }
        if (qFuzzyCompare(expense.amount, amount))
            return true;
        expense.amount = amount;
        emit dataChanged(index, index, {AmountRole});
        emit totalsChanged(total(), remaining());
        return true;
    }
    case NoteRole: {
        const QString note = value.toString().trimmed();
        if (expense.note == note)
            return true;
        expense.note = note;
        emit dataChanged(index, index, {NoteRole});
        return true;
    }
    case DateTimeRole: {
        const QDateTime dateTime = value.toDateTime();
        if (!dateTime.isValid())
            return false;
        expense.dateTime = dateTime;
        emit dataChanged(index, index, {DateTimeRole});
        return true;
    }
    case ArchivedRole: {
        const bool archived = value.toBool();
        if (expense.archived == archived)
            return true;
        expense.archived = archived;
        emit dataChanged(index, index, {ArchivedRole});
        return true;
    }
    default:
        return false;
    }
}

Qt::ItemFlags TransactionModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
}

// Удаление строк — только через beginRemoveRows/endRemoveRows: так view,
// прокси и selection model получают корректные уведомления.
bool TransactionModel::removeRows(int row, int count, const QModelIndex &parent)
{
    if (parent.isValid() || row < 0 || count <= 0 || row + count > m_expenses.size())
        return false;

    beginRemoveRows(QModelIndex(), row, row + count - 1);
    for (int i = 0; i < count; ++i)
        m_expenses.removeAt(row);
    endRemoveRows();
    qDebug() << "[MODEL] removeRows:" << row << "count:" << count;
    emit totalsChanged(total(), remaining());
    return true;
}

// Бюджет живёт в модели, потому что от него зависят итоги и предупреждение.
void TransactionModel::setBudget(double budget)
{
    if (!std::isfinite(budget) || budget <= 0.0) {
        emit errorOccurred(QStringLiteral("Бюджет должен быть положительным числом."));
        return;
    }
    if (qFuzzyCompare(m_budget, budget))
        return;

    m_budget = budget;
    emit budgetChanged(m_budget);
    emit totalsChanged(total(), remaining());
}

// Сумма всех расходов (включая архивные) — база для графика и сводки.
double TransactionModel::total() const
{
    double sum = 0.0;
    for (const Expense &expense : m_expenses)
        sum += expense.amount;
    return sum;
}

// Отдельный счётчик для вкладки/фильтра «Архив».
int TransactionModel::archivedCount() const
{
    int count = 0;
    for (const Expense &expense : m_expenses) {
        if (expense.archived)
            ++count;
    }
    return count;
}

// Прямой доступ к строке нужен окну для агрегации графика по категориям.
// Вызывающий обязан проверить row; Q_ASSERT ловит ошибку в отладке.
const Expense &TransactionModel::expenseAt(int row) const
{
    Q_ASSERT(row >= 0 && row < m_expenses.size());
    return m_expenses.at(row);
}

// Добавление — единственная точка вставки: валидация, beginInsertRows,
// append и сигналы. expenseAdded слушает окно (статус/обработчик).
bool TransactionModel::addExpense(const QString &category, double amount,
                                  const QDateTime &dateTime, const QString &note)
{
    const QString trimmed = category.trimmed();
    if (trimmed.isEmpty()) {
        emit errorOccurred(QStringLiteral("Категория не может быть пустой."));
        return false;
    }
    if (!std::isfinite(amount) || amount <= 0.0) {
        emit errorOccurred(QStringLiteral("Сумма должна быть положительным числом."));
        return false;
    }

    Expense expense;
    expense.id = m_nextId++;
    expense.category = trimmed;
    expense.amount = amount;
    expense.dateTime = dateTime.isValid() ? dateTime : QDateTime::currentDateTime();
    expense.note = note.trimmed();

    const int row = static_cast<int>(m_expenses.size());
    beginInsertRows(QModelIndex(), row, row);
    m_expenses.append(expense);
    endInsertRows();
    qDebug() << "[MODEL] insertRows:" << row << expense.category << expense.amount;

    emit totalsChanged(total(), remaining());
    emit expenseAdded(expense.category, expense.amount, remaining());
    return true;
}

bool TransactionModel::addExpenses(const QList<Expense> &expenses)
{
    if (expenses.isEmpty())
        return false;

    const int first = static_cast<int>(m_expenses.size());
    beginInsertRows(QModelIndex(), first, first + static_cast<int>(expenses.size()) - 1);
    for (const Expense &source : expenses) {
        Expense expense = source;
        expense.id = m_nextId++;
        m_expenses.append(expense);
    }
    endInsertRows();

    qDebug() << "[MODEL] addExpenses:" << expenses.size();
    emit totalsChanged(total(), remaining());
    emit expensesImported(expenses.size());
    return true;
}

// Архивирование — обычный setData по роли ArchivedRole, поэтому прокси
// сам пересчитает фильтр, а view перерисует карточку.
void TransactionModel::setArchived(int row, bool archived)
{
    if (row < 0 || row >= m_expenses.size())
        return;
    const QModelIndex modelIndex = index(row, 0);
    setData(modelIndex, archived, ArchivedRole);
}

// Полная очистка: modelReset — самый сильный сигнал, view и прокси
// сбрасывают всё, включая выделение.
void TransactionModel::clear()
{
    if (m_expenses.isEmpty())
        return;

    beginResetModel();
    m_expenses.clear();
    m_nextId = 1;
    endResetModel();
    qDebug() << "[MODEL] modelReset: список очищен";
    emit totalsChanged(0.0, remaining());
}

void TransactionModel::replaceAll(const QList<Expense> &expenses, double budget, int nextId)
{
    beginResetModel();
    m_expenses = expenses;
    m_budget = budget > 0.0 ? budget : m_budget;
    m_nextId = qMax(nextId, 1);
    endResetModel();

    qDebug() << "[MODEL] replaceAll: строк" << m_expenses.size();
    emit budgetChanged(m_budget);
    emit totalsChanged(total(), remaining());
}
