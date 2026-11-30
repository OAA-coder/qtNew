#ifndef SHAPE_H
#define SHAPE_H

#include <QColor>
#include <QPoint>

// Инструмент: какую фигуру рисует мышь.
enum class Tool { Line, Rect, Ellipse };

// Одна фигура — чистые данные, а не виджет. Цвет хранится ВНУТРИ фигуры,
// поэтому старые фигуры не перекрашиваются при смене текущего цвета.
struct Shape
{
    Tool tool = Tool::Line;
    QPoint start;                        // точка press
    QPoint end;                          // текущая/финальная точка (move/release)
    QColor penColor = Qt::black;         // контур (QPen)
    QColor fillColor = Qt::transparent;  // заливка (QBrush) для rect/ellipse
    int penWidth = 2;                    // толщина контура
};

#endif // SHAPE_H
