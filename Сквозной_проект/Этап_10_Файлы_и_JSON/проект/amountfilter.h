#ifndef AMOUNTFILTER_H
#define AMOUNTFILTER_H

#include <QObject>
#include <QString>

// Фильтр события для поля суммы (ЛР7).
//
// В отличие от «только цифры» из лабораторной, денежной сумме нужен ещё
// десятичный разделитель — и ровно один. Поэтому фильтр смотрит не только на
// нажатую клавишу, но и на текущий текст наблюдаемого QLineEdit.
//
// Q_OBJECT обязателен: у фильтра есть собственный сигнал inputBlocked().
class AmountFilter : public QObject
{
    Q_OBJECT

public:
    explicit AmountFilter(QObject *parent = nullptr);

    void setAllowDecimal(bool allow) { m_allowDecimal = allow; }
    void setMaxDecimals(int count) { m_maxDecimals = count; }

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void inputBlocked(const QString &reason);

private:
    // Проверка строки, приходящей мимо клавиатуры (буфер обмена, IME).
    static bool isAmountText(const QString &text, int maxDecimals);
    static int decimalCount(const QString &text);

    bool m_allowDecimal = true;
    int m_maxDecimals = 2;
};

#endif // AMOUNTFILTER_H
