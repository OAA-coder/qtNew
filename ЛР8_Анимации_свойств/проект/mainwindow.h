#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QWidget>

#include <QEasingCurve>

class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QVBoxLayout;
class QHBoxLayout;
class SpinnerWidget;
class NotificationWidget;
class FadeDialog;

class MainWindow : public QWidget
{
    Q_OBJECT   // слоты панели управления

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void resizeEvent(QResizeEvent *event) override;   // центрируем спиннер

private slots:
    void toggleSpinner();        // старт/стоп вращения + fade in/out
    void animateSpinColor();     // анимация кастомного свойства spinColor
    void animateGeometry();      // geometry демо-бокса с выбранной кривой
    void runGroupDemo();         // sequential(parallel(pos+size), pause, parallel)
    void showDialog();           // FadeDialog: windowOpacity
    void showNotification();     // NotificationWidget: slide -> pause -> fade

private:
    void setupUi();
    void log(const QString &line);
    QEasingCurve selectedEasing() const;

    QFrame *m_stage = nullptr;
    QWidget *m_demoBox = nullptr;
    SpinnerWidget *m_spinner = nullptr;
    NotificationWidget *m_note = nullptr;
    FadeDialog *m_dialog = nullptr;

    QComboBox *m_easingCombo = nullptr;
    QLineEdit *m_probeEdit = nullptr;
    QPlainTextEdit *m_log = nullptr;
    QLabel *m_status = nullptr;

    QPushButton *m_spinBtn = nullptr;
    QPushButton *m_colorBtn = nullptr;
    QPushButton *m_geomBtn = nullptr;
    QPushButton *m_groupBtn = nullptr;
    QPushButton *m_dialogBtn = nullptr;
    QPushButton *m_noteBtn = nullptr;

    QVBoxLayout *m_rootLayout = nullptr;
    QHBoxLayout *m_ctrlRow1 = nullptr;
    QHBoxLayout *m_ctrlRow2 = nullptr;

    bool m_geomAlt = false;      // переключение пресетов геометрии
    bool m_colorAlt = false;     // переключение целевого цвета спиннера
};

#endif // MAINWINDOW_H
