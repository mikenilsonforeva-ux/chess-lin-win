#pragma once
/**
 * @file BoardView.h
 * @brief Шахматная доска на QGraphicsView: клетки, SVG-фигуры, перетаскивание и ход «клик–клик»,
 *        подсветка последнего хода/шаха/выбранной фигуры/допустимых ходов, стрелка подсказки,
 *        анимация ходов, переворот доски, выбор фигуры при превращении.
 *
 * Доска не знает о партии: ей передают позицию (setPosition) и разрешённые для ввода цвета;
 * введённый ход приходит сигналом moveRequested (уже легальный).
 */
#include "core/MoveGen.h"
#include "core/Position.h"
#include "gui/GuiLogic.h"
#include "gui/PieceSet.h"

#include <QGraphicsView>
#include <QStringList>

#include <array>
#include <map>
#include <memory>

class QGraphicsScene;
class QGraphicsPixmapItem;
class QGraphicsRectItem;
class QGraphicsPathItem;
class QGraphicsSimpleTextItem;
class QVariantAnimation;

namespace chess {

class BoardView : public QGraphicsView
{
    Q_OBJECT
public:
    explicit BoardView(QWidget *parent = nullptr);
    ~BoardView() override;

    /** Показывает позицию; `lastMove` подсвечивается, `animate` — плавно переместить фигуры. */
    void setPosition(const Position &pos, Move lastMove = Move(), bool animate = false);
    const Position &position() const { return m_pos; }

    void setFlipped(bool flipped);
    bool flipped() const { return m_geo.flipped; }

    /** Какими цветами пользователь может ходить сейчас (оба — для игры вдвоём). */
    void setMovableColors(bool white, bool black);

    void setPieceSet(const QString &name);
    QString pieceSetName() const { return m_pieces ? m_pieces->name() : QString(); }
    void setShowCoordinates(bool on);
    void setAnimationEnabled(bool on) { m_animate = on; }

    /** Проблемы загрузки текущего набора фигур (пусто — всё хорошо). */
    QStringList pieceSetProblems() const { return m_pieces ? m_pieces->problems() : QStringList(); }
    /** Сколько фигур сейчас на сцене (для самопроверки и тестов). */
    int pieceItemCount() const;

    /** Стрелка-подсказка (Move() — убрать). */
    void setHint(Move m);
    /** Служебное: выбранная клетка (для тестов/подсветки). */
    Square selectedSquare() const { return m_selected; }

    /** Желаемый размер стороны доски в пикселях (из настроек). */
    void setPreferredSize(int px) { m_preferred = px; updateGeometry(); }
    QSize sizeHint() const override { return QSize(m_preferred, m_preferred); }
    QSize minimumSizeHint() const override { return QSize(320, 320); }
    int heightForWidth(int w) const override { return w; }
    bool hasHeightForWidth() const override { return true; }

signals:
    /** Пользователь сделал легальный ход (превращение уже выбрано). */
    void moveRequested(chess::Move move);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    static constexpr double kSceneSize = 800.0;

    void buildStaticItems();
    void rebuildPieces();
    /** Подгоняет растр фигур под текущий масштаб вида (чёткость при любом размере окна). */
    void applyPieceResolution();
    int piecePixelSize() const;
    void layoutCoordinates();
    void updateHighlights();
    void updateArrow();
    void clearTargets();
    void select(Square s);
    void deselect();
    bool canMovePieceAt(Square s) const;
    void tryMove(Square from, Square to);
    PieceType askPromotion(Color c, const QPoint &globalPos);
    void animateTo(const std::array<Piece, 64> &oldBoard, Move lastMove);
    QPointF originOf(Square s) const;
    Square squareAtView(const QPoint &p) const;

    QGraphicsScene *m_scene = nullptr;
    gui::BoardGeometry m_geo;
    std::unique_ptr<PieceSet> m_pieces;
    Position m_pos;
    MoveList m_legal;
    Move m_lastMove;
    Move m_hint;

    std::array<QGraphicsRectItem *, 64> m_squares{};
    std::array<QGraphicsSimpleTextItem *, 16> m_coords{};
    std::array<QGraphicsPixmapItem *, 64> m_pieceItems{};
    std::vector<QGraphicsItem *> m_overlays; ///< подсветки и точки допустимых ходов
    QGraphicsPathItem *m_arrow = nullptr;
    std::vector<QVariantAnimation *> m_animations;

    bool m_movableWhite = false;
    bool m_movableBlack = false;
    bool m_showCoords = true;
    bool m_animate = true;
    int m_preferred = 640;

    Square m_selected = kNoSquare;
    Square m_dragFrom = kNoSquare;
    QGraphicsPixmapItem *m_dragItem = nullptr;
    bool m_dragMoved = false;
    bool m_selectedBeforePress = false;
    bool m_suppressAnim = false; ///< ход сделан перетаскиванием — фигура уже на месте
};

} // namespace chess
