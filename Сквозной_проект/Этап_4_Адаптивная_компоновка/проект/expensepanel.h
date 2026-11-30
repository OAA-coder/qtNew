#ifndef EXPENSEPANEL_H
#define EXPENSEPANEL_H

#include <QScrollArea>

class QLabel;
class QVBoxLayout;
class TransactionWidget;

// Прокручиваемая панель с карточками расходов. Панель — родитель карточек,
// поэтому при её удалении карточки удалятся автоматически (дерево QObject).
class ExpensePanel : public QScrollArea
{
    Q_OBJECT

public:
    explicit ExpensePanel(const QString &emptyText, QWidget *parent = nullptr);

    void addCard(TransactionWidget *card);
    void removeCard(TransactionWidget *card);
    void clear();

    int cardCount() const { return m_cardCount; }
    QWidget *container() const { return m_container; }
    TransactionWidget *cardById(int id) const;

    void updateEmptyState();

private:
    QWidget *m_container = nullptr;
    QVBoxLayout *m_layout = nullptr;
    QLabel *m_emptyLabel = nullptr;
    int m_cardCount = 0;
};

#endif // EXPENSEPANEL_H
