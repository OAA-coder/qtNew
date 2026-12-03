#ifndef DIGITFILTER_H
#define DIGITFILTER_H

#include <QObject>
#include <QString>

// Фильтр «только цифры» для QLineEdit.
//
// Q_OBJECT нужен не ради переопределения eventFilter() (это обычный
// виртуальный метод, макрос ему не требуется), а из-за собственного сигнала
// inputBlocked(): сигналы живут в метаобъектной системе, которую строит MOC.
// Ровно та же эволюция, что у холста в ЛР6.
class DigitFilter : public QObject
{
    Q_OBJECT

public:
    explicit DigitFilter(QObject *parent = nullptr);

    // Вызывается ДО того, как событие дойдёт до наблюдаемого виджета.
    bool eventFilter(QObject *watched, QEvent *event) override;

    // Настройки фильтра (используются окном и сценарием проверки).
    void setBlockContextMenu(bool block) { m_blockContextMenu = block; }
    void setBlockDrop(bool block) { m_blockDrop = block; }
    bool blocksContextMenu() const { return m_blockContextMenu; }
    bool blocksDrop() const { return m_blockDrop; }

signals:
    // Причина блокировки — чтобы окно показало её в статусе и журнале.
    void inputBlocked(const QString &reason);

private:
    static bool isDigitsOnly(const QString &text);

    bool m_blockContextMenu = true;   // ПКМ → меню обходило бы валидацию
    bool m_blockDrop = true;          // drag&drop — второй обход клавиатуры
};

#endif // DIGITFILTER_H
