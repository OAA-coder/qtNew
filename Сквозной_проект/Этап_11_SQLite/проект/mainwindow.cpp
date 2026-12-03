#include "mainwindow.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateEdit>
#include <QDateTime>
#include <QDebug>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFormLayout>
#include <QFutureWatcher>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMessageBox>
#include <QMap>
#include <QProgressBar>
#include <QStandardPaths>
#include <QPropertyAnimation>
#include <QStringConverter>
#include <QTextStream>
#include <QThread>
#include <QPushButton>
#include <QResizeEvent>
#include <QEasingCurve>
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>

#include <QtConcurrent/QtConcurrentRun>

#include <cmath>
#include <utility>

#include "amountfilter.h"
#include "csvimportworker.h"
#include "expensechartwidget.h"
#include "format.h"
#include "hotkeyfilter.h"
#include "overlays.h"
#include "projectstorage.h"
#include "reportsdialog.h"
#include "sqldialog.h"
#include "objecttreedialog.h"
#include "transactiondelegate.h"
#include "transactionfilterproxy.h"
#include "spinnerwidget.h"
#include "transactionmodel.h"

namespace {

QString policyName(QSizePolicy::Policy policy)
{
    switch (policy) {
    case QSizePolicy::Fixed:
        return QStringLiteral("Fixed");
    case QSizePolicy::Minimum:
        return QStringLiteral("Minimum");
    case QSizePolicy::Maximum:
        return QStringLiteral("Maximum");
    case QSizePolicy::Preferred:
        return QStringLiteral("Preferred");
    case QSizePolicy::Expanding:
        return QStringLiteral("Expanding");
    case QSizePolicy::MinimumExpanding:
        return QStringLiteral("MinimumExpanding");
    case QSizePolicy::Ignored:
        return QStringLiteral("Ignored");
    }
    return QStringLiteral("Unknown");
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

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("mainWindow"));
    m_categories = {QStringLiteral("Еда"), QStringLiteral("Транспорт"),
                    QStringLiteral("Жильё"), QStringLiteral("Развлечения"),
                    QStringLiteral("Здоровье")};

    m_model = new TransactionModel(this);

    setupUi();
    setupInputFilters();
    setupHotkeys();
    setupImportThread();
    setImportBusy(false);
    setupProjectWatcher();
    connectModel();
    loadData();
    connectExpenseHandler();
    rebuildCategoryButtons();
    setupTimers();
    updateSummary();

    qDebug() << "[CREATE] MainWindow (этап 11: SQLite как основное хранилище)";
    qDebug() << "[MODEL] TransactionModel + TransactionFilterProxy + TransactionDelegate";
    qDebug() << "[CHART] ExpenseChartWidget подключён к модели";
}

