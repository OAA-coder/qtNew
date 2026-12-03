#include "overlays.h"

#include <QDebug>
#include <QEasingCurve>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPaintEvent>
#include <QPainter>
#include <QPauseAnimation>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QSequentialAnimationGroup>
#include <QVBoxLayout>

// ---------------------------------------------------------------- Notification

NotificationWidget::NotificationWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("notification"));

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(12, 10, 12, 10);
    m_label = new QLabel(this);
    m_label->setWordWrap(true);
    m_label->setFixedWidth(236);
    m_label->setStyleSheet(QStringLiteral("color: white;"));
    lay->addWidget(m_label);

    m_opacity = new QGraphicsOpacityEffect(this);
    setGraphicsEffect(m_opacity);
    m_opacity->setOpacity(0.0);

    m_group = new QSequentialAnimationGroup(this);
    connect(m_group, &QSequentialAnimationGroup::finished, this, [this] {
        hide();
        qDebug().noquote() << QStringLiteral("[NOTIFY] группа завершена, уведомление скрыто");
    });

    qDebug().noquote() << QStringLiteral("[CREATE] NotificationWidget");
}

bool NotificationWidget::animating() const
{
    return m_group && m_group->state() == QAbstractAnimation::Running;
}

void NotificationWidget::showAnimated(const QString &text, int slideMs, int holdMs, int fadeMs)
{
    if (!parentWidget())
        return;
    m_label->setText(text);

    // Размер под текст и позиция: старт ЗА правой границей родителя.
    const int h = m_label->sizeHint().height() + 20;
    setFixedSize(260, h);
    const QRect target(parentWidget()->width() - width() - 12, 12, width(), h);
    const QRect offscreen(parentWidget()->width(), 12, width(), h);

    setGeometry(offscreen);
    m_opacity->setOpacity(1.0);
    raise();
    show();

    // Пересобираем группу: slide -> pause -> fade.
    m_group->clear();   // удаляет прошлые дочерние анимации, группа владеет ими

    auto *slide = new QPropertyAnimation(this, "geometry");
    slide->setDuration(slideMs);
    slide->setStartValue(offscreen);
    slide->setEndValue(target);
    slide->setEasingCurve(QEasingCurve::OutCubic);   // быстрый выезд с доводкой

    auto *pause = new QPauseAnimation(holdMs);

    auto *fade = new QPropertyAnimation(m_opacity, "opacity");
    fade->setDuration(fadeMs);
    fade->setStartValue(1.0);
    fade->setEndValue(0.0);
    fade->setEasingCurve(QEasingCurve::InQuad);

    m_group->addAnimation(slide);
    m_group->addAnimation(pause);
    m_group->addAnimation(fade);
    m_group->start();

    qDebug().noquote() << QStringLiteral("[NOTIFY] показ: slide %1 мс, hold %2 мс, fade %3 мс")
                              .arg(slideMs).arg(holdMs).arg(fadeMs);
}

void NotificationWidget::paintEvent(QPaintEvent * /*event*/)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(44, 62, 80, 235));
    p.drawRoundedRect(rect(), 10, 10);
}

// ------------------------------------------------------------------ FadeDialog

FadeDialog::FadeDialog(QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("fadeDialog"));
    setWindowTitle(QStringLiteral("Диалог с плавным появлением"));

    auto *lay = new QVBoxLayout(this);
    auto *label = new QLabel(QStringLiteral("Я появился через анимацию windowOpacity.\n"
                                            "Закрытие — тоже плавное затухание."),
                             this);
    label->setWordWrap(true);
    auto *ok = new QPushButton(QStringLiteral("Закрыть (fade out)"), this);
    ok->setObjectName(QStringLiteral("fadeCloseButton"));
    lay->addWidget(label);
    lay->addWidget(ok);

    connect(ok, &QPushButton::clicked, this, &FadeDialog::fadeOutAndClose);
    // Лямбда/указатель на метод с контекстом this: собственный сигнал не нужен,
    // поэтому Q_OBJECT этому классу не требуется.

    qDebug().noquote() << QStringLiteral("[CREATE] FadeDialog");
}

void FadeDialog::showAnimated()
{
    setWindowOpacity(0.0);      // свойство окна верхнего уровня
    show();
    auto *a = new QPropertyAnimation(this, "windowOpacity", this);
    a->setDuration(400);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::InOutQuad);
    a->start(QAbstractAnimation::DeleteWhenStopped);
    qDebug().noquote() << QStringLiteral("[DIALOG] fade in (windowOpacity 0->1)");
}

void FadeDialog::fadeOutAndClose()
{
    auto *a = new QPropertyAnimation(this, "windowOpacity", this);
    a->setDuration(300);
    a->setStartValue(windowOpacity());
    a->setEndValue(0.0);
    a->setEasingCurve(QEasingCurve::OutQuad);
    connect(a, &QPropertyAnimation::finished, this, [this] {
        hide();
        setWindowOpacity(1.0);   // вернуть непрозрачность к следующему показу
        qDebug().noquote() << QStringLiteral("[DIALOG] fade out завершён, диалог скрыт");
    });
    a->start(QAbstractAnimation::DeleteWhenStopped);
    qDebug().noquote() << QStringLiteral("[DIALOG] fade out (windowOpacity ->0)");
}

bool FadeDialog::fading() const
{
    return isVisible() && windowOpacity() < 0.999;
}
