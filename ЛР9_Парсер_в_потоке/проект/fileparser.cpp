#include "fileparser.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QThread>

#include <algorithm>

namespace {
QString threadTag()
{
    return QStringLiteral("0x%1")
        .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16);
}
} // namespace

FileParser::FileParser(QObject *parent)
    : QObject(parent)
{
    qDebug().noquote() << QStringLiteral("[WORKER] FileParser создан в потоке %1").arg(threadTag());
}

void FileParser::mergeCounts(QHash<QString, int> &dst, const QHash<QString, int> &src)
{
    for (auto it = src.constBegin(); it != src.constEnd(); ++it)
        dst[it.key()] += it.value();
}

QList<QPair<QString, int>> FileParser::topWords(int limit) const
{
    QList<QPair<QString, int>> snapshot;
    {
        // Минимальная критическая секция: только копирование.
        QMutexLocker locker(&m_mutex);
        snapshot.reserve(m_counts.size());
        for (auto it = m_counts.constBegin(); it != m_counts.constEnd(); ++it)
            snapshot.append(qMakePair(it.key(), it.value()));
    }   // locker вышел из области видимости -> мьютекс освобождён

    // Тяжёлая сортировка ВНЕ замка: рабочий поток не ждёт GUI-поток.
    std::sort(snapshot.begin(), snapshot.end(),
              [](const QPair<QString, int> &a, const QPair<QString, int> &b) {
                  return a.second > b.second;
              });
    if (snapshot.size() > limit)
        snapshot.resize(limit);
    return snapshot;
}

void FileParser::cancel()
{
    QMutexLocker locker(&m_mutex);
    m_cancelRequested = true;
    // Вызов происходит в потоке ВЫЗЫВАЮЩЕГО (GUI) — так и задумано.
    qDebug().noquote() << QStringLiteral("[WORKER] флаг отмены выставлен из потока %1")
                              .arg(threadTag());
}

void FileParser::parse(const QString &path)
{
    qDebug().noquote() << QStringLiteral("[WORKER] parse() выполняется в потоке %1 | файл: %2")
                              .arg(threadTag(), path);

    {
        QMutexLocker locker(&m_mutex);
        m_counts.clear();
        m_cancelRequested = false;
    }

    // ---- Обработка ошибок файла -------------------------------------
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
    const qint64 total = file.size();
    if (total == 0) {
        emit errorOccurred(QStringLiteral("Файл пуст: %1").arg(path));
        return;
    }

    QElapsedTimer timer;
    timer.start();

    // Слово = последовательность букв/цифр (работает и для кириллицы).
    static const QRegularExpression wordRe(QStringLiteral("[\\p{L}\\p{N}]+"));

    QHash<QString, int> local;    // локальный аккумулятор: мьютекс не на каждой строке
    qint64 readBytes = 0;
    int totalWords = 0;
    int lastPercent = -1;
    int lineCounter = 0;

    while (!file.atEnd()) {
        const QByteArray line = file.readLine();
        if (line.isEmpty())
            break;
        readBytes += line.size();   // считаем сами: не зависим от буферизации pos()

        const QString text = QString::fromUtf8(line).toLower();
        auto it = wordRe.globalMatch(text);
        while (it.hasNext()) {
            ++local[it.next().captured(0)];
            ++totalWords;
        }

        // Раз в 512 строк: сливаем аккумулятор в общий словарь и проверяем
        // отмену. Имя флага не должно совпадать с именем сигнала cancelled(),
        // иначе локальная переменная затенит сигнал.
        bool stopRequested = false;
        if (++lineCounter % 512 == 0) {
            QMutexLocker locker(&m_mutex);
            mergeCounts(m_counts, local);
            local.clear();
            stopRequested = m_cancelRequested;
        }
        if (stopRequested) {
            // Сигнал излучаем ВНЕ мьютекса.
            qDebug().noquote() << QStringLiteral("[WORKER] отмена на %1%").arg(lastPercent);
            emit cancelled();
            return;
        }

        // Прогресс — только при смене целого процента, не на каждую строку:
        // иначе очередь событий GUI распухнет.
        const int percent = int(readBytes * 100 / total);
        if (percent != lastPercent) {
            lastPercent = percent;
            emit progressChanged(percent);
        }
    }

    int unique = 0;
    {
        QMutexLocker locker(&m_mutex);
        mergeCounts(m_counts, local);
        unique = m_counts.size();
    }

    qDebug().noquote() << QStringLiteral("[WORKER] готово: слов %1, уникальных %2, мс %3")
                              .arg(totalWords).arg(unique).arg(timer.elapsed());
    emit progressChanged(100);
    emit finished(totalWords, unique, timer.elapsed());
}
