#include "transactionmodel.h"

#include <QDebug>

#include <cmath>
#include <utility>

#include "database.h"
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

    Expense updated = m_expenses.at(index.row());
    QList<int> roles;

    switch (role) {
    case Qt::EditRole:
    case CategoryRole: {
        const QString category = value.toString().trimmed();
        if (category.isEmpty()) {
            emit errorOccurred(QStringLiteral("Категория не может быть пустой."));
            return false;
        }
        if (updated.category == category)
            return true;
        updated.category = category;
        roles = {Qt::EditRole, CategoryRole};
        break;
    }
    case AmountRole: {
        bool ok = false;
        const double amount = value.toDouble(&ok);
        if (!ok || !std::isfinite(amount) || amount <= 0.0) {
            emit errorOccurred(QStringLiteral("Сумма должна быть положительным числом."));
            return false;
        }
        if (qFuzzyCompare(updated.amount, amount))
            return true;
        updated.amount = amount;
        roles = {AmountRole};
        break;
    }
    case NoteRole: {
        const QString note = value.toString().trimmed();
        if (updated.note == note)
            return true;
        updated.note = note;
        roles = {NoteRole};
        break;
    }
    case DateTimeRole: {
        const QDateTime dateTime = value.toDateTime();
        if (!dateTime.isValid())
            return false;
        updated.dateTime = dateTime;
        roles = {DateTimeRole};
        break;
    }
    case ArchivedRole: {
        const bool archived = value.toBool();
        if (updated.archived == archived)
            return true;
        updated.archived = archived;
        roles = {ArchivedRole};
        break;
    }
    default:
        return false;
    }

    if (m_db) {
        QString error;
        if (!m_db->updateExpense(updated, &error)) {
            emit errorOccurred(error);
            return false;
        }
    }

    m_expenses[index.row()] = updated;
    emit dataChanged(index, index, roles);
    if (roles.contains(AmountRole))
        emit totalsChanged(total(), remaining());
    qDebug() << "[MODEL] setData role" << role << "->" << updated.category;
    return true;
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

    QList<int> ids;
    ids.reserve(count);
    for (int i = 0; i < count; ++i)
        ids.append(m_expenses.at(row + i).id);

    if (m_db) {
        QString error;
        if (!m_db->removeExpenses(ids, &error)) {
            emit errorOccurred(error);
            return false;
        }
    }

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

    if (m_db) {
        QString error;
        if (!m_db->saveBudget(budget, &error)) {
            emit errorOccurred(error);
            return;
        }
    }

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
    expense.id = m_nextId;
    expense.category = trimmed;
    expense.amount = amount;
    expense.dateTime = dateTime.isValid() ? dateTime : QDateTime::currentDateTime();
    expense.note = note.trimmed();

    // Сначала база: если запись не удалась, модель не должна показывать
    // строку, которой нет в SQLite.
    if (m_db) {
        QString error;
        if (!m_db->addExpense(expense, &error)) {
            emit errorOccurred(error);
            return false;
        }
    }

    ++m_nextId;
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

    QList<Expense> prepared = expenses;
    for (Expense &expense : prepared)
        expense.id = m_nextId++;

    if (m_db) {
        QString error;
        if (!m_db->bulkInsert(prepared, &error)) {
            emit errorOccurred(error);
            m_nextId -= prepared.size();   // откатываем счётчик
            return false;
        }
    }

    const int first = static_cast<int>(m_expenses.size());
    beginInsertRows(QModelIndex(), first, first + static_cast<int>(prepared.size()) - 1);
    for (const Expense &expense : std::as_const(prepared))
        m_expenses.append(expense);
    endInsertRows();

    qDebug() << "[MODEL] addExpenses:" << prepared.size();
    emit totalsChanged(total(), remaining());
    emit expensesImported(prepared.size());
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

    if (m_db) {
        QString error;
        if (!m_db->clearExpenses(&error)) {
            emit errorOccurred(error);
            return;
        }
    }

    beginResetModel();
    m_expenses.clear();
    m_nextId = 1;
    endResetModel();
    qDebug() << "[MODEL] modelReset: список очищен";
    emit totalsChanged(0.0, remaining());
}

void TransactionModel::replaceAll(const QList<Expense> &expenses, double budget, int nextId)
{
    const double effectiveBudget = budget > 0.0 ? budget : m_budget;
    int effectiveNextId = qMax(nextId, 1);
    for (const Expense &expense : expenses)
        effectiveNextId = qMax(effectiveNextId, expense.id + 1);

    // Замена в базе — одной транзакцией: либо всё, либо ничего.
    if (m_db) {
        QString error;
        if (!m_db->replaceAll(expenses, effectiveBudget, &error)) {
            emit errorOccurred(error);
            return;
        }
    }

    beginResetModel();
    m_expenses = expenses;
    m_budget = effectiveBudget;
    m_nextId = effectiveNextId;
    endResetModel();

    qDebug() << "[MODEL] replaceAll: строк" << m_expenses.size();
    emit budgetChanged(m_budget);
    emit totalsChanged(total(), remaining());
}

void TransactionModel::setDatabase(Database *database)
{
    m_db = database;
    qDebug() << "[MODEL] источник данных: SQLite";
}

bool TransactionModel::loadFromDatabase()
{
    if (!m_db)
        return false;

    QList<Expense> loaded;
    double budget = m_budget;
    QString error;
    if (!m_db->loadAll(&loaded, &budget, &error)) {
        emit errorOccurred(error);
        return false;
    }

    int nextId = 1;
    for (const Expense &expense : std::as_const(loaded))
        nextId = qMax(nextId, expense.id + 1);

    beginResetModel();
    m_expenses = loaded;
    m_budget = budget;
    m_nextId = nextId;
    endResetModel();

    qDebug() << "[MODEL] загружено из базы строк:" << m_expenses.size();
    emit budgetChanged(m_budget);
    emit totalsChanged(total(), remaining());
    return true;
}
