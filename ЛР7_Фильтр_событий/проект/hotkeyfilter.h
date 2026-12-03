#ifndef HOTKEYFILTER_H
#define HOTKEYFILTER_H

#include <QObject>

// Фильтр уровня приложения: установлен на qApp и видит события ВСЕХ
// объектов раньше всех остальных фильтров и обработчиков.
//
// Ловит Ctrl+F независимо от того, где фокус. Q_OBJECT — из-за сигнала
// findRequested(): окно подписывается на него и не знает о деталях ввода.
class HotkeyFilter : public QObject
{
    Q_OBJECT

public:
    explicit HotkeyFilter(QObject *parent = nullptr);

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void findRequested();
};

#endif // HOTKEYFILTER_H
