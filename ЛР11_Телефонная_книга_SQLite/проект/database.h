#ifndef DATABASE_H
#define DATABASE_H

#include <QList>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>

// Одна запись телефонной книги.
struct Contact
{
    QString name;
    QString phone;
    QString email;
    QString group;
};

// Слой доступа к базе: подключение, схема, пакетные операции.
// Класс не является QObject: сигналов, слотов и свойств он не вводит.
class Database
{
public:
    explicit Database(const QString &connectionName = QStringLiteral("phonebook"));
    ~Database();

    bool open(QString *error = nullptr);
    bool ensureSchema(QString *error = nullptr);
    bool seedIfEmpty(QString *error = nullptr);

    // Пакетная вставка в одной транзакции: либо все строки, либо ни одной.
    bool bulkInsert(const QList<Contact> &contacts, QString *error = nullptr);

    int contactCount() const;
    QStringList groups() const;
    QString firstPhone() const;

    QSqlDatabase connection() const;
    QString path() const { return m_path; }
    static QString defaultPath();

private:
    Q_DISABLE_COPY(Database)   // копирование привело бы к двойному удалению соединения

    static void setError(QString *error, const QString &text);

    QString m_name;   // имя соединения, а не сам объект подключения
    QString m_path;
};

#endif // DATABASE_H
