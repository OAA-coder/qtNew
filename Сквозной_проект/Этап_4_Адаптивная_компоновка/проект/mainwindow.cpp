#include "mainwindow.h"

#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateEdit>
#include <QDateTime>
#include <QDebug>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTabWidget>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>

#include <utility>

#include "expensepanel.h"
#include "financemanager.h"
#include "format.h"
#include "objecttreedialog.h"
#include "transactionwidget.h"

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

    m_manager = new FinanceManager(this);

    setupUi();
    connectManager();
    loadData();
    connectExpenseHandler();
    rebuildCategoryButtons();
    setupTimers();
    updateSummary();

    qDebug() << "[CREATE] MainWindow (этап 3: QTimer и динамические соединения)";
    qDebug() << "[TREE] FinanceManager -> MainWindow, карточки -> ExpensePanel";
}

MainWindow::~MainWindow()
{
    qDebug() << "[DESTROY] MainWindow: дети будут удалены автоматически";
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("FinanceTracker — этап 4: адаптивная компоновка"));
    resize(1120, 900);
    setMinimumSize(900, 680);

    setStyleSheet(QStringLiteral(
        "QWidget#mainWindow { background: #f4f6f8; }"
        "QLabel { color: #2c3e50; }"
        "QLabel#appTitle { font-size: 20pt; font-weight: 700; color: #2c3e50; }"
        "QLabel#appSubtitle { color: #7f8c8d; }"
        "QLabel#summaryLabel { color: #34495e; }"
        "QLabel#statusLabel { color: #5d6d7e; }"
        "QLabel#hintLabel { color: #95a5a6; font-size: 9pt; }"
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
        "QComboBox, QDateEdit {"
        "  background: #ffffff; border: 1px solid #cfd8dc; border-radius: 6px;"
        "  padding: 6px 9px; color: #2c3e50; min-height: 20px;"
        "}"
        "QComboBox:focus, QDateEdit:focus { border: 1px solid #3498db; }"
        "QComboBox QAbstractItemView {"
        "  background: #ffffff; selection-background-color: #3498db;"
        "  selection-color: #ffffff; border: 1px solid #cfd8dc;"
        "}"
        "QScrollArea#formScroll, QWidget#formHost, QWidget#listPanel { background: transparent; }"
        "QLineEdit, QDoubleSpinBox {"
        "  background: #ffffff; border: 1px solid #cfd8dc; border-radius: 6px;"
        "  padding: 7px 9px; color: #2c3e50; selection-background-color: #3498db;"
        "}"
        "QLineEdit:focus, QDoubleSpinBox:focus { border: 1px solid #3498db; }"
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
        "QTabWidget::pane {"
        "  border: 1px solid #e3e9ee; border-radius: 10px;"
        "  background: #ffffff; top: -1px;"
        "}"
        "QTabBar::tab {"
        "  background: #e8eef3; color: #5d6d7e; padding: 8px 18px;"
        "  border-top-left-radius: 8px; border-top-right-radius: 8px;"
        "  margin-right: 3px;"
        "}"
        "QTabBar::tab:selected { background: #ffffff; color: #2c3e50; font-weight: 600; }"
        "QProgressBar { border: none; background: #e8edf1; border-radius: 4px; }"
        "QProgressBar::chunk { background: #2ecc71; border-radius: 4px; }"
        "QFrame#toolCard { background: #ffffff; border: 1px solid #e3e9ee; border-radius: 10px; }"
        "QLabel#warningLabel { color: #e74c3c; font-weight: 600; }"
        "QLabel#timerStatus { color: #7f8c8d; font-size: 9pt; }"
        "QPushButton#quickButton {"
        "  background: #eaf4fb; color: #2471a3; padding: 4px 6px;"
        "  font-weight: 500; font-size: 9pt;"
        "}"
        "QPushButton#quickButton:hover { background: #d4eaf9; }"));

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
        QStringLiteral("Сквозной проект · этап 4 · QSizePolicy, QFormLayout и адаптивность"), this);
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
    m_budgetSpin->setValue(m_manager->budget());
    m_budgetSpin->setGroupSeparatorShown(true);
    m_budgetSpin->setFixedWidth(250);
    header->addWidget(m_budgetSpin, 0, Qt::AlignTop);

    root->addLayout(header);

    // 2. Сводка и индикатор расхода бюджета.
    auto *summaryCard = new QFrame(this);
    summaryCard->setObjectName(QStringLiteral("summaryCard"));
    auto *summaryLayout = new QHBoxLayout(summaryCard);
    summaryLayout->setContentsMargins(14, 10, 14, 10);
    summaryLayout->setSpacing(16);

    m_summaryLabel = new QLabel(summaryCard);
    m_summaryLabel->setObjectName(QStringLiteral("summaryLabel"));
    summaryLayout->addWidget(m_summaryLabel);

    m_progress = new QProgressBar(summaryCard);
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

    // 3. Адаптивная рабочая область: слева форма, справа списки.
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

    m_amountSpin = new QDoubleSpinBox(expenseGroup);
    m_amountSpin->setObjectName(QStringLiteral("amountSpin"));
    m_amountSpin->setRange(1.0, 10000000.0);
    m_amountSpin->setDecimals(2);
    m_amountSpin->setSingleStep(100.0);
    m_amountSpin->setValue(500.0);
    m_amountSpin->setSuffix(QStringLiteral(" ₽"));
    m_amountSpin->setGroupSeparatorShown(true);
    m_amountSpin->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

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
    m_formLayout->addRow(QStringLiteral("Сумма:"), m_amountSpin);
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

    auto *timerGroup = new QGroupBox(QStringLiteral("Таймер и обработчик"), formHost);
    auto *timerLayout = new QVBoxLayout(timerGroup);
    timerLayout->setContentsMargins(12, 16, 12, 8);
    timerLayout->setSpacing(6);

    auto *timerTop = new QHBoxLayout();
    timerTop->setSpacing(6);
    m_timerButton = new QPushButton(QStringLiteral("Стоп"), timerGroup);
    m_timerButton->setObjectName(QStringLiteral("secondaryButton"));
    m_timerButton->setCursor(Qt::PointingHandCursor);
    m_modeButton = new QPushButton(QStringLiteral("Режим: автосохранение"), timerGroup);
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

    auto *listPanel = new QWidget(m_splitter);
    listPanel->setObjectName(QStringLiteral("listPanel"));
    auto *listLayout = new QVBoxLayout(listPanel);
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->setSpacing(8);
    listPanel->setMinimumWidth(420);

    m_tabs = new QTabWidget(listPanel);
    m_tabs->setObjectName(QStringLiteral("expenseTabs"));
    m_tabs->setDocumentMode(true);

    m_currentPanel = new ExpensePanel(
        QStringLiteral("Пока нет текущих расходов.\nДобавьте первый расход в форме слева."),
        m_tabs);
    m_currentPanel->setObjectName(QStringLiteral("panelCurrent"));
    m_currentPanel->container()->setObjectName(QStringLiteral("currentPanelContainer"));
    m_archivePanel = new ExpensePanel(
        QStringLiteral("Архив пуст.\nНажмите «→» на карточке, чтобы переместить расход сюда."),
        m_tabs);
    m_archivePanel->setObjectName(QStringLiteral("panelArchive"));
    m_archivePanel->container()->setObjectName(QStringLiteral("archivePanelContainer"));

    m_tabs->addTab(m_currentPanel, QStringLiteral("Текущие"));
    m_tabs->addTab(m_archivePanel, QStringLiteral("Архив"));
    listLayout->addWidget(m_tabs, 1);

    m_splitter->addWidget(formScroll);
    m_splitter->addWidget(listPanel);
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({360, 720});

    root->addWidget(m_splitter, 1);

    // 5. Нижняя панель действий.
    auto *bottomRow = new QHBoxLayout();
    bottomRow->setSpacing(10);

    m_clearButton = new QPushButton(QStringLiteral("Очистить всё"), this);
    m_clearButton->setObjectName(QStringLiteral("dangerButton"));
    m_clearButton->setCursor(Qt::PointingHandCursor);

    m_treeButton = new QPushButton(QStringLiteral("Дерево объектов"), this);
    m_treeButton->setObjectName(QStringLiteral("secondaryButton"));
    m_treeButton->setCursor(Qt::PointingHandCursor);

    m_dumpButton = new QPushButton(QStringLiteral("Дамп политик"), this);
    m_dumpButton->setObjectName(QStringLiteral("secondaryButton"));
    m_dumpButton->setCursor(Qt::PointingHandCursor);

    m_densityButton = new QPushButton(QStringLiteral("Компактный вид"), this);
    m_densityButton->setObjectName(QStringLiteral("secondaryButton"));
    m_densityButton->setCursor(Qt::PointingHandCursor);

    auto *hint = new QLabel(QStringLiteral("«→» — в архив, «×» — удалить"), this);
    hint->setObjectName(QStringLiteral("hintLabel"));

    bottomRow->addWidget(m_clearButton);
    bottomRow->addWidget(m_treeButton);
    bottomRow->addWidget(m_dumpButton);
    bottomRow->addWidget(m_densityButton);
    bottomRow->addStretch(1);
    bottomRow->addWidget(hint);
    root->addLayout(bottomRow);

    m_statusLabel = new QLabel(
        QStringLiteral("Готово. Добавьте расход или откройте дерево объектов."), this);
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));
    m_statusLabel->setWordWrap(true);
    root->addWidget(m_statusLabel);

    connect(m_addButton, &QPushButton::clicked, this, &MainWindow::addExpenseFromForm);
    if (m_categoryCombo->lineEdit()) {
        connect(m_categoryCombo->lineEdit(), &QLineEdit::returnPressed,
                this, &MainWindow::addExpenseFromForm);
    }
    connect(m_noteEdit, &QLineEdit::returnPressed, this, &MainWindow::addExpenseFromForm);
    connect(m_clearButton, &QPushButton::clicked, this, &MainWindow::clearAllExpenses);
    connect(m_treeButton, &QPushButton::clicked, this, &MainWindow::showObjectTree);
    connect(m_budgetSpin, &QDoubleSpinBox::valueChanged, this, [this](double value) {
        m_manager->setBudget(value);
    });
    connect(m_timerButton, &QPushButton::clicked, this, &MainWindow::toggleTimer);
    connect(m_modeButton, &QPushButton::clicked, this, &MainWindow::toggleTimerMode);
    connect(m_handlerButton, &QPushButton::clicked, this, &MainWindow::toggleExpenseHandler);
    connect(m_addCategoryButton, &QPushButton::clicked, this, &MainWindow::addCategory);
    connect(m_resetCategoriesButton, &QPushButton::clicked, this, &MainWindow::resetCategories);
    connect(m_dumpButton, &QPushButton::clicked, this, &MainWindow::dumpLayoutInfo);
    connect(m_densityButton, &QPushButton::clicked, this, &MainWindow::toggleDensity);
}