MainWindow::~MainWindow()
{
    shutdownImportThread();
    // Модели QSqlTableModel держат соединение: удаляем их раньше Database.
    delete m_sqlDialog;
    m_sqlDialog = nullptr;
    delete m_model;
    m_model = nullptr;
    if (m_hotkeyFilter)
        qApp->removeEventFilter(m_hotkeyFilter);
    qDebug() << "[DESTROY] MainWindow: модель, view и делегат удалятся по дереву QObject";
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("FinanceTracker — этап 11: SQLite"));
    resize(1180, 980);
    setMinimumSize(940, 740);

    setStyleSheet(QStringLiteral(
        "QWidget#mainWindow { background: #f4f6f8; }"
        "QLabel { color: #2c3e50; }"
        "QLabel#appTitle { font-size: 20pt; font-weight: 700; color: #2c3e50; }"
        "QLabel#appSubtitle { color: #7f8c8d; }"
        "QLabel#summaryLabel { color: #34495e; }"
        "QLabel#statusLabel { color: #5d6d7e; }"
        "QLabel#hintLabel { color: #95a5a6; font-size: 9pt; }"
        "QLabel#timerStatus { color: #7f8c8d; font-size: 9pt; }"
        "QLabel#warningLabel { color: #e74c3c; font-weight: 600; }"
        "QLabel#emptyViewLabel {"
        "  color: #95a5a6; background: #fbfcfd;"
        "  border: 1px dashed #dfe6e9; border-radius: 10px; padding: 30px;"
        "}"
        "QFrame#summaryCard {"
        "  background: #ffffff; border: 1px solid #e3e9ee; border-radius: 10px;"
        "}"
        "QGroupBox {"
        "  background: #ffffff; border: 1px solid #e3e9ee; border-radius: 10px;"
        "  margin-top: 14px; padding: 12px 8px 8px 8px; font-weight: 600;"
        "}"
        "QGroupBox::title {"
        "  subcontrol-origin: margin; left: 12px; padding: 0 4px; color: #2c3e50;"
        "}"
        "QLineEdit, QDoubleSpinBox, QComboBox, QDateEdit {"
        "  background: #ffffff; border: 1px solid #cfd8dc; border-radius: 6px;"
        "  padding: 6px 9px; color: #2c3e50;"
        "}"
        "QLineEdit:focus, QDoubleSpinBox:focus, QComboBox:focus, QDateEdit:focus {"
        "  border: 1px solid #3498db;"
        "}"
        "QComboBox QAbstractItemView {"
        "  background: #ffffff; selection-background-color: #3498db;"
        "  selection-color: #ffffff; border: 1px solid #cfd8dc;"
        "}"
        "QPushButton {"
        "  background: #3498db; color: #ffffff; border: none; border-radius: 6px;"
        "  padding: 8px 16px; font-weight: 600;"
        "}"
        "QPushButton:hover { background: #2980b9; }"
        "QPushButton:pressed { background: #2471a3; }"
        "QPushButton#secondaryButton { background: #e8eef3; color: #2c3e50; }"
        "QPushButton#secondaryButton:hover { background: #d6e2ea; }"
        "QPushButton#dangerButton { background: #fdecea; color: #c0392b; }"
        "QPushButton#dangerButton:hover { background: #f9d7d3; }"
        "QPushButton:disabled { background: #dfe6e9; color: #95a5a6; }"
        "QPushButton#quickButton {"
        "  background: #eaf4fb; color: #2471a3; padding: 4px 6px;"
        "  font-weight: 500; font-size: 9pt;"
        "}"
        "QPushButton#quickButton:hover { background: #d4eaf9; }"
        "QListView#expenseView {"
        "  background: #fbfcfd; border: 1px solid #e3e9ee; border-radius: 10px;"
        "}"
        "QScrollArea#formScroll, QWidget#formHost, QWidget#listPanel { background: transparent; }"
        "QProgressBar { border: none; background: #e8edf1; border-radius: 4px; }"
        "QProgressBar::chunk { background: #2ecc71; border-radius: 4px; }"
        "QCheckBox { color: #2c3e50; }"));

    m_rootLayout = new QVBoxLayout(this);
    auto *root = m_rootLayout;
    root->setContentsMargins(18, 16, 18, 14);
    root->setSpacing(12);

    // 1. Заголовок и бюджет.
    auto *header = new QHBoxLayout();
    header->setSpacing(12);

    auto *titleColumn = new QVBoxLayout();
    titleColumn->setSpacing(2);
    auto *title = new QLabel(QStringLiteral("FinanceTracker"), this);
    title->setObjectName(QStringLiteral("appTitle"));
    auto *subtitle = new QLabel(
        QStringLiteral("Сквозной проект · этап 11 · Qt SQL: SQLite, QSqlTableModel, транзакции"), this);
    subtitle->setObjectName(QStringLiteral("appSubtitle"));
    titleColumn->addWidget(title);
    titleColumn->addWidget(subtitle);
    header->addLayout(titleColumn, 1);

    m_budgetSpin = new QDoubleSpinBox(this);
    m_budgetSpin->setObjectName(QStringLiteral("budgetSpin"));
    m_budgetSpin->setRange(1000.0, 10000000.0);
    m_budgetSpin->setDecimals(0);
    m_budgetSpin->setSingleStep(500.0);
    m_budgetSpin->setPrefix(QStringLiteral("Бюджет: "));
    m_budgetSpin->setSuffix(QStringLiteral(" ₽"));
    m_budgetSpin->setValue(m_model->budget());
    m_budgetSpin->setGroupSeparatorShown(true);
    m_budgetSpin->setFixedWidth(250);
    header->addWidget(m_budgetSpin, 0, Qt::AlignTop);
    root->addLayout(header);

    // 2. Сводка и индикатор.
    auto *summaryCard = new QFrame(this);
    summaryCard->setObjectName(QStringLiteral("summaryCard"));
    auto *summaryLayout = new QHBoxLayout(summaryCard);
    summaryLayout->setContentsMargins(14, 10, 14, 10);
    summaryLayout->setSpacing(16);

    m_summaryLabel = new QLabel(summaryCard);
    m_summaryLabel->setObjectName(QStringLiteral("summaryLabel"));
    summaryLayout->addWidget(m_summaryLabel);

    // Спиннер — дочерний виджет строки сводки. Скрыт через opacity-эффект,
    // появляется только на время проверки данных.
    m_spinner = new SpinnerWidget(summaryCard);
    summaryLayout->addWidget(m_spinner, 0, Qt::AlignVCenter);

    m_progress = new QProgressBar(summaryCard);
    m_progress->setObjectName(QStringLiteral("budgetProgress"));
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_progress->setTextVisible(false);
    m_progress->setFixedHeight(10);
    summaryLayout->addWidget(m_progress, 1);
    root->addWidget(summaryCard);

    m_warningLabel = new QLabel(this);
    m_warningLabel->setObjectName(QStringLiteral("warningLabel"));
    m_warningLabel->setFixedHeight(20);
    root->addWidget(m_warningLabel);

    // 3. Сплиттер: слева форма, справа Model-View.
    m_splitter = new QSplitter(Qt::Horizontal, this);
    m_splitter->setObjectName(QStringLiteral("mainSplitter"));
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setHandleWidth(6);

    auto *formScroll = new QScrollArea(m_splitter);
    formScroll->setObjectName(QStringLiteral("formScroll"));
    formScroll->setWidgetResizable(true);
    formScroll->setFrameShape(QFrame::NoFrame);
    formScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    formScroll->setMinimumWidth(330);
    formScroll->setMaximumWidth(470);

    auto *formHost = new QWidget(formScroll);
    formHost->setObjectName(QStringLiteral("formHost"));
    auto *formColumn = new QVBoxLayout(formHost);
    formColumn->setContentsMargins(0, 0, 4, 0);
    formColumn->setSpacing(10);

    auto *expenseGroup = new QGroupBox(QStringLiteral("Новый расход"), formHost);
    m_formLayout = new QFormLayout(expenseGroup);
    m_formLayout->setContentsMargins(12, 16, 12, 8);
    m_formLayout->setHorizontalSpacing(10);
    m_formLayout->setVerticalSpacing(8);
    m_formLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_formLayout->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    m_categoryCombo = new QComboBox(expenseGroup);
    m_categoryCombo->setObjectName(QStringLiteral("categoryCombo"));
    m_categoryCombo->setEditable(true);
    m_categoryCombo->setInsertPolicy(QComboBox::NoInsert);
    m_categoryCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    if (m_categoryCombo->lineEdit())
        m_categoryCombo->lineEdit()->setPlaceholderText(QStringLiteral("Например, Продукты"));

    // Было: QDoubleSpinBox. Стало: QLineEdit + AmountFilter (ЛР7).
    // Спин-бокс валидирует сам и прячет путь события; с QLineEdit видно,
    // как фильтр отсекает буквы и лишние разделители до виджета.
    m_amountEdit = new QLineEdit(expenseGroup);
    m_amountEdit->setObjectName(QStringLiteral("amountEdit"));
    m_amountEdit->setPlaceholderText(QStringLiteral("Например, 1250,50"));
    m_amountEdit->setClearButtonEnabled(true);
    m_amountEdit->setMaxLength(16);
    m_amountEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_dateEdit = new QDateEdit(QDate::currentDate(), expenseGroup);
    m_dateEdit->setObjectName(QStringLiteral("dateEdit"));
    m_dateEdit->setCalendarPopup(true);
    m_dateEdit->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    m_dateEdit->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_dateEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_noteEdit = new QLineEdit(expenseGroup);
    m_noteEdit->setObjectName(QStringLiteral("noteEdit"));
    m_noteEdit->setPlaceholderText(QStringLiteral("Примечание (необязательно)"));
    m_noteEdit->setClearButtonEnabled(true);
    m_noteEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    m_addButton = new QPushButton(QStringLiteral("Добавить расход"), expenseGroup);
    m_addButton->setObjectName(QStringLiteral("addButton"));
    m_addButton->setCursor(Qt::PointingHandCursor);
    m_addButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    m_formLayout->addRow(QStringLiteral("Категория:"), m_categoryCombo);
    m_formLayout->addRow(QStringLiteral("Сумма:"), m_amountEdit);
    m_formLayout->addRow(QStringLiteral("Дата:"), m_dateEdit);
    m_formLayout->addRow(QStringLiteral("Примечание:"), m_noteEdit);
    m_formLayout->addRow(m_addButton);
    formColumn->addWidget(expenseGroup);

    auto *categoriesGroup = new QGroupBox(QStringLiteral("Быстрые категории"), formHost);
    auto *categoriesLayout = new QVBoxLayout(categoriesGroup);
    categoriesLayout->setContentsMargins(12, 16, 12, 8);
    categoriesLayout->setSpacing(6);

    m_quickButtonsLayout = new QGridLayout();
    m_quickButtonsLayout->setHorizontalSpacing(4);
    m_quickButtonsLayout->setVerticalSpacing(4);
    categoriesLayout->addLayout(m_quickButtonsLayout);

    auto *categoriesButtonsRow = new QHBoxLayout();
    categoriesButtonsRow->setSpacing(6);
    m_addCategoryButton = new QPushButton(QStringLiteral("+ Категория"), categoriesGroup);
    m_addCategoryButton->setObjectName(QStringLiteral("secondaryButton"));
    m_addCategoryButton->setCursor(Qt::PointingHandCursor);
    m_resetCategoriesButton = new QPushButton(QStringLiteral("Сброс"), categoriesGroup);
    m_resetCategoriesButton->setObjectName(QStringLiteral("secondaryButton"));
    m_resetCategoriesButton->setCursor(Qt::PointingHandCursor);
    categoriesButtonsRow->addWidget(m_addCategoryButton);
    categoriesButtonsRow->addWidget(m_resetCategoriesButton);
    categoriesButtonsRow->addStretch(1);
    categoriesLayout->addLayout(categoriesButtonsRow);
    formColumn->addWidget(categoriesGroup);

    auto *importGroup = new QGroupBox(QStringLiteral("Фоновый импорт CSV (QThread)"), formHost);
    auto *importLayout = new QVBoxLayout(importGroup);
    importLayout->setContentsMargins(12, 16, 12, 8);
    importLayout->setSpacing(6);

    m_generateCsvButton = new QPushButton(QStringLiteral("Создать демо-CSV (~13 МБ)"), importGroup);
    m_generateCsvButton->setObjectName(QStringLiteral("generateCsvButton"));
    m_importButton = new QPushButton(QStringLiteral("Импорт CSV…"), importGroup);
    m_importButton->setObjectName(QStringLiteral("importCsvButton"));

    auto *importButtonsRow = new QHBoxLayout();
    importButtonsRow->setSpacing(6);
    m_cancelImportButton = new QPushButton(QStringLiteral("Отмена"), importGroup);
    m_cancelImportButton->setObjectName(QStringLiteral("cancelImportButton"));
    m_snapshotButton = new QPushButton(QStringLiteral("Снимок"), importGroup);
    m_snapshotButton->setObjectName(QStringLiteral("importSnapshotButton"));
    importButtonsRow->addWidget(m_cancelImportButton);
    importButtonsRow->addWidget(m_snapshotButton);

    m_importProgress = new QProgressBar(importGroup);
    m_importProgress->setObjectName(QStringLiteral("importProgress"));
    m_importProgress->setRange(0, 100);
    m_importProgress->setValue(0);

    m_importSnapshot = new QLabel(QStringLiteral("Снимок топ-категорий появится здесь"), importGroup);
    m_importSnapshot->setObjectName(QStringLiteral("importSnapshot"));
    m_importSnapshot->setWordWrap(true);

    importLayout->addWidget(m_generateCsvButton);
    importLayout->addWidget(m_importButton);
    importLayout->addLayout(importButtonsRow);
    importLayout->addWidget(m_importProgress);
    importLayout->addWidget(m_importSnapshot);
    formColumn->addWidget(importGroup);

    auto *timerGroup = new QGroupBox(QStringLiteral("Таймер и обработчик"), formHost);
    auto *timerLayout = new QVBoxLayout(timerGroup);
    timerLayout->setContentsMargins(12, 16, 12, 8);
    timerLayout->setSpacing(6);

    auto *timerTop = new QHBoxLayout();
    timerTop->setSpacing(6);
    m_timerButton = new QPushButton(QStringLiteral("Стоп"), timerGroup);
    m_timerButton->setObjectName(QStringLiteral("secondaryButton"));
    m_timerButton->setCursor(Qt::PointingHandCursor);
    m_modeButton = new QPushButton(QStringLiteral("Режим: копия JSON"), timerGroup);
    m_modeButton->setObjectName(QStringLiteral("secondaryButton"));
    m_modeButton->setCursor(Qt::PointingHandCursor);
    timerTop->addWidget(m_timerButton);
    timerTop->addWidget(m_modeButton, 1);
    timerLayout->addLayout(timerTop);

    m_timerStatus = new QLabel(timerGroup);
    m_timerStatus->setObjectName(QStringLiteral("timerStatus"));
    m_timerStatus->setWordWrap(true);
    timerLayout->addWidget(m_timerStatus);

    m_handlerButton = new QPushButton(QStringLiteral("Обработчик: A (статус)"), timerGroup);
    m_handlerButton->setObjectName(QStringLiteral("secondaryButton"));
    m_handlerButton->setCursor(Qt::PointingHandCursor);
    timerLayout->addWidget(m_handlerButton);
    formColumn->addWidget(timerGroup);
    formColumn->addStretch(1);
    formScroll->setWidget(formHost);

    // Правая колонка: поиск, фильтр, сортировка, список и CRUD.
    auto *listPanel = new QWidget(m_splitter);
    listPanel->setObjectName(QStringLiteral("listPanel"));
    listPanel->setMinimumWidth(430);
    auto *listLayout = new QVBoxLayout(listPanel);
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->setSpacing(8);

    // График на QPainter — этап 6. Он не знает про TransactionModel:
    // окно агрегирует данные и передаёт готовые CategorySlice.
    auto *chartGroup = new QGroupBox(QStringLiteral("Расходы по категориям (топ-5 + «Другие»)"),
                                     listPanel);
    chartGroup->setMaximumHeight(310);
    auto *chartLayout = new QVBoxLayout(chartGroup);
    chartLayout->setContentsMargins(10, 16, 10, 8);
    chartLayout->setSpacing(4);

    auto *chartTop = new QHBoxLayout();
    chartTop->setSpacing(8);
    auto *chartHint = new QLabel(
        QStringLiteral("Клик по столбцу — отфильтровать список по категории"), chartGroup);
    chartHint->setObjectName(QStringLiteral("hintLabel"));
    m_chartAaCheck = new QCheckBox(QStringLiteral("Сглаживание (AA)"), chartGroup);
    m_chartAaCheck->setObjectName(QStringLiteral("chartAaCheck"));
    m_chartAaCheck->setChecked(true);
    chartTop->addWidget(chartHint);
    chartTop->addStretch(1);
    chartTop->addWidget(m_chartAaCheck);
    chartLayout->addLayout(chartTop);

    m_chart = new ExpenseChartWidget(chartGroup);
    m_chart->setMinimumHeight(210);
    chartLayout->addWidget(m_chart, 1);
    listLayout->addWidget(chartGroup);

    auto *filterRow = new QHBoxLayout();
    filterRow->setSpacing(6);
    m_searchEdit = new QLineEdit(listPanel);
    m_searchEdit->setObjectName(QStringLiteral("searchEdit"));
    m_searchEdit->setPlaceholderText(QStringLiteral("Поиск по категории или примечанию…"));
    m_searchEdit->setClearButtonEnabled(true);

    m_filterCombo = new QComboBox(listPanel);
    m_filterCombo->setObjectName(QStringLiteral("filterCombo"));
    m_filterCombo->addItems({QStringLiteral("Все"), QStringLiteral("Активные"),
                             QStringLiteral("Архив")});
    m_filterCombo->setMinimumWidth(135);

    m_sortCombo = new QComboBox(listPanel);
    m_sortCombo->setObjectName(QStringLiteral("sortCombo"));
    m_sortCombo->addItems({QStringLiteral("Сначала новые"), QStringLiteral("Сначала дорогие"),
                           QStringLiteral("По категории")});
    m_sortCombo->setMinimumWidth(160);

    filterRow->addWidget(m_searchEdit, 1);
    filterRow->addWidget(m_filterCombo);
    filterRow->addWidget(m_sortCombo);
    listLayout->addLayout(filterRow);

    m_proxy = new TransactionFilterProxy(this);
    m_proxy->setSourceModel(m_model);
    m_proxy->sort(0, Qt::DescendingOrder);

    m_listStack = new QStackedWidget(listPanel);
    m_listStack->setObjectName(QStringLiteral("listStack"));

    m_view = new QListView(m_listStack);
    m_view->setObjectName(QStringLiteral("expenseView"));
    m_view->setModel(m_proxy);
    m_delegate = new TransactionDelegate(m_view);
    m_view->setItemDelegate(m_delegate);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    m_view->setEditTriggers(QAbstractItemView::DoubleClicked);
    m_view->setUniformItemSizes(true);
    m_view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_view->setMouseTracking(true);
    m_view->setFrameShape(QFrame::NoFrame);
    m_view->setSpacing(0);

    m_emptyLabel = new QLabel(m_listStack);
    m_emptyLabel->setObjectName(QStringLiteral("emptyViewLabel"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setWordWrap(true);

    m_listStack->addWidget(m_view);
    m_listStack->addWidget(m_emptyLabel);
    m_listStack->setCurrentWidget(m_view);
    listLayout->addWidget(m_listStack, 1);

    auto *crudRow = new QHBoxLayout();
    crudRow->setSpacing(8);
    m_archiveButton = new QPushButton(QStringLiteral("В архив"), listPanel);
    m_archiveButton->setObjectName(QStringLiteral("secondaryButton"));
    m_archiveButton->setCursor(Qt::PointingHandCursor);
    m_deleteButton = new QPushButton(QStringLiteral("Удалить"), listPanel);
    m_deleteButton->setObjectName(QStringLiteral("secondaryButton"));
    m_deleteButton->setCursor(Qt::PointingHandCursor);
    m_clearButton = new QPushButton(QStringLiteral("Очистить всё"), listPanel);
    m_clearButton->setObjectName(QStringLiteral("dangerButton"));
    m_clearButton->setCursor(Qt::PointingHandCursor);
    auto *listHint = new QLabel(QStringLiteral("Двойной клик по карточке — редактирование"),
                                listPanel);
    listHint->setObjectName(QStringLiteral("hintLabel"));
    crudRow->addWidget(m_archiveButton);
    crudRow->addWidget(m_deleteButton);
    crudRow->addWidget(m_clearButton);
    crudRow->addStretch(1);
    crudRow->addWidget(listHint);
    listLayout->addLayout(crudRow);

    m_splitter->addWidget(formScroll);
    m_splitter->addWidget(listPanel);
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({360, 760});
    root->addWidget(m_splitter, 1);

    // 4. Нижняя панель.
    auto *bottomRow = new QHBoxLayout();
    bottomRow->setSpacing(10);
    m_checkButton = new QPushButton(QStringLiteral("Проверить данные"), this);
    m_checkButton->setObjectName(QStringLiteral("checkButton"));
    m_summaryButton = new QPushButton(QStringLiteral("Сводка"), this);
    m_summaryButton->setObjectName(QStringLiteral("summaryButton"));
    m_treeButton = new QPushButton(QStringLiteral("Дерево объектов"), this);
    m_treeButton->setObjectName(QStringLiteral("secondaryButton"));
    m_treeButton->setCursor(Qt::PointingHandCursor);
    m_dumpButton = new QPushButton(QStringLiteral("Дамп политик"), this);
    m_dumpButton->setObjectName(QStringLiteral("secondaryButton"));
    m_dumpButton->setCursor(Qt::PointingHandCursor);
    m_densityButton = new QPushButton(QStringLiteral("Компактный вид"), this);
    m_densityButton->setObjectName(QStringLiteral("secondaryButton"));
    m_densityButton->setCursor(Qt::PointingHandCursor);
    auto *hint = new QLabel(
        QStringLiteral("Данные — в TransactionModel, карточка — в делегате"), this);
    hint->setObjectName(QStringLiteral("hintLabel"));
    bottomRow->addWidget(m_checkButton);
    bottomRow->addWidget(m_summaryButton);
    bottomRow->addWidget(m_treeButton);
    bottomRow->addWidget(m_dumpButton);
    bottomRow->addWidget(m_densityButton);
    bottomRow->addStretch(1);
    bottomRow->addWidget(hint);
    root->addLayout(bottomRow);

    // Файловые операции этапа 10: отчёты в каталоге данных приложения.
    auto *reportsRow = new QHBoxLayout();
    reportsRow->setSpacing(8);
    m_sqlButton = new QPushButton(QStringLiteral("База данных (SQL)"), this);
    m_sqlButton->setObjectName(QStringLiteral("sqlButton"));
    m_reportsButton = new QPushButton(QStringLiteral("Файлы отчётов"), this);
    m_reportsButton->setObjectName(QStringLiteral("reportsButton"));
    m_exportTextButton = new QPushButton(QStringLiteral("Экспорт TXT"), this);
    m_exportTextButton->setObjectName(QStringLiteral("exportTextButton"));
    m_backupButton = new QPushButton(QStringLiteral("Резервная копия BIN"), this);
    m_backupButton->setObjectName(QStringLiteral("backupButton"));
    m_loadBinaryButton = new QPushButton(QStringLiteral("Загрузить BIN…"), this);
    m_loadBinaryButton->setObjectName(QStringLiteral("loadBinaryButton"));
    auto *storageHint = new QLabel(
        QStringLiteral("Данные: QStandardPaths::AppDataLocation"), this);
    storageHint->setObjectName(QStringLiteral("hintLabel"));
    reportsRow->addWidget(m_sqlButton);
    reportsRow->addWidget(m_reportsButton);
    reportsRow->addWidget(m_exportTextButton);
    reportsRow->addWidget(m_backupButton);
    reportsRow->addWidget(m_loadBinaryButton);
    reportsRow->addStretch(1);
    reportsRow->addWidget(storageHint);
    root->addLayout(reportsRow);

    m_statusLabel = new QLabel(
        QStringLiteral("Готово. Добавьте расход: модель обновит список и сводку."), this);
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));
    m_statusLabel->setWordWrap(true);
    root->addWidget(m_statusLabel);

    connect(m_addButton, &QPushButton::clicked, this, &MainWindow::addExpenseFromForm);
    if (m_categoryCombo->lineEdit()) {
        connect(m_categoryCombo->lineEdit(), &QLineEdit::returnPressed,
                this, &MainWindow::addExpenseFromForm);
    }
    connect(m_noteEdit, &QLineEdit::returnPressed, this, &MainWindow::addExpenseFromForm);
    connect(m_amountEdit, &QLineEdit::returnPressed, this, &MainWindow::addExpenseFromForm);
    connect(m_archiveButton, &QPushButton::clicked, this, &MainWindow::archiveSelected);
    connect(m_deleteButton, &QPushButton::clicked, this, &MainWindow::deleteSelected);
    connect(m_clearButton, &QPushButton::clicked, this, &MainWindow::clearAllExpenses);
    connect(m_generateCsvButton, &QPushButton::clicked, this, &MainWindow::generateSampleCsv);
    connect(m_importButton, &QPushButton::clicked, this, &MainWindow::startImport);
    connect(m_cancelImportButton, &QPushButton::clicked, this, &MainWindow::cancelImport);
    connect(m_snapshotButton, &QPushButton::clicked, this, &MainWindow::showImportSnapshot);
    connect(m_sqlButton, &QPushButton::clicked, this, &MainWindow::showSqlDialog);
    connect(m_reportsButton, &QPushButton::clicked, this, &MainWindow::showReportsDialog);
    connect(m_exportTextButton, &QPushButton::clicked, this, &MainWindow::exportTextReport);
    connect(m_backupButton, &QPushButton::clicked, this, &MainWindow::backupBinary);
    connect(m_loadBinaryButton, &QPushButton::clicked, this, &MainWindow::loadBinaryBackup);
    connect(m_checkButton, &QPushButton::clicked, this, &MainWindow::runDataCheck);
    connect(m_summaryButton, &QPushButton::clicked, this, &MainWindow::showSummaryDialog);
    connect(m_treeButton, &QPushButton::clicked, this, &MainWindow::showObjectTree);
    connect(m_dumpButton, &QPushButton::clicked, this, &MainWindow::dumpLayoutInfo);
    connect(m_densityButton, &QPushButton::clicked, this, &MainWindow::toggleDensity);
    connect(m_budgetSpin, &QDoubleSpinBox::valueChanged, this, [this](double value) {
        m_model->setBudget(value);
    });
    connect(m_timerButton, &QPushButton::clicked, this, &MainWindow::toggleTimer);
    connect(m_modeButton, &QPushButton::clicked, this, &MainWindow::toggleTimerMode);
    connect(m_handlerButton, &QPushButton::clicked, this, &MainWindow::toggleExpenseHandler);
    connect(m_addCategoryButton, &QPushButton::clicked, this, &MainWindow::addCategory);
    connect(m_resetCategoriesButton, &QPushButton::clicked, this, &MainWindow::resetCategories);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &MainWindow::applyFilters);
    connect(m_filterCombo, &QComboBox::currentIndexChanged, this, &MainWindow::applyFilters);
    connect(m_sortCombo, &QComboBox::currentIndexChanged, this, &MainWindow::applySort);
    connect(m_chartAaCheck, &QCheckBox::toggled, this, [this](bool on) {
        m_chart->setAntialiasing(on);
        setStatus(QStringLiteral("Сглаживание графика: %1.")
                      .arg(on ? QStringLiteral("включено") : QStringLiteral("выключено")));
    });
    connect(m_chart, &ExpenseChartWidget::categoryActivated, this,
            [this](const QString &category) {
                if (category == QStringLiteral("Другие")) {
                    m_filterCombo->setCurrentIndex(0);
                    m_searchEdit->clear();
                    setStatus(QStringLiteral("«Другие» — агрегированные категории; "
                                             "список не фильтруется."));
                    return;
                }
                if (m_filterCombo->currentIndex() != 0)
                    m_filterCombo->setCurrentIndex(0);
                m_searchEdit->setText(category);
                setStatus(QStringLiteral("График: категория «%1» — список отфильтрован.")
                              .arg(category));
            });
    m_notification = new NotificationWidget(this);
    m_notification->hide();
}

