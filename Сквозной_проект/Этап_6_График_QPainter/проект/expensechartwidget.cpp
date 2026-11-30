#include "expensechartwidget.h"

#include <QDebug>
#include <QFontMetrics>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QToolTip>

#include <algorithm>

#include "format.h"

namespace {

constexpr int kBarHeight = 22;
constexpr int kBarGap = 10;
constexpr int kTop = 12;
constexpr int kSide = 14;
constexpr int kAmountWidth = 118;
constexpr int kMaxBars = 6;

QColor paletteColor(int index)
{
    static const QColor colors[] = {
        QColor(QStringLiteral("#3498db")), QColor(QStringLiteral("#e74c3c")),
        QColor(QStringLiteral("#2ecc71")), QColor(QStringLiteral("#f39c12")),
        QColor(QStringLiteral("#9b59b6")), QColor(QStringLiteral("#1abc9c")),
        QColor(QStringLiteral("#e67e22")), QColor(QStringLiteral("#34495e"))
    };
    return colors[index % (sizeof(colors) / sizeof(colors[0]))];
}

QString operationsWord(int count)
{
    const int mod100 = count % 100;
    const int mod10 = count % 10;
    if (mod100 >= 11 && mod100 <= 14)
        return QStringLiteral("операций");
    if (mod10 == 1)
        return QStringLiteral("операция");
    if (mod10 >= 2 && mod10 <= 4)
        return QStringLiteral("операции");
    return QStringLiteral("операций");
}

} // namespace

ExpenseChartWidget::ExpenseChartWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("expenseChart"));
    setMouseTracking(true);
    setMinimumSize(320, 210);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setCursor(Qt::ArrowCursor);
}

void ExpenseChartWidget::setCategoryData(const QVector<CategorySlice> &slices, double total)
{
    m_slices = slices;
    std::sort(m_slices.begin(), m_slices.end(), [](const CategorySlice &a, const CategorySlice &b) {
        return a.amount > b.amount;
    });

    // Топ-N: всё, что не поместилось, сворачиваем в один столбец «Другие».
    // Сумма «Других» сохраняется, поэтому проценты по-прежнему в сумме 100.
    if (m_slices.size() > kMaxBars) {
        CategorySlice other;
        other.category = QStringLiteral("Другие");
        for (int i = kMaxBars - 1; i < m_slices.size(); ++i) {
            other.amount += m_slices.at(i).amount;
            other.count += m_slices.at(i).count;
        }
        m_slices.resize(kMaxBars - 1);
        m_slices.append(other);
    }

    m_total = total;
    m_hovered = -1;
    setCursor(Qt::ArrowCursor);
    update();

    qDebug().noquote() << QStringLiteral("[CHART] категорий: %1, всего: %2")
                              .arg(m_slices.size())
                              .arg(formatMoney(m_total));
}

void ExpenseChartWidget::setAntialiasing(bool on)
{
    if (m_antialiasing == on)
        return;
    m_antialiasing = on;
    update();
    qDebug().noquote() << QStringLiteral("[CHART] сглаживание: %1")
                              .arg(on ? QStringLiteral("вкл") : QStringLiteral("выкл"));
}

QSize ExpenseChartWidget::sizeHint() const
{
    return QSize(560, 260);
}

QSize ExpenseChartWidget::minimumSizeHint() const
{
    return QSize(320, 210);
}

int ExpenseChartWidget::labelWidth() const
{
    return qBound(90, width() / 4, 150);
}

QRectF ExpenseChartWidget::barRect(int index) const
{
    const int left = kSide + labelWidth() + 10;
    const int right = kSide + kAmountWidth;
    const int barWidth = qMax(30, width() - left - right);
    return QRectF(left, kTop + index * (kBarHeight + kBarGap), barWidth, kBarHeight);
}

int ExpenseChartWidget::barIndexAt(const QPoint &pos) const
{
    for (int i = 0; i < m_slices.size(); ++i) {
        const QRectF bar = barRect(i);
        const QRectF hitArea(kSide, bar.top() - kBarGap / 2.0,
                             width() - 2 * kSide, bar.height() + kBarGap);
        if (hitArea.contains(pos))
            return i;
    }
    return -1;
}

QString ExpenseChartWidget::tooltipFor(int index) const
{
    if (index < 0 || index >= m_slices.size())
        return {};
    const CategorySlice &slice = m_slices.at(index);
    const double percent = m_total > 0.0 ? slice.amount / m_total * 100.0 : 0.0;
    return QStringLiteral("%1\n%2 · %3 · %4%")
        .arg(slice.category, formatMoney(slice.amount),
             QStringLiteral("%1 %2").arg(slice.count).arg(operationsWord(slice.count)))
        .arg(QLocale(QLocale::Russian).toString(percent, 'f', 1));
}

void ExpenseChartWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    // QPainter создаётся только здесь, локально, и умирает вместе с paintEvent.
    painter.setRenderHint(QPainter::Antialiasing, m_antialiasing);
    painter.fillRect(rect(), QColor(QStringLiteral("#ffffff")));

    // Пустое состояние — тоже часть картины: подсказываем, что делать.
    if (m_slices.isEmpty()) {
        QFont titleFont = painter.font();
        titleFont.setPointSize(10);
        titleFont.setBold(true);
        painter.setFont(titleFont);
        painter.setPen(QColor(QStringLiteral("#95a5a6")));
        painter.drawText(rect().adjusted(20, 0, -20, -12), Qt::AlignCenter,
                         QStringLiteral("Нет расходов для графика"));
        QFont hintFont = painter.font();
        hintFont.setPointSize(9);
        hintFont.setBold(false);
        painter.setFont(hintFont);
        painter.setPen(QColor(QStringLiteral("#b2bec3")));
        painter.drawText(rect().adjusted(20, 28, -20, 0), Qt::AlignCenter,
                         QStringLiteral("Добавьте расход — столбцы появятся автоматически"));
        return;
    }

    const double maxAmount = m_slices.first().amount > 0.0 ? m_slices.first().amount : 1.0;

    for (int i = 0; i < m_slices.size(); ++i) {
        const CategorySlice &slice = m_slices.at(i);
        const QRectF bar = barRect(i);
        const bool hovered = i == m_hovered;
        const QColor color = paletteColor(i);

        // Подпись категории и цветная точка.
        QRectF labelRect(kSide, bar.top(), labelWidth(), bar.height());
        painter.setPen(QColor(QStringLiteral("#2c3e50")));
        QFont labelFont = painter.font();
        labelFont.setPointSize(9);
        labelFont.setBold(hovered);
        painter.setFont(labelFont);
        const QFontMetrics labelMetrics(labelFont);
        painter.drawText(labelRect.adjusted(14, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter,
                         labelMetrics.elidedText(slice.category, Qt::ElideRight,
                                                 static_cast<int>(labelRect.width()) - 16));

        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(QPointF(kSide + 4, bar.center().y()), 4, 4);

        // Фоновая дорожка и заполненная часть.
        QPainterPath track;
        track.addRoundedRect(bar, kBarHeight / 2.0, kBarHeight / 2.0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(QStringLiteral("#eef3f7")));
        painter.drawPath(track);

        // Ширина пропорциональна максимальной категории, а не общей сумме:
        // так самый большой столбец всегда занимает всю дорожку.
        const double ratio = qBound(0.0, slice.amount / maxAmount, 1.0);
        QRectF fill = bar;
        fill.setWidth(qMax(6.0, bar.width() * ratio));
        QPainterPath fillPath;
        fillPath.addRoundedRect(fill, kBarHeight / 2.0, kBarHeight / 2.0);
        painter.setBrush(hovered ? color.lighter(112) : color);
        painter.setPen(hovered ? QPen(color.darker(125), 2) : Qt::NoPen);
        painter.drawPath(fillPath);

        // Сумма и доля справа.
        const double percent = m_total > 0.0 ? slice.amount / m_total * 100.0 : 0.0;
        painter.setPen(QColor(QStringLiteral("#2c3e50")));
        QFont amountFont = painter.font();
        amountFont.setPointSize(9);
        amountFont.setBold(true);
        painter.setFont(amountFont);
        const QString amountText = QStringLiteral("%1 · %2%")
                                       .arg(formatMoney(slice.amount),
                                            QLocale(QLocale::Russian).toString(percent, 'f', 1));
        const QFontMetrics amountMetrics(amountFont);
        painter.drawText(QRectF(bar.right() + 8, bar.top(), kAmountWidth - 8, bar.height()),
                         Qt::AlignRight | Qt::AlignVCenter,
                         amountMetrics.elidedText(amountText, Qt::ElideRight, kAmountWidth - 10));
    }

    if (m_hovered >= 0 && m_hovered < m_slices.size()) {
        const CategorySlice &slice = m_slices.at(m_hovered);
        const double percent = m_total > 0.0 ? slice.amount / m_total * 100.0 : 0.0;
        QFont detailFont = painter.font();
        detailFont.setPointSize(8);
        detailFont.setBold(false);
        painter.setFont(detailFont);
        painter.setPen(QColor(QStringLiteral("#5d6d7e")));
        const QString detail = QStringLiteral("%1: %2 · %3 %4 · %5% от всех расходов")
                                   .arg(slice.category, formatMoney(slice.amount))
                                   .arg(slice.count)
                                   .arg(operationsWord(slice.count))
                                   .arg(QLocale(QLocale::Russian).toString(percent, 'f', 1));
        painter.drawText(QRectF(kSide, height() - 20, width() - 2 * kSide, 16),
                         Qt::AlignLeft | Qt::AlignVCenter, detail);
    }
}

void ExpenseChartWidget::mouseMoveEvent(QMouseEvent *event)
{
    const int index = barIndexAt(event->position().toPoint());
    if (index != m_hovered) {
        m_hovered = index;
        setCursor(index >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        if (index >= 0)
            setToolTip(tooltipFor(index));
        else
            setToolTip(QString());
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void ExpenseChartWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        const int index = barIndexAt(event->position().toPoint());
        if (index >= 0) {
            const QString category = m_slices.at(index).category;
            qDebug().noquote() << QStringLiteral("[CHART] клик по категории: %1").arg(category);
            emit categoryActivated(category);
        }
    }
    QWidget::mousePressEvent(event);
}

void ExpenseChartWidget::leaveEvent(QEvent *event)
{
    if (m_hovered != -1) {
        m_hovered = -1;
        setCursor(Qt::ArrowCursor);
        setToolTip(QString());
        update();
    }
    QWidget::leaveEvent(event);
}
