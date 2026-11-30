#include "mainwindow.h"

#include <QDebug>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QVBoxLayout>

#include "expensepanel.h"
#include "financemanager.h"
#include "format.h"
#include "objecttreedialog.h"
#include "transactionwidget.h"

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("mainWindow"));
    m_manager = new FinanceManager(this);

    setupUi();
    connectManager();
    updateSummary();

    qDebug() << "[CREATE] MainWindow (этап 2: дерево объектов)";
    qDebug() << "[TREE] FinanceManager -> MainWindow, карточки -> ExpensePanel";
}

MainWindow::~MainWindow()
{
    qDebug() << "[DESTROY] MainWindow: дети будут удалены автоматически";
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("FinanceTracker — этап 2: дерево объектов"));
    resize(980, 760);
    setMinimumSize(760, 560);

    setStyleSheet(QStringLiteral(
        "QWidget#mainWindow { background: #f4f6f8; }"
        "QLabel { color: #2c3e50; }"
        "QLabel#appTitle { font-size: 20pt; font-weight: 700; color: #2c3e50; }"
        "QLabel#appSubtitle { color: #7f8c8d; }"
        "QLabel#summaryLabel { color: #34495e; }"
        "QLabel#statusLabel { color: #5d6d7e; }"
        "QLabel#hintLabel { color: #95a5a6; font-size: 9pt; }"
        "QFrame#summaryCard, QFrame#inputCard {"
        "  background: #ffffff; border: 1px solid #e3e9ee; border-radius: 10px;"
        "}"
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
        "QProgressBar::chunk { background: #2ecc71; border-radius: 4px; }"));

    auto *root = new QVBoxLayout(this);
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
        QStringLiteral("Сквозной проект · этап 2 · дерево объектов QObject и владение"), this);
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

    // 3. Форма добавления.
    auto *inputCard = new QFrame(this);
    inputCard->setObjectName(QStringLiteral("inputCard"));
    auto *inputLayout = new QHBoxLayout(inputCard);
    inputLayout->setContentsMargins(12, 10, 12, 10);
    inputLayout->setSpacing(10);

    m_categoryEdit = new QLineEdit(inputCard);
    m_categoryEdit->setObjectName(QStringLiteral("categoryEdit"));
    m_categoryEdit->setPlaceholderText(QStringLiteral("Категория, например «Продукты»"));
    m_categoryEdit->setClearButtonEnabled(true);

    m_amountSpin = new QDoubleSpinBox(inputCard);
    m_amountSpin->setObjectName(QStringLiteral("amountSpin"));
    m_amountSpin->setRange(1.0, 10000000.0);
    m_amountSpin->setDecimals(2);
    m_amountSpin->setSingleStep(100.0);
    m_amountSpin->setValue(500.0);
    m_amountSpin->setSuffix(QStringLiteral(" ₽"));
    m_amountSpin->setGroupSeparatorShown(true);
    m_amountSpin->setFixedWidth(200);

    m_addButton = new QPushButton(QStringLiteral("Добавить"), inputCard);
    m_addButton->setObjectName(QStringLiteral("addButton"));
    m_addButton->setCursor(Qt::PointingHandCursor);

    inputLayout->addWidget(m_categoryEdit, 1);
    inputLayout->addWidget(m_amountSpin);
    inputLayout->addWidget(m_addButton);
    root->addWidget(inputCard);

    // 4. Две панели: текущие расходы и архив. Обе — дети QTabWidget.
    m_tabs = new QTabWidget(this);
    m_tabs->setObjectName(QStringLiteral("expenseTabs"));
    m_tabs->setDocumentMode(true);

    m_currentPanel = new ExpensePanel(
        QStringLiteral("Пока нет текущих расходов.\nДобавьте первый расход в форме выше."),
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
    root->addWidget(m_tabs, 1);

    // 5. Нижняя панель действий.
    auto *bottomRow = new QHBoxLayout();
    bottomRow->setSpacing(10);

    m_clearButton = new QPushButton(QStringLiteral("Очистить всё"), this);
    m_clearButton->setObjectName(QStringLiteral("dangerButton"));
    m_clearButton->setCursor(Qt::PointingHandCursor);

    m_treeButton = new QPushButton(QStringLiteral("Дерево объектов"), this);
    m_treeButton->setObjectName(QStringLiteral("secondaryButton"));
    m_treeButton->setCursor(Qt::PointingHandCursor);

    auto *hint = new QLabel(
        QStringLiteral("«→» перемещает карточку в архив через setParent(), «×» — удаляет"), this);
    hint->setObjectName(QStringLiteral("hintLabel"));

    bottomRow->addWidget(m_clearButton);
    bottomRow->addWidget(m_treeButton);
    bottomRow->addStretch(1);
    bottomRow->addWidget(hint);
    root->addLayout(bottomRow);

    m_statusLabel = new QLabel(
        QStringLiteral("Готово. Добавьте расход или откройте дерево объектов."), this);
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));
    m_statusLabel->setWordWrap(true);
    root->addWidget(m_statusLabel);

    connect(m_addButton, &QPushButton::clicked, this, &MainWindow::addExpenseFromForm);
    connect(m_categoryEdit, &QLineEdit::returnPressed, this, &MainWindow::addExpenseFromForm);
    connect(m_clearButton, &QPushButton::clicked, this, &MainWindow::clearAllExpenses);
    connect(m_treeButton, &QPushButton::clicked, this, &MainWindow::showObjectTree);
    connect(m_budgetSpin, &QDoubleSpinBox::valueChanged, this, [this](double value) {
        m_manager->setBudget(value);
    });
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
    const QString category = m_categoryEdit->text().trimmed();
    if (category.isEmpty()) {
        setStatus(QStringLiteral("Введите категорию расхода."), true);
        m_categoryEdit->setFocus();
        return;
    }

    const int before = m_manager->count();
    const double amount = m_amountSpin->value();
    m_manager->addExpense(category, amount);
    if (m_manager->count() == before)
        return; // ошибку уже показал сигнал errorOccurred

    m_categoryEdit->clear();
    m_categoryEdit->setFocus();
    setStatus(QStringLiteral("Добавлен расход: %1 на %2.").arg(category, formatMoney(amount)));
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

void MainWindow::setStatus(const QString &text, bool error)
{
    m_statusLabel->setText(text);
    m_statusLabel->setStyleSheet(error ? QStringLiteral("color: #c0392b; font-weight: 600;")
                                       : QString());
}
