#include "purchase_delegate.h"

#include <QColor>
#include <QDebug>
#include <QLineEdit>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QStyle>

PurchaseDelegate::PurchaseDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
    qDebug() << "[DELEGATE] создан PurchaseDelegate";
}

QLineEdit *PurchaseDelegate::lineEdit(QWidget *editor)
{
    return qobject_cast<QLineEdit *>(editor);
}

QWidget *PurchaseDelegate::createEditor(QWidget *parent,
                                        const QStyleOptionViewItem & /*option*/,
                                        const QModelIndex &index) const
{
    // View возьмёт владение этим виджетом и удалит его сам (дерево объектов).
    auto *editor = new QLineEdit(parent);
    editor->setObjectName(QStringLiteral("purchaseEditor"));
    // Синяя рамка + отступ слева, чтобы текст редактора встал на место
    // текста, нарисованного делегатом (полоса gutter занята маркером).
    editor->setStyleSheet(QStringLiteral(
        "QLineEdit { border: 2px solid #2563eb; border-radius: 4px;"
        " background: #ffffff; padding-left: 16px; }"));
    qDebug() << "[EDITOR] createEditor: открыт QLineEdit для строки" << index.row();
    return editor;
}

void PurchaseDelegate::setEditorData(QWidget *editor,
                                     const QModelIndex &index) const
{
    // Берём текущее значение ячейки с ролью редактирования и кладём в
    // редактор. Без этого редактор открылся бы пустым.
    const QString value = index.data(Qt::EditRole).toString();
    if (auto *le = lineEdit(editor)) {
        le->setText(value);
        le->selectAll();
        qDebug() << "[EDITOR] setEditorData: row=" << index.row() << "text=" << value;
    }
}

void PurchaseDelegate::setModelData(QWidget *editor,
                                    QAbstractItemModel *model,
                                    const QModelIndex &index) const
{
    // По завершении редактирования забираем текст из редактора и пишем в
    // МОДЕЛЬ. Именно запись в модель (а не в view) сохраняет изменение и
    // заставляет QListView перерисоваться через сигнал dataChanged.
    auto *le = lineEdit(editor);
    if (!le)
        return;

    const QString newValue = le->text().trimmed();
    if (newValue.isEmpty()) {
        qDebug() << "[EDITOR] setModelData: пустой текст, изменение отменено";
        return;
    }

    model->setData(index, newValue, Qt::EditRole);
    qDebug() << "[EDITOR] setModelData: сохранено в модель:" << newValue
             << "row=" << index.row();
}

void PurchaseDelegate::updateEditorGeometry(QWidget *editor,
                                            const QStyleOptionViewItem &option,
                                            const QModelIndex & /*index*/) const
{
    // Критично: без позиционирования редактор ляжет в угол окна и будет
    // казаться «не работающим» двойным кликом. Ставим его ровно на ячейку.
    editor->setGeometry(option.rect);
}

QSize PurchaseDelegate::sizeHint(const QStyleOptionViewItem &option,
                                 const QModelIndex &index) const
{
    QSize hint = QStyledItemDelegate::sizeHint(option, index);
    hint.setHeight(qMax(hint.height() + 14, 38));
    return hint;
}

void PurchaseDelegate::paint(QPainter *painter,
                             const QStyleOptionViewItem &option,
                             const QModelIndex &index) const
{
    // 1. Фон/выделение на ВСЮ ширину ячейки рисуем сами, чтобы в полосе
    //    слева не осталось щели цвета окна. Дальше сузим rect для базового
    //    paint, и текст уедет вправо, освободив место под маркер.
    if (option.state & QStyle::State_Selected) {
        painter->save();
        painter->fillRect(option.rect, option.palette.brush(QPalette::Highlight));
        painter->restore();
    }

    // 2. Базовая отрисовка ТЕКСТА в rect, сдвинутом вправо на gutter.
    QStyleOptionViewItem opt = option;  // копия: option приходит const&
    opt.rect.adjust(Gutter, 0, 0, 0);
    QStyledItemDelegate::paint(painter, opt, index);

    // 3. Маркер в освобождённой полосе + тонкая рамка по границе ячейки.
    //    Все мутации painter закрыты save()/restore(), чтобы состояние не
    //    «утекло» на следующую ячейку: view переиспользует один QPainter.
    painter->save();

    const QRect r = option.rect;
    const int dot = 6;
    const bool selected = option.state & QStyle::State_Selected;

    painter->setRenderHint(QPainter::Antialiasing, true);

    // Точка-маркер: цвет HighlightedText на выделении, зелёный в остальном.
    painter->setBrush(selected ? option.palette.color(QPalette::HighlightedText)
                               : QColor(0x2e, 0xcc, 0x71));
    painter->setPen(Qt::NoPen);
    painter->drawEllipse(r.left() + (Gutter - dot) / 2,
                         r.center().y() - dot / 2,
                         dot, dot);

    // Тонкая рамка вокруг ячейки (вторая мутация painter — тоже внутри
    // save()/restore()).
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(QColor(0, 0, 0, 40), 1));
    painter->drawRect(r.adjusted(1, 1, -1, -1));

    painter->restore();

    qDebug() << "[PAINT] row=" << index.row()
             << "текст=" << index.data(Qt::DisplayRole).toString();
}