void MainWindow::setupImportThread()
{
    m_importThread = new QThread(this);          // управляющий объект — в GUI-потоке
    m_importWorker = new CsvImportWorker();      // БЕЗ родителя: иначе moveToThread нельзя
    m_importWorker->moveToThread(m_importThread);

    connect(m_importThread, &QThread::finished, m_importWorker.data(), &QObject::deleteLater);
    connect(this, &MainWindow::runImport, m_importWorker.data(), &CsvImportWorker::importFile);

    connect(m_importWorker.data(), &CsvImportWorker::progressChanged,
            this, &MainWindow::onImportProgress, Qt::QueuedConnection);
    connect(m_importWorker.data(), &CsvImportWorker::finished,
            this, &MainWindow::onImportFinished, Qt::QueuedConnection);
    connect(m_importWorker.data(), &CsvImportWorker::errorOccurred,
            this, &MainWindow::onImportError, Qt::QueuedConnection);
    connect(m_importWorker.data(), &CsvImportWorker::cancelled,
            this, &MainWindow::onImportCancelled, Qt::QueuedConnection);

    m_importThread->start();
    qDebug() << "[IMPORT] рабочий поток запущен";
}

void MainWindow::setupInputFilters()
{
    // Фильтр уровня получателя: стоит только на поле суммы. qApp-фильтр
    // ниже отвечает за горячие клавиши — два разных уровня в одном окне.
    m_amountFilter = new AmountFilter(this);
    m_amountEdit->installEventFilter(m_amountFilter);

    connect(m_amountFilter, &AmountFilter::inputBlocked, this,
            [this](const QString &reason) {
                ++m_blockedInputs;
                setStatus(QStringLiteral("Ввод в сумму отклонён: %1 (всего: %2)")
                              .arg(reason)
                              .arg(m_blockedInputs),
                          true);
                qDebug().noquote() << QStringLiteral("[BLOCK] %1").arg(reason);
            });

    qDebug() << "[FILTER] AmountFilter установлен на amountEdit";
}

