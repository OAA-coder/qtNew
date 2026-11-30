#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QColor>
#include <QList>
#include <QWidget>

#include "shape.h"

class DrawingCanvas;
class QCheckBox;
class QLabel;
class QPushButton;
class QSlider;

class MainWindow : public QWidget
{
    Q_OBJECT // слоты панели инструментов и сигнал холста

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void selectLine();
    void selectRect();
    void selectEllipse();
    void toggleAntialiasing(bool on);
    void clearCanvas();
    void undoLast();
    void savePng();

private:
    void setupUi();
    void setTool(Tool t);
    void setColor(const QColor &c);
    void refreshStatus();
    void updateUndoState();
    static QString toolName(Tool t);

    DrawingCanvas *m_canvas = nullptr;
    QLabel *m_status = nullptr;
    QCheckBox *m_aaCheck = nullptr;
    QPushButton *m_lineBtn = nullptr;
    QPushButton *m_rectBtn = nullptr;
    QPushButton *m_ellipseBtn = nullptr;
    QPushButton *m_clearBtn = nullptr;
    QPushButton *m_undoBtn = nullptr;
    QPushButton *m_saveBtn = nullptr;
    QSlider *m_widthSlider = nullptr;
    QLabel *m_widthLabel = nullptr;
    QList<QPushButton *> m_colorButtons;

    Tool m_tool = Tool::Line;
    QColor m_color = Qt::black;
};

#endif // MAINWINDOW_H