void MainWindow::connectManager()
{
    connect(m_manager, &FinanceManager::expenseAdded, this, &MainWindow::onExpenseAdded);
    connect(m_manager, &FinanceManager::expenseRemoved, this, &MainWindow::onExpenseRemoved);
    connect(m_manager, &FinanceManager::expenseArchived, this, &MainWindow::onExpenseArchived);
    connect(m_manager, &FinanceManager::expensesCleared, this, &MainWindow::onExpensesCleared);
    connect(m_manager, &FinanceManager::budgetChanged, this, &MainWindow::onBudgetChanged);
    connect(m_manager, &FinanceManager::spentChanged, this, [this](double) { updateSummary(); });
    connect(m_manager, &FinanceManager::errorOccurred, this, &MainWindow::onError);
}

void MainWindow::addExpenseFromForm()
{
    const QString category = m_categoryCombo->currentText().trimmed();
    if (category.isEmpty()) {
        setStatus(QStringLiteral("Введите категорию расхода."), true);
        m_categoryCombo->setFocus();
        return;
    }

    const int before = m_manager->count();
    const double amount = m_amountSpin->value();
    const QDateTime dateTime(m_dateEdit->date(), QTime::currentTime());
    m_manager->addExpenseAt(category, amount, dateTime, m_noteEdit->text());
    if (m_manager->count() == before)
        return; // ошибку уже показал сигнал errorOccurred

    if (!m_categories.contains(category, Qt::CaseInsensitive)) {
        m_categories.append(category);
        rebuildCategoryButtons();
    }

    m_noteEdit->clear();
    m_categoryCombo->setCurrentText(QString());
    m_categoryCombo->setFocus();
}