void MainWindow::setupHotkeys()
{
    // Ctrl+S и Ctrl+N — QShortcut с контекстом приложения: работают при
    // любом фокусе и не требуют фильтра.
    auto *saveShortcut = new QShortcut(QKeySequence::Save, this);
    saveShortcut->setObjectName(QStringLiteral("shortcutSave"));
    saveShortcut->setContext(Qt::ApplicationShortcut);
    connect(saveShortcut, &QShortcut::activated, this, [this] { saveNow(false); });

    auto *newShortcut = new QShortcut(QKeySequence::New, this);
    newShortcut->setObjectName(QStringLiteral("shortcutNew"));
    newShortcut->setContext(Qt::ApplicationShortcut);
    connect(newShortcut, &QShortcut::activated, this, &MainWindow::focusAmountField);

    // Ctrl+F — фильтр на qApp: сочетание не задаётся ни одному виджету,
    // поэтому срабатывает независимо от фокуса.
    m_hotkeyFilter = new HotkeyFilter(this);
    qApp->installEventFilter(m_hotkeyFilter);
    connect(m_hotkeyFilter, &HotkeyFilter::findRequested,
            this, &MainWindow::focusSearchField);

    qDebug() << "[HOTKEY] Ctrl+S — сохранить, Ctrl+N — новый расход, Ctrl+F — поиск";
}

void MainWindow::focusAmountField()
{
    if (m_categoryCombo->currentText().trimmed().isEmpty()) {
        m_categoryCombo->setFocus();
        setStatus(QStringLiteral("Ctrl+N: новый расход — выберите или введите категорию."));
        return;
    }
    m_amountEdit->setFocus();
    m_amountEdit->selectAll();
    setStatus(QStringLiteral("Ctrl+N: новый расход — введите сумму и нажмите Enter."));
}

void MainWindow::focusSearchField()
{
    m_searchEdit->setFocus();
    m_searchEdit->selectAll();
    setStatus(QStringLiteral("Ctrl+F: поиск по категории или примечанию."));
    qDebug() << "[HOTKEY] фокус переведён в поиск";
}

void MainWindow::runDataCheck()
{
    if (m_checking)
        return;
    m_checking = true;
    m_checkButton->setEnabled(false);

    // Проверка мгновенная, поэтому спиннер показывается не меньше 1,2 с:
    // иначе индикатор мигал бы один кадр. Это тот же приём «минимального
    // времени показа», что и в реальных загрузках.
    m_spinner->startSpin();
    m_spinner->fadeIn(250);
    setStatus(QStringLiteral("Проверка данных…"));
    qDebug().noquote() << QStringLiteral("[CHECK] начало проверки");
    QTimer::singleShot(1200, this, &MainWindow::finishDataCheck);
}

void MainWindow::finishDataCheck()
{
    int large = 0;
    int duplicates = 0;
    int emptyNotes = 0;
    QMap<QString, int> seen;
    const double threshold = m_model->budget() * 0.2;

    for (int row = 0; row < m_model->rowCount(); ++row) {
        const Expense &expense = m_model->expenseAt(row);
        if (expense.amount > threshold)
            ++large;
        if (expense.note.isEmpty())
            ++emptyNotes;
        const QString key = expense.category + QLatin1Char('|')
                            + QString::number(expense.amount, 'f', 2);
        if (seen.value(key) > 0)
            ++duplicates;
        seen[key] += 1;
    }

    m_spinner->fadeOut(250);
    QTimer::singleShot(300, m_spinner, &SpinnerWidget::stopSpin);
    m_checking = false;
    m_checkButton->setEnabled(true);

    const QString text = QStringLiteral(
        "Проверка: крупных расходов %1, дублей %2, без примечания %3")
                             .arg(large).arg(duplicates).arg(emptyNotes);
    setStatus(text);
    qDebug().noquote() << QStringLiteral("[CHECK] %1").arg(text);

    if (m_notification)
        m_notification->showAnimated(text, 350, 2600, 350);
}

void MainWindow::showSummaryDialog()
{
    double topAmount = 0.0;
    QString topCategory;
    QMap<QString, double> totals;
    for (int row = 0; row < m_model->rowCount(); ++row) {
        const Expense &expense = m_model->expenseAt(row);
        totals[expense.category] += expense.amount;
    }
    for (auto it = totals.cbegin(); it != totals.cend(); ++it) {
        if (it.value() > topAmount) {
            topAmount = it.value();
            topCategory = it.key();
        }
    }

    if (!m_summaryDialog)
        m_summaryDialog = new SummaryDialog(this);
    m_summaryDialog->setSummary(
        QStringLiteral("Бюджет: %1\nПотрачено: %2\nОстаток: %3\n"
                       "Операций: %4, из них в архиве: %5\n"
                       "Крупнейшая категория: %6 (%7)")
            .arg(formatMoney(m_model->budget()),
                 formatMoney(m_model->total()),
                 formatMoney(m_model->remaining()))
            .arg(m_model->rowCount())
            .arg(m_model->archivedCount())
            .arg(topCategory.isEmpty() ? QStringLiteral("—") : topCategory,
                 formatMoney(topAmount)));
    m_summaryDialog->showAnimated();
    setStatus(QStringLiteral("Сводка показана с анимацией windowOpacity."));
}

double MainWindow::parseAmount(const QString &text, bool *ok) const
{
    // Принимаем и «1250,50», и «1250.50», и «1 250,50»: человеку удобно,
    // а хранение всё равно в double.
    QString normalized = text.trimmed();
    normalized.remove(QLatin1Char(' '));
    normalized.remove(QChar(0x00A0));
    normalized.replace(QLatin1Char(','), QLatin1Char('.'));

    bool parsed = false;
    const double value = normalized.toDouble(&parsed);
    const bool valid = parsed && std::isfinite(value) && value > 0.0;
    if (ok)
        *ok = valid;
    return valid ? value : 0.0;
}

void MainWindow::connectModel()
{
    connect(m_model, &TransactionModel::budgetChanged, this, &MainWindow::onBudgetChanged);
    connect(m_model, &TransactionModel::totalsChanged, this, &MainWindow::onTotalsChanged);
    connect(m_model, &TransactionModel::expenseAdded, this, &MainWindow::onExpenseAdded);
    connect(m_model, &TransactionModel::errorOccurred, this, &MainWindow::onError);
    connect(m_model, &QAbstractItemModel::modelReset, this, &MainWindow::updateSummary);
    connect(m_model, &QAbstractItemModel::rowsInserted, this, &MainWindow::updateSummary);
    connect(m_model, &QAbstractItemModel::rowsRemoved, this, &MainWindow::updateSummary);
    connect(m_model, &QAbstractItemModel::dataChanged, this, &MainWindow::updateSummary);

    connect(m_proxy, &QAbstractItemModel::modelReset, this, &MainWindow::updateSummary);
    connect(m_proxy, &QAbstractItemModel::rowsInserted, this, &MainWindow::updateSummary);
    connect(m_proxy, &QAbstractItemModel::rowsRemoved, this, &MainWindow::updateSummary);
    connect(m_proxy, &QAbstractItemModel::layoutChanged, this, &MainWindow::updateSummary);

    if (m_view->selectionModel()) {
        connect(m_view->selectionModel(), &QItemSelectionModel::selectionChanged,
                this, &MainWindow::updateSelectionState);
        connect(m_view->selectionModel(), &QItemSelectionModel::currentChanged,
                this, &MainWindow::updateSelectionState);
    }
}

