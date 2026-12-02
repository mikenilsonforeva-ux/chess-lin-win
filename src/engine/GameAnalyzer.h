#pragma once
/**
 * @file GameAnalyzer.h
 * @brief Асинхронный анализ партии: Analyzer выполняется в рабочем потоке,
 *        GUI получает прогресс и итоговый список MoveAnalysis сигналами.
 */
#include "core/Game.h"
#include "engine/builtin/Analyzer.h"

#include <QObject>
#include <QString>

#include <atomic>
#include <vector>

class QThread;

namespace chess {

using AnalysisResult = std::vector<MoveAnalysis>;

/** Рабочий объект (живёт в QThread). Напрямую из GUI не используется. */
class AnalysisWorker : public QObject
{
    Q_OBJECT
public:
    explicit AnalysisWorker(QObject *parent = nullptr);

    /** Потокобезопасно: отменяет задания с id <= jobId, прерывает текущее. */
    void cancelUpTo(quint64 jobId) noexcept;

    /** Выполняется в потоке worker'а. */
    void run(const QString &startFen, const std::vector<Move> &line, const AnalyzerConfig &cfg, quint64 jobId);

signals:
    void progress(quint64 jobId, int done, int total);
    void finished(quint64 jobId, const chess::AnalysisResult &result, bool cancelled);
    void failed(quint64 jobId, const QString &message);

private:
    Analyzer m_analyzer;
    std::atomic<quint64> m_cancelUpTo{0};
};

class GameAnalyzer : public QObject
{
    Q_OBJECT
public:
    explicit GameAnalyzer(QObject *parent = nullptr);
    ~GameAnalyzer() override;

    /** Запускает анализ (предыдущий отменяется). @return id задания. */
    quint64 start(const Game &game, const AnalyzerConfig &cfg = {});
    quint64 start(const QString &startFen, const std::vector<Move> &line, const AnalyzerConfig &cfg = {});

    /** Прерывает анализ; finished(…, cancelled=true) вернёт уже готовую часть. */
    void cancel();
    bool isRunning() const { return m_running; }

signals:
    void progress(int done, int total);
    void finished(const chess::AnalysisResult &result, bool cancelled);
    void failed(const QString &message);

private:
    QThread *m_thread = nullptr;
    AnalysisWorker *m_worker = nullptr;
    quint64 m_lastJob = 0;
    bool m_running = false;
};

} // namespace chess

Q_DECLARE_METATYPE(chess::AnalysisResult)
