#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QWidget>

class QListView;
class QComboBox;
class QStringListModel;
class QLineEdit;
class QPushButton;
class QLabel;
class QHBoxLayout;
class QVBoxLayout;

// Главное окно приложения «Менеджер списка покупок».
// Q_OBJECT нужен: в окне объявлены слоты кнопок CRUD и используются
// сигналы/слоты Qt. Делегат (purchase_delegate.h) — обратный пример.
class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void addItem();         // CRUD: добавить текст из поля ввода в модель
    void removeSelected();  // CRUD: удалить выделенную строку из модели
    void clearAll();        // CRUD: очистить модель целиком

private:
    void setupUi();
    void refreshStatus();   // счётчик, текст выделения, доступность кнопок

    QStringListModel *m_model;   // ЕДИНСТВЕННЫЙ источник данных
    QListView        *m_view;    // первое представление, привязанное к модели
    QComboBox        *m_secondView;  // второе представление ТОЙ ЖЕ модели
    QLineEdit        *m_input;   // поле для нового элемента
    QLabel           *m_status;  // счётчик элементов и выделение
    QPushButton      *m_addBtn;
    QPushButton      *m_removeBtn;
    QPushButton      *m_clearBtn;

    QVBoxLayout *m_rootLayout;
    QHBoxLayout *m_inputRow;
    QHBoxLayout *m_btnRow;
};

#endif // MAINWINDOW_H
