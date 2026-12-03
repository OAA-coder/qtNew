#include "digitfilter.h"

#include <QClipboard>
#include <QDebug>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEvent>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMouseEvent>

namespace {

// Служебные клавиши, которые обязаны работать всегда. Их text() пуст или
// является управляющим символом, поэтому проверять их «по тексту» нельзя:
// именно на этом ломается наивный фильтр «только цифры».
bool isServiceKey(int key)
{
    switch (key) {
    case Qt::Key_Backspace:
    case Qt::Key_Delete:
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_Home:
    case Qt::Key_End:
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Escape:
    case Qt::Key_Insert:
        return true;
    default:
        return false;
    }
}

} // namespace

DigitFilter::DigitFilter(QObject *parent)
    : QObject(parent)
{
    qDebug().noquote() << QStringLiteral("[CREATE] DigitFilter");
}

bool DigitFilter::isDigitsOnly(const QString &text)
{
    if (text.isEmpty())
        return false;
    for (const QChar &c : text) {
        if (!c.isDigit())
            return false;
    }
    return true;
}

bool DigitFilter::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {

    // ------------------------------------------------------------------
    // 1. Клавиатура — основной канал ввода.
    // ------------------------------------------------------------------
    case QEvent::KeyPress: {
        // QEvent не является QObject: qobject_cast неприменим, приведение —
        // только static_cast после проверки type().
        auto *ke = static_cast<QKeyEvent *>(event);
        const int key = ke->key();
        const Qt::KeyboardModifiers mods = ke->modifiers();
        const QString text = ke->text();

        // 1.1. Служебные клавиши пропускаем ПО КОДУ, не глядя на text().
        // Иначе Backspace/стрелки (у них text() пуст) были бы заблокированы
        // и поле стало бы «мёртвым».
        if (isServiceKey(key)) {
            qDebug().noquote() << QStringLiteral("[KEY] служебная клавиша %1 пропущена").arg(key);
            return false;
        }

        // 1.2. Ctrl-комбинации: не ломаем копирование/выделение/отмену.
        if (mods & Qt::ControlModifier) {
            if (key == Qt::Key_V) {
                // Вставка — канал мимо клавиатуры: проверяем содержимое буфера.
                const QString clip = QGuiApplication::clipboard()->text();
                if (clip.isEmpty() || isDigitsOnly(clip)) {
                    qDebug().noquote() << QStringLiteral("[PASTE] Ctrl+V из буфера «%1» разрешена").arg(clip);
                    return false;
                }
                emit inputBlocked(QStringLiteral("вставка из буфера: «%1»").arg(clip));
                return true;   // съесть: вставка не выполнится
            }
            // Ctrl+C/X/A/Z/... — стандартное поведение сохраняем.
            return false;
        }

        // 1.3. Shift+Insert — альтернативный канал вставки.
        if ((mods & Qt::ShiftModifier) && key == Qt::Key_Insert) {
            const QString clip = QGuiApplication::clipboard()->text();
            if (clip.isEmpty() || isDigitsOnly(clip)) {
                qDebug().noquote() << QStringLiteral("[PASTE] Shift+Insert из буфера «%1» разрешена").arg(clip);
                return false;
            }
            emit inputBlocked(QStringLiteral("вставка Shift+Insert: «%1»").arg(clip));
            return true;
        }

        // 1.4. Символы: пропускаем только цифры.
        if (isDigitsOnly(text)) {
            qDebug().noquote() << QStringLiteral("[KEY] цифра «%1» пропущена").arg(text);
            return false;
        }

        // 1.5. Всё остальное (буквы, знаки, пробел) — блокируем.
        if (text.isEmpty()) {
            emit inputBlocked(QStringLiteral("клавиша, код %1").arg(key));
        } else {
            emit inputBlocked(QStringLiteral("символ «%1»").arg(text));
        }
        return true;
    }

    // ------------------------------------------------------------------
    // 2. Мышь: наблюдаем, но НЕ вмешиваемся — каретка и выделение работают.
    // ------------------------------------------------------------------
    case QEvent::MouseButtonPress: {
        auto *me = static_cast<QMouseEvent *>(event);
        qDebug().noquote() << QStringLiteral("[MOUSE] press на «%1» в (%2, %3), кнопка %4")
                                  .arg(watched->objectName())
                                  .arg(me->position().x())
                                  .arg(me->position().y())
                                  .arg(int(me->button()));
        return false;   // пропускаем: стандартная реакция QLineEdit сохраняется
    }

    case QEvent::MouseButtonDblClick:
        qDebug().noquote() << QStringLiteral("[MOUSE] двойной клик — выделение слова работает");
        return false;

    // ------------------------------------------------------------------
    // 3. Каналы ввода, обходящие клавиатуру. Их закрываем.
    // ------------------------------------------------------------------
    case QEvent::ContextMenu:
        if (m_blockContextMenu) {
            emit inputBlocked(QStringLiteral("контекстное меню (обход валидации)"));
            return true;   // меню не появится: в нём непроверенная «Вставка»
        }
        return false;

    case QEvent::DragEnter:
        if (m_blockDrop) {
            // Событие-«предложение» перетаскивания. Съедаем его, чтобы
            // перетаскивание не дошло до Drop.
            emit inputBlocked(QStringLiteral("drag&drop (обход валидации)"));
            return true;
        }
        return false;

    case QEvent::Drop:
        if (m_blockDrop) {
            emit inputBlocked(QStringLiteral("drop текста в поле"));
            return true;
        }
        return false;

    // Методы ввода (экранная клавиатура, IME) умеют вставлять текст без
    // KeyPress. Проверяем строку подтверждения: цифры — пусть, остальное — нет.
    case QEvent::InputMethod: {
        auto *ime = static_cast<QInputMethodEvent *>(event);
        const QString commit = ime->commitString();
        if (commit.isEmpty() || isDigitsOnly(commit))
            return false;
        emit inputBlocked(QStringLiteral("метод ввода: «%1»").arg(commit));
        return true;
    }

    default:
        // Paint, Focus, KeyRelease, Timer и всё остальное — без изменений.
        return QObject::eventFilter(watched, event);
    }
}
