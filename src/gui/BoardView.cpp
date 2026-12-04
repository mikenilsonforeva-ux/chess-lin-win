#include "gui/BoardView.h"

#include <QAction>
#include <QCursor>
#include <QEvent>
#include <QGraphicsEllipseItem>
#include <QGraphicsPathItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsPixmapItem>
#include <QIcon>
#include <QMenu>
#include <QMouseEvent>
#include <QPainterPath>
#include <QVariantAnimation>

#include "config/Logging.h"

#include <algorithm>
#include <cmath>

namespace chess {

namespace {
const QColor kLightSquare(0xf0, 0xd9, 0xb5);
const QColor kDarkSquare(0xb5, 0x88, 0x63);
constexpr double kPieceZ = 2.0;
constexpr int kAnimMs = 170;
} // namespace

BoardView::BoardView(QWidget *parent) : QGraphicsView(parent)
{
    m_scene = new QGraphicsScene(this);
    m_scene->setSceneRect(0, 0, kSceneSize, kSceneSize);
    setScene(m_scene);
    setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setFrameShape(QFrame::NoFrame);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    setMouseTracking(true);
    setFocusPolicy(Qt::NoFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_geo.size = kSceneSize;
    m_pieces = std::make_unique<PieceSet>();
    m_pos.setFen(Position::kStartFen);
    m_legal = generateLegalMoves(m_pos);

    buildStaticItems();
    rebuildPieces();
    updateHighlights();
}

BoardView::~BoardView()
{
    const std::vector<QVariantAnimation *> anims = m_animations; // finished-лямбда меняет m_animations
    for (QVariantAnimation *a : anims)
        a->stop();
}

// ---------------------------------------------------------------- построение сцены

QPointF BoardView::originOf(Square s) const
{
    double x, y;
    m_geo.origin(s, x, y);
    return {x, y};
}

void BoardView::buildStaticItems()
{
    const double c = m_geo.cell();
    for (Square s = 0; s < 64; ++s) {
        auto *r = m_scene->addRect(0, 0, c, c, Qt::NoPen, ((fileOf(s) + rankOf(s)) & 1) ? kLightSquare : kDarkSquare);
        r->setZValue(0);
        r->setPos(originOf(s));
        m_squares[std::size_t(s)] = r;
    }
    QFont f;
    f.setPixelSize(int(c * 0.17));
    f.setBold(true);
    for (int i = 0; i < 16; ++i) {
        auto *t = m_scene->addSimpleText(i < 8 ? QString(QChar('a' + i)) : QString::number(i - 7), f);
        t->setZValue(1);
        m_coords[std::size_t(i)] = t;
    }
    layoutCoordinates();
}

void BoardView::layoutCoordinates()
{
    const double c = m_geo.cell();
    const int bottomRank = m_geo.flipped ? 7 : 0;
    const int leftFile = m_geo.flipped ? 7 : 0;
    for (int i = 0; i < 16; ++i) {
        QGraphicsSimpleTextItem *t = m_coords[std::size_t(i)];
        t->setVisible(m_showCoords);
        Square s;
        if (i < 8) {
            s = makeSquare(i, bottomRank);
            const QPointF o = originOf(s);
            t->setPos(o.x() + c - t->boundingRect().width() - c * 0.05, o.y() + c - t->boundingRect().height() - c * 0.02);
        } else {
            s = makeSquare(leftFile, i - 8);
            const QPointF o = originOf(s);
            t->setPos(o.x() + c * 0.05, o.y() + c * 0.02);
        }
        const bool light = ((fileOf(s) + rankOf(s)) & 1) != 0;
        t->setBrush(light ? kDarkSquare : kLightSquare);
    }
}

void BoardView::rebuildPieces()
{
    const std::vector<QVariantAnimation *> oldAnims = std::move(m_animations);
    m_animations.clear();
    for (QVariantAnimation *a : oldAnims) {
        a->stop();
        a->deleteLater();
    }
    m_dragItem = nullptr;
    for (auto &item : m_pieceItems) {
        delete item;
        item = nullptr;
    }
    for (Square s = 0; s < 64; ++s) {
        const Piece p = m_pos.pieceOn(s);
        if (p == NoPiece)
            continue;
        // Фигура — растровый элемент: картинку даёт PieceSet (SVG или запасной значок), так что
        // элемент никогда не зависит от жизни QSvgRenderer и не бывает «пустым».
        auto *item = new QGraphicsPixmapItem();
        item->setTransformationMode(Qt::SmoothTransformation);
        item->setShapeMode(QGraphicsPixmapItem::BoundingRectShape);
        item->setZValue(kPieceZ);
        item->setPos(originOf(s));
        m_scene->addItem(item);
        m_pieceItems[std::size_t(s)] = item;
    }
    applyPieceResolution();
}

int BoardView::piecePixelSize() const
{
    const double onScreen = m_geo.cell() * std::abs(transform().m11()) * devicePixelRatioF();
    return std::clamp(int(std::ceil(onScreen)), 16, 1024);
}

void BoardView::applyPieceResolution()
{
    if (!m_pieces)
        return;
    const int px = piecePixelSize();
    for (Square s = 0; s < 64; ++s) {
        QGraphicsPixmapItem *item = m_pieceItems[std::size_t(s)];
        if (!item)
            continue;
        const QPixmap pm = m_pieces->pixmap(m_pos.pieceOn(s), px);
        item->setPixmap(pm);
        item->setScale(m_geo.cell() / double(px));
    }
}

int BoardView::pieceItemCount() const
{
    int n = 0;
    for (const auto *item : m_pieceItems)
        if (item && item->scene() == m_scene && !item->pixmap().isNull())
            ++n;
    return n;
}

void BoardView::updateHighlights()
{
    for (QGraphicsItem *it : m_overlays) {
        m_scene->removeItem(it);
        delete it;
    }
    m_overlays.clear();
    const double c = m_geo.cell();

    auto addSquare = [&](Square s, const QColor &col, double z) {
        auto *r = m_scene->addRect(0, 0, c, c, Qt::NoPen, col);
        r->setPos(originOf(s));
        r->setZValue(z);
        m_overlays.push_back(r);
    };

    if (!m_lastMove.isNull()) {
        addSquare(m_lastMove.from(), QColor(246, 246, 105, 130), 0.5);
        addSquare(m_lastMove.to(), QColor(246, 246, 105, 150), 0.5);
    }
    if (m_pos.inCheck()) {
        const Square k = m_pos.kingSquare(m_pos.sideToMove());
        auto *g = m_scene->addEllipse(0, 0, c, c, Qt::NoPen, QColor(220, 40, 40, 170));
        g->setPos(originOf(k));
        g->setZValue(0.6);
        m_overlays.push_back(g);
    }
    if (m_selected != kNoSquare) {
        addSquare(m_selected, QColor(80, 180, 90, 150), 0.7);
        for (const Move &m : m_legal) {
            if (m.from() != m_selected)
                continue;
            const bool capture = m_pos.pieceOn(m.to()) != NoPiece || (typeOf(m_pos.pieceOn(m.from())) == Pawn && fileOf(m.from()) != fileOf(m.to()));
            QGraphicsEllipseItem *e;
            if (capture) {
                e = m_scene->addEllipse(c * 0.06, c * 0.06, c * 0.88, c * 0.88, QPen(QColor(60, 60, 60, 120), c * 0.09), Qt::NoBrush);
            } else {
                e = m_scene->addEllipse(c * 0.36, c * 0.36, c * 0.28, c * 0.28, Qt::NoPen, QColor(60, 60, 60, 110));
            }
            e->setPos(originOf(m.to()));
            e->setZValue(3);
            m_overlays.push_back(e);
        }
    }
    updateArrow();
}

void BoardView::updateArrow()
{
    if (m_arrow) {
        m_scene->removeItem(m_arrow);
        delete m_arrow;
        m_arrow = nullptr;
    }
    if (m_hint.isNull())
        return;
    double x1, y1, x2, y2;
    m_geo.center(m_hint.from(), x1, y1);
    m_geo.center(m_hint.to(), x2, y2);
    const double dx = x2 - x1, dy = y2 - y1;
    const double len = std::hypot(dx, dy);
    if (len < 1)
        return;
    const double ux = dx / len, uy = dy / len, px = -uy, py = ux;
    const double c = m_geo.cell();
    const double shaft = c * 0.14, head = c * 0.34, headLen = c * 0.40;
    const double sx = x1 + ux * c * 0.25, sy = y1 + uy * c * 0.25; // стрелка начинается чуть дальше центра
    const double bx = x2 - ux * headLen, by = y2 - uy * headLen;
    QPainterPath path;
    path.moveTo(sx + px * shaft / 2, sy + py * shaft / 2);
    path.lineTo(bx + px * shaft / 2, by + py * shaft / 2);
    path.lineTo(bx + px * head, by + py * head);
    path.lineTo(x2, y2);
    path.lineTo(bx - px * head, by - py * head);
    path.lineTo(bx - px * shaft / 2, by - py * shaft / 2);
    path.lineTo(sx - px * shaft / 2, sy - py * shaft / 2);
    path.closeSubpath();
    m_arrow = m_scene->addPath(path, QPen(Qt::NoPen), QColor(30, 130, 220, 190));
    m_arrow->setZValue(5);
}

// ---------------------------------------------------------------- публичный API

void BoardView::setPosition(const Position &pos, Move lastMove, bool animate)
{
    std::array<Piece, 64> oldBoard{};
    for (Square s = 0; s < 64; ++s)
        oldBoard[std::size_t(s)] = m_pos.pieceOn(s);

    m_pos = pos;
    m_legal = generateLegalMoves(m_pos);
    m_lastMove = lastMove;
    m_hint = Move();
    m_selected = kNoSquare;
    m_dragFrom = kNoSquare;

    rebuildPieces();
    updateHighlights();
    if (animate && m_animate && !m_suppressAnim && !lastMove.isNull())
        animateTo(oldBoard, lastMove);
    m_suppressAnim = false;
}

void BoardView::animateTo(const std::array<Piece, 64> &oldBoard, Move lastMove)
{
    struct Job { Square from, to; };
    std::vector<Job> jobs;
    std::array<bool, 64> used{};
    jobs.push_back({lastMove.from(), lastMove.to()});
    used[std::size_t(lastMove.from())] = true;
    // Остальные «прибывшие» фигуры (ладья при рокировке): ищем такую же на освободившейся клетке.
    for (Square a = 0; a < 64; ++a) {
        const Piece np = m_pos.pieceOn(a);
        if (np == NoPiece || np == oldBoard[std::size_t(a)] || a == lastMove.to())
            continue;
        for (Square v = 0; v < 64; ++v)
            if (!used[std::size_t(v)] && oldBoard[std::size_t(v)] == np && m_pos.pieceOn(v) != np) {
                jobs.push_back({v, a});
                used[std::size_t(v)] = true;
                break;
            }
    }
    for (const Job &j : jobs) {
        QGraphicsPixmapItem *item = m_pieceItems[std::size_t(j.to)];
        if (!item)
            continue;
        const QPointF from = originOf(j.from), to = originOf(j.to);
        item->setPos(from);
        item->setZValue(kPieceZ + 1);
        auto *anim = new QVariantAnimation(this);
        anim->setDuration(kAnimMs);
        anim->setStartValue(0.0);
        anim->setEndValue(1.0);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        // Элементы удаляются только в rebuildPieces(), где все анимации сперва останавливаются,
        // поэтому сырой указатель здесь безопасен.
        connect(anim, &QVariantAnimation::valueChanged, this, [item, from, to](const QVariant &v) {
            item->setPos(from + (to - from) * v.toDouble());
        });
        connect(anim, &QVariantAnimation::finished, this, [this, item, to, anim] {
            item->setPos(to);
            item->setZValue(kPieceZ);
            m_animations.erase(std::remove(m_animations.begin(), m_animations.end(), anim), m_animations.end());
            anim->deleteLater();
        });
        m_animations.push_back(anim);
        anim->start();
    }
}

void BoardView::setFlipped(bool flipped)
{
    if (m_geo.flipped == flipped)
        return;
    m_geo.flipped = flipped;
    for (Square s = 0; s < 64; ++s)
        m_squares[std::size_t(s)]->setPos(originOf(s));
    layoutCoordinates();
    rebuildPieces();
    updateHighlights();
}

void BoardView::setMovableColors(bool white, bool black)
{
    m_movableWhite = white;
    m_movableBlack = black;
    if (m_selected != kNoSquare && !canMovePieceAt(m_selected))
        deselect();
}

void BoardView::setPieceSet(const QString &name)
{
    const QString n = PieceSet::normalized(name);
    if (m_pieces && m_pieces->name() == n)
        return;
    // Порядок важен: сначала убираем элементы сцены, потом меняем набор.
    const std::vector<QVariantAnimation *> oldAnims = std::move(m_animations);
    m_animations.clear();
    for (QVariantAnimation *a : oldAnims) {
        a->stop();
        a->deleteLater();
    }
    m_dragItem = nullptr;
    for (auto &item : m_pieceItems) {
        delete item;
        item = nullptr;
    }
    m_pieces = std::make_unique<PieceSet>(n);
    if (!m_pieces->isComplete())
        qCWarning(lcGui) << "piece set" << n << "is incomplete:" << m_pieces->problems();
    rebuildPieces();
}

void BoardView::setShowCoordinates(bool on)
{
    m_showCoords = on;
    layoutCoordinates();
}

void BoardView::setHint(Move m)
{
    m_hint = m;
    updateArrow();
}

// ---------------------------------------------------------------- ввод

void BoardView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);
    applyPieceResolution();
}

