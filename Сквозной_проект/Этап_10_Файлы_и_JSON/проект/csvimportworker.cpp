#include "csvimportworker.h"

#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QThread>

#include <algorithm>
#include <utility>

namespace {
QString threadTag()
{
    return QStringLiteral("0x%1")
        .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16);
}

bool parseLine(const QString &line, Expense *expense)
{
    // Формат: dd.MM.yyyy;Категория;123.45;примечание
    const QStringList fields = line.split(QLatin1Char(';'));
    if (fields.size() < 3)
        return false;

    const QDate date = QDate::fromString(fields.at(0).trimmed(), QStringLiteral("dd.MM.yyyy"));
    if (!date.isValid())
        return false;

    bool amountOk = false;
    QString amountText = fields.at(2).trimmed();
    amountText.replace(QLatin1Char(','), QLatin1Char('.'));
    const double amount = amountText.toDouble(&amountOk);
    if (!amountOk || amount <= 0.0)
        return false;

    const QString category = fields.at(1).trimmed();
    if (category.isEmpty())
        return false;

    expense->category = category;
    expense->amount = amount;
    expense->dateTime = QDateTime(date, QTime(12, 0));
    expense->note = fields.size() > 3 ? fields.at(3).trimmed() : QString();
    expense->archived = false;
    return true;
}
} // namespace

CsvImportWorker::CsvImportWorker(QObject *parent)
    : QObject(parent)
{
    qDebug().noquote() << QStringLiteral("[WORKER] CsvImportWorker создан в потоке %1")
                              .arg(threadTag());
}

QList<QPair<QString, double>> CsvImportWorker::topCategories(int limit) const
{
    QList<QPair<QString, double>> snapshot;
    {
        QMutexLocker locker(&m_mutex);
        snapshot.reserve(m_totals.size());
        for (auto it = m_totals.constBegin(); it != m_totals.constEnd(); ++it)
            snapshot.append(qMakePair(it.key(), it.value()));
    }

    // Сортировка вне мьютекса: рабочий поток не ждёт GUI.
    std::sort(snapshot.begin(), snapshot.end(),
              [](const QPair<QString, double> &a, const QPair<QString, double> &b) {
                  return a.second > b.second;
              });
    if (snapshot.size() > limit)
        snapshot.resize(limit);
    return snapshot;
}

QList<Expense> CsvImportWorker::takeExpenses()
{
    QMutexLocker locker(&m_mutex);
    if (!m_hasResults)
        return {};
    m_hasResults = false;
    return std::move(m_results);
}

void CsvImportWorker::cancel()
{
    QMutexLocker locker(&m_mutex);
    m_cancelRequested = true;
    qDebug().noquote() << QStringLiteral("[WORKER] флаг отмены выставлен из потока %1")
                              .arg(threadTag());
}

void CsvImportWorker::importFile(const QString &path)
{
    qDebug().noquote() << QStringLiteral("[WORKER] importFile() выполняется в потоке %1 | файл: %2")
                              .arg(threadTag(), path);

    {
        QMutexLocker locker(&m_mutex);
        m_results.clear();
        m_totals.clear();
        m_cancelRequested = false;
        m_hasResults = false;
    }

    const QFileInfo info(path);
    if (!info.exists()) {
        emit errorOccurred(QStringLiteral("Файл не найден: %1").arg(path));
        return;
    }
    if (!info.isFile()) {
        emit errorOccurred(QStringLiteral("Указанный путь не является файлом: %1").arg(path));
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        emit errorOccurred(QStringLiteral("Не удалось открыть файл (%1): %2")
                               .arg(path, file.errorString()));
        return;
    }
    const qint64 totalBytes = file.size();
    if (totalBytes == 0) {
        emit errorOccurred(QStringLiteral("Файл пуст: %1").arg(path));
        return;
    }

    QElapsedTimer timer;
    timer.start();

    QList<Expense> local;
    QHash<QString, double> localTotals;
    qint64 readBytes = 0;
    int imported = 0;
    int skipped = 0;
    int lastPercent = -1;
    int lineCounter = 0;

    while (!file.atEnd()) {
        QByteArray line = file.readLine();
        if (line.isEmpty())
            break;
        readBytes += line.size();
        if (line.endsWith('\n'))
            line.chop(1);
        if (line.endsWith('\r'))
            line.chop(1);
        if (line.trimmed().isEmpty())
            continue;

        const QString text = QString::fromUtf8(line);
        Expense expense;
        if (parseLine(text, &expense)) {
            local.append(expense);
            localTotals[expense.category] += expense.amount;
            ++imported;
        } else {
            ++skipped;
        }

        // Раз в 512 строк сливаем итоги и проверяем отмену под мьютексом.
        bool stopRequested = false;
        if (++lineCounter % 512 == 0) {
            QMutexLocker locker(&m_mutex);
            for (auto it = localTotals.constBegin(); it != localTotals.constEnd(); ++it)
                m_totals[it.key()] += it.value();
            localTotals.clear();
            stopRequested = m_cancelRequested;
        }
        if (stopRequested) {
            qDebug().noquote() << QStringLiteral("[WORKER] отмена на %1%").arg(lastPercent);
            emit cancelled();
            return;
        }

        const int percent = int(readBytes * 100 / totalBytes);
        if (percent != lastPercent) {
            lastPercent = percent;
            emit progressChanged(percent);
        }
    }

    {
        QMutexLocker locker(&m_mutex);
        for (auto it = localTotals.constBegin(); it != localTotals.constEnd(); ++it)
            m_totals[it.key()] += it.value();
        m_results = local;
        m_hasResults = true;
    }

    qDebug().noquote() << QStringLiteral("[WORKER] готово: импортировано %1, пропущено %2, мс %3")
                              .arg(imported).arg(skipped).arg(timer.elapsed());
    emit progressChanged(100);
    emit finished(imported, skipped, timer.elapsed());
}
