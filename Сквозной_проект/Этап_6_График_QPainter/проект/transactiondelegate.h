#ifndef TRANSACTIONDELEGATE_H
#define TRANSACTIONDELEGATE_H

#include <QStyledItemDelegate>

class TransactionEditor;

// Делегат рисует карточку расхода и создаёт редактор для двойного клика.
// Собственных сигналов/слотов у делегата нет, поэтому Q_OBJECT не нужен:
// переопределяются только виртуальные методы QStyledItemDelegate.
class TransactionDelegate : public QStyledItemDelegate
{
public:
    explicit TransactionDelegate(QObject *parent = nullptr);

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override;

private:
    TransactionEditor *makeEditor(QWidget *parent) const;
};

#endif // TRANSACTIONDELEGATE_H
