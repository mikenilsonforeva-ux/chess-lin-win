#include "gui/PieceSet.h"

#include "config/AppPaths.h"
#include "config/Logging.h"

#include <QDir>
#include <QFile>
#include <QFont>
#include <QImage>
#include <QPainter>

#include <algorithm>

namespace chess {

namespace {
constexpr int kMaxCachedPixmaps = 256;

/** Что реально лежит во встроенных ресурсах — для диагностики «нет фигур». */
QString describeResources()
{
    auto list = [](const QString &dir) {
        return QDir(dir).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).join(QLatin1Char(','));
    };
    return QStringLiteral("embedded resources: ':/' = [%1]; ':/pieces' = [%2]; ':/pieces/classic' = [%3]")
        .arg(list(QStringLiteral(":/")), list(QStringLiteral(":/pieces")), list(QStringLiteral(":/pieces/classic")));
}
} // namespace

QStringList PieceSet::availableSets()
{
    return {QStringLiteral("classic"), QStringLiteral("minimalist"), QStringLiteral("merida"), QStringLiteral("glossy")};
}

QString PieceSet::normalized(const QString &name)
{
    return availableSets().contains(name) ? name : QStringLiteral("classic");
}

QString PieceSet::fileName(Piece p)
{
    static const char kLetters[] = " PNBRQK";
    const int t = int(typeOf(p));
    if (p == NoPiece || t < 1 || t > 6)
        return QString();
    QString name;
    name += QChar(colorOf(p) == White ? 'w' : 'b');
    name += QChar(kLetters[t]);
    return name;
}

QString PieceSet::relativePath(const QString &set, Piece p)
{
    return QStringLiteral("pieces/%1/%2.svg").arg(set, fileName(p));
}

bool PieceSet::hasVisiblePixels(const QImage &img)
{
    if (img.isNull())
        return false;
    const QImage a = img.convertToFormat(QImage::Format_ARGB32);
    int visible = 0;
    for (int y = 0; y < a.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(a.constScanLine(y));
        for (int x = 0; x < a.width(); ++x)
            if (qAlpha(line[x]) > 32 && ++visible >= 8)
                return true;
    }
    return false;
}

/** Загружает файл в рендерер; true — валиден и размер ненулевой. */
bool PieceSet::tryLoad(Piece p, const QString &path, QString *why)
{
    if (!QFile::exists(path)) {
        *why = QStringLiteral("file not found");
        return false;
    }
    auto r = std::make_unique<QSvgRenderer>(path);
    if (!r->isValid()) {
        *why = QStringLiteral("QSvgRenderer: invalid SVG");
        return false;
    }
    const QSize sz = r->defaultSize();
    if (sz.isEmpty()) {
        *why = QStringLiteral("SVG has an empty default size");
        return false;
    }
    // Проверка «рисует ли файл хоть что-то»: пробная растеризация 32×32.
    QImage probe(32, 32, QImage::Format_ARGB32_Premultiplied);
    probe.fill(Qt::transparent);
    {
        QPainter painter(&probe);
        r->render(&painter, QRectF(0, 0, 32, 32));
    }
    if (!hasVisiblePixels(probe)) {
        *why = QStringLiteral("SVG renders as fully transparent");
        return false;
    }
    m_renderers[std::size_t(p)] = std::move(r);
    m_paths[std::size_t(p)] = path;
    return true;
}

