#include "gui/PieceSet.h"

#include "config/AppPaths.h"
#include "config/Logging.h"

#include <QPainter>

namespace chess {

QStringList PieceSet::availableSets()
{
    return {QStringLiteral("classic"), QStringLiteral("minimalist"), QStringLiteral("merida")};
}

QString PieceSet::normalized(const QString &name)
{
    return availableSets().contains(name) ? name : QStringLiteral("classic");
}

QString PieceSet::fileName(Piece p)
{
    static const char kLetters[] = " PNBRQK";
    const int t = int(typeOf(p));
    if (t < 1 || t > 6)
        return QString();
    QString name;
    name += QChar(colorOf(p) == White ? 'w' : 'b');
    name += QChar(kLetters[t]);
    return name;
}

PieceSet::PieceSet(const QString &name) : m_name(normalized(name))
{
    for (int c = 0; c < 2; ++c) {
        for (int t = Pawn; t <= King; ++t) {
            const Piece p = makePiece(Color(c), PieceType(t));
            // Файл рядом с exe (resources/pieces/...) имеет приоритет над встроенным ресурсом.
            const QString path = AppPaths::resolveResource(QStringLiteral("pieces/%1/%2.svg").arg(m_name, fileName(p)));
            auto r = std::make_unique<QSvgRenderer>(path);
            if (!r->isValid())
                qCWarning(lcGui) << "invalid piece SVG:" << path;
            m_renderers[std::size_t(p)] = std::move(r);
        }
    }
}

QSvgRenderer *PieceSet::renderer(Piece p) const
{
    const int i = int(p);
    return (i > 0 && i < 16) ? m_renderers[std::size_t(i)].get() : nullptr;
}

QPixmap PieceSet::pixmap(Piece p, int px) const
{
    QPixmap pm(px, px);
    pm.fill(Qt::transparent);
    if (QSvgRenderer *r = renderer(p)) {
        QPainter painter(&pm);
        painter.setRenderHint(QPainter::Antialiasing);
        r->render(&painter);
    }
    return pm;
}

} // namespace chess
