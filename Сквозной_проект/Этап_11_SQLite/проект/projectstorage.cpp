#include "projectstorage.h"

#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>

#include "format.h"

namespace {
constexpr quint32 kMagic = 0x46543130;   // "FT10"
constexpr quint32 kBinaryVersion = 1;
constexpr int kJsonVersion = 2;          // v1 читаем для миграции с этапа 9

const QDateTime kFallbackDate = QDateTime::currentDateTime();
} // namespace

void ProjectStorage::setError(QString *error, const QString &text)
{
    if (error)
        *error = text;
}

QString ProjectStorage::storageDirectory()
{
    // Не рядом с исполняемым файлом: каталог установки может быть только
    // для чтения. Путь зависит от имён организации и приложения.
    const QString directory =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(directory);
    return directory;
}

QString ProjectStorage::defaultProjectPath()
{
    return QDir(storageDirectory()).filePath(QStringLiteral("finance_project.json"));
}

QString ProjectStorage::reportsDirectory()
{
    const QString directory = QDir(storageDirectory()).filePath(QStringLiteral("reports"));
    QDir().mkpath(directory);
    return directory;
}

QString ProjectStorage::timestampedPath(const QString &directory,
                                        const QString &prefix,
                                        const QString &suffix)
{
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
    return QDir(directory).filePath(
        QStringLiteral("%1_%2.%3").arg(prefix, stamp, suffix));
}

// ---------------------------------------------------------------- JSON

bool ProjectStorage::saveJson(const QString &path, const Snapshot &data, QString *error)
{
    QJsonArray expenses;
    for (const Expense &expense : data.expenses) {
        QJsonObject object;
        object[QStringLiteral("id")] = expense.id;
        object[QStringLiteral("category")] = expense.category;
        object[QStringLiteral("amount")] = expense.amount;
        object[QStringLiteral("dateTime")] = expense.dateTime.toString(Qt::ISODate);
        object[QStringLiteral("note")] = expense.note;
        object[QStringLiteral("archived")] = expense.archived;
        expenses.append(object);
    }

    QJsonObject root;
    root[QStringLiteral("formatVersion")] = kJsonVersion;
    root[QStringLiteral("savedAt")] = QDateTime::currentDateTime().toString(Qt::ISODate);
    root[QStringLiteral("budget")] = data.budget;
    root[QStringLiteral("nextId")] = data.nextId;
    root[QStringLiteral("expenses")] = expenses;

    // Атомарная запись: при сбое старый файл остаётся целым.
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        setError(error, QStringLiteral("Не удалось открыть файл для записи: %1")
                            .arg(file.errorString()));
        return false;
    }
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size()) {
        setError(error, QStringLiteral("Запись не завершена: %1").arg(file.errorString()));
        return false;
    }
    if (!file.commit()) {
        setError(error, QStringLiteral("Не удалось сохранить файл (место/права): %1")
                            .arg(file.errorString()));
        return false;
    }
    return true;
}

bool ProjectStorage::loadJson(const QString &path, Snapshot *data, QString *error)
{
    if (!data)
        return false;
    QFile file(path);
    if (!file.exists()) {
        setError(error, QStringLiteral("Файл проекта не найден: %1").arg(path));
        return false;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
        return false;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        setError(error, QStringLiteral("Ошибка разбора JSON: %1").arg(parseError.errorString()));
        return false;
    }

    const QJsonObject root = document.object();
    const int version = root.value(QStringLiteral("formatVersion")).toInt(1);
    if (version < 1 || version > kJsonVersion) {
        setError(error, QStringLiteral("Неподдерживаемая версия формата: %1").arg(version));
        return false;
    }
    const double budget = root.value(QStringLiteral("budget")).toDouble(10000.0);
    if (budget <= 0.0) {
        setError(error, QStringLiteral("В файле некорректный бюджет."));
        return false;
    }

    QList<Expense> loaded;
    const QJsonArray array = root.value(QStringLiteral("expenses")).toArray();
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
            expense.dateTime = kFallbackDate;
        loaded.append(expense);
        maxId = qMax(maxId, expense.id);
    }

    data->expenses = loaded;
    data->budget = budget;
    data->nextId = qMax(root.value(QStringLiteral("nextId")).toInt(0), maxId + 1);
    return true;
}

