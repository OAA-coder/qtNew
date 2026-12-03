#ifndef SQLDIALOG_H
#define SQLDIALOG_H

#include <QDialog>
#include <QString>

#include <functional>

class QLabel;
class QLineEdit;
class QSqlTableModel;
class QTableView;

// Прямая работа с таблицей SQLite через QSqlTableModel (этап 11).
// Немодальный диалог: правки копятся в модели (OnManualSubmit), затем
// сохраняются submitAll() или отменяются revertAll().
// Собственных сигналов нет — об изменениях сообщает callback.
class SqlDialog : public QDialog
{
public:
    explicit SqlDialog(const QString &connectionName, QWidget *parent = nullptr);

    void setRefreshCallback(std::function<void()> callback);

    void submitChanges();
    void revertChanges();
    void refresh();
    void rollbackDemo();
    void schemaErrorDemo();

    QSqlTableModel *tableModel() const { return m_model; }

private:
    void setupUi();
    void applyFilter();
    void updateStatus();
    void setStatus(const QString &text, bool error = false);
    int rowCountInDatabase() const;

    QString m_connection;
    QSqlTableModel *m_model = nullptr;
    QTableView *m_table = nullptr;
    QLineEdit *m_search = nullptr;
    QLabel *m_status = nullptr;
    std::function<void()> m_refreshCallback;
};

#endif // SQLDIALOG_H
