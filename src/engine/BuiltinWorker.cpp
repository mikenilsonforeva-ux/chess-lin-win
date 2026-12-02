#include "engine/BuiltinWorker.h"

#include "config/Logging.h"
#include "engine/IEngine.h"

#include <exception>

namespace chess {

BuiltinWorker::BuiltinWorker(std::size_t hashMb, QObject *parent) : QObject(parent), m_core(hashMb)
{
    IEngine::registerMetaTypes();
}

void BuiltinWorker::cancelUpTo(quint64 id) noexcept
{
    // Порядок важен: сначала отметка отмены, затем флаг остановки (см. run()).
    m_cancelUpTo.store(id);
    m_core.requestStop();
}

void BuiltinWorker::newGame()
{
    m_core.newGame();
}

void BuiltinWorker::run(const Position &pos, const GoParams &params, quint64 id, int hashMb, int moveTimeOverrideMs)
{
    // Сначала сбрасываем флаг, затем проверяем отмену: stop(), пришедший до сброса,
    // виден по m_cancelUpTo; пришедший после — взведёт флаг заново.
    m_core.clearStop();
    if (m_cancelUpTo.load() >= id) {
        qCDebug(lcEngine) << "request" << id << "cancelled before start";
        return;
    }

    try {
        m_core.setHashMb(std::size_t(hashMb > 0 ? hashMb : 64));
        m_core.setLevel(params.level > 0 ? params.level : kDefaultLevel);
        m_core.setMoveTimeOverrideMs(moveTimeOverrideMs);

        const BestMoveInfo best = m_core.think(pos, params, [this, id](const EngineInfo &i) {
            EngineInfo copy = i;
            copy.requestId = id;
            emit info(copy);
        });

        if (params.purpose == SearchPurpose::Analysis) {
            AnalysisInfo a;
            a.requestId = id;
            a.depth = best.depth;
            a.seldepth = best.seldepth;
            a.scoreCp = best.score;
            a.mateIn = best.mateIn;
            a.nodes = best.nodes;
            a.timeMs = best.timeMs;
            a.nps = best.timeMs > 0 ? best.nodes * 1000 / std::uint64_t(best.timeMs) : 0;
            a.pv = best.pv;
            a.bestMove = best.move;
            a.final = true;
            emit analysis(a);
        } else {
            BestMoveInfo out = best;
            out.requestId = id;
            emit bestMove(out);
        }
    } catch (const std::exception &e) {
        qCCritical(lcEngine) << "builtin search failed:" << e.what();
        emit failed(QString::fromUtf8(e.what()));
    } catch (...) {
        qCCritical(lcEngine) << "builtin search failed: unknown exception";
        emit failed(QStringLiteral("unknown error"));
    }
}

} // namespace chess
