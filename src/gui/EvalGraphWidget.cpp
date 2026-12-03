#include "gui/EvalGraphWidget.h"

#include "engine/builtin/Analyzer.h"
#include "gui/GuiLogic.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>

namespace chess {

EvalGraphWidget::EvalGraphWidget(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(70);
    setCursor(Qt::PointingHandCursor);
}

void EvalGraphWidget::setSeries(const std::vector<int> &s)
{
    m_series = s;
    update();
}

void EvalGraphWidget::setCurrentPly(int ply)
{
    m_current = ply;
    update();
}

double EvalGraphWidget::xOf(int ply) const
{
    const QRectF r = QRectF(rect()).adjusted(4, 4, -4, -4);
    const int n = int(m_series.size()) - 1;
    return n <= 0 ? r.left() : r.left() + r.width() * double(ply) / double(n);
}

int EvalGraphWidget::plyAt(double x) const
{
    const QRectF r = QRectF(rect()).adjusted(4, 4, -4, -4);
    const int n = int(m_series.size()) - 1;
    if (n <= 0)
        return 0;
    const double t = std::clamp((x - r.left()) / r.width(), 0.0, 1.0);
    return int(t * n + 0.5);
}

void EvalGraphWidget::mousePressEvent(QMouseEvent *e)
{
    if (!m_series.empty() && e->button() == Qt::LeftButton)
        emit plySelected(plyAt(e->position().x()));
}

void EvalGraphWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(4, 4, -4, -4);
    p.fillRect(rect(), palette().color(QPalette::Base));
    p.setPen(QPen(palette().color(QPalette::Mid), 1));
    p.drawRect(r);
    if (m_series.size() < 2) {
        p.setPen(palette().color(QPalette::PlaceholderText));
        p.drawText(r, Qt::AlignCenter, tr("Run analysis to see the graph"));
        return;
    }
    const double mid = r.top() + r.height() / 2;
    // Область «преимущество белых» — светлая, чёрных — тёмная.
    QPainterPath line;
    for (std::size_t i = 0; i < m_series.size(); ++i) {
        const QPointF pt(xOf(int(i)), r.top() + r.height() * gui::graphY(m_series[i], kEvalClampCp));
        i == 0 ? line.moveTo(pt) : line.lineTo(pt);
    }
    QPainterPath fill = line;
    fill.lineTo(xOf(int(m_series.size()) - 1), mid);
    fill.lineTo(xOf(0), mid);
    fill.closeSubpath();
    p.setClipRect(r);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(128, 128, 128, 110));
    p.drawPath(fill);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(palette().color(QPalette::Text), 1.5));
    p.drawPath(line);
    p.setPen(QPen(palette().color(QPalette::Mid), 1, Qt::DashLine));
    p.drawLine(QPointF(r.left(), mid), QPointF(r.right(), mid));
    p.setClipping(false);
    // Маркер текущей позиции.
    const int cur = std::clamp(m_current, 0, int(m_series.size()) - 1);
    p.setPen(QPen(palette().color(QPalette::Highlight), 2));
    p.drawLine(QPointF(xOf(cur), r.top()), QPointF(xOf(cur), r.bottom()));
}

} // namespace chess
