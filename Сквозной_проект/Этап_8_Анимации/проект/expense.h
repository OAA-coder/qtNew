#ifndef EXPENSE_H
#define EXPENSE_H

#include <QDateTime>
#include <QString>

// Одна операция расхода. Это чистые данные (не QObject): ими владеет
// FinanceManager, а интерфейс лишь отображает их.
struct Expense
{
    int id = 0;
    QString category;
    double amount = 0.0;
    QDateTime dateTime;
    QString note;
    bool archived = false;
};

#endif // EXPENSE_H