void MainWindow::toggleCardArchive(int id)
{
    const Expense *expense = m_manager->findExpense(id);
    if (!expense) {
        setStatus(QStringLiteral("Расход id=%1 не найден.").arg(id), true);
        return;
    }
    m_manager->setArchived(id, !expense->archived);
}

void MainWindow::removeCard(int id)
{
    m_manager->removeExpense(id);
}

void MainWindow::clearAllExpenses()
{
    if (m_manager->count() == 0) {
        setStatus(QStringLiteral("Список расходов уже пуст."));
        return;
    }
    m_manager->clearExpenses();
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
    setStatus(QStringLiteral("Открыто дерево объектов: родитель владеет всеми потомками."));
}

void MainWindow::onExpenseAdded(int id, const QString &category, double amount,
                                double remaining)
{
    if (TransactionWidget *card = createCard(id)) {
        addCardToPanel(card, card->expense().archived);
    }

    setStatus(QStringLiteral("Создана карточка «%1» на %2. Остаток: %3.")
                  .arg(category, formatMoney(amount), formatMoney(remaining)));
    updateSummary();
}

void MainWindow::onExpenseRemoved(int id)
{
    const QPointer<TransactionWidget> card = m_cards.take(id);
    if (card) {
        if (card->parentWidget() == m_currentPanel->container())
            m_currentPanel->removeCard(card);
        else if (card->parentWidget() == m_archivePanel->container())
            m_archivePanel->removeCard(card);
        card->hide();
        card->deleteLater();
    }

    setStatus(QStringLiteral("Расход id=%1 удалён; его карточка удалится через deleteLater().")
                  .arg(id));
    updateSummary();
}

