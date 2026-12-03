#ifndef SPINNER_H
#define SPINNER_H

#include <QColor>
#include <QWidget>

class QPropertyAnimation;
class QGraphicsOpacityEffect;

// Спиннер: вращение через пользовательское свойство angle.
//
// Q_OBJECT обязателен: именно MOC регистрирует Q_PROPERTY в метаобъекте,
// а QPropertyAnimation ищет свойство по имени. Без макроса анимация молча
// не заработает — в консоль придёт только предупреждение
// «trying to animate a non-existing property» (рантайм, а не сборка).
class SpinnerWidget : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int angle READ angle WRITE setAngle)
    Q_PROPERTY(QColor spinColor READ spinColor WRITE setSpinColor)

public:
    explicit SpinnerWidget(QWidget *parent = nullptr);

    int angle() const { return m_angle; }
    void setAngle(int a);                     // сеттер ОБЯЗАН звать update()

    QColor spinColor() const { return m_spinColor; }
    void setSpinColor(const QColor &c);

    void startSpin();
    void stopSpin();
    bool spinning() const;

    // Прозрачность ДОЧЕРНЕГО виджета: через QGraphicsOpacityEffect,
    // потому что windowOpacity у детей не работает.
    void fadeIn(int ms = 300);
    void fadeOut(int ms = 300);
    qreal opacity() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_angle = 0;
    QColor m_spinColor = QColor(QStringLiteral("#3498db"));
    QPropertyAnimation *m_spinAnim = nullptr;      // angle 0..360, бесконечно
    QGraphicsOpacityEffect *m_opacity = nullptr;   // fade in/out
};

#endif // SPINNER_H
