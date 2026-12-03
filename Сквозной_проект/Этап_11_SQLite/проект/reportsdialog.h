#ifndef REPORTSDIALOG_H
#define REPORTSDIALOG_H

#include <QDialog>
#include <QString>

class QFileSystemModel;
class QFileSystemWatcher;
class QLabel;
class QPlainTextEdit;
class QTreeView;

// Файловый менеджер папки отчётов (этап 10, по мотивам ЛР10).
// Немодальный диалог: дерево каталогов на QFileSystemModel, метаданные через
// QFileInfo/QStorageInfo, контекстное меню и наблюдение за изменениями.
// Собственных сигналов нет, поэтому Q_OBJECT не нужен.
class ReportsDialog : public QDialog
{
public:
    explicit ReportsDialog(QWidget *parent = nullptr);

    // Публичные операции: их вызывают и кнопки, и сценарий проверки.
    void copySelected();
    void renameSelected();
    void deleteSelected();
    void makeDirectory();
    void previewSelected();
    void refreshMeta();

    QString currentPath() const;

private:
    void setupUi();
    void watchDirectory(const QString &path);
    void setStatus(const QString &text, bool error = false);

    QFileSystemModel *m_model = nullptr;
    QTreeView *m_tree = nullptr;
    QFileSystemWatcher *m_watcher = nullptr;
    QPlainTextEdit *m_meta = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_pathLabel = nullptr;
    QString m_watchedDir;
};

#endif // REPORTSDIALOG_H