void MainWindow::onExpenseArchived(int id, bool archived)
{
    const QPointer<TransactionWidget> card = m_cards.value(id);
    if (card) {
        moveCardToPanel(card, archived);
        card->setArchived(archived);
    }
    setStatus(archived ? QStringLiteral("Карточка id=%1 перемещена в архив.").arg(id)
                       : QStringLiteral("Карточка id=%1 возвращена из архива.").arg(id));
    updateSummary();
}

void MainWindow::onExpensesCleared()
{
    m_cards.clear();
    m_currentPanel->clear();
    m_archivePanel->clear();
    setStatus(QStringLiteral("Все расходы очищены: карточки удалены вместе с детьми."));
    updateSummary();
}

void MainWindow::onBudgetChanged(double budget)
{
    const QSignalBlocker blocker(m_budgetSpin);
    m_budgetSpin->setValue(budget);
    updateSummary();
}

void MainWindow::onError(const QString &message)
{
    setStatus(message, true);
}

void MainWindow::updateSummary()
{
    const double budget = m_manager->budget();
    const double spent = m_manager->spent();
    const double remaining = budget - spent;
    const int total = m_manager->count();

    int archivedCount = 0;
    for (const Expense &expense : m_manager->expenses()) {
        if (expense.archived)
            ++archivedCount;
    }
    const int currentCount = total - archivedCount;

    m_summaryLabel->setText(
        QStringLiteral("Потрачено: <b>%1</b> &nbsp;|&nbsp; Остаток: <b>%2</b>"
                       " &nbsp;|&nbsp; Операций: <b>%3</b>")
            .arg(formatMoney(spent), formatMoney(remaining))
            .arg(total));

    const int percent = budget > 0.0
                            ? qBound(0, static_cast<int>(spent / budget * 100.0), 100)
                            : 0;
    m_progress->setValue(percent);

    const bool low = remaining < budget * 0.2;
    const QString chunkColor = remaining < 0.0 ? QStringLiteral("#c0392b")
                                               : (low ? QStringLiteral("#e67e22")
                                                      : QStringLiteral("#2ecc71"));
    m_progress->setStyleSheet(
        QStringLiteral("QProgressBar { border: none; background: #e8edf1; border-radius: 4px; }"
                       "QProgressBar::chunk { background: %1; border-radius: 4px; }")
            .arg(chunkColor));

    m_tabs->setTabText(0, QStringLiteral("Текущие (%1)").arg(currentCount));
    m_tabs->setTabText(1, QStringLiteral("Архив (%1)").arg(archivedCount));
    m_clearButton->setEnabled(total > 0);

    updateBlinkState(low);
}

