#ifndef PURCHASE_DELEGATE_H
#define PURCHASE_DELEGATE_H

#include <QStyledItemDelegate>

class QLineEdit;

// Делегат для ячеек списка покупок.
//
// Q_OBJECT здесь НЕ объявлен намеренно: класс только переопределяет
// виртуальные методы QStyledItemDelegate (paint / createEditor /
// setEditorData / setModelData / updateEditorGeometry) и не вводит
// собственных сигналов, слотов или свойств. Метаобъектная система для
// переопределения виртуальных функций не нужна. Если позже понадобится
// собственный сигнал, макрос придётся добавить.
class PurchaseDelegate : public QStyledItemDelegate
{
public:
    explicit PurchaseDelegate(QObject *parent = nullptr);

    // 1. Создание редактора ячейки (двойной клик -> QLineEdit).
    QWidget *createEditor(QWidget *parent,
                          const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;

    // 2. Перенос данных ИЗ модели В редактор при открытии.
    void setEditorData(QWidget *editor,
                       const QModelIndex &index) const override;

    // 3. Перенос данных ИЗ редактора В модель при закрытии (сохранение).
    void setModelData(QWidget *editor,
                      QAbstractItemModel *model,
                      const QModelIndex &index) const override;

    // 4. Позиционирование редактора ровно поверх ячейки.
    void updateEditorGeometry(QWidget *editor,
                              const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override;

    // 5. Отрисовка ячейки: базовая реализация + декоративный оверлей
    //    с обязательным save()/restore() состояния QPainter.
    void paint(QPainter *painter,
               const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;

    // Комфортная высота строки: стандартных 25 px не хватает редактору.
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;

    // Ширина левой полосы под точку-маркер; используется и в paint(),
    // и в updateEditorGeometry(), чтобы текст редактора не «прыгал».
    static constexpr int Gutter = 18;

private:
    // Общая проверка: редактор — это QLineEdit (qobject_cast безопасен,
    // даже если у делегата нет Q_OBJECT: метаобъект есть у QLineEdit).
    static QLineEdit *lineEdit(QWidget *editor);
};

#endif // PURCHASE_DELEGATE_H
