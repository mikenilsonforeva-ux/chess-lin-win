#pragma once
/**
 * @file BuiltinWorker.h
 * @brief Рабочий объект встроенного движка: живёт в отдельном QThread, выполняет
 *        поиск и возвращает результаты сигналами. Не вызывается напрямую из GUI —
 *        только через BuiltinEngine.
 */
#include "engine/EngineTypes.h"
#include "engine/builtin/BuiltinCore.h"
#include "core/Position.h"

#include <QObject>
#include <QString>

#include <atomic>

namespace chess {

class BuiltinWorker : public QObject
{
    Q_OBJECT
public:
    explicit BuiltinWorker(std::size_t hashMb = 64, QObject *parent = nullptr);

    /**
     * Потокобезопасно (вызывается из GUI-потока): отменяет все запросы с id <= `id`
     * и останавливает идущий поиск.
     */
    void cancelUpTo(quint64 id) noexcept;

    // --- Выполняются в потоке worker'а (queued-вызовом из BuiltinEngine) ---
    void newGame();
    void run(const Position &pos, const GoParams &params, quint64 id, int hashMb, int moveTimeOverrideMs);

signals:
    void info(const chess::EngineInfo &info);
    void bestMove(const chess::BestMoveInfo &best);
    void analysis(const chess::AnalysisInfo &result);
    void failed(const QString &message);

private:
    BuiltinCore m_core;
    std::atomic<quint64> m_cancelUpTo{0};
};

} // namespace chess
