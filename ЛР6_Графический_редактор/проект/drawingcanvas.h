#ifndef DRAWINGCANVAS_H
#define DRAWINGCANVAS_H

#include <QColor>
#include <QList>
#include <QWidget>

#include "shape.h"

class QMouseEvent;
class QPaintEvent;
class QPainter;

// Холст: хранит фигуры и воспроизводит их в paintEvent().
//
// Q_OBJECT появился здесь ТОЛЬКО вместе с собственным сигналом
// shapesChanged(int): переопределение paintEvent/mouse* макроса не требует
// (та же граница, что resizeEvent в ЛР4 и делегат в ЛР5), а сигнал без MOC
// не работает.
class DrawingCanvas : public QWidget
{
    Q_OBJECT

public:
    explicit DrawingCanvas(QWidget *parent = nullptr);
    ~DrawingCanvas() override;

    void setTool(Tool t);
    Tool tool() const { return m_tool; }

    void setColor(const QColor &c);
    QColor color() const { return m_color; }

    void setPenWidth(int width);
    int penWidth() const { return m_penWidth; }

    void setAntialiasing(bool on);
    bool antialiasing() const { return m_antialiasing; }

    void clear();
    bool undo();
    int shapeCount() const { return static_cast<int>(m_shapes.size()); }

signals:
    // Количество фигур изменилось (окно обновляет статус и кнопку «Отменить»).
    void shapesChanged(int count);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    void drawShape(QPainter &p, const Shape &s) const;

    QList<Shape> m_shapes;    // завершённые фигуры — единственный источник картины
    Shape m_current;          // фигура в процессе («резиновая нить»)
    bool m_drawing = false;   // кнопка мыши держится
    Tool m_tool = Tool::Line;
    QColor m_color = Qt::black;
    int m_penWidth = 2;
    bool m_antialiasing = true;
};

#endif // DRAWINGCANVAS_H