// ---------------------------------------------------------------- Текст

bool ProjectStorage::exportText(const QString &path, const Snapshot &data, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        setError(error, QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
        return false;
    }
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);

    double total = 0.0;
    QHash<QString, double> byCategory;
    for (const Expense &expense : data.expenses) {
        total += expense.amount;
        byCategory[expense.category] += expense.amount;
    }

    out << "FinanceTracker — отчёт по расходам\n";
    out << "Сформирован: " << QDateTime::currentDateTime().toString(Qt::ISODate) << '\n';
    out << "Бюджет: " << formatMoney(data.budget) << "\n";
    out << "Потрачено: " << formatMoney(total)
        << ", остаток: " << formatMoney(data.budget - total) << "\n";
    out << "Операций: " << data.expenses.size() << "\n\n";
    out << "Категория\tСумма\n";
    for (auto it = byCategory.constBegin(); it != byCategory.constEnd(); ++it)
        out << it.key() << '\t' << QString::number(it.value(), 'f', 2) << '\n';
    out << "\nДата\tКатегория\tСумма\tПримечание\tАрхив\n";
    for (const Expense &expense : data.expenses) {
        out << expense.dateTime.toString(QStringLiteral("dd.MM.yyyy HH:mm")) << '\t'
            << expense.category << '\t'
            << QString::number(expense.amount, 'f', 2) << '\t'
            << expense.note << '\t'
            << (expense.archived ? QStringLiteral("да") : QStringLiteral("нет")) << '\n';
    }
    out.flush();
    if (file.error() != QFile::NoError) {
        setError(error, QStringLiteral("Ошибка записи: %1").arg(file.errorString()));
        return false;
    }
    return true;
}

// ---------------------------------------------------------------- Бинарный формат

bool ProjectStorage::saveBinary(const QString &path, const Snapshot &data, QString *error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        setError(error, QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
        return false;
    }
    QDataStream out(&file);
    out.setVersion(QDataStream::Qt_6_0);
    out << kMagic << kBinaryVersion << data.budget << qint32(data.nextId)
        << qint32(data.expenses.size());
    for (const Expense &expense : data.expenses) {
        out << qint32(expense.id) << expense.category << expense.amount
            << expense.dateTime << expense.note << expense.archived;
    }
    if (out.status() != QDataStream::Ok) {
        setError(error, QStringLiteral("Ошибка сериализации резервной копии"));
        return false;
    }
    if (!file.commit()) {
        setError(error, QStringLiteral("Не удалось сохранить файл (место/права): %1")
                            .arg(file.errorString()));
        return false;
    }
    return true;
}

bool ProjectStorage::loadBinary(const QString &path, Snapshot *data, QString *error)
{
    if (!data)
        return false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString()));
        return false;
    }
    QDataStream in(&file);
    in.setVersion(QDataStream::Qt_6_0);

    quint32 magic = 0;
    quint32 version = 0;
    in >> magic >> version;
    if (magic != kMagic) {
        setError(error, QStringLiteral("Это не файл FinanceTracker (не совпало магическое число)"));
        return false;
    }
    if (version != kBinaryVersion) {
        setError(error, QStringLiteral("Неподдерживаемая версия резервной копии"));
        return false;
    }

    double budget = 0.0;
    qint32 nextId = 1;
    qint32 count = 0;
    in >> budget >> nextId >> count;
    if (budget <= 0.0 || count < 0 || count > 1000000) {
        setError(error, QStringLiteral("Файл повреждён: некорректные заголовки"));
        return false;
    }

    QList<Expense> loaded;
    loaded.reserve(count);
    for (qint32 i = 0; i < count; ++i) {
        Expense expense;
        qint32 id = 0;
        in >> id >> expense.category >> expense.amount >> expense.dateTime
            >> expense.note >> expense.archived;
        expense.id = id;
        loaded.append(expense);
    }
    if (in.status() != QDataStream::Ok) {
        setError(error, QStringLiteral("Файл повреждён или обрезан"));
        return false;
    }

    data->expenses = loaded;
    data->budget = budget;
    data->nextId = qMax(int(nextId), 1);
    return true;
}
