#include "database.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QVariant>

namespace {
const char *kInsertSql =
    "INSERT INTO expenses (id, category, amount, date_time, note, archived) "
    "VALUES (?, ?, ?, ?, ?, ?)";
}

Database::Database(const QString &connectionName)
    : m_name(connectionName)
{
}

Database::~Database()
{
    {
        QSqlDatabase db = QSqlDatabase::database(m_name, false);
        if (db.isOpen())
            db.close();
    }   // локальная копия уничтожена — соединение можно удалять
    QSqlDatabase::removeDatabase(m_name);
    qDebug().noquote() << QStringLiteral("[DB] соединение закрыто и удалено: %1").arg(m_name);
}

void Database::setError(QString *error, const QString &text)
{
    if (error)
        *error = text;
}

QString Database::defaultPath()
{
    const QString directory =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(directory);
    return QDir(directory).filePath(QStringLiteral("finance.db"));
}

QSqlDatabase Database::connection() const
{
    return QSqlDatabase::database(m_name);
}

bool Database::open(QString *error)
{
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        setError(error, QStringLiteral("Драйвер QSQLITE недоступен. Доступные: %1")
                            .arg(QSqlDatabase::drivers().join(QStringLiteral(", "))));
        return false;
    }

    m_path = defaultPath();
    QSqlDatabase db = QSqlDatabase::contains(m_name)
        ? QSqlDatabase::database(m_name)
        : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_name);
    db.setDatabaseName(m_path);
    if (!db.open()) {
        setError(error, QStringLiteral("Не удалось открыть базу: %1")
                            .arg(db.lastError().text()));
        return false;
    }
    qDebug().noquote() << QStringLiteral("[DB] база открыта: %1").arg(m_path);
    return true;
}

bool Database::ensureSchema(QString *error)
{
    QSqlQuery query(connection());
    const QString createExpenses = QStringLiteral(
        "CREATE TABLE IF NOT EXISTS expenses ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "category TEXT NOT NULL,"
        "amount REAL NOT NULL CHECK(amount > 0),"
        "date_time TEXT NOT NULL,"
        "note TEXT,"
        "archived INTEGER NOT NULL DEFAULT 0)");
    if (!query.exec(createExpenses)) {
        setError(error, QStringLiteral("Не удалось создать таблицу expenses: %1")
                            .arg(query.lastError().text()));
        return false;
    }

    const QString createSettings = QStringLiteral(
        "CREATE TABLE IF NOT EXISTS settings ("
        "key TEXT PRIMARY KEY,"
        "value TEXT NOT NULL)");
    if (!query.exec(createSettings)) {
        setError(error, QStringLiteral("Не удалось создать таблицу settings: %1")
                            .arg(query.lastError().text()));
        return false;
    }

    const QString createIndex = QStringLiteral(
        "CREATE INDEX IF NOT EXISTS idx_expenses_category ON expenses(category)");
    if (!query.exec(createIndex)) {
        setError(error, QStringLiteral("Не удалось создать индекс: %1")
                            .arg(query.lastError().text()));
        return false;
    }
    return true;
}

bool Database::loadAll(QList<Expense> *expenses, double *budget, QString *error) const
{
    if (!expenses || !budget)
        return false;

    expenses->clear();
    QSqlQuery query(connection());
    if (!query.exec(QStringLiteral(
            "SELECT id, category, amount, date_time, note, archived "
            "FROM expenses ORDER BY id"))) {
        setError(error, QStringLiteral("Не удалось прочитать расходы: %1")
                            .arg(query.lastError().text()));
        return false;
    }
    while (query.next()) {
        Expense expense;
        expense.id = query.value(0).toInt();
        expense.category = query.value(1).toString();
        expense.amount = query.value(2).toDouble();
        expense.dateTime = QDateTime::fromString(query.value(3).toString(), Qt::ISODate);
        expense.note = query.value(4).toString();
        expense.archived = query.value(5).toBool();
        expenses->append(expense);
    }

    *budget = 10000.0;
    if (query.exec(QStringLiteral("SELECT value FROM settings WHERE key = 'budget'"))
        && query.next()) {
        const double stored = query.value(0).toDouble();
        if (stored > 0.0)
            *budget = stored;
    }
    return true;
}

int Database::expenseCount() const
{
    QSqlQuery query(connection());
    if (query.exec(QStringLiteral("SELECT COUNT(*) FROM expenses")) && query.next())
        return query.value(0).toInt();
    return -1;
}

bool Database::addExpense(const Expense &expense, QString *error)
{
    QSqlQuery query(connection());
    query.prepare(QString::fromLatin1(kInsertSql));
    query.bindValue(0, expense.id > 0 ? QVariant(expense.id) : QVariant());
    query.bindValue(1, expense.category);
    query.bindValue(2, expense.amount);
    query.bindValue(3, expense.dateTime.toString(Qt::ISODate));
    query.bindValue(4, expense.note);
    query.bindValue(5, expense.archived ? 1 : 0);
    if (!query.exec()) {
        setError(error, QStringLiteral("Не удалось добавить расход: %1")
                            .arg(query.lastError().text()));
        return false;
    }
    return true;
}

