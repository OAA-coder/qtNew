#ifndef FILEPARSER_H
#define FILEPARSER_H

#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QPair>
#include <QString>

// Рабочий объект: живёт в отдельном потоке, о GUI не знает вообще.
//
// Q_OBJECT обязателен: класс вводит сигналы и слот parse(). Без макроса
// линкер не найдёт реализации сигналов (undefined reference) — это
// сборочная, а не рантайм-ошибка.
class FileParser : public QObject
{
    Q_OBJECT

public:
    explicit FileParser(QObject *parent = nullptr);

    // Потокобезопасные методы: трогают только данные под мьютексом и не
    // касаются QObject-внутренностей. Поэтому их легально звать напрямую
    // из GUI-потока (отмена и снимок словаря).
    QList<QPair<QString, int>> topWords(int limit) const;
    void cancel();

public slots:
    // Выполняется в рабочем потоке: сюда попадаем через queued-соединение
    // сигнала MainWindow::startParsing.
    void parse(const QString &path);

signals:
    void progressChanged(int percent);
    void finished(int totalWords, int uniqueWords, qint64 elapsedMs);
    void errorOccurred(const QString &message);
    void cancelled();

private:
    static void mergeCounts(QHash<QString, int> &dst, const QHash<QString, int> &src);

    mutable QMutex m_mutex;            // mutable: блокируем и в const topWords()
    QHash<QString, int> m_counts;      // разделяемое состояние №1
    bool m_cancelRequested = false;    // разделяемое состояние №2
};

#endif // FILEPARSER_H
