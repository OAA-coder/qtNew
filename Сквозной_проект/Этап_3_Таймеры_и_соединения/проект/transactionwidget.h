#ifndef TRANSACTIONWIDGET_H
#define TRANSACTIONWIDGET_H

#include <QFrame>

#include "expense.h"

class QLabel;
class QToolButton;

// Карточка одного расхода. Это QWidget-ребёнок панели: при удалении панели
// (или окна) карточка и все её дочерние QLabel/QToolButton удалятся
// автоматически — дерево объектов QObject в действии (ЛР2).
class TransactionWidget : public QFrame
{
    Q_OBJECT

public:
    explicit TransactionWidget(const Expense &expense, QWidget *parent = nullptr);
    ~TransactionWidget() override;

    int expenseId() const { return m_expense.id; }
    const Expense &expense() const { return m_expense; }

    void setArchived(bool archived);

signals:
    void moveRequested(int id);
    void deleteRequested(int id);

private:
    Expense m_expense;
    QLabel *m_categoryLabel = nullptr;
    QLabel *m_noteLabel = nullptr;
    QLabel *m_amountLabel = nullptr;
    QLabel *m_dateLabel = nullptr;
    QToolButton *m_moveButton = nullptr;
    QToolButton *m_deleteButton = nullptr;
};

#endif // TRANSACTIONWIDGET_H
