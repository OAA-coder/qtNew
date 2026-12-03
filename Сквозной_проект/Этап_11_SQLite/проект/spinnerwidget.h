#ifndef SPINNERWIDGET_H
#define SPINNERWIDGET_H

#include <QColor>
#include <QWidget>

class QPropertyAnimation;
class QGraphicsOpacityEffect;

// Компактный спиннер для строки сводки (этап 8).
// Q_OBJECT + Q_PROPERTY обязательны: QPropertyAnimation ищет свойство angle
// через метаобъект и без регистрации MOC молча ничего не сделает.
class SpinnerWidget : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int angle READ angle WRITE setAngle)

public:
    explicit SpinnerWidget(QWidget *parent = nullptr);

    int angle() const { return m_angle; }
    void setAngle(int angle);          // сеттер обязан звать update()

    void setSpinColor(const QColor &color);
    void startSpin();
    void stopSpin();
    bool spinning() const;

    // Прозрачность дочернего виджета — через QGraphicsOpacityEffect,
    // потому что windowOpacity у детей не работает.
    void fadeIn(int ms = 250);
    void fadeOut(int ms = 250);
    qreal opacity() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_angle = 0;
    QColor m_color = QColor(QStringLiteral("#3498db"));
    QPropertyAnimation *m_animation = nullptr;
    QGraphicsOpacityEffect *m_opacity = nullptr;
};

#endif // SPINNERWIDGET_H
