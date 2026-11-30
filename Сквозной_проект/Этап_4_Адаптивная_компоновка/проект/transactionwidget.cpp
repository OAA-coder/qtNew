#include "transactionwidget.h"

#include <QDateTime>
#include <QDebug>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>

#include "format.h"

namespace {

QString parentInfo(const QWidget *parent)
{
    if (!parent)
        return QStringLiteral("nullptr");
    const QString className = QString::fromLatin1(parent->metaObject()->className());
    return parent->objectName().isEmpty()
               ? className
               : className + QLatin1Char(':') + parent->objectName();
}

} // namespace

TransactionWidget::TransactionWidget(const Expense &expense, QWidget *parent)
    : QFrame(parent)
    , m_expense(expense)
{
    setObjectName(QStringLiteral("transactionCard"));
    setFrameShape(QFrame::NoFrame);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMinimumHeight(74);

    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(14, 10, 10, 10);
    root->setSpacing(10);

    auto *textColumn = new QVBoxLayout();
    textColumn->setSpacing(3);

    m_categoryLabel = new QLabel(expense.category, this);
    m_categoryLabel->setObjectName(QStringLiteral("cardCategory"));
    QFont categoryFont = m_categoryLabel->font();
    categoryFont.setPointSize(11);
    categoryFont.setBold(true);
    m_categoryLabel->setFont(categoryFont);

    m_noteLabel = new QLabel(expense.note, this);
    m_noteLabel->setObjectName(QStringLiteral("cardNote"));
    m_noteLabel->setWordWrap(true);
    m_noteLabel->setVisible(!expense.note.isEmpty());

    textColumn->addWidget(m_categoryLabel);
    textColumn->addWidget(m_noteLabel);
    textColumn->addStretch(1);
    root->addLayout(textColumn, 1);

    auto *rightColumn = new QVBoxLayout();
    rightColumn->setSpacing(3);

    m_amountLabel = new QLabel(QStringLiteral("−%1").arg(formatMoney(expense.amount)), this);
    m_amountLabel->setObjectName(QStringLiteral("cardAmount"));
    m_amountLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    QFont amountFont = m_amountLabel->font();
    amountFont.setPointSize(11);
    amountFont.setBold(true);
    m_amountLabel->setFont(amountFont);

    m_dateLabel = new QLabel(formatDateTime(expense.dateTime), this);
    m_dateLabel->setObjectName(QStringLiteral("cardDate"));
    m_dateLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    QFont dateFont = m_dateLabel->font();
    dateFont.setPointSize(8);
    m_dateLabel->setFont(dateFont);

    rightColumn->addWidget(m_amountLabel);
    rightColumn->addWidget(m_dateLabel);
    root->addLayout(rightColumn);

    m_moveButton = new QToolButton(this);
    m_moveButton->setObjectName(QStringLiteral("cardMoveButton"));
    m_moveButton->setFixedSize(30, 30);
    m_moveButton->setCursor(Qt::PointingHandCursor);

    m_deleteButton = new QToolButton(this);
    m_deleteButton->setObjectName(QStringLiteral("cardDeleteButton"));
    m_deleteButton->setText(QStringLiteral("×"));
    m_deleteButton->setToolTip(QStringLiteral("Удалить расход"));
    m_deleteButton->setFixedSize(30, 30);
    m_deleteButton->setCursor(Qt::PointingHandCursor);

    root->addWidget(m_moveButton);
    root->addWidget(m_deleteButton);

    setArchived(expense.archived);

    setStyleSheet(QStringLiteral(
        "QFrame#transactionCard {"
        "  background: #ffffff;"
        "  border: 1px solid #dfe6e9;"
        "  border-radius: 8px;"
        "}"
        "QFrame#transactionCard:hover { border: 1px solid #3498db; }"
        "QFrame#transactionCard QLabel { background: transparent; }"
        "QLabel#cardNote { color: #7f8c8d; }"
        "QLabel#cardDate { color: #95a5a6; }"
        "QLabel#cardAmount { color: #c0392b; }"
        "QToolButton {"
        "  border: none; border-radius: 5px;"
        "  background: #ecf0f1; color: #2c3e50; font-size: 15px;"
        "}"
        "QToolButton:hover { background: #d6eaf8; }"
        "QToolButton#cardDeleteButton:hover { background: #fadbd8; color: #c0392b; }"));

    connect(m_moveButton, &QToolButton::clicked, this, [this] {
        emit moveRequested(m_expense.id);
    });
    connect(m_deleteButton, &QToolButton::clicked, this, [this] {
        emit deleteRequested(m_expense.id);
    });

    qDebug() << "[CREATE] TransactionWidget id=" << m_expense.id
             << "category=" << m_expense.category
             << "parent=" << parentInfo(this->parentWidget());
}

TransactionWidget::~TransactionWidget()
{
    qDebug() << "[DESTROY] TransactionWidget id=" << m_expense.id
             << "category=" << m_expense.category
             << "parent=" << parentInfo(this->parentWidget());
}

void TransactionWidget::setArchived(bool archived)
{
    m_expense.archived = archived;
    if (m_moveButton) {
        m_moveButton->setText(archived ? QStringLiteral("←") : QStringLiteral("→"));
        m_moveButton->setToolTip(archived ? QStringLiteral("Вернуть из архива")
                                          : QStringLiteral("Переместить в архив (setParent)"));
    }
}