void BoardView::changeEvent(QEvent *event)
{
    QGraphicsView::changeEvent(event);
}

Square BoardView::squareAtView(const QPoint &p) const
{
    const QPointF sp = mapToScene(p);
    return m_geo.squareAt(sp.x(), sp.y());
}

bool BoardView::canMovePieceAt(Square s) const
{
    if (!isValidSquare(s))
        return false;
    const Piece p = m_pos.pieceOn(s);
    if (p == NoPiece || colorOf(p) != m_pos.sideToMove())
        return false;
    return colorOf(p) == White ? m_movableWhite : m_movableBlack;
}

void BoardView::select(Square s)
{
    m_selected = s;
    updateHighlights();
}

void BoardView::deselect()
{
    if (m_selected == kNoSquare)
        return;
    m_selected = kNoSquare;
    updateHighlights();
}

void BoardView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QGraphicsView::mousePressEvent(event);
        return;
    }
    const Square s = squareAtView(event->position().toPoint());
    m_dragMoved = false;
    m_dragFrom = kNoSquare;
    m_dragItem = nullptr;

    if (s == kNoSquare) {
        deselect();
        return;
    }
    // Клик по клетке-цели при выбранной фигуре — это ход «клик–клик».
    if (m_selected != kNoSquare && s != m_selected) {
        bool isTarget = false;
        for (const Move &m : m_legal)
            if (m.from() == m_selected && m.to() == s)
                isTarget = true;
        if (isTarget) {
            tryMove(m_selected, s);
            return;
        }
    }
    if (canMovePieceAt(s)) {
        m_selectedBeforePress = (m_selected == s);
        select(s);
        m_dragFrom = s;
        m_dragItem = m_pieceItems[std::size_t(s)];
        if (m_dragItem)
            m_dragItem->setZValue(10);
    } else {
        deselect();
    }
}