bool Database::updateExpense(const Expense &expense, QString *error)
{
    QSqlQuery query(connection());
    query.prepare(QStringLiteral(
        "UPDATE expenses SET category = ?, amount = ?, date_time = ?, "
        "note = ?, archived = ? WHERE id = ?"));
    query.bindValue(0, expense.category);
    query.bindValue(1, expense.amount);
    query.bindValue(2, expense.dateTime.toString(Qt::ISODate));
    query.bindValue(3, expense.note);
    query.bindValue(4, expense.archived ? 1 : 0);
    query.bindValue(5, expense.id);
    if (!query.exec()) {
        setError(error, QStringLiteral("Не удалось изменить расход: %1")
                            .arg(query.lastError().text()));
        return false;
    }
    return true;
}

bool Database::removeExpenses(const QList<int> &ids, QString *error)
{
    if (ids.isEmpty())
        return true;
    QSqlDatabase db = connection();
    if (!db.transaction()) {
        setError(error, QStringLiteral("Не удалось начать транзакцию: %1")
                            .arg(db.lastError().text()));
        return false;
    }
    QSqlQuery query(db);
    query.prepare(QStringLiteral("DELETE FROM expenses WHERE id = ?"));
    for (int id : ids) {
        query.bindValue(0, id);
        if (!query.exec()) {
            const QString message = query.lastError().text();
            db.rollback();
            setError(error, QStringLiteral("Удаление отменено: %1").arg(message));
            return false;
        }
    }
    if (!db.commit()) {
        const QString message = db.lastError().text();
        db.rollback();
        setError(error, QStringLiteral("Не удалось зафиксировать удаление: %1").arg(message));
        return false;
    }
    return true;
}

bool Database::clearExpenses(QString *error)
{
    QSqlQuery query(connection());
    if (!query.exec(QStringLiteral("DELETE FROM expenses"))) {
        setError(error, QStringLiteral("Не удалось очистить таблицу: %1")
                            .arg(query.lastError().text()));
        return false;
    }
    return true;
}

bool Database::bulkInsert(const QList<Expense> &expenses, QString *error)
{
    if (expenses.isEmpty())
        return true;
    QSqlDatabase db = connection();
    if (!db.transaction()) {
        setError(error, QStringLiteral("Не удалось начать транзакцию: %1")
                            .arg(db.lastError().text()));
        return false;
    }
    QSqlQuery query(db);
    if (!query.prepare(QString::fromLatin1(kInsertSql))) {
        const QString message = query.lastError().text();
        db.rollback();
        setError(error, message);
        return false;
    }
    for (const Expense &expense : expenses) {
        query.bindValue(0, expense.id > 0 ? QVariant(expense.id) : QVariant());
        query.bindValue(1, expense.category);
        query.bindValue(2, expense.amount);
        query.bindValue(3, expense.dateTime.toString(Qt::ISODate));
        query.bindValue(4, expense.note);
        query.bindValue(5, expense.archived ? 1 : 0);
        if (!query.exec()) {
            const QString message = query.lastError().text();
            db.rollback();   // откат всего пакета
            setError(error, QStringLiteral("Пакет отменён: %1").arg(message));
            return false;
        }
    }
    if (!db.commit()) {
        const QString message = db.lastError().text();
        db.rollback();
        setError(error, QStringLiteral("Не удалось зафиксировать пакет: %1").arg(message));
        return false;
    }
    return true;
}

bool Database::replaceAll(const QList<Expense> &expenses, double budget, QString *error)
{
    QSqlDatabase db = connection();
    if (!db.transaction()) {
        setError(error, QStringLiteral("Не удалось начать транзакцию: %1")
                            .arg(db.lastError().text()));
        return false;
    }
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("DELETE FROM expenses"))) {
        const QString message = query.lastError().text();
        db.rollback();
        setError(error, message);
        return false;
    }
    if (!query.prepare(QString::fromLatin1(kInsertSql))) {
        const QString message = query.lastError().text();
        db.rollback();
        setError(error, message);
        return false;
    }
    for (const Expense &expense : expenses) {
        query.bindValue(0, expense.id > 0 ? QVariant(expense.id) : QVariant());
        query.bindValue(1, expense.category);
        query.bindValue(2, expense.amount);
        query.bindValue(3, expense.dateTime.toString(Qt::ISODate));
        query.bindValue(4, expense.note);
        query.bindValue(5, expense.archived ? 1 : 0);
        if (!query.exec()) {
            const QString message = query.lastError().text();
            db.rollback();
            setError(error, QStringLiteral("Замена данных отменена: %1").arg(message));
            return false;
        }
    }
    if (!db.commit()) {
        const QString message = db.lastError().text();
        db.rollback();
        setError(error, QStringLiteral("Не удалось зафиксировать замену: %1").arg(message));
        return false;
    }
    return writeSettings(budget, error);
}

bool Database::saveBudget(double budget, QString *error)
{
    return writeSettings(budget, error);
}

bool Database::writeSettings(double budget, QString *error)
{
    QSqlQuery query(connection());
    query.prepare(QStringLiteral(
        "INSERT INTO settings (key, value) VALUES ('budget', ?) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value"));
    query.bindValue(0, QString::number(budget, 'f', 2));
    if (!query.exec()) {
        setError(error, QStringLiteral("Не удалось сохранить бюджет: %1")
                            .arg(query.lastError().text()));
        return false;
    }
    return true;
}
