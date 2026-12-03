#ifndef OVERLAYS_H
#define OVERLAYS_H

#include <QDialog>
#include <QWidget>

class QLabel;
class QGraphicsOpacityEffect;
class QSequentialAnimationGroup;

// Всплывающее уведомление (этап 8): выезд справа (geometry) → пауза →
// затухание (opacity эффекта) → hide.
// Собственных сигналов/свойств нет, поэтому Q_OBJECT не нужен.
class NotificationWidget : public QWidget
{
public:
    explicit NotificationWidget(QWidget *parent = nullptr);

    void showAnimated(const QString &text,
                      int slideMs = 350,
                      int holdMs = 2200,
                      int fadeMs = 350);

    bool animating() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QLabel *m_label = nullptr;
    QGraphicsOpacityEffect *m_opacity = nullptr;
    QSequentialAnimationGroup *m_group = nullptr;   // slide -> pause -> fade
};

// Немодальное окно сводки с плавным появлением через windowOpacity.
// windowOpacity работает только у окон верхнего уровня (это QDialog).
class SummaryDialog : public QDialog
{
public:
    explicit SummaryDialog(QWidget *parent = nullptr);

    void setSummary(const QString &text);
    void showAnimated();
    void fadeOutAndClose();

private:
    QLabel *m_text = nullptr;
};

#endif // OVERLAYS_H
