#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QWidget>

class QLineEdit;
class QPlainTextEdit;
class QLabel;
class QPushButton;
class QCheckBox;
class QVBoxLayout;
class QHBoxLayout;
class DigitFilter;
class HotkeyFilter;

class MainWindow : public QWidget
{
    Q_OBJECT   // слоты действий и хоткеев + собственный сигнал не нужен,
               // но без макроса не будет ни слотов, ни Q_OBJECT-соединений

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // Счётчик блокировок вынесен наружу: по нему сценарий проверки
    // убеждается, что фильтр действительно срабатывал.
    int blockedCount() const { return m_blockedCount; }
    QString sessionPath() const;

protected:
    // Диспетчер СВОЕГО объекта: срабатывает после фильтров и до конкретных
    // обработчиков. Демонстрирует отличие event() от eventFilter().
    bool event(QEvent *e) override;

    // Третья семантика: решение о закрытии выражается accept()/ignore(),
    // а не возвратом фильтра.
    void closeEvent(QCloseEvent *e) override;

private slots:
    void onSave();           // Ctrl+S
    void onNew();            // Ctrl+N
    void onFind();           // Ctrl+F
    void toggleFilter(bool on);

private:
    void setupUi();
    void log(const QString &line);

    QLineEdit *m_digitEdit = nullptr;      // поле под фильтром
    QLineEdit *m_plainEdit = nullptr;      // контрастное поле без фильтра
    QPlainTextEdit *m_log = nullptr;
    QLabel *m_status = nullptr;
    QCheckBox *m_filterCheck = nullptr;
    QPushButton *m_saveBtn = nullptr;
    QPushButton *m_newBtn = nullptr;
    QPushButton *m_findBtn = nullptr;

    DigitFilter *m_digitFilter = nullptr;
    HotkeyFilter *m_hotkeyFilter = nullptr;

    QVBoxLayout *m_rootLayout = nullptr;
    QHBoxLayout *m_fieldRow = nullptr;
    QHBoxLayout *m_btnRow = nullptr;

    int m_blockedCount = 0;
};

#endif // MAINWINDOW_H
