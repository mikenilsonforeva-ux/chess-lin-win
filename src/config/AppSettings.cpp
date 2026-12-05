#include "config/AppSettings.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

#include <algorithm>

namespace chess {
namespace {

const QStringList kLanguages = {QStringLiteral("ru"), QStringLiteral("en")};
const QStringList kPieceSets = {QStringLiteral("classic"), QStringLiteral("minimalist"),
                                QStringLiteral("merida"), QStringLiteral("glossy")};

QString toJson(const QJsonValue &v)
{
    QJsonDocument doc;
    if (v.isArray())
        doc = QJsonDocument(v.toArray());
    else
        doc = QJsonDocument(v.toObject());
    return QString::fromUtf8(doc.toJson(QJsonDocument::Compact));
}

QJsonDocument parseJson(const QString &s)
{
    return QJsonDocument::fromJson(s.toUtf8()); // при ошибке -> null-документ
}

} // namespace

AppSettings::AppSettings(QObject *parent)
    : QObject(parent), m_s(std::make_unique<QSettings>())
{
}

AppSettings::AppSettings(const QString &iniFilePath, QObject *parent)
    : QObject(parent),
      m_s(std::make_unique<QSettings>(iniFilePath, QSettings::IniFormat))
{
}

AppSettings::~AppSettings() = default;

// --- Интерфейс ------------------------------------------------------------

QString AppSettings::language() const
{
    const QString v = m_s->value(QStringLiteral("ui/language"), QStringLiteral("ru")).toString();
    return kLanguages.contains(v) ? v : QStringLiteral("ru");
}

void AppSettings::setLanguage(const QString &lang)
{
    if (!kLanguages.contains(lang) || lang == language())
        return;
    m_s->setValue(QStringLiteral("ui/language"), lang);
    emit languageChanged(lang);
}

Theme AppSettings::theme() const
{
    return m_s->value(QStringLiteral("ui/theme"), QStringLiteral("light")).toString()
                   == QStringLiteral("dark")
               ? Theme::Dark
               : Theme::Light;
}

void AppSettings::setTheme(Theme t)
{
    if (t == theme())
        return;
    m_s->setValue(QStringLiteral("ui/theme"),
                  t == Theme::Dark ? QStringLiteral("dark") : QStringLiteral("light"));
    emit themeChanged(t);
}

int AppSettings::boardSize() const
{
    return std::clamp(m_s->value(QStringLiteral("ui/boardSize"), 640).toInt(), 320, 1600);
}

void AppSettings::setBoardSize(int px)
{
    px = std::clamp(px, 320, 1600);
    if (px == boardSize())
        return;
    m_s->setValue(QStringLiteral("ui/boardSize"), px);
    emit boardSettingsChanged();
}

bool AppSettings::showCoordinates() const
{
    return m_s->value(QStringLiteral("ui/showCoordinates"), true).toBool();
}

void AppSettings::setShowCoordinates(bool on)
{
    if (on == showCoordinates())
        return;
    m_s->setValue(QStringLiteral("ui/showCoordinates"), on);
    emit boardSettingsChanged();
}

bool AppSettings::animationEnabled() const
{
    return m_s->value(QStringLiteral("ui/animation"), true).toBool();
}

void AppSettings::setAnimationEnabled(bool on)
{
    if (on == animationEnabled())
        return;
    m_s->setValue(QStringLiteral("ui/animation"), on);
    emit boardSettingsChanged();
}

bool AppSettings::soundEnabled() const
{
    return m_s->value(QStringLiteral("ui/sound"), true).toBool();
}

void AppSettings::setSoundEnabled(bool on)
{
    if (on == soundEnabled())
        return;
    m_s->setValue(QStringLiteral("ui/sound"), on);
    emit soundSettingsChanged();
}

QString AppSettings::pieceSet() const
{
    const QString v = m_s->value(QStringLiteral("ui/pieceSet"), QStringLiteral("classic")).toString();
    return kPieceSets.contains(v) ? v : QStringLiteral("classic");
}

void AppSettings::setPieceSet(const QString &name)
{
    if (!kPieceSets.contains(name) || name == pieceSet())
        return;
    m_s->setValue(QStringLiteral("ui/pieceSet"), name);
    emit boardSettingsChanged();
}

// --- Встроенный движок ----------------------------------------------------

int AppSettings::builtinLevel() const
{
    return std::clamp(m_s->value(QStringLiteral("engine/builtinLevel"), 7).toInt(), 1, 15);
}

void AppSettings::setBuiltinLevel(int level)
{
    level = std::clamp(level, 1, 15);
    if (level == builtinLevel())
        return;
    m_s->setValue(QStringLiteral("engine/builtinLevel"), level);
    emit engineSettingsChanged();
}

int AppSettings::moveTimeMs() const
{
    return std::clamp(m_s->value(QStringLiteral("engine/moveTimeMs"), 0).toInt(), 0, 600000);
}

void AppSettings::setMoveTimeMs(int ms)
{
    ms = std::clamp(ms, 0, 600000);
    if (ms == moveTimeMs())
        return;
    m_s->setValue(QStringLiteral("engine/moveTimeMs"), ms);
    emit engineSettingsChanged();
}

// --- Внешние движки -------------------------------------------------------
// Аргументы и UCI-опции хранятся как JSON-строки: надёжно для путей с
// пробелами/запятыми (ini-формат плохо сериализует QStringList).

QList<EngineProfile> AppSettings::engines() const
{
    QList<EngineProfile> out;
    const int n = m_s->beginReadArray(QStringLiteral("engines"));
    for (int i = 0; i < n; ++i) {
        m_s->setArrayIndex(i);
        EngineProfile p;
        p.id = m_s->value(QStringLiteral("id")).toString();
        p.name = m_s->value(QStringLiteral("name")).toString();
        p.path = m_s->value(QStringLiteral("path")).toString();

        const QJsonDocument args = parseJson(m_s->value(QStringLiteral("args")).toString());
        if (args.isArray()) {
            for (const QJsonValue &v : args.array())
                p.arguments << v.toString();
        }
        const QJsonDocument opts = parseJson(m_s->value(QStringLiteral("options")).toString());
        if (opts.isObject())
            p.options = opts.object().toVariantMap();

        if (!p.id.isEmpty() && !p.path.isEmpty())
            out << p;
    }
    m_s->endArray();
    return out;
}

void AppSettings::setEngines(const QList<EngineProfile> &list)
{
    if (list == engines())
        return;
    m_s->remove(QStringLiteral("engines"));
    m_s->beginWriteArray(QStringLiteral("engines"), int(list.size()));
    for (int i = 0; i < list.size(); ++i) {
        m_s->setArrayIndex(i);
        const EngineProfile &p = list.at(i);
        m_s->setValue(QStringLiteral("id"), p.id);
        m_s->setValue(QStringLiteral("name"), p.name);
        m_s->setValue(QStringLiteral("path"), p.path);
        m_s->setValue(QStringLiteral("args"), toJson(QJsonArray::fromStringList(p.arguments)));
        m_s->setValue(QStringLiteral("options"), toJson(QJsonObject::fromVariantMap(p.options)));
    }
    m_s->endArray();
    emit engineSettingsChanged();
}

QString AppSettings::activePlayEngineId() const
{
    return m_s->value(QStringLiteral("engine/activePlay"), kBuiltinEngineId).toString();
}

void AppSettings::setActivePlayEngineId(const QString &id)
{
    if (id == activePlayEngineId())
        return;
    m_s->setValue(QStringLiteral("engine/activePlay"), id);
    emit engineSettingsChanged();
}

QString AppSettings::activeAnalysisEngineId() const
{
    return m_s->value(QStringLiteral("engine/activeAnalysis"), kBuiltinEngineId).toString();
}

void AppSettings::setActiveAnalysisEngineId(const QString &id)
{
    if (id == activeAnalysisEngineId())
        return;
    m_s->setValue(QStringLiteral("engine/activeAnalysis"), id);
    emit engineSettingsChanged();
}

void AppSettings::sync()
{
    m_s->sync();
}

} // namespace chess
