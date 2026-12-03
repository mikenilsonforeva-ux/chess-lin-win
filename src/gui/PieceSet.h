#pragma once
/**
 * @file PieceSet.h
 * @brief Набор SVG-фигур (classic / minimalist / merida) из ресурсов :/pieces/<имя>/<wK>.svg.
 *        SVG остаётся векторным: QGraphicsSvgItem масштабируется без потери качества.
 */
#include "core/types.h"

#include <QPixmap>
#include <QString>
#include <QStringList>
#include <QSvgRenderer>

#include <array>
#include <memory>

namespace chess {

class PieceSet
{
public:
    explicit PieceSet(const QString &name = QStringLiteral("classic"));

    const QString &name() const { return m_name; }
    /** Общий рендерер фигуры (nullptr для NoPiece). Принадлежит набору. */
    QSvgRenderer *renderer(Piece p) const;
    /** Картинка фигуры заданного размера (для превью и меню превращения). */
    QPixmap pixmap(Piece p, int px) const;

    /** "classic", "minimalist", "merida". */
    static QStringList availableSets();
    /** Нормализует имя: неизвестное → "classic". */
    static QString normalized(const QString &name);
    /** Имя файла фигуры: "wK", "bP". */
    static QString fileName(Piece p);

private:
    QString m_name;
    std::array<std::unique_ptr<QSvgRenderer>, 16> m_renderers;
};

} // namespace chess