void BoardView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragItem && (event->buttons() & Qt::LeftButton)) {
        const QPointF sp = mapToScene(event->position().toPoint());
        const double c = m_geo.cell();
        m_dragItem->setPos(sp.x() - c / 2, sp.y() - c / 2);
        m_dragMoved = true;
        return;
    }
    QGraphicsView::mouseMoveEvent(event);
}

void BoardView::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || m_dragFrom == kNoSquare) {
        QGraphicsView::mouseReleaseEvent(event);
        return;
    }
    const Square from = m_dragFrom;
    QGraphicsPixmapItem *item = m_dragItem;
    m_dragFrom = kNoSquare;
    m_dragItem = nullptr;
    if (item) {
        item->setPos(originOf(from));
        item->setZValue(kPieceZ);
    }
    const Square to = squareAtView(event->position().toPoint());
    if (to == kNoSquare)
        return;
    if (to == from) {
        if (!m_dragMoved && m_selectedBeforePress)
            deselect();
        return;
    }
    m_suppressAnim = m_dragMoved; // перетащили — анимация не нужна
    tryMove(from, to);
    m_suppressAnim = false; // флаг учтён синхронно в setPosition; при отказе тоже сбрасываем
}

void BoardView::tryMove(Square from, Square to)
{
    std::vector<Move> candidates;
    for (const Move &m : m_legal)
        if (m.from() == from && m.to() == to)
            candidates.push_back(m);
    if (candidates.empty()) {
        deselect();
        return;
    }
    Move chosen = candidates.front();
    if (chosen.promotion() != NoPieceType) {
        const PieceType pt = askPromotion(m_pos.sideToMove(), QCursor::pos());
        if (pt == NoPieceType) {
            m_suppressAnim = false;
            return; // отмена: выбор остаётся
        }
        bool found = false;
        for (const Move &m : candidates)
            if (m.promotion() == pt) {
                chosen = m;
                found = true;
            }
        if (!found)
            return;
    }
    const bool suppress = m_suppressAnim;
    deselect();
    m_suppressAnim = suppress;
    emit moveRequested(chosen);
    m_suppressAnim = false;
}

PieceType BoardView::askPromotion(Color c, const QPoint &globalPos)
{
    QMenu menu(this);
    struct Entry { PieceType t; QString text; };
    const Entry entries[] = {{Queen, tr("Queen")}, {Rook, tr("Rook")}, {Bishop, tr("Bishop")}, {Knight, tr("Knight")}};
    for (const Entry &e : entries) {
        QAction *a = menu.addAction(QIcon(m_pieces->pixmap(makePiece(c, e.t), 40)), e.text);
        a->setData(int(e.t));
    }
    menu.setStyleSheet(QStringLiteral("QMenu::icon { padding-left: 6px; }"));
    QAction *chosen = menu.exec(globalPos);
    return chosen ? PieceType(chosen->data().toInt()) : NoPieceType;
}

} // namespace chess
