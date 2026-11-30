#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QHash>
#include <QPointer>
#include <QWidget>

class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QTabWidget;

class FinanceManager;
class ExpensePanel;
class ObjectTreeDialog;
class TransactionWidget;

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void addExpenseFromForm();
    void toggleCardArchive(int id);
    void removeCard(int id);
    void clearAllExpenses();
    void showObjectTree();

    void onExpenseAdded(int id, const QString &category, double amount, double remaining);
    void onExpenseRemoved(int id);
    void onExpenseArchived(int id, bool archived);
    void onExpensesCleared();
    void onBudgetChanged(double budget);
    void onError(const QString &message);
    void updateSummary();

private:
    void setupUi();
    void connectManager();
    TransactionWidget *createCard(int id);
    void addCardToPanel(TransactionWidget *card, bool archived);
    void moveCardToPanel(TransactionWidget *card, bool archived);
    void setStatus(const QString &text, bool error = false);

    FinanceManager *m_manager = nullptr;

    QLabel *m_summaryLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QProgressBar *m_progress = nullptr;
    QDoubleSpinBox *m_budgetSpin = nullptr;
    QLineEdit *m_categoryEdit = nullptr;
    QDoubleSpinBox *m_amountSpin = nullptr;
    QPushButton *m_addButton = nullptr;
    QPushButton *m_clearButton = nullptr;
    QPushButton *m_treeButton = nullptr;
    QTabWidget *m_tabs = nullptr;

    ExpensePanel *m_currentPanel = nullptr;
    ExpensePanel *m_archivePanel = nullptr;

    QHash<int, QPointer<TransactionWidget>> m_cards;
    ObjectTreeDialog *m_treeDialog = nullptr;
};

#endif // MAINWINDOW_H
