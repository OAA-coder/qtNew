#include "transactiondelegate.h"

#include <QAbstractItemModel>
#include <QDebug>
#include <QDoubleSpinBox>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPainter>
#include <QStyle>
#include <QVBoxLayout>

#include "format.h"
#include "transactionmodel.h"

// Редактор ячейки: категория + сумма + примечание. Живёт внутри делегата,
// view владеет им и удаляет его автоматически (дерево объектов).
// Внутренние поля — обычные виджеты; делегат лишь переносит данные туда-обратно.
class TransactionEditor : public QWidget
{
public:
    explicit TransactionEditor(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("transactionEditor"));
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(8, 6, 8, 6);
        layout->setSpacing(4);

        auto *topRow = new QHBoxLayout();
        topRow->setSpacing(6);
        m_category = new QLineEdit(this);
        m_category->setPlaceholderText(QStringLiteral("Категория"));
        m_amount = new QDoubleSpinBox(this);
        m_amount->setRange(1.0, 10000000.0);
        m_amount->setDecimals(2);
        m_amount->setGroupSeparatorShown(true);
        m_amount->setSuffix(QStringLiteral(" ₽"));
        m_amount->setFixedWidth(140);
        topRow->addWidget(m_category, 1);
        topRow->addWidget(m_amount);

        m_note = new QLineEdit(this);
        m_note->setPlaceholderText(QStringLiteral("Примечание"));
        m_note->setClearButtonEnabled(true);

        layout->addLayout(topRow);
        layout->addWidget(m_note);

        setFocusProxy(m_category);
        setStyleSheet(QStringLiteral(
            "QWidget#transactionEditor { background: #ffffff; border: 2px solid #3498db;"
            "  border-radius: 8px; }"
            "QLineEdit, QDoubleSpinBox { background: #ffffff; border: 1px solid #cfd8dc;"
            "  border-radius: 4px; padding: 4px 6px; }"));
    }

    QLineEdit *categoryEdit() const { return m_category; }
    QDoubleSpinBox *amountSpin() const { return m_amount; }
    QLineEdit *noteEdit() const { return m_note; }

    QString category() const { return m_category->text().trimmed(); }
    double amount() const { return m_amount->value(); }
    QString note() const { return m_note->text().trimmed(); }

    void setValues(const QString &category, double amount, const QString &note)
    {
        m_category->setText(category);
        m_amount->setValue(amount);
        m_note->setText(note);
        m_category->setCursorPosition(m_category->text().size());
    }

private:
    QLineEdit *m_category = nullptr;
    QDoubleSpinBox *m_amount = nullptr;
    QLineEdit *m_note = nullptr;
};

namespace {

QColor accentFor(const QString &category)
{
    const int hue = static_cast<int>(qHash(category) % 360);
    return QColor::fromHsv(hue, 150, 185);
}

} // namespace

TransactionDelegate::TransactionDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

// Высота карточки фиксирована (94 px): по ней QListView считает прокрутку,
// а updateEditorGeometry получает готовый прямоугольник.
QSize TransactionDelegate::sizeHint(const QStyleOptionViewItem &option,
                                    const QModelIndex &index) const
{
    Q_UNUSED(index);
    return QSize(qMax(option.rect.width(), 320), 94);
}

void TransactionDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                                const QModelIndex &index) const
{
    if (!index.isValid())
        return;

    const QString category = index.data(TransactionModel::CategoryRole).toString();
    const double amount = index.data(TransactionModel::AmountRole).toDouble();
    const QDateTime dateTime = index.data(TransactionModel::DateTimeRole).toDateTime();
    const QString note = index.data(TransactionModel::NoteRole).toString();
    const bool archived = index.data(TransactionModel::ArchivedRole).toBool();
    const bool selected = option.state & QStyle::State_Selected;
    const bool hovered = option.state & QStyle::State_MouseOver;

    // Карточка с полями 6/4 px: между строками остаётся воздух, а фон
    // выделения не прилипает к краям viewport.
    const QRect card = option.rect.adjusted(6, 4, -6, -4);

    // Всё рисование — внутри save()/restore(): QListView переиспользует
    // один QPainter для всех видимых ячеек.
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    QColor background = archived ? QColor(QStringLiteral("#f7f8f9"))
                                 : QColor(Qt::white);
    if (hovered)
        background = QColor(QStringLiteral("#f2f9fd"));
    QColor border = archived ? QColor(QStringLiteral("#e1e5e8"))
                             : QColor(QStringLiteral("#dfe6e9"));
    if (selected) {
        background = QColor(QStringLiteral("#eaf4fb"));
        border = QColor(QStringLiteral("#3498db"));
    }

    painter->setPen(QPen(border, selected ? 2 : 1));
    painter->setBrush(background);
    painter->drawRoundedRect(card, 9, 9);

    // Цветная полоса слева — быстрый визуальный признак категории.
    const QColor accent = archived ? QColor(QStringLiteral("#bdc3c7")) : accentFor(category);
    QRect stripe(card.left() + 1, card.top() + 9, 5, card.height() - 18);
    painter->setPen(Qt::NoPen);
    painter->setBrush(accent);
    painter->drawRoundedRect(stripe, 2, 2);

    // Кружок с первой буквой категории.
    const QRect circle(card.left() + 16, card.center().y() - 15, 30, 30);
    painter->setBrush(accent.lighter(175));
    painter->drawEllipse(circle);
    QFont initialFont = painter->font();
    initialFont.setPointSize(11);
    initialFont.setBold(true);
    painter->setFont(initialFont);
    painter->setPen(accent.darker(150));
    const QString initial = category.isEmpty() ? QStringLiteral("?")
                                               : category.left(1).toUpper();
    painter->drawText(circle, Qt::AlignCenter, initial);

    const int textLeft = card.left() + 58;
    const int textRight = card.right() - 160;
    const QRect categoryRect(textLeft, card.top() + 12, qMax(40, textRight - textLeft), 22);
    const QRect noteRect(textLeft, card.top() + 34, qMax(40, textRight - textLeft), 18);
    const QRect dateRect(textLeft, card.top() + 54, qMax(40, textRight - textLeft), 18);

    QFont categoryFont = painter->font();
    categoryFont.setPointSize(10);
    categoryFont.setBold(true);
    painter->setFont(categoryFont);
    painter->setPen(archived ? QColor(QStringLiteral("#7f8c8d"))
                             : QColor(QStringLiteral("#2c3e50")));
    const QFontMetrics categoryMetrics(categoryFont);
    painter->drawText(categoryRect, Qt::AlignLeft | Qt::AlignVCenter,
                      categoryMetrics.elidedText(category, Qt::ElideRight,
                                                 categoryRect.width()));

    QFont smallFont = painter->font();
    smallFont.setPointSize(8);
    smallFont.setBold(false);
    painter->setFont(smallFont);
    const QFontMetrics smallMetrics(smallFont);
    painter->setPen(QColor(QStringLiteral("#7f8c8d")));
    if (!note.isEmpty()) {
        painter->drawText(noteRect, Qt::AlignLeft | Qt::AlignVCenter,
                          smallMetrics.elidedText(note, Qt::ElideRight, noteRect.width()));
    } else {
        painter->setPen(QColor(QStringLiteral("#b2bec3")));
        painter->drawText(noteRect, Qt::AlignLeft | Qt::AlignVCenter,
                          QStringLiteral("без примечания"));
    }

    painter->setPen(QColor(QStringLiteral("#95a5a6")));
    painter->drawText(dateRect, Qt::AlignLeft | Qt::AlignVCenter,
                      dateTime.toString(QStringLiteral("dd.MM.yyyy HH:mm")));

    // Сумма справа: у расхода минус и красный цвет.
    const QRect amountRect(card.right() - 150, card.top() + 12, 140, 24);
    QFont amountFont = painter->font();
    amountFont.setPointSize(10);
    amountFont.setBold(true);
    painter->setFont(amountFont);
    painter->setPen(archived ? QColor(QStringLiteral("#95a5a6"))
                             : QColor(QStringLiteral("#c0392b")));
    painter->drawText(amountRect, Qt::AlignRight | Qt::AlignVCenter,
                      QStringLiteral("−%1").arg(formatMoney(amount)));

    if (archived) {
        const QRect badge(card.right() - 84, card.top() + 40, 76, 20);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(QStringLiteral("#e8ecef")));
        painter->drawRoundedRect(badge, 11, 11);
        painter->setPen(QColor(QStringLiteral("#7f8c8d")));
        QFont badgeFont = painter->font();
        badgeFont.setPointSize(8);
        badgeFont.setBold(false);
        painter->setFont(badgeFont);
        painter->drawText(badge, Qt::AlignCenter, QStringLiteral("в архиве"));
    }

    painter->restore();
}

TransactionEditor *TransactionDelegate::makeEditor(QWidget *parent) const
{
    auto *editor = new TransactionEditor(parent);
    const auto commit = [this, editor] {
        auto *self = const_cast<TransactionDelegate *>(this);
        self->commitData(editor);
        self->closeEditor(editor, QAbstractItemDelegate::NoHint);
    };
    connect(editor->categoryEdit(), &QLineEdit::returnPressed, editor, commit);
    connect(editor->noteEdit(), &QLineEdit::returnPressed, editor, commit);
    return editor;
}

QWidget *TransactionDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                                           const QModelIndex &index) const
{
    Q_UNUSED(option);
    Q_UNUSED(index);
    qDebug() << "[EDITOR] createEditor: карточка расхода";
    return makeEditor(parent);
}

void TransactionDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    auto *expenseEditor = static_cast<TransactionEditor *>(editor);
    expenseEditor->setValues(index.data(TransactionModel::CategoryRole).toString(),
                             index.data(TransactionModel::AmountRole).toDouble(),
                             index.data(TransactionModel::NoteRole).toString());
    qDebug() << "[EDITOR] setEditorData:" << expenseEditor->category();
}

void TransactionDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                       const QModelIndex &index) const
{
    auto *expenseEditor = static_cast<TransactionEditor *>(editor);
    model->setData(index, expenseEditor->category(), Qt::EditRole);
    model->setData(index, expenseEditor->amount(), TransactionModel::AmountRole);
    model->setData(index, expenseEditor->note(), TransactionModel::NoteRole);
    qDebug() << "[EDITOR] setModelData:" << expenseEditor->category()
             << expenseEditor->amount();
}

void TransactionDelegate::updateEditorGeometry(QWidget *editor,
                                               const QStyleOptionViewItem &option,
                                               const QModelIndex &index) const
{
    Q_UNUSED(index);
    editor->setGeometry(option.rect.adjusted(8, 8, -8, -8));
}
