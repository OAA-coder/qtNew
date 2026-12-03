#include "database.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QVariant>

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
    }   // локальная копия уничтожена — ссылка на соединение освобождена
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
    // Не рядом с исполняемым файлом: каталог установки обычно защищён от записи.
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(dir).filePath(QStringLiteral("phonebook.db"));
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
    const QString dir = QFileInfo(m_path).absolutePath();
    if (!QDir().mkpath(dir)) {
        setError(error, QStringLiteral("Не удалось создать каталог данных: %1").arg(dir));
        return false;
    }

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

    const QString createTable = QStringLiteral(
        "CREATE TABLE IF NOT EXISTS contacts ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "name TEXT NOT NULL,"
        "phone TEXT NOT NULL UNIQUE,"
        "email TEXT,"
        "grp TEXT NOT NULL DEFAULT 'Общие')");

    if (!query.exec(createTable)) {
        setError(error, QStringLiteral("Не удалось создать таблицу: %1")
                            .arg(query.lastError().text()));
        return false;
    }

    // Столбец назван grp, а не group: GROUP — ключевое слово SQL,
    // иначе его пришлось бы кавычить в каждом запросе.
    const QString createIndex = QStringLiteral(
        "CREATE INDEX IF NOT EXISTS idx_contacts_name ON contacts(name)");
    if (!query.exec(createIndex)) {
        setError(error, QStringLiteral("Не удалось создать индекс: %1")
                            .arg(query.lastError().text()));
        return false;
    }
    return true;
}

int Database::contactCount() const
{
    QSqlQuery query(connection());
    if (query.exec(QStringLiteral("SELECT COUNT(*) FROM contacts")) && query.next())
        return query.value(0).toInt();
    return -1;
}

QStringList Database::groups() const
{
    QStringList result;
    QSqlQuery query(connection());
    if (query.exec(QStringLiteral("SELECT DISTINCT grp FROM contacts ORDER BY grp"))) {
        while (query.next())
            result << query.value(0).toString();
    }
    return result;
}

QString Database::firstPhone() const
{
    QSqlQuery query(connection());
    if (query.exec(QStringLiteral("SELECT phone FROM contacts ORDER BY id LIMIT 1"))
        && query.next())
        return query.value(0).toString();
    return QString();
}

bool Database::bulkInsert(const QList<Contact> &contacts, QString *error)
{
    QSqlDatabase db = connection();
    if (!db.isOpen()) {
        setError(error, QStringLiteral("База не открыта"));
        return false;
    }
    if (!db.transaction()) {
        setError(error, QStringLiteral("Не удалось начать транзакцию: %1")
                            .arg(db.lastError().text()));
        return false;
    }

    QSqlQuery query(db);
    if (!query.prepare(QStringLiteral(
            "INSERT INTO contacts (name, phone, email, grp) VALUES (?, ?, ?, ?)"))) {
        const QString message = query.lastError().text();
        db.rollback();
        setError(error, message);
        return false;
    }

    for (const Contact &contact : contacts) {
        query.bindValue(0, contact.name);
        query.bindValue(1, contact.phone);
        query.bindValue(2, contact.email);
        query.bindValue(3, contact.group);
        if (!query.exec()) {
            const QString message = query.lastError().text();
            db.rollback();   // откатываем весь пакет, а не только последнюю строку
            setError(error, QStringLiteral("Откат пакета: %1").arg(message));
            return false;
        }
    }

    if (!db.commit()) {
        const QString message = db.lastError().text();
        db.rollback();
        setError(error, QStringLiteral("Не удалось зафиксировать транзакцию: %1")
                            .arg(message));
        return false;
    }
    return true;
}

bool Database::seedIfEmpty(QString *error)
{
    if (contactCount() != 0)
        return true;   // база уже содержит данные — ничего не делаем

    const QList<Contact> demo = {
        {QStringLiteral("Иванов Иван"), QStringLiteral("+79001112233"),
         QStringLiteral("ivanov@example.com"), QStringLiteral("Работа")},
        {QStringLiteral("Петрова Анна"), QStringLiteral("+79002223344"),
         QStringLiteral("petrova@example.com"), QStringLiteral("Работа")},
        {QStringLiteral("Сидоров Пётр"), QStringLiteral("+79003334455"),
         QStringLiteral("sidorov@example.com"), QStringLiteral("Семья")},
        {QStringLiteral("Кузнецова Ольга"), QStringLiteral("+79004445566"),
         QStringLiteral("kuznetsova@example.com"), QStringLiteral("Друзья")},
        {QStringLiteral("Смирнов Алексей"), QStringLiteral("+79005556677"),
         QStringLiteral("smirnov@example.com"), QStringLiteral("Друзья")}
    };
    return bulkInsert(demo, error);
}
