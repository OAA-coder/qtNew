#include "spinnerwidget.h"

#include <QDebug>
#include <QEasingCurve>
#include <QGraphicsOpacityEffect>
#include <QPaintEvent>
#include <QPainter>
#include <QPropertyAnimation>

SpinnerWidget::SpinnerWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("summarySpinner"));
    setFixedSize(30, 30);

    m_opacity = new QGraphicsOpacityEffect(this);
    setGraphicsEffect(m_opacity);
    m_opacity->setOpacity(0.0);

    m_animation = new QPropertyAnimation(this, "angle", this);
    m_animation->setStartValue(0);
    m_animation->setEndValue(360);
    m_animation->setDuration(1000);
    m_animation->setLoopCount(-1);
    m_animation->setEasingCurve(QEasingCurve::Linear);

    qDebug().noquote() << QStringLiteral("[CREATE] SpinnerWidget (angle зарегистрирован MOC)");
}

void SpinnerWidget::setAngle(int angle)
{
    m_angle = angle;
    update();   // без update() значение меняется, а картинка — нет
}

void SpinnerWidget::setSpinColor(const QColor &color)
{
    m_color = color;
    update();
}

void SpinnerWidget::startSpin()
{
    m_animation->start();
    qDebug().noquote() << QStringLiteral("[SPIN] start");
}

void SpinnerWidget::stopSpin()
{
    m_animation->stop();
    qDebug().noquote() << QStringLiteral("[SPIN] stop");
}

bool SpinnerWidget::spinning() const
{
    return m_animation->state() == QAbstractAnimation::Running;
}

qreal SpinnerWidget::opacity() const
{
    return m_opacity ? m_opacity->opacity() : 1.0;
}

void SpinnerWidget::fadeIn(int ms)
{
    auto *animation = new QPropertyAnimation(m_opacity, "opacity", this);
    animation->setDuration(ms);
    animation->setStartValue(m_opacity->opacity());
    animation->setEndValue(1.0);
    animation->setEasingCurve(QEasingCurve::OutQuad);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void SpinnerWidget::fadeOut(int ms)
{
    auto *animation = new QPropertyAnimation(m_opacity, "opacity", this);
    animation->setDuration(ms);
    animation->setStartValue(m_opacity->opacity());
    animation->setEndValue(0.0);
    animation->setEasingCurve(QEasingCurve::OutQuad);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void SpinnerWidget::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    painter.save();
    painter.translate(rect().center());
    painter.rotate(m_angle);

    const int radius = 10;
    const int dot = 3;
    for (int i = 0; i < 12; ++i) {
        painter.save();
        painter.rotate(i * 30);
        QColor color = m_color;
        color.setAlpha(40 + (215 * i) / 11);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(QRect(-dot / 2, -radius - dot / 2, dot, dot));
        painter.restore();
    }
    painter.restore();

    // Лога здесь нет: paintEvent вызывается каждый кадр.
}