void MainWindow::addExpenseFromForm()
{
    const QString category = m_categoryCombo->currentText().trimmed();
    if (category.isEmpty()) {
        setStatus(QStringLiteral("Введите категорию расхода."), true);
        m_categoryCombo->setFocus();
        return;
    }

    bool amountOk = false;
    const double amount = parseAmount(m_amountEdit->text(), &amountOk);
    if (!amountOk) {
        setStatus(QStringLiteral("Сумма должна быть положительным числом, например 1250,50."), true);
        m_amountEdit->setFocus();
        m_amountEdit->selectAll();
        return;
    }

    const bool added = m_model->addExpense(
        category, amount,
        QDateTime(m_dateEdit->date(), QTime::currentTime()), m_noteEdit->text());
    if (!added)
        return;

    if (!m_categories.contains(category, Qt::CaseInsensitive)) {
        m_categories.append(category);
        rebuildCategoryButtons();
    }

    const QModelIndex sourceIndex = m_model->index(m_model->rowCount() - 1, 0);
    const QModelIndex proxyIndex = m_proxy->mapFromSource(sourceIndex);
    if (proxyIndex.isValid())
        m_view->setCurrentIndex(proxyIndex);

    m_noteEdit->clear();
    m_amountEdit->clear();
    m_categoryCombo->setCurrentText(QString());
    m_categoryCombo->setFocus();
}

void MainWindow::archiveSelected()
{
    const QModelIndex proxyIndex = m_view->currentIndex();
    if (!proxyIndex.isValid()) {
        setStatus(QStringLiteral("Выберите расход в списке."), true);
        return;
    }
    const QModelIndex sourceIndex = m_proxy->mapToSource(proxyIndex);
    const bool archived = sourceIndex.data(TransactionModel::ArchivedRole).toBool();
    const QString category = sourceIndex.data(TransactionModel::CategoryRole).toString();
    m_model->setArchived(sourceIndex.row(), !archived);
    setStatus(archived ? QStringLiteral("Расход «%1» возвращён из архива.").arg(category)
                       : QStringLiteral("Расход «%1» перемещён в архив.").arg(category));
}

void MainWindow::deleteSelected()
{
    const QModelIndex proxyIndex = m_view->currentIndex();
    if (!proxyIndex.isValid()) {
        setStatus(QStringLiteral("Выберите расход для удаления."), true);
        return;
    }
    const QModelIndex sourceIndex = m_proxy->mapToSource(proxyIndex);
    const QString category = sourceIndex.data(TransactionModel::CategoryRole).toString();
    m_model->removeRows(sourceIndex.row(), 1);
    setStatus(QStringLiteral("Расход «%1» удалён из модели.").arg(category));
}

void MainWindow::clearAllExpenses()
{
    if (m_model->rowCount() == 0) {
        setStatus(QStringLiteral("Список расходов уже пуст."));
        return;
    }
    m_model->clear();
    setStatus(QStringLiteral("Модель очищена: view обновился по сигналу modelReset."));
}

void MainWindow::onBudgetChanged(double budget)
{
    const QSignalBlocker blocker(m_budgetSpin);
    m_budgetSpin->setValue(budget);
    updateSummary();
}

void MainWindow::onTotalsChanged(double, double)
{
    updateSummary();
}

void MainWindow::onExpenseAdded(const QString &category, double amount, double remaining)
{
    setStatus(QStringLiteral("Добавлено: %1 на %2; остаток %3.")
                  .arg(category, formatMoney(amount), formatMoney(remaining)));
    if (m_notification) {
        m_notification->showAnimated(
            QStringLiteral("Добавлен расход: %1\n%2 · остаток %3")
                .arg(category, formatMoney(amount), formatMoney(remaining)));
    }
    updateEmptyState();
}

void MainWindow::onError(const QString &message)
{
    setStatus(message, true);
}

void MainWindow::updateSummary()
{
    if (!m_model || !m_summaryLabel)
        return;

    const double budget = m_model->budget();
    const double spent = m_model->total();
    const double remaining = budget - spent;
    const int total = m_model->rowCount();
    const int archived = m_model->archivedCount();

    m_summaryLabel->setText(
        QStringLiteral("Потрачено: <b>%1</b> &nbsp;|&nbsp; Остаток: <b>%2</b>"
                       " &nbsp;|&nbsp; Операций: <b>%3</b> &nbsp;|&nbsp; В архиве: %4")
            .arg(formatMoney(spent), formatMoney(remaining))
            .arg(total)
            .arg(archived));

    const int percent = budget > 0.0
                            ? qBound(0, static_cast<int>(spent / budget * 100.0), 100)
                            : 0;
    // Прогресс бюджета не «прыгает»: анимируем стандартное свойство value
    // (QPropertyAnimation + QEasingCurve, как в ЛР8).
    if (!m_progressAnim) {
        m_progressAnim = new QPropertyAnimation(m_progress, "value", this);
        m_progressAnim->setDuration(550);
        m_progressAnim->setEasingCurve(QEasingCurve::OutCubic);
    }
    if (m_progressAnim->state() == QAbstractAnimation::Running)
        m_progressAnim->stop();
    m_progressAnim->setStartValue(m_progress->value());
    m_progressAnim->setEndValue(percent);
    m_progressAnim->start();

    const bool low = remaining < budget * 0.2;
    const QString chunkColor = remaining < 0.0 ? QStringLiteral("#c0392b")
                                               : (low ? QStringLiteral("#e67e22")
                                                      : QStringLiteral("#2ecc71"));
    m_progress->setStyleSheet(
        QStringLiteral("QProgressBar { border: none; background: #e8edf1; border-radius: 4px; }"
                       "QProgressBar::chunk { background: %1; border-radius: 4px; }")
            .arg(chunkColor));

    m_clearButton->setEnabled(total > 0);
    updateFilterCounts();
    updateEmptyState();
    updateSelectionState();
    updateChart();
    updateBlinkState(low);
}

void MainWindow::updateFilterCounts()
{
    if (!m_filterCombo)
        return;
    const int total = m_model->rowCount();
    const int archived = m_model->archivedCount();
    m_filterCombo->setItemText(0, QStringLiteral("Все (%1)").arg(total));
    m_filterCombo->setItemText(1, QStringLiteral("Активные (%1)").arg(total - archived));
    m_filterCombo->setItemText(2, QStringLiteral("Архив (%1)").arg(archived));
}

void MainWindow::updateEmptyState()
{
    if (!m_listStack || !m_emptyLabel)
        return;

    const bool hasVisibleRows = m_proxy->rowCount() > 0;
    m_listStack->setCurrentWidget(hasVisibleRows ? static_cast<QWidget *>(m_view)
                                                 : static_cast<QWidget *>(m_emptyLabel));
    if (!hasVisibleRows) {
        m_emptyLabel->setText(m_model->rowCount() == 0
                                  ? QStringLiteral("Список расходов пуст.\n"
                                                   "Добавьте первый расход в форме слева.")
                                  : QStringLiteral("Ничего не найдено.\n"
                                                   "Измените поисковый запрос или фильтр."));
    }
}

void MainWindow::updateSelectionState()
{
    if (!m_view || !m_deleteButton)
        return;

    const QModelIndex proxyIndex = m_view->currentIndex();
    const bool hasSelection = proxyIndex.isValid();
    m_deleteButton->setEnabled(hasSelection);
    m_archiveButton->setEnabled(hasSelection);
    if (!hasSelection) {
        m_archiveButton->setText(QStringLiteral("В архив"));
        return;
    }
    const QModelIndex sourceIndex = m_proxy->mapToSource(proxyIndex);
    const bool archived = sourceIndex.data(TransactionModel::ArchivedRole).toBool();
    m_archiveButton->setText(archived ? QStringLiteral("Из архива")
                                      : QStringLiteral("В архив"));
}

// Агрегация модели по категориям. График получает уже готовые срезы,
// поэтому его paintEvent не зависит от QModelIndex и прокси.
void MainWindow::updateChart()
{
    if (!m_chart)
        return;

    QMap<QString, double> totals;
    QMap<QString, int> counts;
    for (int row = 0; row < m_model->rowCount(); ++row) {
        const Expense &expense = m_model->expenseAt(row);
        totals[expense.category] += expense.amount;
        counts[expense.category] += 1;
    }

    QVector<CategorySlice> slices;
    slices.reserve(totals.size());
    for (auto it = totals.cbegin(); it != totals.cend(); ++it) {
        CategorySlice slice;
        slice.category = it.key();
        slice.amount = it.value();
        slice.count = counts.value(it.key());
        slices.append(slice);
    }
    m_chart->setCategoryData(slices, m_model->total());
}

void MainWindow::applyFilters()
{
    m_proxy->setSearchText(m_searchEdit->text());
    switch (m_filterCombo->currentIndex()) {
    case 1:
        m_proxy->setArchiveFilter(TransactionFilterProxy::ArchiveFilter::Active);
        break;
    case 2:
        m_proxy->setArchiveFilter(TransactionFilterProxy::ArchiveFilter::Archived);
        break;
    default:
        m_proxy->setArchiveFilter(TransactionFilterProxy::ArchiveFilter::All);
        break;
    }
    updateSummary();
    setStatus(QStringLiteral("Фильтр: «%1», найдено %2.")
                  .arg(m_searchEdit->text().isEmpty() ? QStringLiteral("—") : m_searchEdit->text())
                  .arg(m_proxy->rowCount()));
}

