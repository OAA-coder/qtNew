#include "amountfilter.h"

#include <QClipboard>
#include <QDebug>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEvent>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMouseEvent>

namespace {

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

bool isSeparator(const QString &text)
{
    return text == QLatin1String(",") || text == QLatin1String(".");
}

} // namespace

AmountFilter::AmountFilter(QObject *parent)
    : QObject(parent)
{
    qDebug().noquote() << QStringLiteral("[CREATE] AmountFilter (сумма: цифры + один разделитель)");
}

namespace {
int separatorPosition(const QString &text)
{
    for (int i = 0; i < text.size(); ++i) {
        if (text.at(i) == QLatin1Char(',') || text.at(i) == QLatin1Char('.'))
            return i;
    }
    return -1;
}
} // namespace

int AmountFilter::decimalCount(const QString &text)
{
    const int pos = separatorPosition(text);
    if (pos < 0)
        return 0;
    return text.size() - pos - 1;
}

bool AmountFilter::isAmountText(const QString &text, int maxDecimals)
{
    if (text.isEmpty())
        return true;
    QString value = text.trimmed();
    value.remove(QLatin1Char(' '));
    value.remove(QChar(0x00A0));
    if (value.isEmpty())
        return true;

    bool hasSeparator = false;
    int decimals = 0;
    for (const QChar &c : value) {
        if (c.isDigit()) {
            if (hasSeparator)
                ++decimals;
            continue;
        }
        if ((c == QLatin1Char(',') || c == QLatin1Char('.')) && !hasSeparator) {
            hasSeparator = true;
            continue;
        }
        return false;
    }
    return decimals <= maxDecimals;
}

bool AmountFilter::eventFilter(QObject *watched, QEvent *event)
{
    auto *edit = qobject_cast<QLineEdit *>(watched);

    switch (event->type()) {
    case QEvent::KeyPress: {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        const int key = keyEvent->key();
        const Qt::KeyboardModifiers modifiers = keyEvent->modifiers();
        const QString text = keyEvent->text();

        if (isServiceKey(key))
            return false;

        if (modifiers & Qt::ControlModifier) {
            if (key == Qt::Key_V) {
                const QString clip = QGuiApplication::clipboard()->text();
                if (isAmountText(clip, m_maxDecimals)) {
                    qDebug().noquote() << QStringLiteral("[AMOUNT] вставка «%1» разрешена").arg(clip);
                    return false;
                }
                emit inputBlocked(QStringLiteral("вставка «%1»").arg(clip));
                return true;
            }
            return false;   // Ctrl+A/C/X/Z не ломаем
        }

        if ((modifiers & Qt::ShiftModifier) && key == Qt::Key_Insert) {
            const QString clip = QGuiApplication::clipboard()->text();
            if (isAmountText(clip, m_maxDecimals))
                return false;
            emit inputBlocked(QStringLiteral("вставка Shift+Insert «%1»").arg(clip));
            return true;
        }

        // Цифры: ограничиваем только число знаков после разделителя.
        if (!text.isEmpty() && text.at(0).isDigit()) {
            if (edit && m_allowDecimal) {
                const int separator = separatorPosition(edit->text());
                if (separator >= 0 && edit->cursorPosition() > separator
                    && decimalCount(edit->text()) >= m_maxDecimals) {
                    emit inputBlocked(QStringLiteral("больше %1 знаков после запятой")
                                          .arg(m_maxDecimals));
                    return true;
                }
            }
            return false;
        }

        // Разделитель: ровно один, и только если включены копейки.
        if (isSeparator(text)) {
            if (!m_allowDecimal) {
                emit inputBlocked(QStringLiteral("десятичный разделитель"));
                return true;
            }
            if (edit && separatorPosition(edit->text()) >= 0) {
                emit inputBlocked(QStringLiteral("второй десятичный разделитель"));
                return true;
            }
            return false;
        }

        emit inputBlocked(text.isEmpty() ? QStringLiteral("клавиша, код %1").arg(key)
                                         : QStringLiteral("символ «%1»").arg(text));
        return true;
    }

    case QEvent::MouseButtonPress: {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        qDebug().noquote() << QStringLiteral("[AMOUNT] клик в поле суммы (%1, %2)")
                                  .arg(mouseEvent->position().x())
                                  .arg(mouseEvent->position().y());
        return false;
    }

    case QEvent::ContextMenu:
        emit inputBlocked(QStringLiteral("контекстное меню"));
        return true;

    case QEvent::DragEnter:
    case QEvent::Drop:
        emit inputBlocked(QStringLiteral("drag&drop"));
        return true;

    case QEvent::InputMethod: {
        auto *ime = static_cast<QInputMethodEvent *>(event);
        if (isAmountText(ime->commitString(), m_maxDecimals))
            return false;
        emit inputBlocked(QStringLiteral("метод ввода «%1»").arg(ime->commitString()));
        return true;
    }

    default:
        return QObject::eventFilter(watched, event);
    }
}
