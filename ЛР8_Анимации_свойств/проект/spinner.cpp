#include "spinner.h"

#include <QDebug>
#include <QEasingCurve>
#include <QGraphicsOpacityEffect>
#include <QPaintEvent>
#include <QPainter>
#include <QPropertyAnimation>

SpinnerWidget::SpinnerWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("spinner"));
    setFixedSize(96, 96);

    // Эффект прозрачности для дочернего виджета. windowOpacity здесь
    // принципиально не подошёл бы: он действует только на окна верхнего уровня.
    m_opacity = new QGraphicsOpacityEffect(this);
    setGraphicsEffect(m_opacity);
    m_opacity->setOpacity(0.0);           // старт невидимым, появление — fadeIn

    // Бесконечное равномерное вращение: анимируем СОБСТВЕННОЕ свойство "angle".
    m_spinAnim = new QPropertyAnimation(this, "angle", this);
    m_spinAnim->setStartValue(0);
    m_spinAnim->setEndValue(360);
    m_spinAnim->setDuration(1200);
    m_spinAnim->setLoopCount(-1);                     // бесконечно
    m_spinAnim->setEasingCurve(QEasingCurve::Linear); // равномерно

    qDebug().noquote()
        << QStringLiteral("[CREATE] SpinnerWidget (свойства angle/spinColor зарегистрированы MOC)");
}

void SpinnerWidget::setAngle(int a)
{
    m_angle = a;
    update();   // БЕЗ этой строки свойство менялось бы, а картинка — нет
}

void SpinnerWidget::setSpinColor(const QColor &c)
{
    m_spinColor = c;
    update();
}

void SpinnerWidget::startSpin()
{
    m_spinAnim->start();
    qDebug().noquote() << QStringLiteral("[SPIN] start (angle 0->360, Linear, loop=-1)");
}

void SpinnerWidget::stopSpin()
{
    m_spinAnim->stop();
    qDebug().noquote() << QStringLiteral("[SPIN] stop");
}

bool SpinnerWidget::spinning() const
{
    return m_spinAnim->state() == QAbstractAnimation::Running;
}

qreal SpinnerWidget::opacity() const
{
    return m_opacity ? m_opacity->opacity() : 1.0;
}

void SpinnerWidget::fadeIn(int ms)
{
    auto *a = new QPropertyAnimation(m_opacity, "opacity", this);
    a->setDuration(ms);
    a->setStartValue(m_opacity->opacity());
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutQuad);
    // Одноразовая анимация сама удалит себя по завершении: ручного delete нет.
    a->start(QAbstractAnimation::DeleteWhenStopped);
    qDebug().noquote() << QStringLiteral("[FADE] fade in %1 мс").arg(ms);
}

void SpinnerWidget::fadeOut(int ms)
{
    auto *a = new QPropertyAnimation(m_opacity, "opacity", this);
    a->setDuration(ms);
    a->setStartValue(m_opacity->opacity());
    a->setEndValue(0.0);
    a->setEasingCurve(QEasingCurve::OutQuad);
    a->start(QAbstractAnimation::DeleteWhenStopped);
    qDebug().noquote() << QStringLiteral("[FADE] fade out %1 мс").arg(ms);
}

void SpinnerWidget::paintEvent(QPaintEvent * /*event*/)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Поворот системы координат вокруг центра — приём из ЛР6.
    p.save();
    p.translate(rect().center());
    p.rotate(m_angle);

    // 12 точек с градиентом прозрачности — классический вид спиннера.
    const int radius = 34;
    const int dot = 8;
    for (int i = 0; i < 12; ++i) {
        p.save();
        p.rotate(i * 30);
        QColor c = m_spinColor;
        c.setAlpha(40 + (215 * i) / 11);   // хвост затухает
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawEllipse(QRect(-dot / 2, -radius - dot / 2, dot, dot));
        p.restore();                       // изолируем мутации painter (ЛР5/ЛР6)
    }
    p.restore();

    // Лога здесь НЕТ намеренно: paintEvent вызывается каждый кадр,
    // qDebug затопил бы консоль и тормозил бы UI.
}
