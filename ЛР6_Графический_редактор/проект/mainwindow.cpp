#include "mainwindow.h"

#include "drawingcanvas.h"

#include <QCheckBox>
#include <QDebug>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QShortcut>
#include <QSlider>
#include <QVBoxLayout>

#include <utility>

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("mainWindow"));
    setupUi();
    refreshStatus();
    updateUndoState();
    qDebug().noquote()
        << QStringLiteral("[INIT] ShapeEditor готов: ЛКМ — рисовать, Ctrl+Z — отменить, "
                          "Ctrl+S — сохранить PNG");
}

MainWindow::~MainWindow()
{
    qDebug().noquote() << QStringLiteral("[DESTROY] MainWindow");
}

QString MainWindow::toolName(Tool t)
{
    switch (t) {
    case Tool::Line:
        return QStringLiteral("линия");
    case Tool::Rect:
        return QStringLiteral("прямоугольник");
    case Tool::Ellipse:
        return QStringLiteral("эллипс");
    }
    return {};
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("ShapeEditor — графический редактор на QPainter"));
    resize(900, 680);
    setMinimumSize(720, 560);

    // Оформление только средствами Qt Style Sheets — без .ui и без ресурсов.
    setStyleSheet(QStringLiteral(R"(
        QPushButton { padding: 5px 12px; }
        QPushButton:checked {
            background-color: #2f6fed;
            color: white;
            border: 1px solid #1f57c3;
            border-radius: 3px;
        }
        QPushButton:disabled { color: #9aa4b2; }
        QLabel#statusLabel {
            background: #f4f6f9;
            border: 1px solid #d4dae2;
            border-radius: 4px;
            padding: 5px 8px;
            color: #263238;
        }
        QLabel#hintLabel { color: #4a5563; }
        QCheckBox { spacing: 6px; }
    )"));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);

    // Строка 1: выбор инструмента, отмена и сохранение.
    auto *toolRow = new QHBoxLayout();
    toolRow->setSpacing(6);

    auto *toolLabel = new QLabel(QStringLiteral("Инструмент:"), this);
    toolLabel->setObjectName(QStringLiteral("hintLabel"));
    toolRow->addWidget(toolLabel);

    m_lineBtn = new QPushButton(QStringLiteral("Линия"), this);
    m_rectBtn = new QPushButton(QStringLiteral("Прямоугольник"), this);
    m_ellipseBtn = new QPushButton(QStringLiteral("Эллипс"), this);
    m_lineBtn->setObjectName(QStringLiteral("lineButton"));
    m_rectBtn->setObjectName(QStringLiteral("rectButton"));
    m_ellipseBtn->setObjectName(QStringLiteral("ellipseButton"));
    const QList<QPushButton *> toolButtons{m_lineBtn, m_rectBtn, m_ellipseBtn};
    for (QPushButton *b : toolButtons) {
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        toolRow->addWidget(b);
    }
    m_lineBtn->setChecked(true);
    m_lineBtn->setToolTip(QStringLiteral("Рисовать линию"));
    m_rectBtn->setToolTip(QStringLiteral("Рисовать прямоугольник"));
    m_ellipseBtn->setToolTip(QStringLiteral("Рисовать эллипс"));
    toolRow->addStretch();

    m_undoBtn = new QPushButton(QStringLiteral("Отменить"), this);
    m_undoBtn->setObjectName(QStringLiteral("undoButton"));
    m_undoBtn->setToolTip(QStringLiteral("Отменить последнюю фигуру (Ctrl+Z)"));
    m_undoBtn->setCursor(Qt::PointingHandCursor);
    m_saveBtn = new QPushButton(QStringLiteral("Сохранить PNG…"), this);
    m_saveBtn->setObjectName(QStringLiteral("saveButton"));
    m_saveBtn->setToolTip(QStringLiteral("Сохранить холст в PNG (Ctrl+S)"));
    m_saveBtn->setCursor(Qt::PointingHandCursor);
    toolRow->addWidget(m_undoBtn);
    toolRow->addWidget(m_saveBtn);
    root->addLayout(toolRow);

    // Строка 2: палитра цветов и толщина пера.
    auto *colorRow = new QHBoxLayout();
    colorRow->setSpacing(6);

    auto *colorLabel = new QLabel(QStringLiteral("Цвет:"), this);
    colorLabel->setObjectName(QStringLiteral("hintLabel"));
    colorRow->addWidget(colorLabel);

    // Кнопки-образцы цвета: обработчики — лямбды с контекстом [this, c].
    auto makeColorButton = [this, colorRow](const QColor &c) {
        auto *b = new QPushButton(this);
        b->setObjectName(QStringLiteral("colorButton_%1").arg(c.name().mid(1)));
        b->setProperty("colorHex", c.name());
        b->setFixedSize(32, 26);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(c.name());
        b->setAccessibleName(QStringLiteral("Цвет %1").arg(c.name()));
        connect(b, &QPushButton::clicked, this, [this, c] { setColor(c); });
        m_colorButtons.append(b);
        colorRow->addWidget(b);
    };
    makeColorButton(Qt::black);
    makeColorButton(QColor(QStringLiteral("#e74c3c")));
    makeColorButton(QColor(QStringLiteral("#2ecc71")));
    makeColorButton(QColor(QStringLiteral("#3498db")));
    colorRow->addSpacing(12);

    auto *widthLabel = new QLabel(QStringLiteral("Толщина:"), this);
    widthLabel->setObjectName(QStringLiteral("hintLabel"));
    colorRow->addWidget(widthLabel);

    m_widthSlider = new QSlider(Qt::Horizontal, this);
    m_widthSlider->setObjectName(QStringLiteral("penWidthSlider"));
    m_widthSlider->setRange(1, 12);
    m_widthSlider->setValue(2);
    m_widthSlider->setFixedWidth(150);
    m_widthSlider->setToolTip(QStringLiteral("Толщина пера для новых фигур (1–12 px)"));
    colorRow->addWidget(m_widthSlider);

    m_widthLabel = new QLabel(QStringLiteral("2 px"), this);
    m_widthLabel->setObjectName(QStringLiteral("penWidthLabel"));
    m_widthLabel->setMinimumWidth(42);
    colorRow->addWidget(m_widthLabel);
    colorRow->addStretch();
    root->addLayout(colorRow);

    // Строка 3: сглаживание и очистка.
    auto *miscRow = new QHBoxLayout();
    m_aaCheck = new QCheckBox(QStringLiteral("Сглаживание (Antialiasing)"), this);
    m_aaCheck->setObjectName(QStringLiteral("aaCheck"));
    m_aaCheck->setChecked(true);
    m_aaCheck->setCursor(Qt::PointingHandCursor);
    m_aaCheck->setToolTip(QStringLiteral("Включает QPainter::Antialiasing"));
    m_clearBtn = new QPushButton(QStringLiteral("Очистить"), this);
    m_clearBtn->setObjectName(QStringLiteral("clearButton"));
    m_clearBtn->setToolTip(QStringLiteral("Удалить все фигуры с холста"));
    m_clearBtn->setCursor(Qt::PointingHandCursor);
    miscRow->addWidget(m_aaCheck);
    miscRow->addStretch();
    miscRow->addWidget(m_clearBtn);
    root->addLayout(miscRow);

    // Холст тянется (stretch = 1, закрепление ЛР4).
    m_canvas = new DrawingCanvas(this);
    root->addWidget(m_canvas, 1);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("statusLabel"));
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_status->setToolTip(QStringLiteral("Текущие настройки редактора и число фигур"));
    root->addWidget(m_status);

    // Соединения: указатели на методы + контекст this (правила ЛР1/ЛР3).
    connect(m_lineBtn, &QPushButton::clicked, this, &MainWindow::selectLine);
    connect(m_rectBtn, &QPushButton::clicked, this, &MainWindow::selectRect);
    connect(m_ellipseBtn, &QPushButton::clicked, this, &MainWindow::selectEllipse);
    connect(m_aaCheck, &QCheckBox::toggled, this, &MainWindow::toggleAntialiasing);
    connect(m_clearBtn, &QPushButton::clicked, this, &MainWindow::clearCanvas);
    connect(m_undoBtn, &QPushButton::clicked, this, &MainWindow::undoLast);
    connect(m_saveBtn, &QPushButton::clicked, this, &MainWindow::savePng);

    connect(m_widthSlider, &QSlider::valueChanged, this, [this](int value) {
        m_canvas->setPenWidth(value);
        m_widthLabel->setText(QStringLiteral("%1 px").arg(value));
    });

    // Сигнал холста -> обновление статуса и доступности «Отменить».
    connect(m_canvas, &DrawingCanvas::shapesChanged, this, [this](int) {
        refreshStatus();
        updateUndoState();
    });

    // Горячие клавиши: Ctrl+Z и Ctrl+S (работают на уровне окна).
    auto *undoShortcut = new QShortcut(QKeySequence::Undo, this);
    connect(undoShortcut, &QShortcut::activated, this, &MainWindow::undoLast);
    auto *saveShortcut = new QShortcut(QKeySequence::Save, this);
    connect(saveShortcut, &QShortcut::activated, this, &MainWindow::savePng);

    // Начальное состояние палитры (подсветка выбранного образца).
    setColor(m_color);
}