void MainWindow::applySort()
{
    switch (m_sortCombo->currentIndex()) {
    case 1:
        m_proxy->setSortRole(TransactionModel::AmountRole);
        m_proxy->sort(0, Qt::DescendingOrder);
        break;
    case 2:
        m_proxy->setSortRole(TransactionModel::CategoryRole);
        m_proxy->sort(0, Qt::AscendingOrder);
        break;
    default:
        m_proxy->setSortRole(TransactionModel::DateTimeRole);
        m_proxy->sort(0, Qt::DescendingOrder);
        break;
    }
    updateSummary();
    setStatus(QStringLiteral("Сортировка: %1.").arg(m_sortCombo->currentText()));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    // Подтверждение выхода — третья семантика из ЛР7: accept()/ignore(),
    // а не возврат фильтра. «Отмена» оставляет окно жить.
    const auto answer = QMessageBox::question(
        this, QStringLiteral("Выход"),
        QStringLiteral("Создать резервную копию JSON перед выходом?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save);

    if (answer == QMessageBox::Cancel) {
        qDebug() << "[CLOSE] отменено -> ignore()";
        setStatus(QStringLiteral("Закрытие отменено: данные остаются в окне."));
        event->ignore();
        return;
    }
    shutdownImportThread();
    if (answer == QMessageBox::Save) {
        saveNow(true);
        qDebug() << "[CLOSE] сохранено -> accept()";
    } else {
        qDebug() << "[CLOSE] выход без сохранения -> accept()";
    }
    QWidget::closeEvent(event);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_splitter) {
        qDebug() << "[RESIZE] окно" << event->size().width() << "x" << event->size().height()
                 << "| панели:" << m_splitter->sizes();
    }
}

QString MainWindow::dataFilePath() const
{
    // Было: каталог рядом с исполняемым файлом. Стало: каталог данных
    // пользователя (QStandardPaths), как в ЛР10.
    return ProjectStorage::defaultProjectPath();
}

void MainWindow::loadData()
{
    QString error;
    if (!m_db.open(&error)) {
        qDebug().noquote() << QStringLiteral("[DB][ERROR] %1").arg(error);
        setStatus(QStringLiteral("База данных недоступна: %1").arg(error), true);
        return;
    }
    if (!m_db.ensureSchema(&error)) {
        qDebug().noquote() << QStringLiteral("[DB][ERROR] %1").arg(error);
        setStatus(QStringLiteral("Ошибка схемы: %1").arg(error), true);
        return;
    }

    m_model->setDatabase(&m_db);

    // Миграция этапа 10: JSON-файл -> таблица expenses.
    if (m_db.expenseCount() == 0) {
        const QString jsonPath = ProjectStorage::defaultProjectPath();
        ProjectStorage::Snapshot snapshot;
        if (QFileInfo::exists(jsonPath)
            && ProjectStorage::loadJson(jsonPath, &snapshot, &error)) {
            if (m_db.replaceAll(snapshot.expenses, snapshot.budget, &error)) {
                qDebug().noquote()
                    << QStringLiteral("[MIGRATE] JSON -> SQLite: %1 (%2 операций)")
                           .arg(jsonPath).arg(snapshot.expenses.size());
            } else {
                qDebug().noquote() << QStringLiteral("[MIGRATE][ERROR] %1").arg(error);
            }
        }
    }

    if (!m_model->loadFromDatabase()) {
        setStatus(QStringLiteral("Не удалось загрузить данные из SQLite."), true);
        return;
    }

    qDebug().noquote() << QStringLiteral("[LOAD] SQLite: %1 операций, файл %2")
                              .arg(m_model->rowCount()).arg(m_db.path());
    setStatus(QStringLiteral("SQLite: %1 %2, файл %3")
                  .arg(m_model->rowCount())
                  .arg(operationsWord(m_model->rowCount()), m_db.path()));
}

void MainWindow::saveNow(bool quiet)
{
    ProjectStorage::Snapshot snapshot;
    snapshot.expenses = m_model->expenses();
    snapshot.budget = m_model->budget();
    snapshot.nextId = m_model->nextId();

    QString error;
    if (ProjectStorage::saveJson(dataFilePath(), snapshot, &error)) {
        qDebug().noquote() << QStringLiteral("[BACKUP] JSON: %1 строк -> %2")
                                  .arg(m_model->rowCount()).arg(dataFilePath());
        // QSaveFile заменяет файл атомарно — наблюдение за путём слетает,
        // поэтому добавляем его заново (как в ЛР10).
        if (m_projectWatcher && !m_projectWatcher->files().contains(dataFilePath())
            && QFileInfo::exists(dataFilePath())) {
            m_projectWatcher->addPath(dataFilePath());
        }
        if (!quiet) {
            setStatus(QStringLiteral("Резервная копия JSON: %1 %2 в %3")
                          .arg(m_model->rowCount())
                          .arg(operationsWord(m_model->rowCount()), dataFilePath()));
            if (m_notification) {
                m_notification->showAnimated(
                    QStringLiteral("Резервная копия JSON: %1 %2")
                        .arg(m_model->rowCount())
                        .arg(operationsWord(m_model->rowCount())));
            }
        }
    } else {
        qDebug() << "[SAVE][ERROR]" << error;
        setStatus(QStringLiteral("Ошибка сохранения: %1").arg(error), true);
    }
}

void MainWindow::setupProjectWatcher()
{
    m_projectWatcher = new QFileSystemWatcher(this);
    connect(m_projectWatcher, &QFileSystemWatcher::fileChanged,
            this, &MainWindow::onProjectFileChanged);
    if (QFileInfo::exists(dataFilePath()) && m_projectWatcher->addPath(dataFilePath()))
        qDebug() << "[WATCH] наблюдение за файлом проекта:" << dataFilePath();
}

void MainWindow::onProjectFileChanged(const QString &path)
{
    qDebug().noquote() << QStringLiteral("[WATCH] файл проекта изменён извне: %1").arg(path);
    setStatus(QStringLiteral("Файл проекта изменён извне: %1").arg(path));
    // После атомарной замены наблюдение нужно восстановить.
    if (QFileInfo::exists(path) && !m_projectWatcher->files().contains(path)) {
        if (m_projectWatcher->addPath(path))
            qDebug() << "[WATCH] наблюдение за файлом проекта восстановлено";
    }
}

void MainWindow::showSqlDialog()
{
    if (!m_sqlDialog) {
        m_sqlDialog = new SqlDialog(m_db.connectionName(), this);
        // QSqlTableModel в диалоге правит ту же таблицу: после submitAll
        // перечитываем кэш основной модели, иначе список покажет старое.
        m_sqlDialog->setRefreshCallback([this] {
            m_model->loadFromDatabase();
            updateSummary();
            setStatus(QStringLiteral("Список перечитан из SQLite после правок в SQL-диалоге."));
        });
    }
    m_sqlDialog->show();
    m_sqlDialog->raise();
    m_sqlDialog->activateWindow();
    setStatus(QStringLiteral("Открыт SQL-диалог: %1").arg(m_db.path()));
    qDebug() << "[SQL] диалог открыт:" << m_db.path();
}

void MainWindow::showReportsDialog()
{
    if (!m_reportsDialog)
        m_reportsDialog = new ReportsDialog(this);
    m_reportsDialog->show();
    m_reportsDialog->raise();
    m_reportsDialog->activateWindow();
    setStatus(QStringLiteral("Открыт файловый менеджер отчётов: %1")
                  .arg(ProjectStorage::reportsDirectory()));
    qDebug() << "[REPORTS] открыт диалог:" << ProjectStorage::reportsDirectory();
}

void MainWindow::exportTextReport()
{
    ProjectStorage::Snapshot snapshot;
    snapshot.expenses = m_model->expenses();
    snapshot.budget = m_model->budget();
    snapshot.nextId = m_model->nextId();

    const QString path = ProjectStorage::timestampedPath(
        ProjectStorage::reportsDirectory(), QStringLiteral("report"), QStringLiteral("txt"));
    QString error;
    if (!ProjectStorage::exportText(path, snapshot, &error)) {
        setStatus(QStringLiteral("Ошибка экспорта: %1").arg(error), true);
        return;
    }
    setStatus(QStringLiteral("Отчёт сохранён: %1").arg(path));
    qDebug().noquote() << QStringLiteral("[EXPORT] TXT: %1").arg(path);
    if (m_notification)
        m_notification->showAnimated(QStringLiteral("Отчёт TXT: %1").arg(path), 350, 2200, 350);
}

void MainWindow::backupBinary()
{
    ProjectStorage::Snapshot snapshot;
    snapshot.expenses = m_model->expenses();
    snapshot.budget = m_model->budget();
    snapshot.nextId = m_model->nextId();

    const QString path = ProjectStorage::timestampedPath(
        ProjectStorage::reportsDirectory(), QStringLiteral("backup"), QStringLiteral("ftr"));
    QString error;
    if (!ProjectStorage::saveBinary(path, snapshot, &error)) {
        setStatus(QStringLiteral("Ошибка резервной копии: %1").arg(error), true);
        return;
    }
    setStatus(QStringLiteral("Резервная копия создана: %1").arg(path));
    qDebug().noquote() << QStringLiteral("[BACKUP] BIN: %1").arg(path);
    if (m_notification)
        m_notification->showAnimated(QStringLiteral("Резервная копия: %1").arg(path), 350, 2200, 350);
}

void MainWindow::loadBinaryBackup()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Загрузить резервную копию"),
        ProjectStorage::reportsDirectory(),
        QStringLiteral("Резервные копии (*.ftr);;Все файлы (*)"));
    if (path.isEmpty())
        return;

    ProjectStorage::Snapshot snapshot;
    QString error;
    if (!ProjectStorage::loadBinary(path, &snapshot, &error)) {
        setStatus(QStringLiteral("Ошибка загрузки: %1").arg(error), true);
        qDebug().noquote() << QStringLiteral("[BACKUP][ERROR] %1").arg(error);
        QMessageBox::warning(this, QStringLiteral("Резервная копия"), error);
        return;
    }

    m_model->replaceAll(snapshot.expenses, snapshot.budget, snapshot.nextId);
    setStatus(QStringLiteral("Загружена резервная копия: %1 (%2 операций)")
                  .arg(path).arg(snapshot.expenses.size()));
    qDebug().noquote() << QStringLiteral("[BACKUP] загружено %1 строк из %2")
                              .arg(snapshot.expenses.size()).arg(path);
    if (m_notification)
        m_notification->showAnimated(
            QStringLiteral("Загружено операций: %1").arg(snapshot.expenses.size()), 350, 2200, 350);
}

void MainWindow::setupTimers()
{
    m_timer = new QTimer(this);
    m_timer->setInterval(5000);
    m_blinkTimer = new QTimer(this);
    m_blinkTimer->setInterval(450);

    rebuildTimerConnection();
    m_timer->start();

    qDebug() << "[TIMER] таймер запущен, интервал" << m_timer->interval() << "мс";
    updateTimerUi();
}

