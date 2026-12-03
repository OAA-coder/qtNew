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

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 12, 14, 12);
    m_label = new QLabel(this);
    m_label->setWordWrap(true);
    m_label->setFixedWidth(272);
    m_label->setStyleSheet(QStringLiteral("color: white;"));
    layout->addWidget(m_label);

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

    const int height = m_label->sizeHint().height() + 24;
    setFixedSize(300, height);
    const QRect target(parentWidget()->width() - width() - 14, 74, width(), height);
    const QRect offscreen(parentWidget()->width(), 74, width(), height);

    // Пересобираем группу ДО показа: clear() может испустить finished(),
    // и старый обработчик спрятал бы только что показанное уведомление.
    m_group->blockSignals(true);
    m_group->clear();
    m_group->blockSignals(false);

    setGeometry(offscreen);
    m_opacity->setOpacity(1.0);
    raise();
    show();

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

    qDebug().noquote() << QStringLiteral("[NOTIFY] показ: slide %1, hold %2, fade %3 мс")
                              .arg(slideMs).arg(holdMs).arg(fadeMs);
}

void NotificationWidget::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(44, 62, 80, 238));
    painter.drawRoundedRect(rect(), 10, 10);
}

// ---------------------------------------------------------------- SummaryDialog

SummaryDialog::SummaryDialog(QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("summaryDialog"));
    setWindowTitle(QStringLiteral("Сводка по бюджету"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 16, 18, 14);
    layout->setSpacing(10);

    auto *title = new QLabel(QStringLiteral("Сводка по бюджету"), this);
    title->setStyleSheet(QStringLiteral("font-size: 14pt; font-weight: 700; color: #2c3e50;"));
    layout->addWidget(title);

    m_text = new QLabel(this);
    m_text->setWordWrap(true);
    m_text->setMinimumWidth(330);
    layout->addWidget(m_text);

    auto *close = new QPushButton(QStringLiteral("Закрыть (fade out)"), this);
    close->setObjectName(QStringLiteral("summaryCloseButton"));
    layout->addWidget(close);
    connect(close, &QPushButton::clicked, this, &SummaryDialog::fadeOutAndClose);

    qDebug().noquote() << QStringLiteral("[CREATE] SummaryDialog");
}

void SummaryDialog::setSummary(const QString &text)
{
    m_text->setText(text);
    adjustSize();
}

void SummaryDialog::showAnimated()
{
    setWindowOpacity(0.0);
    show();
    auto *animation = new QPropertyAnimation(this, "windowOpacity", this);
    animation->setDuration(400);
    animation->setStartValue(0.0);
    animation->setEndValue(1.0);
    animation->setEasingCurve(QEasingCurve::InOutQuad);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
    qDebug().noquote() << QStringLiteral("[DIALOG] fade in (windowOpacity 0->1)");
}

void SummaryDialog::fadeOutAndClose()
{
    auto *animation = new QPropertyAnimation(this, "windowOpacity", this);
    animation->setDuration(300);
    animation->setStartValue(windowOpacity());
    animation->setEndValue(0.0);
    animation->setEasingCurve(QEasingCurve::OutQuad);
    connect(animation, &QPropertyAnimation::finished, this, [this] {
        hide();
        setWindowOpacity(1.0);
        qDebug().noquote() << QStringLiteral("[DIALOG] fade out завершён");
    });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
    qDebug().noquote() << QStringLiteral("[DIALOG] fade out (windowOpacity ->0)");
}
