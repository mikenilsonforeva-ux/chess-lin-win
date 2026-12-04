#pragma once
/**
 * @file PieceSet.h
 * @brief Набор SVG-фигур (classic / minimalist / merida).
 *
 * Загрузка устойчива к сбоям: файл рядом с exe (resources/pieces/…) проверяется и при порче
 * заменяется встроенным ресурсом :/pieces/…; если не годится и он, фигура рисуется запасным
 * значком (диск с буквой), так что доска никогда не остаётся без фигур. Каждая проблема
 * попадает в журнал (категория gui) с именем фигуры и фактическим путём.
 *
 * Картинки фигур растеризуются в QPixmap нужного размера и кэшируются; QSvgRenderer живёт
 * внутри набора и не отдаётся графическим элементам (нет висячих указателей).
 */
#include "core/types.h"

#include <QHash>
#include <QImage>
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

    /** Все 12 фигур загружены из SVG (без запасных значков). */
    bool isComplete() const { return m_problems.isEmpty(); }
    /** Человекочитаемый список проблем загрузки (пуст, если всё хорошо). */
    const QStringList &problems() const { return m_problems; }
    /** SVG фигуры валиден и имеет ненулевой размер. */
    bool isLoaded(Piece p) const;
    /** Путь, откуда реально загружена фигура (пусто — запасной значок). */
    QString sourcePath(Piece p) const;
    /** Размер SVG по умолчанию (пустой, если не загружен). */
    QSize defaultSize(Piece p) const;

    /**
     * Картинка фигуры `px`×`px` физических пикселей (с учётом devicePixelRatio).
     * Никогда не пустая: при сбое SVG возвращается запасной значок.
     */
    QPixmap pixmap(Piece p, int px, qreal devicePixelRatio = 1.0) const;

    /** "classic", "minimalist", "merida". */
    static QStringList availableSets();
    /** Нормализует имя: неизвестное → "classic". */
    static QString normalized(const QString &name);
    /** Имя файла без расширения: "wK", "bP"; пусто для NoPiece. */
    static QString fileName(Piece p);
    /** Относительный путь ресурса: "pieces/classic/wK.svg". */
    static QString relativePath(const QString &set, Piece p);
    /** Есть ли в картинке хоть один непрозрачный пиксель. */
    static bool hasVisiblePixels(const QImage &img);

private:
    bool tryLoad(Piece p, const QString &path, QString *why);
    QPixmap renderSvg(Piece p, int px) const;
    QPixmap fallback(Piece p, int px) const;

    QString m_name;
    std::array<std::unique_ptr<QSvgRenderer>, 16> m_renderers;
    std::array<QString, 16> m_paths;
    QStringList m_problems;
    mutable QHash<quint64, QPixmap> m_cache;
};

} // namespace chess
