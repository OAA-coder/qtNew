#include "drawingcanvas.h"

#include <QDebug>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPalette>

#include <utility>

namespace {

QString toolName(Tool t)
{
    switch (t) {
    case Tool::Line:
        return QStringLiteral("линия");
    case Tool::Rect:
        return QStringLiteral("прямоугольник");
    case Tool::Ellipse:
        return QStringLiteral("эллипс");
    }
    return QStringLiteral("неизвестно");
}

} // namespace

DrawingCanvas::DrawingCanvas(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("drawingCanvas"));
    // Минимальный размер холста задаёт и минимальный размер всего окна.
    setMinimumSize(480, 360);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setCursor(Qt::CrossCursor);

    // Белый фон холста: без этого виджет использовал бы серый фон окна.
    QPalette pal = palette();
    pal.setColor(QPalette::Window, Qt::white);
    setPalette(pal);
    setAutoFillBackground(true);

    qDebug().noquote() << QStringLiteral("[CREATE] DrawingCanvas");
}

DrawingCanvas::~DrawingCanvas()
{
    qDebug().noquote() << QStringLiteral("[DESTROY] DrawingCanvas");
}

void DrawingCanvas::setTool(Tool t)
{
    m_tool = t;
    qDebug().noquote() << QStringLiteral("[TOOL] инструмент: %1").arg(toolName(t));
}

void DrawingCanvas::setColor(const QColor &c)
{
    m_color = c;
    qDebug().noquote() << QStringLiteral("[COLOR] цвет: %1").arg(c.name());
}

void DrawingCanvas::setPenWidth(int width)
{
    m_penWidth = qBound(1, width, 12);
    qDebug().noquote() << QStringLiteral("[WIDTH] толщина пера: %1 px").arg(m_penWidth);
}

void DrawingCanvas::setAntialiasing(bool on)
{
    m_antialiasing = on;
    update(); // эффект виден только после перерисовки
    qDebug().noquote() << QStringLiteral("[AA] сглаживание: %1")
                              .arg(on ? QStringLiteral("вкл") : QStringLiteral("выкл"));
}

void DrawingCanvas::clear()
{
    m_shapes.clear();
    m_drawing = false;
    update();
    emit shapesChanged(0);
    qDebug().noquote() << QStringLiteral("[CLEAR] холст очищен, фигур: 0");
}

bool DrawingCanvas::undo()
{
    if (m_shapes.isEmpty()) {
        qDebug().noquote() << QStringLiteral("[UNDO] нечего отменять: список фигур пуст");
        return false;
    }

    m_shapes.removeLast();
    m_drawing = false;
    update();
    emit shapesChanged(static_cast<int>(m_shapes.size()));
    qDebug().noquote() << QStringLiteral("[UNDO] отменена последняя фигура, осталось: %1")
                              .arg(m_shapes.size());
    return true;
}

void DrawingCanvas::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    // QPainter создаётся ЛОКАЛЬНО и только здесь (теория, п. 1).
    // Никакого painter'а в полях класса нет.
    QPainter p(this);

    // Сглаживание — до примитивов: это состояние painter'а.
    p.setRenderHint(QPainter::Antialiasing, m_antialiasing);

    // 1. Завершённые фигуры: картина воспроизводится из данных.
    for (const Shape &s : std::as_const(m_shapes))
        drawShape(p, s);

    // 2. «Резиновая нить»: фигура, которая тянется прямо сейчас.
    if (m_drawing)
        drawShape(p, m_current);

    qDebug().noquote() << QStringLiteral("[PAINT] фигур: %1%2 | AA: %3")
                              .arg(m_shapes.size())
                              .arg(m_drawing ? QStringLiteral(" + резина") : QString())
                              .arg(m_antialiasing ? QStringLiteral("вкл")
                                                  : QStringLiteral("выкл"));
}

void DrawingCanvas::drawShape(QPainter &p, const Shape &s) const
{
    // Перо и кисть выставляются перед КАЖДЫМ примитивом: это состояние
    // painter'а, и оно не должно протекать на следующую фигуру.
    QPen pen(s.penColor, s.penWidth);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    p.setPen(pen);

    // normalized(): корректный QRect при любом направлении протяжки
    // (вправо-вниз, влево-вверх и т. д.).
    const QRect rect = QRect(s.start, s.end).normalized();

    switch (s.tool) {
    case Tool::Line:
        p.setBrush(Qt::NoBrush); // у линии заливки нет
        p.drawLine(s.start, s.end);
        break;
    case Tool::Rect:
        p.setBrush(QBrush(s.fillColor)); // полупрозрачная заливка (alpha = 60)
        p.drawRect(rect);
        break;
    case Tool::Ellipse:
        p.setBrush(QBrush(s.fillColor));
        p.drawEllipse(rect);
        break;
    }
}

void DrawingCanvas::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }

    // Начало фигуры: заполняем временные данные. Цвет и толщина
    // копируются в Shape, поэтому смена настроек не изменит старые фигуры.
    m_drawing = true;
    m_current = Shape();
    m_current.tool = m_tool;
    m_current.penColor = m_color;
    m_current.fillColor = m_color;
    m_current.fillColor.setAlpha(60); // «стеклянная» заливка
    m_current.penWidth = m_penWidth;
    m_current.start = event->position().toPoint(); // Qt 6: pos() устарел!
    m_current.end = m_current.start;

    qDebug().noquote() << QStringLiteral("[MOUSE] press (%1, %2), инструмент: %3, цвет: %4")
                              .arg(m_current.start.x())
                              .arg(m_current.start.y())
                              .arg(toolName(m_tool))
                              .arg(m_color.name());

    update(); // показать резиновую нить «точка-в-точку»
}

void DrawingCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_drawing) {
        QWidget::mouseMoveEvent(event);
        return;
    }

    m_current.end = event->position().toPoint();
    update(); // каждое движение -> одна запланированная перерисовка
    // Лог здесь НЕ пишем: move приходит десятки раз в секунду и затопит консоль.
}

void DrawingCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !m_drawing) {
        QWidget::mouseReleaseEvent(event);
        return;
    }

    m_current.end = event->position().toPoint();
    m_shapes.append(m_current); // фигура становится постоянной (данные!)
    m_drawing = false;

    qDebug().noquote() << QStringLiteral("[MOUSE] release (%1, %2) | фигур в списке: %3")
                              .arg(m_current.end.x())
                              .arg(m_current.end.y())
                              .arg(m_shapes.size());

    update(); // финальная перерисовка без «резины»
    emit shapesChanged(static_cast<int>(m_shapes.size()));
}
