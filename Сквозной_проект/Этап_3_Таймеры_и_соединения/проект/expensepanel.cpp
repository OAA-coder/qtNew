#include "expensepanel.h"

#include <QLabel>
#include <QVBoxLayout>

#include "transactionwidget.h"

ExpensePanel::ExpensePanel(const QString &emptyText, QWidget *parent)
    : QScrollArea(parent)
{
    setWidgetResizable(true);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setStyleSheet(QStringLiteral("QScrollArea { background: transparent; }"));

    m_container = new QWidget(this);
    m_container->setObjectName(QStringLiteral("panelContainer"));
    m_container->setStyleSheet(QStringLiteral("QWidget#panelContainer { background: #fbfcfd; }"));

    m_layout = new QVBoxLayout(m_container);
    m_layout->setContentsMargins(8, 8, 8, 8);
    m_layout->setSpacing(8);

    m_emptyLabel = new QLabel(emptyText, m_container);
    m_emptyLabel->setObjectName(QStringLiteral("emptyPanelLabel"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setWordWrap(true);
    m_emptyLabel->setStyleSheet(QStringLiteral("color: #95a5a6; padding: 24px;"));
    m_layout->addWidget(m_emptyLabel);
    m_layout->addStretch(1);

    setWidget(m_container);
}

void ExpensePanel::addCard(TransactionWidget *card)
{
    if (!card)
        return;

    card->setParent(m_container);
    m_layout->insertWidget(m_layout->count() - 1, card);
    card->show();
    ++m_cardCount;
    updateEmptyState();
}

void ExpensePanel::removeCard(TransactionWidget *card)
{
    if (!card)
        return;

    m_layout->removeWidget(card);
    if (m_cardCount > 0)
        --m_cardCount;
    updateEmptyState();
}

void ExpensePanel::clear()
{
    QList<TransactionWidget *> cards;
    for (int i = 0; i < m_layout->count(); ++i) {
        if (auto *card = qobject_cast<TransactionWidget *>(m_layout->itemAt(i)->widget()))
            cards.append(card);
    }
    for (TransactionWidget *card : cards) {
        m_layout->removeWidget(card);
        card->hide();
        card->deleteLater(); // безопасное удаление внутри обработчика сигнала
    }
    m_cardCount = 0;
    updateEmptyState();
}

TransactionWidget *ExpensePanel::cardById(int id) const
{
    for (int i = 0; i < m_layout->count(); ++i) {
        auto *card = qobject_cast<TransactionWidget *>(m_layout->itemAt(i)->widget());
        if (card && card->expenseId() == id)
            return card;
    }
    return nullptr;
}

void ExpensePanel::updateEmptyState()
{
    if (m_emptyLabel)
        m_emptyLabel->setVisible(m_cardCount == 0);
}
