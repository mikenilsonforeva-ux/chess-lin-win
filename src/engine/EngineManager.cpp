#include "engine/EngineManager.h"

#include "config/AppSettings.h"
#include "engine/BuiltinEngine.h"
#include "engine/UciEngine.h"

namespace chess {

EngineManager::EngineManager(AppSettings &settings, QObject *parent) : QObject(parent), m_settings(settings) {}

QList<EngineManager::Choice> EngineManager::choices() const
{
    QList<Choice> out;
    out.push_back({kBuiltinEngineId, tr("Built-in engine")});
    for (const EngineProfile &p : m_settings.engines())
        out.push_back({p.id, p.name.isEmpty() ? p.path : p.name});
    return out;
}

EngineProfile EngineManager::profile(const QString &id) const
{
    for (const EngineProfile &p : m_settings.engines())
        if (p.id == id)
            return p;
    return EngineProfile();
}

std::unique_ptr<IEngine> EngineManager::create(const QString &id, QObject *parent, QString *fallbackReason) const
{
    if (id != kBuiltinEngineId) {
        const EngineProfile p = profile(id);
        if (p.id.isEmpty()) {
            if (fallbackReason)
                *fallbackReason = tr("Engine is not found in the list; the built-in engine is used");
        } else {
            const QString err = UciEngine::checkExecutable(p.path);
            if (err.isEmpty()) {
                auto e = std::make_unique<UciEngine>(p, parent);
                e->setDefaultMoveTimeMs(m_settings.moveTimeMs() > 0 ? m_settings.moveTimeMs() : 1000);
                return e;
            }
            if (fallbackReason)
                *fallbackReason = err + QStringLiteral(" — ") + tr("the built-in engine is used");
        }
    }
    auto b = std::make_unique<BuiltinEngine>(parent);
    b->setLevel(m_settings.builtinLevel());
    b->setMoveTimeMs(m_settings.moveTimeMs());
    return b;
}

std::unique_ptr<IEngine> EngineManager::createPlayEngine(QObject *parent, QString *fallbackReason) const
{
    return create(m_settings.activePlayEngineId(), parent, fallbackReason);
}

std::unique_ptr<IEngine> EngineManager::createAnalysisEngine(QObject *parent, QString *fallbackReason) const
{
    return create(m_settings.activeAnalysisEngineId(), parent, fallbackReason);
}

} // namespace chess
