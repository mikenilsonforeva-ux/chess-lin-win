#pragma once
/**
 * @file EvalBarWidget.h
 * @brief Вертикальная шкала оценки (белая/чёрная части) с подписью «+0.35» / «M3».
 */
#include <QWidget>

class QVariantAnimation;

namespace chess {

class EvalBarWidget : public QWidget
{
    Q_OBJECT
public:
    explicit EvalBarWidget(QWidget *parent = nullptr);

    /** Оценка с точки зрения белых: сантипешки и/или мат в N (знак — кто ставит). */
    void setEval(int cpWhite, int mateWhite = 0);
    void clearEval();
    /** true — белые сверху (доска перевёрнута). */
    void setFlipped(bool flipped);

    QSize sizeHint() const override { return QSize(34, 400); }
    QSize minimumSizeHint() const override { return QSize(28, 120); }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_cp = 0;
    int m_mate = 0;
    bool m_valid = false;
    bool m_flipped = false;
    double m_shown = 0.5; ///< плавно догоняет целевое значение
    QVariantAnimation *m_anim = nullptr;
};

} // namespace chess
