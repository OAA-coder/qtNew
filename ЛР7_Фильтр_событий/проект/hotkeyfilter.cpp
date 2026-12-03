#include "hotkeyfilter.h"

#include <QDebug>
#include <QEvent>
#include <QKeyEvent>

HotkeyFilter::HotkeyFilter(QObject *parent)
    : QObject(parent)
{
    qDebug().noquote() << QStringLiteral("[CREATE] HotkeyFilter (уровень приложения)");
}

bool HotkeyFilter::eventFilter(QObject *watched, QEvent *event)
{
    Q_UNUSED(watched);

    // БЫСТРЫЙ ОТСЕВ — обязательная первая строка фильтра на qApp:
    // он видит paint, timer, move, метаданные и десятки других событий.
    // Без этой проверки приложение тормозило бы на каждом из них.
    if (event->type() != QEvent::KeyPress)
        return false;

    auto *ke = static_cast<QKeyEvent *>(event);
    if (ke->modifiers() == Qt::ControlModifier && ke->key() == Qt::Key_F) {
        qDebug().noquote() << QStringLiteral("[HOTKEY] Ctrl+F перехвачен на уровне приложения");
        emit findRequested();
        return true;   // съесть: сочетание не уйдёт дальше и не сработает дважды
    }
    return false;      // остальные клавиши — стандартная доставка
}
