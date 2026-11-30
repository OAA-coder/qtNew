#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QHash>
#include <QMetaObject>
#include <QPointer>
#include <QStringList>
#include <QWidget>

class QCloseEvent;
class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QFormLayout;
class QGridLayout;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QTabWidget;
class QSplitter;
class QTimer;
class QVBoxLayout;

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

protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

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

    void toggleTimer();
    void toggleTimerMode();
    void toggleExpenseHandler();
    void addCategory();
    void resetCategories();
    void toggleDensity();
    void dumpLayoutInfo();

private:
    enum class TimerMode { AutoSave, BudgetCheck };

    void setupUi();
    void setupTimers();
    void connectManager();
    void loadData();
    void saveNow(bool quiet);
    void rebuildTimerConnection();
    void rebuildCategoryButtons();
    void updateBlinkState(bool low);
    void updateTimerUi();
    void connectExpenseHandler();
    QString dataFilePath() const;
    TransactionWidget *createCard(int id);
    void addCardToPanel(TransactionWidget *card, bool archived);
    void moveCardToPanel(TransactionWidget *card, bool archived);
    void setStatus(const QString &text, bool error = false);

    FinanceManager *m_manager = nullptr;

    QLabel *m_summaryLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_warningLabel = nullptr;
    QLabel *m_timerStatus = nullptr;
    QProgressBar *m_progress = nullptr;
    QDoubleSpinBox *m_budgetSpin = nullptr;
    QComboBox *m_categoryCombo = nullptr;
    QDoubleSpinBox *m_amountSpin = nullptr;
    QDateEdit *m_dateEdit = nullptr;
    QLineEdit *m_noteEdit = nullptr;
    QPushButton *m_addButton = nullptr;
    QPushButton *m_clearButton = nullptr;
    QPushButton *m_treeButton = nullptr;
    QPushButton *m_timerButton = nullptr;
    QPushButton *m_modeButton = nullptr;
    QPushButton *m_handlerButton = nullptr;
    QPushButton *m_addCategoryButton = nullptr;
    QPushButton *m_resetCategoriesButton = nullptr;
    QPushButton *m_densityButton = nullptr;
    QPushButton *m_dumpButton = nullptr;
    QTabWidget *m_tabs = nullptr;
    QVBoxLayout *m_rootLayout = nullptr;
    QFormLayout *m_formLayout = nullptr;
    QGridLayout *m_quickButtonsLayout = nullptr;
    QSplitter *m_splitter = nullptr;

    ExpensePanel *m_currentPanel = nullptr;
    ExpensePanel *m_archivePanel = nullptr;

    QHash<int, QPointer<TransactionWidget>> m_cards;
    ObjectTreeDialog *m_treeDialog = nullptr;

    QStringList m_categories;
    QList<QPushButton *> m_categoryButtons;
    QList<QMetaObject::Connection> m_categoryConnections;

    QTimer *m_timer = nullptr;
    QTimer *m_blinkTimer = nullptr;
    QMetaObject::Connection m_timerConnection;
    QMetaObject::Connection m_blinkConnection;
    QMetaObject::Connection m_expenseHandlerConnection;

    TimerMode m_timerMode = TimerMode::AutoSave;
    bool m_handlerAlt = false;
    bool m_blinkVisible = false;
    bool m_compact = false;
};

#endif // MAINWINDOW_H
