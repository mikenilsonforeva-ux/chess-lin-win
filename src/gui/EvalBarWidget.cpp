#include "gui/EvalBarWidget.h"

#include "gui/GuiLogic.h"

#include <QPainter>
#include <QVariantAnimation>

#include <algorithm>

namespace chess {

EvalBarWidget::EvalBarWidget(QWidget *parent) : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(250);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_shown = v.toDouble();
        update();
    });
}

void EvalBarWidget::setEval(int cpWhite, int mateWhite)
{
    m_cp = cpWhite;
    m_mate = mateWhite;
    m_valid = true;
    m_anim->stop();
    m_anim->setStartValue(m_shown);
    m_anim->setEndValue(gui::evalFraction(cpWhite, mateWhite));
    m_anim->start();
    update();
}

void EvalBarWidget::clearEval()
{
    m_valid = false;
    m_anim->stop();
    m_shown = 0.5;
    update();
}

void EvalBarWidget::setFlipped(bool flipped)
{
    m_flipped = flipped;
    update();
}

void EvalBarWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(2, 2, -2, -2);
    const double h = r.height() * m_shown; // высота белой части
    const QColor white(0xf2, 0xf2, 0xf2), black(0x30, 0x30, 0x30);
    QRectF whiteRect, blackRect;
    if (!m_flipped) {
        whiteRect = QRectF(r.left(), r.bottom() - h, r.width(), h);
        blackRect = QRectF(r.left(), r.top(), r.width(), r.height() - h);
    } else {
        whiteRect = QRectF(r.left(), r.top(), r.width(), h);
        blackRect = QRectF(r.left(), r.top() + h, r.width(), r.height() - h);
    }
    p.setPen(Qt::NoPen);
    p.setBrush(black);
    p.drawRect(blackRect);
    p.setBrush(white);
    p.drawRect(whiteRect);
    p.setPen(QPen(palette().color(QPalette::Mid), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(r);
    p.drawLine(QPointF(r.left(), r.center().y()), QPointF(r.right(), r.center().y()));

    if (m_valid) {
        const QString text = QString::fromStdString(gui::formatEval(m_cp, m_mate)).remove(QLatin1Char('+'));
        QFont f = font();
        f.setPixelSize(std::max(9, int(r.width() * 0.36)));
        f.setBold(true);
        p.setFont(f);
        const bool whiteAhead = (m_mate != 0 ? m_mate > 0 : m_cp >= 0);
        // Подпись у «своей» стороны шкалы: у белой части — внизу (при перевороте — вверху).
        const bool atBottom = whiteAhead != m_flipped;
        const QRectF textRect = atBottom ? QRectF(r.left(), r.bottom() - 20, r.width(), 18) : QRectF(r.left(), r.top() + 2, r.width(), 18);
        p.setPen(whiteAhead ? QColor(0x30, 0x30, 0x30) : QColor(0xf2, 0xf2, 0xf2));
        p.drawText(textRect, Qt::AlignCenter, text);
    }
}

} // namespace chess