void MainWindow::rebuildTimerConnection()
{
    if (m_timerConnection) {
        disconnect(m_timerConnection);
        m_timerConnection = QMetaObject::Connection();
        qDebug() << "[CONN] старое соединение таймера разорвано";
    }

    if (m_timerMode == TimerMode::AutoSave) {
        m_timer->setInterval(5000);
        m_timerConnection = connect(m_timer, &QTimer::timeout, this, [this] {
            qDebug() << "[TIMER] тик резервной копии";
            saveNow(true);
            setStatus(QStringLiteral("Резервная копия: %1 %2 в %3")
                          .arg(m_model->rowCount())
                          .arg(operationsWord(m_model->rowCount()),
                               QTime::currentTime().toString(QStringLiteral("HH:mm:ss"))));
        });
        qDebug() << "[CONN] таймер -> автосохранение (5000 мс)";
    } else {
        m_timer->setInterval(1000);
        m_timerConnection = connect(m_timer, &QTimer::timeout, this, [this] {
            const double remaining = m_model->remaining();
            qDebug() << "[TIMER] проверка бюджета: остаток" << formatMoney(remaining);
            if (remaining < 0.0) {
                setStatus(QStringLiteral("Превышение бюджета на %1!")
                              .arg(formatMoney(-remaining)), true);
            } else if (remaining < m_model->budget() * 0.2) {
                setStatus(QStringLiteral("Внимание: остаток %1 — меньше 20% бюджета.")
                              .arg(formatMoney(remaining)), true);
            } else {
                setStatus(QStringLiteral("Проверка бюджета: остаток %1.")
                              .arg(formatMoney(remaining)));
            }
        });
        qDebug() << "[CONN] таймер -> проверка бюджета (1000 мс)";
    }

    updateTimerUi();
}

void MainWindow::updateTimerUi()
{
    if (!m_timer || !m_timerStatus)
        return;

    const QString mode = m_timerMode == TimerMode::AutoSave
                             ? QStringLiteral("резервная копия")
                             : QStringLiteral("проверка бюджета");
    m_timerStatus->setText(QStringLiteral("%1 · %2 с · %3")
                               .arg(m_timer->isActive() ? QStringLiteral("запущен")
                                                        : QStringLiteral("остановлен"))
                               .arg(m_timer->interval() / 1000)
                               .arg(mode));
    m_modeButton->setText(m_timerMode == TimerMode::AutoSave
                              ? QStringLiteral("Режим: копия JSON")
                              : QStringLiteral("Режим: проверка бюджета"));
    m_timerButton->setText(m_timer->isActive() ? QStringLiteral("Стоп")
                                               : QStringLiteral("Старт"));
}

void MainWindow::toggleTimer()
{
    if (m_timer->isActive()) {
        m_timer->stop();
        qDebug() << "[TIMER] остановлен";
        setStatus(QStringLiteral("Таймер остановлен."));
    } else {
        m_timer->start();
        qDebug() << "[TIMER] запущен, интервал" << m_timer->interval();
        setStatus(QStringLiteral("Таймер запущен."));
    }
    updateTimerUi();
}

void MainWindow::toggleTimerMode()
{
    m_timerMode = m_timerMode == TimerMode::AutoSave ? TimerMode::BudgetCheck
                                                      : TimerMode::AutoSave;
    const bool wasActive = m_timer->isActive();
    rebuildTimerConnection();
    if (wasActive)
        m_timer->start();
    updateTimerUi();

    qDebug() << "[TIMER] режим переключён:"
             << (m_timerMode == TimerMode::AutoSave ? "автосохранение" : "проверка бюджета");
    setStatus(m_timerMode == TimerMode::AutoSave
                  ? QStringLiteral("Режим таймера: резервная копия JSON каждые 5 секунд.")
                  : QStringLiteral("Режим таймера: проверка бюджета каждую секунду."));
}

void MainWindow::updateBlinkState(bool low)
{
    if (!m_warningLabel || !m_blinkTimer)
        return;

    if (low) {
        m_warningLabel->setText(QStringLiteral("⚠ Остаток меньше 20% бюджета — проверьте расходы"));
        if (!m_blinkConnection) {
            m_blinkVisible = true;
            m_blinkConnection = connect(m_blinkTimer, &QTimer::timeout, this, [this] {
                m_blinkVisible = !m_blinkVisible;
                m_warningLabel->setStyleSheet(
                    m_blinkVisible ? QStringLiteral("color: #e74c3c; font-weight: 600;")
                                   : QStringLiteral("color: transparent;"));
            });
            m_blinkTimer->start();
            qDebug() << "[CONN] создано динамическое соединение мигания предупреждения";
        }
    } else {
        if (m_blinkConnection) {
            disconnect(m_blinkConnection);
            m_blinkConnection = QMetaObject::Connection();
            m_blinkTimer->stop();
            qDebug() << "[CONN] соединение мигания разорвано";
        }
        m_warningLabel->setText(QString());
        m_warningLabel->setStyleSheet(QString());
    }
}

void MainWindow::connectExpenseHandler()
{
    if (m_handlerButton) {
        m_handlerButton->setText(m_handlerAlt
                                     ? QStringLiteral("Обработчик: B (заголовок)")
                                     : QStringLiteral("Обработчик: A (статус)"));
    }

    if (m_expenseHandlerConnection) {
        disconnect(m_expenseHandlerConnection);
        m_expenseHandlerConnection = QMetaObject::Connection();
        qDebug() << "[CONN] обработчик expenseAdded разорван";
    }

    if (m_handlerAlt) {
        m_expenseHandlerConnection = connect(
            m_model, &TransactionModel::expenseAdded, this,
            [this](const QString &category, double amount, double) {
                const QString title = QStringLiteral("FinanceTracker — последний расход: %1 (%2)")
                                          .arg(category, formatMoney(amount));
                setWindowTitle(title);
                qDebug() << "[HANDLER B] заголовок окна:" << title;
            });
        qDebug() << "[CONN] expenseAdded -> обработчик B (заголовок окна)";
    } else {
        setWindowTitle(QStringLiteral("FinanceTracker — этап 11: SQLite"));
        m_expenseHandlerConnection = connect(
            m_model, &TransactionModel::expenseAdded, this,
            [this](const QString &category, double amount, double) {
                setStatus(QStringLiteral("[обработчик A] добавлен расход: %1 на %2")
                              .arg(category, formatMoney(amount)));
                qDebug() << "[HANDLER A] статус обновлён";
            });
        qDebug() << "[CONN] expenseAdded -> обработчик A (статус)";
    }
}

void MainWindow::toggleExpenseHandler()
{
    m_handlerAlt = !m_handlerAlt;
    connectExpenseHandler();
    setStatus(m_handlerAlt ? QStringLiteral("Обработчик расхода: заголовок окна (вариант B).")
                           : QStringLiteral("Обработчик расхода: строка статуса (вариант A)."));
}

void MainWindow::rebuildCategoryButtons()
{
    const QString currentText = m_categoryCombo ? m_categoryCombo->currentText() : QString();

    for (const QMetaObject::Connection &connection : std::as_const(m_categoryConnections)) {
        if (connection)
            disconnect(connection);
    }
    m_categoryConnections.clear();

    for (QPushButton *button : std::as_const(m_categoryButtons)) {
        m_quickButtonsLayout->removeWidget(button);
        button->hide();
        button->deleteLater();
    }
    m_categoryButtons.clear();

    if (m_categoryCombo) {
        const QSignalBlocker blocker(m_categoryCombo);
        m_categoryCombo->clear();
        m_categoryCombo->addItems(m_categories);
        m_categoryCombo->setCurrentText(currentText);
    }

    int index = 0;
    for (const QString &category : std::as_const(m_categories)) {
        auto *button = new QPushButton(category, this);
        button->setObjectName(QStringLiteral("quickButton"));
        button->setCursor(Qt::PointingHandCursor);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_quickButtonsLayout->addWidget(button, index / 3, index % 3);
        m_categoryButtons.append(button);
        ++index;

        const QMetaObject::Connection connection = connect(
            button, &QPushButton::clicked, this, [this, category] {
                m_categoryCombo->setCurrentText(category);
                m_amountEdit->setFocus();
                m_amountEdit->selectAll();
                setStatus(QStringLiteral("Выбрана категория «%1»: введите сумму.").arg(category));
            });
        m_categoryConnections.append(connection);
    }
    m_quickButtonsLayout->setColumnStretch(0, 1);
    m_quickButtonsLayout->setColumnStretch(1, 1);
    m_quickButtonsLayout->setColumnStretch(2, 1);

    qDebug() << "[CONN] динамических соединений категорий:" << m_categoryConnections.size();
}

void MainWindow::addCategory()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("Новая категория"),
                                               QStringLiteral("Название категории:"),
                                               QLineEdit::Normal, QString(), &ok)
                             .trimmed();
    if (!ok || name.isEmpty())
        return;

    for (const QString &category : std::as_const(m_categories)) {
        if (category.compare(name, Qt::CaseInsensitive) == 0) {
            setStatus(QStringLiteral("Категория «%1» уже есть.").arg(name), true);
            return;
        }
    }

    m_categories.append(name);
    rebuildCategoryButtons();
    m_categoryCombo->setCurrentText(name);
    setStatus(QStringLiteral("Добавлена быстрая категория «%1».").arg(name));
    qDebug() << "[CATEGORY] добавлена" << name;
}

void MainWindow::resetCategories()
{
    m_categories = {QStringLiteral("Еда"), QStringLiteral("Транспорт"),
                    QStringLiteral("Жильё"), QStringLiteral("Развлечения"),
                    QStringLiteral("Здоровье")};
    rebuildCategoryButtons();
    m_categoryCombo->setCurrentText(QString());
    setStatus(QStringLiteral("Список быстрых категорий сброшен."));
}

void MainWindow::toggleDensity()
{
    m_compact = !m_compact;

    if (m_compact) {
        m_rootLayout->setContentsMargins(8, 8, 8, 8);
        m_rootLayout->setSpacing(6);
        m_formLayout->setHorizontalSpacing(6);
        m_formLayout->setVerticalSpacing(4);
        m_splitter->setHandleWidth(2);
        m_densityButton->setText(QStringLiteral("Обычный вид"));
    } else {
        m_rootLayout->setContentsMargins(18, 16, 18, 14);
        m_rootLayout->setSpacing(12);
        m_formLayout->setHorizontalSpacing(10);
        m_formLayout->setVerticalSpacing(8);
        m_splitter->setHandleWidth(6);
        m_densityButton->setText(QStringLiteral("Компактный вид"));
    }

    qDebug() << "[LAYOUT] компактный режим:" << (m_compact ? "вкл" : "выкл")
             << "| margins" << m_rootLayout->contentsMargins()
             << "| spacing" << m_rootLayout->spacing();
    setStatus(m_compact ? QStringLiteral("Компактная компоновка: уменьшены отступы и зазоры.")
                        : QStringLiteral("Обычная компоновка: увеличены отступы и зазоры."));
}

