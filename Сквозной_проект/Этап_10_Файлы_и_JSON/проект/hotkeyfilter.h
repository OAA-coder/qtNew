#ifndef HOTKEYFILTER_H
#define HOTKEYFILTER_H

#include <QObject>

// Фильтр уровня приложения (ЛР7): ставится на qApp и потому видит события
// всех объектов раньше остальных. Ловит Ctrl+F независимо от фокуса.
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