PieceSet::PieceSet(const QString &name) : m_name(normalized(name))
{
    if (name != m_name)
        qCWarning(lcGui) << "unknown piece set" << name << "- using" << m_name;

    bool resourcesDescribed = false;
    for (int c = 0; c < 2; ++c) {
        for (int t = Pawn; t <= King; ++t) {
            const Piece p = makePiece(Color(c), PieceType(t));
            const QString rel = relativePath(m_name, p);
            const QString preferred = AppPaths::resolveResource(rel); // файл у exe или :/rel
            const QString builtin = QStringLiteral(":/") + rel;

            QString why;
            if (tryLoad(p, preferred, &why))
                continue;
            QString msg = QStringLiteral("piece %1 (%2): %3 [%4]").arg(fileName(p), m_name, why, preferred);
            if (preferred != builtin) {
                // Внешний файл испорчен — пробуем встроенный ресурс.
                qCWarning(lcGui).noquote() << msg << "- falling back to the built-in resource";
                QString why2;
                if (tryLoad(p, builtin, &why2))
                    continue;
                msg = QStringLiteral("piece %1 (%2): %3 [%4]").arg(fileName(p), m_name, why2, builtin);
            }
            if (!resourcesDescribed) {
                resourcesDescribed = true;
                qCCritical(lcGui).noquote() << msg;
                qCCritical(lcGui).noquote() << describeResources();
            }
#ifdef CHESS_SOURCE_DIR
            // Запасной путь для запуска из каталога сборки: исходники рядом, а ресурсы в exe не попали.
            {
                const QString devPath = QStringLiteral(CHESS_SOURCE_DIR "/resources/") + rel;
                QString why3;
                if (tryLoad(p, devPath, &why3)) {
                    qCWarning(lcGui).noquote() << "piece" << fileName(p) << "loaded from the source tree" << devPath
                                               << "- the resources are NOT embedded in the executable (check app.qrc/AUTORCC)";
                    continue;
                }
            }
#endif
            qCCritical(lcGui).noquote() << msg << "- using a placeholder glyph";
            m_problems << msg;
        }
    }
    if (m_problems.isEmpty())
        qCInfo(lcGui) << "piece set" << m_name << "loaded: 12 SVG pieces";
}

bool PieceSet::isLoaded(Piece p) const
{
    const int i = int(p);
    return i > 0 && i < 16 && m_renderers[std::size_t(i)] != nullptr;
}

QString PieceSet::sourcePath(Piece p) const
{
    const int i = int(p);
    return (i > 0 && i < 16) ? m_paths[std::size_t(i)] : QString();
}

QSize PieceSet::defaultSize(Piece p) const
{
    return isLoaded(p) ? m_renderers[std::size_t(p)]->defaultSize() : QSize();
}

QPixmap PieceSet::renderSvg(Piece p, int px) const
{
    QImage img(px, px, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
        QPainter painter(&img);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        m_renderers[std::size_t(p)]->render(&painter, QRectF(0, 0, px, px));
    }
    return QPixmap::fromImage(img);
}

QPixmap PieceSet::fallback(Piece p, int px) const
{
    static const char kLetters[] = " PNBRQK";
    QImage img(px, px, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
        QPainter painter(&img);
        painter.setRenderHint(QPainter::Antialiasing);
        const bool white = colorOf(p) == White;
        painter.setPen(QPen(white ? QColor(0x22, 0x22, 0x22) : QColor(0xee, 0xee, 0xee), std::max(1.0, px / 25.0)));
        painter.setBrush(white ? QColor(0xf7, 0xf3, 0xe8) : QColor(0x3a, 0x3a, 0x3a));
        const double m = px * 0.08;
        painter.drawEllipse(QRectF(m, m, px - 2 * m, px - 2 * m));
        QFont f;
        f.setPixelSize(std::max(6, int(px * 0.5)));
        f.setBold(true);
        painter.setFont(f);
        painter.drawText(QRectF(0, 0, px, px), Qt::AlignCenter, QString(QChar(kLetters[int(typeOf(p)) % 7])));
    }
    return QPixmap::fromImage(img);
}

QPixmap PieceSet::pixmap(Piece p, int px, qreal dpr) const
{
    const int phys = std::max(8, int(px * dpr + 0.5));
    const quint64 key = (quint64(int(p)) << 48) | (quint64(int(dpr * 100)) << 32) | quint64(phys);
    if (auto it = m_cache.constFind(key); it != m_cache.constEnd())
        return *it;
    if (m_cache.size() > kMaxCachedPixmaps)
        m_cache.clear();

    QPixmap pm;
    if (isLoaded(p)) {
        pm = renderSvg(p, phys);
        if (!hasVisiblePixels(pm.toImage())) { // рендерер «молчит» — не показываем пустоту
            qCCritical(lcGui) << "piece" << fileName(p) << "rendered fully transparent at" << phys << "px; using placeholder";
            pm = fallback(p, phys);
        }
    } else {
        pm = fallback(p, phys);
    }
    pm.setDevicePixelRatio(dpr);
    m_cache.insert(key, pm);
    return pm;
}

} // namespace chess
