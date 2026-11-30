#include "mainwindow.h"

#include "purchase_delegate.h"

#include <QComboBox>
#include <QColor>
#include <QDebug>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QItemSelection>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPalette>
#include <QPushButton>
#include <QShortcut>
#include <QStringListModel>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
    , m_model(nullptr)
    , m_view(nullptr)
    , m_secondView(nullptr)
    , m_input(nullptr)
    , m_status(nullptr)
    , m_addBtn(nullptr)
    , m_removeBtn(nullptr)
    , m_clearBtn(nullptr)
    , m_rootLayout(nullptr)
    , m_inputRow(nullptr)
    , m_btnRow(nullptr)
{
    setupUi();
    refreshStatus();
    qDebug() << "[INIT] окно создано; данные живут в модели, view их только показывает";
}

MainWindow::~MainWindow()
{
    qDebug() << "[DESTROY] MainWindow (модель и view удалятся автоматически)";
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("Менеджер списка покупок — Model-View"));
    resize(1200, 760);
    setMinimumSize(760, 560);

    m_rootLayout = new QVBoxLayout(this);
    m_rootLayout->setContentsMargins(28, 24, 28, 24);
    m_rootLayout->setSpacing(12);

    // Единый аккуратный вид без .ui: правила касаются кнопок, полей и рамки
    // карточки со списком. Сам QListView не стилизуем, чтобы кастомный
    // делегат рисовал выделение штатной палитрой.
    setStyleSheet(QStringLiteral(
        "QPushButton { padding: 6px 16px; border: 1px solid #bcc5d2;"
        " border-radius: 6px; background: #ffffff; }"
        "QPushButton:hover { background: #eef4ff; border-color: #8fb0e6; }"
        "QPushButton:pressed { background: #dbe8fb; }"
        "QPushButton:disabled { color: #9aa3af; background: #f3f5f8;"
        " border-color: #dde2e9; }"
        "QPushButton#addButton { background: #2563eb; border-color: #2563eb;"
        " color: #ffffff; font-weight: 600; }"
        "QPushButton#addButton:hover { background: #1d4ed8; }"
        "QPushButton#addButton:pressed { background: #1e40af; }"
        "QLineEdit { padding: 4px 10px; border: 1px solid #bcc5d2;"
        " border-radius: 6px; background: #ffffff;"
        " selection-background-color: #2563eb; selection-color: #ffffff; }"
        "QLineEdit:focus { border: 2px solid #2563eb; padding: 3px 9px; }"
        "QComboBox { padding: 5px 10px; border: 1px solid #bcc5d2;"
        " border-radius: 6px; background: #ffffff; }"
        "QComboBox:focus { border: 1px solid #2563eb; }"
        "QComboBox QAbstractItemView { selection-background-color: #2563eb;"
        " selection-color: #ffffff; }"
        "QLabel#hintLabel { color: #6b7280; }"
        "QLabel#statusLabel { color: #374151; }"
        "QFrame#listCard { background: #ffffff; border: 1px solid #cfd6df;"
        " border-radius: 8px; }"));

    auto *title = new QLabel(QStringLiteral("Менеджер списка покупок — Model-View"), this);
    title->setObjectName(QStringLiteral("titleLabel"));
    QFont titleFont = title->font();
    titleFont.setPointSizeF(titleFont.pointSizeF() * 1.55);
    titleFont.setBold(true);
    title->setFont(titleFont);
    m_rootLayout->addWidget(title);

    auto *subtitle = new QLabel(
        QStringLiteral("Model-View-Delegate: QStringListModel — единственный источник данных, "
                       "QListView — представление, PurchaseDelegate — отрисовка и редактор."),
        this);
    subtitle->setObjectName(QStringLiteral("subtitleLabel"));
    subtitle->setWordWrap(true);
    subtitle->setStyleSheet(QStringLiteral("color: #5b6472;"));
    m_rootLayout->addWidget(subtitle);

    // МОДЕЛЬ: создаём и наполняем стартовыми данными. Подписываемся на её
    // сигналы ДО наполнения, чтобы в логе был виден самый первый modelReset.
    m_model = new QStringListModel(this);
    m_model->setObjectName(QStringLiteral("purchaseModel"));

    connect(m_model, &QAbstractItemModel::rowsInserted, this,
            [this](const QModelIndex &parent, int first, int last) {
                qDebug() << "[MODEL] rowsInserted: parent=" << (parent.isValid() ? parent.row() : -1)
                         << "first=" << first << "last=" << last
                         << "rowCount=" << m_model->rowCount();
                refreshStatus();
            });
    connect(m_model, &QAbstractItemModel::rowsRemoved, this,
            [this](const QModelIndex &parent, int first, int last) {
                qDebug() << "[MODEL] rowsRemoved: parent=" << (parent.isValid() ? parent.row() : -1)
                         << "first=" << first << "last=" << last
                         << "rowCount=" << m_model->rowCount();
                refreshStatus();
            });
    connect(m_model, &QAbstractItemModel::dataChanged, this,
            [this](const QModelIndex &topLeft, const QModelIndex &bottomRight,
                   const QList<int> &roles) {
                qDebug() << "[MODEL] dataChanged: rows" << topLeft.row() << ".." << bottomRight.row()
                         << "roles=" << roles << "text="
                         << topLeft.data(Qt::DisplayRole).toString();
                refreshStatus();
            });
    connect(m_model, &QAbstractItemModel::modelReset, this, [this]() {
        qDebug() << "[MODEL] modelReset: строк в модели" << m_model->rowCount();
        refreshStatus();
    });

    m_model->setStringList({QStringLiteral("Молоко"), QStringLiteral("Хлеб"),
                            QStringLiteral("Яблоки")});

    // VIEW: привязываем к модели. Дальше view сам слушает её сигналы и
    // перерисовывается без ручных вызовов update().
    auto *listCard = new QFrame(this);
    listCard->setObjectName(QStringLiteral("listCard"));
    auto *listLayout = new QVBoxLayout(listCard);
    listLayout->setContentsMargins(8, 8, 8, 8);

    m_view = new QListView(listCard);
    m_view->setObjectName(QStringLiteral("purchaseListView"));
    m_view->setModel(m_model);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    // Редактирование ТОЛЬКО по двойному клику (чистота демонстрации ТЗ).
    m_view->setEditTriggers(QAbstractItemView::DoubleClicked);
    // Кастомный делегат: рисует оверлей и даёт QLineEdit для правки.
    m_view->setItemDelegate(new PurchaseDelegate(m_view));  // родитель = view
    // Цвет выделения под стать акцентной кнопке; делегат читает именно
    // QPalette::Highlight, поэтому фон и текст выделения согласованы.
    QPalette listPalette = m_view->palette();
    listPalette.setColor(QPalette::Highlight, QColor(0x25, 0x63, 0xeb));
    listPalette.setColor(QPalette::HighlightedText, QColor(Qt::white));
    m_view->setPalette(listPalette);
    m_view->setFrameShape(QFrame::NoFrame);
    m_view->setMinimumHeight(280);
    QFont viewFont = m_view->font();
    viewFont.setPointSizeF(viewFont.pointSizeF() * 1.15);
    m_view->setFont(viewFont);
    m_view->setSpacing(3);
    listLayout->addWidget(m_view);
    m_rootLayout->addWidget(listCard, /*stretch=*/1);

    // Строка ввода нового элемента + кнопка «Добавить».
    m_inputRow = new QHBoxLayout();
    m_inputRow->setSpacing(8);
    m_input = new QLineEdit(this);
    m_input->setObjectName(QStringLiteral("itemInput"));
    m_input->setPlaceholderText(QStringLiteral("Новый товар…"));
    m_input->setClearButtonEnabled(true);
    m_input->setMinimumHeight(34);
    m_addBtn = new QPushButton(QStringLiteral("Добавить"), this);
    m_addBtn->setObjectName(QStringLiteral("addButton"));
    m_addBtn->setMinimumHeight(34);
    m_addBtn->setMinimumWidth(120);
    m_inputRow->addWidget(m_input, 1);
    m_inputRow->addWidget(m_addBtn);
    m_rootLayout->addLayout(m_inputRow);

    // Панель CRUD-кнопок, прижатая влево пружиной справа.
    m_btnRow = new QHBoxLayout();
    m_btnRow->setSpacing(8);
    m_removeBtn = new QPushButton(QStringLiteral("Удалить выделенное"), this);
    m_removeBtn->setObjectName(QStringLiteral("removeButton"));
    m_removeBtn->setMinimumHeight(34);
    m_clearBtn = new QPushButton(QStringLiteral("Очистить"), this);
    m_clearBtn->setObjectName(QStringLiteral("clearButton"));
    m_clearBtn->setMinimumHeight(34);
    m_btnRow->addWidget(m_removeBtn);
    m_btnRow->addWidget(m_clearBtn);
    m_btnRow->addStretch();
    auto *hint = new QLabel(
        QStringLiteral("Подсказка: двойной клик — редактирование, Delete — удаление"), this);
    hint->setObjectName(QStringLiteral("hintLabel"));
    m_btnRow->addWidget(hint);
    m_rootLayout->addLayout(m_btnRow);

    // Бонус: второе представление ТОЙ ЖЕ модели. QComboBox — самостоятельный
    // view: он сам подписан на сигналы QStringListModel и обновляется
    // автоматически, без единой строки синхронизации в коде окна.
    auto *secondRow = new QHBoxLayout();
    secondRow->setSpacing(10);
    auto *secondLabel = new QLabel(QStringLiteral("Второе представление (та же модель)"), this);
    secondLabel->setObjectName(QStringLiteral("secondViewLabel"));
    secondLabel->setStyleSheet(QStringLiteral("color: #5b6472;"));
    m_secondView = new QComboBox(this);
    m_secondView->setObjectName(QStringLiteral("secondViewCombo"));
    m_secondView->setModel(m_model);
    m_secondView->setEditable(false);
    m_secondView->setMinimumHeight(34);
    m_secondView->setMinimumWidth(300);
    m_secondView->setMaximumWidth(460);
    m_secondView->setToolTip(QStringLiteral(
        "QComboBox привязан к тому же QStringListModel: изменения модели "
        "видны здесь автоматически."));
    secondRow->addWidget(secondLabel);
    secondRow->addWidget(m_secondView);
    secondRow->addStretch();
    m_rootLayout->addLayout(secondRow);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("statusLabel"));
    m_status->setWordWrap(true);
    m_status->setStyleSheet(QStringLiteral("color: #374151;"));
    m_rootLayout->addWidget(m_status);

    // Соединения (указатели на методы, контекст = this).
    connect(m_addBtn, &QPushButton::clicked, this, &MainWindow::addItem);
    connect(m_removeBtn, &QPushButton::clicked, this, &MainWindow::removeSelected);
    connect(m_clearBtn, &QPushButton::clicked, this, &MainWindow::clearAll);
    // Enter в поле ввода = добавить (сигнал модели не касается).
    connect(m_input, &QLineEdit::returnPressed, this, &MainWindow::addItem);

    // Выделение в view влияет на статус и доступность кнопки «Удалить».
    // Лямбда с контекстом this — правило времени жизни соединения.
    connect(m_view->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            [this](const QItemSelection &, const QItemSelection &) {
                qDebug() << "[VIEW] selectionChanged";
                refreshStatus();
            });

    // Delete удаляет выделенное, но только когда фокус именно в списке:
    // WidgetShortcut не перехватывает Delete у открытого QLineEdit-редактора.
    auto *deleteShortcut = new QShortcut(QKeySequence::Delete, m_view);
    deleteShortcut->setContext(Qt::WidgetShortcut);
    connect(deleteShortcut, &QShortcut::activated, this, &MainWindow::removeSelected);
}