TransactionWidget *MainWindow::createCard(int id)
{
    const Expense *expense = m_manager->findExpense(id);
    if (!expense) {
        qWarning() << "[UI] Не найден расход id=" << id;
        return nullptr;
    }

    auto *card = new TransactionWidget(*expense);
    connect(card, &TransactionWidget::moveRequested, this, &MainWindow::toggleCardArchive);
    connect(card, &TransactionWidget::deleteRequested, this, &MainWindow::removeCard);
    m_cards.insert(id, card);
    return card;
}

void MainWindow::addCardToPanel(TransactionWidget *card, bool archived)
{
    ExpensePanel *panel = archived ? m_archivePanel : m_currentPanel;
    panel->addCard(card);
    qDebug() << "[TREE] Карточка id=" << card->expenseId() << "->"
             << (archived ? "архив" : "текущие") << "(родитель:"
             << card->parentWidget()->objectName() << ")";
}

void MainWindow::moveCardToPanel(TransactionWidget *card, bool archived)
{
    ExpensePanel *source = card->parentWidget() == m_archivePanel->container()
                               ? m_archivePanel
                               : m_currentPanel;
    ExpensePanel *target = archived ? m_archivePanel : m_currentPanel;
    if (source == target)
        return;

    source->removeCard(card);
    const QString oldParent = card->parentWidget()->objectName();
    card->setParent(target->container());
    target->addCard(card);
    qDebug() << "[MOVE] setParent: card id=" << card->expenseId()
             << "из" << oldParent << "в" << card->parentWidget()->objectName();
}


void MainWindow::closeEvent(QCloseEvent *event)
{
    saveNow(true);
    qDebug() << "[CLOSE] MainWindow закрывается, данные сохранены";
    QWidget::closeEvent(event);
}

QString MainWindow::dataFilePath() const
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/finance_data.json");
}

void MainWindow::loadData()
{
    const QString path = dataFilePath();
    if (!QFileInfo::exists(path)) {
        qDebug() << "[LOAD] файл не найден:" << path << "— стартуем с пустым списком";
        setStatus(QStringLiteral("Новый файл данных: %1").arg(path));
        return;
    }

    QString error;
    if (m_manager->loadFromFile(path, &error)) {
        qDebug() << "[LOAD] загружено операций:" << m_manager->count() << "из" << path;
        setStatus(QStringLiteral("Загружено: %1 %2 из %3")
                      .arg(m_manager->count())
                      .arg(operationsWord(m_manager->count()), path));
    } else {
        qDebug() << "[LOAD][ERROR]" << error;
        setStatus(QStringLiteral("Не удалось загрузить данные: %1").arg(error), true);
    }
}

