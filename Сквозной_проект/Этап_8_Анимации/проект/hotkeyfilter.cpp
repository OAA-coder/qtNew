#include "hotkeyfilter.h"

#include <QDebug>
#include <QEvent>
#include <QKeyEvent>

HotkeyFilter::HotkeyFilter(QObject *parent)
    : QObject(parent)
{
    qDebug().noquote() << QStringLiteral("[CREATE] HotkeyFilter (Ctrl+F на уровне приложения)");
}

bool HotkeyFilter::eventFilter(QObject *watched, QEvent *event)
{
    Q_UNUSED(watched);

    // Фильтр на qApp получает paint/timer/move — первая строка обязана
    // отсекать всё, кроме клавиш, иначе приложение тормозит.
    if (event->type() != QEvent::KeyPress)
        return false;

    auto *keyEvent = static_cast<QKeyEvent *>(event);
    if (keyEvent->modifiers() == Qt::ControlModifier && keyEvent->key() == Qt::Key_F) {
        qDebug().noquote() << QStringLiteral("[HOTKEY] Ctrl+F перехвачен на уровне приложения");
        emit findRequested();
        return true;   // событие съедено: дальше не уйдёт
    }
    return false;
}