void MainWindow::dumpLayoutInfo()
{
    qDebug().noquote() << "\n=== ДАМП QSIZEPOLICY И РАЗМЕРОВ ===";
    qDebug() << "Окно:" << width() << "x" << height()
             << "| QSplitter:" << m_splitter->sizes()
             << "| handle:" << m_splitter->handleWidth();
    qDebug() << "Модель: строк" << m_model->rowCount()
             << "| в архиве" << m_model->archivedCount()
             << "| прокси показывает" << m_proxy->rowCount();

    auto dump = [](QWidget *widget) {
        if (!widget)
            return;
        const QSizePolicy policy = widget->sizePolicy();
        qDebug().noquote()
            << QStringLiteral("%1 (%2)")
                   .arg(widget->objectName(), QString::fromLatin1(widget->metaObject()->className()))
            << "| policy:" << policyName(policy.horizontalPolicy()) << "/"
            << policyName(policy.verticalPolicy())
            << "| size:" << widget->width() << "x" << widget->height()
            << "| hint:" << widget->sizeHint().width() << "x" << widget->sizeHint().height()
            << "| minHint:" << widget->minimumSizeHint().width() << "x"
            << widget->minimumSizeHint().height();
    };

    dump(m_splitter);
    dump(m_categoryCombo);
    dump(m_amountEdit);
    dump(m_dateEdit);
    dump(m_noteEdit);
    dump(m_addButton);
    dump(m_searchEdit);
    dump(m_filterCombo);
    dump(m_sortCombo);
    dump(m_view);
    dump(m_listStack);
    dump(m_chart);
    dump(m_chartAaCheck);
    dump(m_statusLabel);
    qDebug() << "График: столбцов" << m_chart->sliceCount()
             << "| AA" << m_chart->antialiasing();
    qDebug().noquote() << "=== КОНЕЦ ДАМПА ===\n";

    setStatus(QStringLiteral("Дамп политик и размеров выведен в консоль."));
}

void MainWindow::showObjectTree()
{
    qDebug().noquote() << "\n===== ДЕРЕВО ОБЪЕКТОВ QOBJECT =====";
    dumpObjectTree();
    qDebug().noquote() << "===== КОНЕЦ ДЕРЕВА =====\n";

    if (!m_treeDialog) {
        m_treeDialog = new ObjectTreeDialog(this, this);
        m_treeDialog->setObjectName(QStringLiteral("objectTreeDialog"));
    }
    m_treeDialog->show();
    m_treeDialog->raise();
    m_treeDialog->activateWindow();
    setStatus(QStringLiteral("Открыто дерево объектов: модель, view и делегат — дети окна."));
}

void MainWindow::generateSampleCsv()
{
    const QString path =
        QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
            .filePath(QStringLiteral("finance_import_demo.csv"));
    m_sampleCsvPath = path;
    m_generateCsvButton->setEnabled(false);
    setStatus(QStringLiteral("Генерация демо-CSV в пуле потоков…"));
    qDebug().noquote() << QStringLiteral("[GEN] старт генерации: %1").arg(path);

    // Третий подход из ЛР9: QtConcurrent::run для «вычисли и верни».
    auto *watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher] {
        qInfo().noquote() << watcher->result();
        watcher->deleteLater();
        m_generateCsvButton->setEnabled(!m_importing);
    });
    watcher->setFuture(QtConcurrent::run([path]() -> QString {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
            return QStringLiteral("[GEN] ошибка: %1").arg(file.errorString());
        QTextStream out(&file);
        out.setEncoding(QStringConverter::Utf8);

        static const char *categories[] = {"Продукты", "Транспорт", "Жильё",
                                           "Развлечения", "Здоровье", "Кафе"};
        const QDate start(2026, 1, 1);
        for (int i = 0; i < 40000; ++i) {
            const QString note =
                QStringLiteral("Покупка №%1: демонстрационная строка для проверки "
                               "фонового импорта в отдельном потоке; ")
                    .arg(i)
                + QStringLiteral("категория, дата, сумма и примечание; ")
                + QStringLiteral("категория, дата, сумма и примечание.");
            out << start.addDays(i % 365).toString(QStringLiteral("dd.MM.yyyy")) << ';'
                << QString::fromUtf8(categories[i % 6]) << ';'
                << QString::number(50.0 + (i * 137) % 900 / 10.0, 'f', 2) << ';'
                << note << '\n';
        }
        out.flush();
        return QStringLiteral("[GEN] готово: %1 (%2 МБ)")
            .arg(path)
            .arg(QString::number(file.size() / 1024.0 / 1024.0, 'f', 1));
    }));
}

void MainWindow::startImport()
{
    if (m_importing || m_importWorker.isNull())
        return;

    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Импорт расходов из CSV"),
        m_sampleCsvPath.isEmpty() ? QDir::tempPath()
                                  : QFileInfo(m_sampleCsvPath).absolutePath(),
        QStringLiteral("CSV (*.csv);;Все файлы (*)"));
    if (path.isEmpty())
        return;

    setImportBusy(true);
    m_importProgress->setValue(0);
    m_importSnapshot->setText(QStringLiteral("Импорт идёт… Снимок топ-категорий доступен."));
    setStatus(QStringLiteral("Импорт: старт в рабочем потоке."));
    qDebug().noquote() << QStringLiteral("[GUI] старт импорта: %1").arg(path);
    emit runImport(path);   // НЕ вызываем worker->importFile() напрямую
}

void MainWindow::cancelImport()
{
    if (m_importWorker.isNull() || !m_importing)
        return;
    // Прямой потокобезопасный вызов: queued-сигнал ждал бы конца importFile().
    m_importWorker->cancel();
    setStatus(QStringLiteral("Импорт: запрошена отмена."));
    qDebug() << "[GUI] запрошена отмена импорта";
}

void MainWindow::showImportSnapshot()
{
    if (m_importWorker.isNull() || !m_importing)
        return;
    const auto top = m_importWorker->topCategories(5);
    QString text = QStringLiteral("Снимок топ-категорий (QMutex): ");
    for (const auto &pair : top)
        text += QStringLiteral("%1 — %2; ").arg(pair.first, formatMoney(pair.second));
    m_importSnapshot->setText(text);
    qDebug() << "[GUI] снимок топ-категорий получен под мьютексом";
}

void MainWindow::onImportProgress(int percent)
{
    m_importProgress->setValue(percent);
    setStatus(QStringLiteral("Импорт: %1%").arg(percent));
    if (percent % 10 == 0)
        qDebug().noquote() << QStringLiteral("[GUI] импорт progress %1 в потоке 0x%2")
                                  .arg(percent)
                                  .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16);
}

void MainWindow::onImportFinished(int imported, int skipped, qint64 elapsedMs)
{
    const QList<Expense> rows = m_importWorker.isNull() ? QList<Expense>()
                                                       : m_importWorker->takeExpenses();
    setImportBusy(false);
    m_importProgress->setValue(100);

    if (!rows.isEmpty())
        m_model->addExpenses(rows);

    const QString text = QStringLiteral("Импортировано %1, пропущено %2, время %3 мс")
                             .arg(imported).arg(skipped).arg(elapsedMs);
    setStatus(text);
    m_importSnapshot->setText(QStringLiteral("Импорт завершён: %1").arg(text));
    qDebug().noquote() << QStringLiteral("[IMPORT] %1").arg(text);
    if (m_notification)
        m_notification->showAnimated(QStringLiteral("CSV: %1").arg(text), 350, 2600, 350);
}

void MainWindow::onImportError(const QString &message)
{
    setImportBusy(false);
    m_importProgress->setValue(0);
    m_importSnapshot->setText(QStringLiteral("Ошибка импорта: %1").arg(message));
    setStatus(QStringLiteral("Ошибка импорта: %1").arg(message), true);
    qDebug().noquote() << QStringLiteral("[IMPORT][ERROR] %1").arg(message);
    if (m_notification)
        m_notification->showAnimated(QStringLiteral("Ошибка импорта: %1").arg(message), 350, 2600, 350);
    QMessageBox::warning(this, QStringLiteral("Ошибка импорта"), message);
}

void MainWindow::onImportCancelled()
{
    setImportBusy(false);
    m_importProgress->setValue(0);
    m_importSnapshot->setText(QStringLiteral("Импорт отменён — частичные данные не добавлены."));
    setStatus(QStringLiteral("Импорт отменён: частичные данные не добавлены."));
    qDebug() << "[IMPORT] отменено, интерфейс свободен";
    if (m_notification)
        m_notification->showAnimated(QStringLiteral("Импорт отменён"), 350, 2000, 350);
}

void MainWindow::setImportBusy(bool busy)
{
    m_importing = busy;
    m_importButton->setEnabled(!busy);
    m_generateCsvButton->setEnabled(!busy);
    m_cancelImportButton->setEnabled(busy);
    m_snapshotButton->setEnabled(busy);
    m_checkButton->setEnabled(!busy);

    if (busy) {
        m_spinner->startSpin();
        m_spinner->fadeIn(200);
    } else {
        m_spinner->fadeOut(250);
        QTimer::singleShot(300, m_spinner, &SpinnerWidget::stopSpin);
    }
}

void MainWindow::shutdownImportThread()
{
    if (!m_importThread)
        return;
    if (m_importThread->isRunning()) {
        qDebug() << "[SHUTDOWN] cancel -> quit -> wait";
        if (!m_importWorker.isNull())
            m_importWorker->cancel();
        m_importThread->quit();
        if (!m_importThread->wait(5000)) {
            qWarning() << "[SHUTDOWN] wait истёк, применяем terminate";
            m_importThread->terminate();
            m_importThread->wait();
        }
    }
    m_importThread = nullptr;
}

void MainWindow::setStatus(const QString &text, bool error)
{
    m_statusLabel->setText(text);
    m_statusLabel->setStyleSheet(error ? QStringLiteral("color: #c0392b; font-weight: 600;")
                                       : QString());
}