void MainWindow::saveNow(bool quiet)
{
    QString error;
    if (m_manager->saveToFile(dataFilePath(), &error)) {
        qDebug() << "[SAVE] операций:" << m_manager->count() << "->" << dataFilePath();
        if (!quiet) {
            setStatus(QStringLiteral("Сохранено: %1 %2 в %3")
                          .arg(m_manager->count())
                          .arg(operationsWord(m_manager->count()), dataFilePath()));
        }
    } else {
        qDebug() << "[SAVE][ERROR]" << error;
        setStatus(QStringLiteral("Ошибка сохранения: %1").arg(error), true);
    }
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
            qDebug() << "[TIMER] тик автосохранения";
            saveNow(true);
            setStatus(QStringLiteral("Автосохранение: %1 %2 в %3")
                          .arg(m_manager->count())
                          .arg(operationsWord(m_manager->count()),
                               QTime::currentTime().toString(QStringLiteral("HH:mm:ss"))));
        });
        qDebug() << "[CONN] таймер -> автосохранение (5000 мс)";
    } else {
        m_timer->setInterval(1000);
        m_timerConnection = connect(m_timer, &QTimer::timeout, this, [this] {
            const double remaining = m_manager->remaining();
            qDebug() << "[TIMER] проверка бюджета: остаток" << formatMoney(remaining);
            if (remaining < 0.0) {
                setStatus(QStringLiteral("Превышение бюджета на %1!")
                              .arg(formatMoney(-remaining)), true);
            } else if (remaining < m_manager->budget() * 0.2) {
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
                             ? QStringLiteral("автосохранение")
                             : QStringLiteral("проверка бюджета");
    m_timerStatus->setText(QStringLiteral("%1 · %2 с · %3")
                               .arg(m_timer->isActive() ? QStringLiteral("запущен")
                                                        : QStringLiteral("остановлен"))
                               .arg(m_timer->interval() / 1000)
                               .arg(mode));
    m_modeButton->setText(m_timerMode == TimerMode::AutoSave
                              ? QStringLiteral("Режим: автосохранение")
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

    qDebug() << "[TIMER] режим переключён:" << (m_timerMode == TimerMode::AutoSave ? "автосохранение"
                                                                                  : "проверка бюджета");
    setStatus(m_timerMode == TimerMode::AutoSave
                  ? QStringLiteral("Режим таймера: автосохранение каждые 5 секунд.")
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
            m_manager, &FinanceManager::expenseAdded, this,
            [this](int, const QString &category, double amount, double) {
                const QString title = QStringLiteral("FinanceTracker — последний расход: %1 (%2)")
                                          .arg(category, formatMoney(amount));
                setWindowTitle(title);
                qDebug() << "[HANDLER B] заголовок окна:" << title;
            });
        qDebug() << "[CONN] expenseAdded -> обработчик B (заголовок окна)";
    } else {
        setWindowTitle(QStringLiteral("FinanceTracker — этап 4: адаптивная компоновка"));
        m_expenseHandlerConnection = connect(
            m_manager, &FinanceManager::expenseAdded, this,
            [this](int, const QString &category, double amount, double) {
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
                m_amountSpin->setFocus();
                m_amountSpin->selectAll();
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


void MainWindow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_splitter) {
        qDebug() << "[RESIZE] окно" << event->size().width() << "x" << event->size().height()
                 << "| панели:" << m_splitter->sizes();
    }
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
    dump(m_amountSpin);
    dump(m_dateEdit);
    dump(m_noteEdit);
    dump(m_addButton);
    dump(m_currentPanel);
    dump(m_archivePanel);
    dump(m_tabs);
    dump(m_statusLabel);
    qDebug().noquote() << "=== КОНЕЦ ДАМПА ===\n";

    setStatus(QStringLiteral("Дамп политик и размеров выведен в консоль."));
}

void MainWindow::setStatus(const QString &text, bool error)
{
    m_statusLabel->setText(text);
    m_statusLabel->setStyleSheet(error ? QStringLiteral("color: #c0392b; font-weight: 600;")
                                       : QString());
}