void MainWindow::setTool(Tool t)
{
    m_tool = t;
    m_canvas->setTool(t);
    m_lineBtn->setChecked(t == Tool::Line);
    m_rectBtn->setChecked(t == Tool::Rect);
    m_ellipseBtn->setChecked(t == Tool::Ellipse);
    refreshStatus();
}

void MainWindow::setColor(const QColor &c)
{
    m_color = c;
    m_canvas->setColor(c);

    // Подсветка выбранного образца: у остальных — тонкая серая рамка.
    for (QPushButton *b : std::as_const(m_colorButtons)) {
        const QString hex = b->property("colorHex").toString();
        const bool selected = QColor(hex) == c;
        b->setStyleSheet(QStringLiteral("background-color:%1; border:%2; border-radius:3px;")
                             .arg(hex,
                                  selected ? QStringLiteral("2px solid #2f6fed")
                                           : QStringLiteral("1px solid #8a94a6")));
    }

    refreshStatus();
}

void MainWindow::selectLine()
{
    setTool(Tool::Line);
}

void MainWindow::selectRect()
{
    setTool(Tool::Rect);
}

void MainWindow::selectEllipse()
{
    setTool(Tool::Ellipse);
}

void MainWindow::toggleAntialiasing(bool on)
{
    m_canvas->setAntialiasing(on); // внутри уже есть update()
    refreshStatus();
}

