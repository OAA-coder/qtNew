#ifndef CSVIMPORTWORKER_H
#define CSVIMPORTWORKER_H

#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QPair>
#include <QString>

#include "expense.h"

// Рабочий объект импорта CSV (этап 9, по мотивам ЛР9).
//
// Живёт в отдельном QThread (moveToThread), о GUI не знает: только читает
// файл, разбирает строки и испускает сигналы. Результат забирается в
// GUI-потоке после finished().
class CsvImportWorker : public QObject
{
    Q_OBJECT

public:
    explicit CsvImportWorker(QObject *parent = nullptr);

    // Потокобезопасные методы: трогают только данные под мьютексом.
    // Нужны для снимка топ-категорий во время импорта и для отмены.
    QList<QPair<QString, double>> topCategories(int limit) const;
    QList<Expense> takeExpenses();
    void cancel();

public slots:
    void importFile(const QString &path);

signals:
    void progressChanged(int percent);
    void finished(int imported, int skipped, qint64 elapsedMs);
    void errorOccurred(const QString &message);
    void cancelled();

private:
    mutable QMutex m_mutex;
    QList<Expense> m_results;               // накопленный результат
    QHash<QString, double> m_totals;        // для снимка топ-категорий
    bool m_cancelRequested = false;
    bool m_hasResults = false;
};

#endif // CSVIMPORTWORKER_H
