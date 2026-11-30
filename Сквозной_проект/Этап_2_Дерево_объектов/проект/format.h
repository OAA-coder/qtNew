#ifndef FORMAT_H
#define FORMAT_H

#include <QDateTime>
#include <QLocale>
#include <QString>

// Единое форматирование денег и даты во всём проекте.
inline QString formatMoney(double value)
{
    return QLocale(QLocale::Russian).toString(value, 'f', 2) + QStringLiteral(" ₽");
}

inline QString formatDateTime(const QDateTime &dateTime)
{
    return dateTime.toString(QStringLiteral("dd.MM.yyyy HH:mm"));
}

#endif // FORMAT_H