void MainWindow::clearCanvas()
{
    m_canvas->clear(); // внутри уже есть update() и shapesChanged
}

void MainWindow::undoLast()
{
    m_canvas->undo(); // внутри уже есть update() и shapesChanged
}

void MainWindow::savePng()
{
    const QString fileName = QFileDialog::getSaveFileName(
        this,
        QStringLiteral("Сохранить холст в PNG"),
        QStringLiteral("shapeeditor.png"),
        QStringLiteral("PNG-изображение (*.png);;Все файлы (*)"));

    if (fileName.isEmpty())
        return;

    QString path = fileName;
    if (!path.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive))
        path += QStringLiteral(".png");

    const QPixmap pixmap = m_canvas->grab();
    if (pixmap.save(path, "PNG")) {
        qDebug().noquote() << QStringLiteral("[SAVE] PNG сохранён: %1 (%2×%3)")
                                  .arg(path)
                                  .arg(pixmap.width())
                                  .arg(pixmap.height());
    } else {
        qWarning().noquote() << QStringLiteral("[SAVE] не удалось сохранить PNG: %1").arg(path);
        QMessageBox::warning(this,
                             QStringLiteral("Ошибка сохранения"),
                             QStringLiteral("Не удалось сохранить файл:\n%1").arg(path));
    }
}

void MainWindow::refreshStatus()
{
    if (!m_status)
        return;

    m_status->setText(QStringLiteral("Инструмент: %1 | Цвет: %2 | Фигур: %3 | AA: %4")
                          .arg(toolName(m_tool),
                               m_color.name(),
                               QString::number(m_canvas->shapeCount()),
                               m_aaCheck->isChecked() ? QStringLiteral("вкл")
                                                      : QStringLiteral("выкл")));
}

void MainWindow::updateUndoState()
{
    if (m_undoBtn)
        m_undoBtn->setEnabled(m_canvas && m_canvas->shapeCount() > 0);
}
