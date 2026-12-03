#ifndef OVERLAYS_H
#define OVERLAYS_H

#include <QDialog>
#include <QWidget>

class QLabel;
class QGraphicsOpacityEffect;
class QSequentialAnimationGroup;

// Всплывающее уведомление-оверлей: выезд сбоку (geometry) -> пауза ->
// затухание (opacity эффекта) -> hide.
//
// Собственных сигналов и свойств нет, поэтому Q_OBJECT не нужен: только
// методы и лямбды-приёмники. Это граница макроса из ЛР4/ЛР5.
class NotificationWidget : public QWidget
{
public:
    explicit NotificationWidget(QWidget *parent = nullptr);

    void showAnimated(const QString &text,
                      int slideMs = 400,
                      int holdMs = 1500,
                      int fadeMs = 350);

    bool animating() const;

protected:
    void paintEvent(QPaintEvent *event) override;   // скруглённая плашка

private:
    QLabel *m_label = nullptr;
    QGraphicsOpacityEffect *m_opacity = nullptr;
    QSequentialAnimationGroup *m_group = nullptr;   // slide -> pause -> fade
};

// Диалог с плавным появлением/исчезновением через windowOpacity —
// стандартное свойство QWidget, работающее ТОЛЬКО у окон верхнего уровня.
class FadeDialog : public QDialog
{
public:
    explicit FadeDialog(QWidget *parent = nullptr);

    void showAnimated();      // opacity 0 -> 1
    void fadeOutAndClose();   // opacity 1 -> 0, затем hide()

    bool fading() const;
};

#endif // OVERLAYS_H