void MainWindow::addItem()
{
    const QString text = m_input->text().trimmed();
    if (text.isEmpty()) {
        qDebug() << "[CRUD] addItem: пустой ввод, игнорируем";
        return;
    }

    // Изменяем МОДЕЛЬ, а не view. Вставляем строку в конец и пишем текст.
    const int row = m_model->rowCount();
    m_model->insertRow(row);
    m_model->setData(m_model->index(row, 0), text, Qt::EditRole);

    m_input->clear();
    m_input->setFocus();
    refreshStatus();
    qDebug() << "[CRUD] addItem: в модель добавлено" << text
             << ", всего строк:" << m_model->rowCount();
}

void MainWindow::removeSelected()
{
    const QModelIndexList selected = m_view->selectionModel()->selectedIndexes();
    if (selected.isEmpty()) {
        qDebug() << "[CRUD] removeSelected: ничего не выделено";
        return;
    }

    // Удаляем строку ИЗ МОДЕЛИ по индексу выделения. View обновится сам.
    const int row = selected.first().row();
    m_model->removeRow(row);
    refreshStatus();
    qDebug() << "[CRUD] removeSelected: удалена строка" << row
             << ", осталось:" << m_model->rowCount();
}

void MainWindow::clearAll()
{
    // Полная замена содержимого модели -> сигнал modelReset -> view очистится.
    m_model->setStringList({});
    refreshStatus();
    qDebug() << "[CRUD] clearAll: модель сброшена";
}

void MainWindow::refreshStatus()
{
    if (!m_model || !m_status || !m_removeBtn || !m_clearBtn)
        return;

    const int n = m_model->rowCount();
    const QModelIndexList selected = m_view && m_view->selectionModel()
                                         ? m_view->selectionModel()->selectedIndexes()
                                         : QModelIndexList();
    const bool hasSel = !selected.isEmpty();

    const QString selection = hasSel
        ? QStringLiteral("«%1»").arg(selected.first().data(Qt::DisplayRole).toString())
        : QStringLiteral("нет");
    m_status->setText(QStringLiteral("Элементов в модели: %1 | выделение: %2")
                          .arg(n)
                          .arg(selection));
    m_removeBtn->setEnabled(hasSel);
    m_clearBtn->setEnabled(n > 0);
}
