#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMetaObject>
#include <QPointer>

#include "database.h"
#include <QStringList>
#include <QWidget>

class QCloseEvent;
class QCheckBox;
class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QFormLayout;
class QGridLayout;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QListView;
class QFileSystemWatcher;
class QProgressBar;
class QPropertyAnimation;
class QPushButton;
class QSplitter;
class QStackedWidget;
class QThread;
class QTimer;
class QVBoxLayout;

class AmountFilter;
class CsvImportWorker;
class ExpenseChartWidget;
class HotkeyFilter;
class NotificationWidget;
class ReportsDialog;
class SqlDialog;
class ObjectTreeDialog;
class SpinnerWidget;
class SummaryDialog;
class TransactionDelegate;
class TransactionFilterProxy;
class TransactionModel;

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    bool importing() const { return m_importing; }

    // Счётчик блокировок фильтра — для сценария проверки.
    int blockedInputs() const { return m_blockedInputs; }

protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

signals:
    // Запуск импорта сигналом: соединение с worker'ом межпоточное (Queued).
    void runImport(const QString &path);

private slots:
    void addExpenseFromForm();
    void archiveSelected();
    void deleteSelected();
    void clearAllExpenses();
    void showObjectTree();

    void onBudgetChanged(double budget);
    void onTotalsChanged(double spent, double remaining);
    void onExpenseAdded(const QString &category, double amount, double remaining);
    void onError(const QString &message);
    void updateSummary();
    void updateSelectionState();
    void updateEmptyState();
    void updateFilterCounts();
    void updateChart();
    void applyFilters();
    void applySort();

    void toggleTimer();
    void toggleTimerMode();
    void toggleExpenseHandler();
    void addCategory();
    void resetCategories();
    void focusAmountField();
    void focusSearchField();
    void runDataCheck();
    void finishDataCheck();
    void showSummaryDialog();
    void showReportsDialog();
    void showSqlDialog();
    void exportTextReport();
    void backupBinary();
    void loadBinaryBackup();
    void onProjectFileChanged(const QString &path);
    void generateSampleCsv();
    void startImport();
    void cancelImport();
    void showImportSnapshot();
    void onImportProgress(int percent);
    void onImportFinished(int imported, int skipped, qint64 elapsedMs);
    void onImportError(const QString &message);
    void onImportCancelled();
    void toggleDensity();
    void dumpLayoutInfo();

private:
    enum class TimerMode { AutoSave, BudgetCheck };

    void setupUi();
    void setupInputFilters();
    void setupHotkeys();
    void setupProjectWatcher();
    void setupImportThread();
    void shutdownImportThread();
    void setImportBusy(bool busy);
    void setupTimers();
    void connectModel();
    void loadData();
    void saveNow(bool quiet);
    void rebuildTimerConnection();
    void rebuildCategoryButtons();
    void updateBlinkState(bool low);
    void updateTimerUi();
    void connectExpenseHandler();
    QString dataFilePath() const;
    double parseAmount(const QString &text, bool *ok) const;
    void setStatus(const QString &text, bool error = false);

    TransactionModel *m_model = nullptr;
    TransactionFilterProxy *m_proxy = nullptr;
    TransactionDelegate *m_delegate = nullptr;

    QLabel *m_summaryLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_warningLabel = nullptr;
    QLabel *m_timerStatus = nullptr;
    QLabel *m_emptyLabel = nullptr;
    QProgressBar *m_progress = nullptr;
    SpinnerWidget *m_spinner = nullptr;
    NotificationWidget *m_notification = nullptr;
    SummaryDialog *m_summaryDialog = nullptr;
    QPropertyAnimation *m_progressAnim = nullptr;
    QCheckBox *m_chartAaCheck = nullptr;
    QDoubleSpinBox *m_budgetSpin = nullptr;
    QComboBox *m_categoryCombo = nullptr;
    QLineEdit *m_amountEdit = nullptr;
    QDateEdit *m_dateEdit = nullptr;
    QLineEdit *m_noteEdit = nullptr;
    QPushButton *m_addButton = nullptr;
    QPushButton *m_archiveButton = nullptr;
    QPushButton *m_deleteButton = nullptr;
    QPushButton *m_clearButton = nullptr;
    QPushButton *m_generateCsvButton = nullptr;
    QPushButton *m_importButton = nullptr;
    QPushButton *m_cancelImportButton = nullptr;
    QPushButton *m_snapshotButton = nullptr;
    QProgressBar *m_importProgress = nullptr;
    QLabel *m_importSnapshot = nullptr;
    QPushButton *m_sqlButton = nullptr;
    QPushButton *m_reportsButton = nullptr;
    QPushButton *m_exportTextButton = nullptr;
    QPushButton *m_backupButton = nullptr;
    QPushButton *m_loadBinaryButton = nullptr;
    QPushButton *m_checkButton = nullptr;
    QPushButton *m_summaryButton = nullptr;
    QPushButton *m_treeButton = nullptr;
    QPushButton *m_dumpButton = nullptr;
    QPushButton *m_densityButton = nullptr;
    QPushButton *m_timerButton = nullptr;
    QPushButton *m_modeButton = nullptr;
    QPushButton *m_handlerButton = nullptr;
    QPushButton *m_addCategoryButton = nullptr;
    QPushButton *m_resetCategoriesButton = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QComboBox *m_filterCombo = nullptr;
    QComboBox *m_sortCombo = nullptr;
    QListView *m_view = nullptr;
    QStackedWidget *m_listStack = nullptr;
    ExpenseChartWidget *m_chart = nullptr;
    QVBoxLayout *m_rootLayout = nullptr;
    QFormLayout *m_formLayout = nullptr;
    QGridLayout *m_quickButtonsLayout = nullptr;
    QSplitter *m_splitter = nullptr;

    ObjectTreeDialog *m_treeDialog = nullptr;
    ReportsDialog *m_reportsDialog = nullptr;
    SqlDialog *m_sqlDialog = nullptr;
    QFileSystemWatcher *m_projectWatcher = nullptr;
    Database m_db;
    AmountFilter *m_amountFilter = nullptr;
    HotkeyFilter *m_hotkeyFilter = nullptr;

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
    int m_blockedInputs = 0;
    bool m_checking = false;

    QThread *m_importThread = nullptr;
    QPointer<CsvImportWorker> m_importWorker;
    bool m_importing = false;
    QString m_sampleCsvPath;
};

#endif // MAINWINDOW_H
