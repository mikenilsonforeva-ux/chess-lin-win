#include "engine/GameAnalyzer.h"

#include "config/Logging.h"

#include <QMetaObject>
#include <QMetaType>
#include <QThread>

#include <exception>

namespace chess {

AnalysisWorker::AnalysisWorker(QObject *parent) : QObject(parent) {}

void AnalysisWorker::cancelUpTo(quint64 jobId) noexcept
{
    m_cancelUpTo.store(jobId);
    m_analyzer.requestStop();
}

void AnalysisWorker::run(const QString &startFen, const std::vector<Move> &line, const AnalyzerConfig &cfg,
                         quint64 jobId)
{
    // Порядок: сброс флага → проверка отмены (см. BuiltinWorker::run).
    m_analyzer.clearStop();
    if (m_cancelUpTo.load() >= jobId) {
        emit finished(jobId, AnalysisResult(), true);
        return;
    }
    try {
        AnalysisResult result = m_analyzer.analyze(startFen.toStdString(), line, cfg, [this, jobId](int done, int total) {
            emit progress(jobId, done, total);
        });
        const bool cancelled = m_cancelUpTo.load() >= jobId;
        emit finished(jobId, result, cancelled);
    } catch (const std::exception &e) {
        qCCritical(lcEngine) << "analysis failed:" << e.what();
        emit failed(jobId, QString::fromUtf8(e.what()));
    } catch (...) {
        emit failed(jobId, QStringLiteral("unknown error"));
    }
}

GameAnalyzer::GameAnalyzer(QObject *parent) : QObject(parent)
{
    qRegisterMetaType<chess::AnalysisResult>("chess::AnalysisResult");

    m_thread = new QThread(this);
    m_thread->setObjectName(QStringLiteral("GameAnalyzerThread"));
    m_worker = new AnalysisWorker();
    m_worker->moveToThread(m_thread);
    connect(m_thread, &QThread::finished, m_worker, &QObject::deleteLater);

    connect(m_worker, &AnalysisWorker::progress, this, [this](quint64 id, int done, int total) {
        if (id == m_lastJob)
            emit progress(done, total);
    });
    connect(m_worker, &AnalysisWorker::finished, this, [this](quint64 id, const AnalysisResult &r, bool cancelled) {
        if (id != m_lastJob)
            return;
        m_running = false;
        emit finished(r, cancelled);
    });
    connect(m_worker, &AnalysisWorker::failed, this, [this](quint64 id, const QString &msg) {
        if (id != m_lastJob)
            return;
        m_running = false;
        emit failed(msg);
    });
    m_thread->start();
}

GameAnalyzer::~GameAnalyzer()
{
    if (m_worker)
        m_worker->cancelUpTo(m_lastJob);
    m_thread->quit();
    m_thread->wait();
}

quint64 GameAnalyzer::start(const Game &game, const AnalyzerConfig &cfg)
{
    return start(QString::fromStdString(game.startFen()), game.line(), cfg);
}

quint64 GameAnalyzer::start(const QString &startFen, const std::vector<Move> &line, const AnalyzerConfig &cfg)
{
    if (m_running)
        m_worker->cancelUpTo(m_lastJob); // предыдущее задание прервётся, его результат будет отброшен
    const quint64 id = ++m_lastJob;
    m_running = true;
    AnalysisWorker *w = m_worker;
    QMetaObject::invokeMethod(
        w, [w, startFen, line, cfg, id] { w->run(startFen, line, cfg, id); }, Qt::QueuedConnection);
    return id;
}

void GameAnalyzer::cancel()
{
    if (m_running && m_worker)
        m_worker->cancelUpTo(m_lastJob);
}

} // namespace chess
