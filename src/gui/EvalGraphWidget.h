#pragma once
/**
 * @file EvalGraphWidget.h
 * @brief График оценки по ходам партии (с точки зрения белых), клик — переход к ходу.
 */
#include <QWidget>

#include <vector>

namespace chess {

class EvalGraphWidget : public QWidget
{
    Q_OBJECT
public:
    explicit EvalGraphWidget(QWidget *parent = nullptr);

    /** Оценки позиций 0..N (сантипешки, белые). Пустой — график скрыт. */
    void setSeries(const std::vector<int> &cpPerPosition);
    void setCurrentPly(int ply);
    void clear() { setSeries({}); }

    QSize sizeHint() const override { return QSize(300, 110); }
    QSize minimumSizeHint() const override { return QSize(120, 70); }

signals:
    void plySelected(int ply);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    int plyAt(double x) const;
    double xOf(int ply) const;

    std::vector<int> m_series;
    int m_current = 0;
};

} // namespace chess
