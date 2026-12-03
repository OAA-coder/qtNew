#ifndef EXPENSECHARTWIDGET_H
#define EXPENSECHARTWIDGET_H

#include <QColor>
#include <QString>
#include <QVector>
#include <QWidget>

struct CategorySlice
{
    QString category;
    double amount = 0.0;
    int count = 0;
};

// Пользовательский график расходов по категориям.
// Вся картина воспроизводится в paintEvent() из данных m_slices:
// холст ничего не «дорисовывает» по факту клика, а меняет данные и зовёт
// update(). Это прямой аналог Model-View из ЛР5, только для рисования.
class ExpenseChartWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ExpenseChartWidget(QWidget *parent = nullptr);

    void setCategoryData(const QVector<CategorySlice> &slices, double total);
    void setAntialiasing(bool on);
    bool antialiasing() const { return m_antialiasing; }
    int sliceCount() const { return m_slices.size(); }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    // Клик по столбцу: окно фильтрует список по этой категории.
    void categoryActivated(const QString &category);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    int barIndexAt(const QPoint &pos) const;
    QRectF barRect(int index) const;
    int labelWidth() const;
    QString tooltipFor(int index) const;

    QVector<CategorySlice> m_slices; // уже отсортированы и агрегированы
    double m_total = 0.0;
    bool m_antialiasing = true;
    int m_hovered = -1;
};

#endif // EXPENSECHARTWIDGET_H
