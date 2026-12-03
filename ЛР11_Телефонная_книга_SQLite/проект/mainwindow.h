#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QWidget>

#include <QSqlTableModel>

#include "database.h"

class QTableView;
class QLineEdit;
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QVBoxLayout;

class MainWindow : public QWidget
{
    Q_OBJECT   // класс вводит слоты для кнопок и полей поиска

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    int totalCount() const { return m_db.contactCount(); }
    int shownCount() const { return m_model ? m_model->rowCount() : 0; }
    bool hasDirtyEdits() const { return m_model && m_model->isDirty(); }

private slots:
    void addContact();
    void removeSelected();
    void submitChanges();
    void revertChanges();
    void refresh();
    void applyFilter();
    void bulkInsertDemo();
    void rollbackDemo();
    void missingTableDemo();

private:
    void setupUi();
    void log(const QString &line);
    void warn(const QString &message);
    void refreshGroups();
    void refreshStatus();
    bool modelReady() const;

    Database m_db;   // объявлен раньше модели: уничтожится позже
    QSqlTableModel *m_model = nullptr;
    QTableView *m_view = nullptr;

    QLineEdit *m_search = nullptr;
    QComboBox *m_groupFilter = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_pathLabel = nullptr;
    QPlainTextEdit *m_log = nullptr;

    QPushButton *m_addBtn = nullptr;
    QPushButton *m_removeBtn = nullptr;
    QPushButton *m_submitBtn = nullptr;
    QPushButton *m_revertBtn = nullptr;
    QPushButton *m_refreshBtn = nullptr;
    QPushButton *m_bulkBtn = nullptr;
    QPushButton *m_rollbackBtn = nullptr;
    QPushButton *m_errorBtn = nullptr;

    QVBoxLayout *m_rootLayout = nullptr;
};

#endif // MAINWINDOW_H
