#include "engine/BuiltinEngine.h"

#include "config/Logging.h"
#include "core/Notation.h"
#include "engine/BuiltinWorker.h"
#include "engine/EngineConfig.h"

#include <QMetaObject>
#include <QThread>

#include <algorithm>

namespace chess {

BuiltinEngine::BuiltinEngine(QObject *parent) : IEngine(parent)
{
    m_level = kDefaultLevel;
}

BuiltinEngine::~BuiltinEngine()
{
    shutdown();
}

QString BuiltinEngine::name() const
{
    return tr("Built-in engine");
}

void BuiltinEngine::setReady(bool ready)
{
    if (m_ready == ready)
        return;
    m_ready = ready;
    emit readyChanged(ready);
}

void BuiltinEngine::start()
{
    if (m_thread)
        return;

    m_thread = new QThread(this);
    m_thread->setObjectName(QStringLiteral("BuiltinEngineThread"));
    m_worker = new BuiltinWorker(std::size_t(m_hashMb));
    m_worker->moveToThread(m_thread);

    // Worker удаляется в своём потоке после остановки цикла событий.
    connect(m_thread, &QThread::finished, m_worker, &QObject::deleteLater);

    // Результаты возвращаются в GUI-поток (queued); устаревшие запросы отбрасываются.
    connect(m_worker, &BuiltinWorker::info, this, [this](const EngineInfo &i) {
        if (i.requestId == m_lastId)
            emit infoUpdated(i);
    });
    connect(m_worker, &BuiltinWorker::bestMove, this, [this](const BestMoveInfo &b) {
        if (b.requestId == m_lastId)
            emit bestMoveReady(b);
    });
    connect(m_worker, &BuiltinWorker::analysis, this, [this](const AnalysisInfo &a) {
        if (a.requestId == m_lastId)
            emit analysisReady(a);
    });
    connect(m_worker, &BuiltinWorker::failed, this, [this](const QString &msg) { emit errorOccurred(msg); });

    m_thread->start();
    setReady(true);
    qCInfo(lcEngine) << "Builtin engine started";
}

void BuiltinEngine::shutdown()
{
    if (!m_thread)
        return;
    stop();
    m_thread->quit();
    m_thread->wait(); // поиск прерывается флагом в пределах ~1024 узлов
    delete m_thread;  // QThread — ребёнок this, но удаляем явно, чтобы start() мог создать новый
    m_thread = nullptr;
    m_worker = nullptr; // удалён через deleteLater по finished
    setReady(false);
    qCInfo(lcEngine) << "Builtin engine stopped";
}

void BuiltinEngine::newGame()
{
    if (!m_thread)
        start();
    BuiltinWorker *w = m_worker;
    QMetaObject::invokeMethod(w, [w] { w->newGame(); }, Qt::QueuedConnection);
}

bool BuiltinEngine::setPosition(const QString &fen, const QStringList &uciMoves)
{
    Position p;
    std::string err;
    if (!p.setFen(fen.toStdString(), &err)) {
        emit errorOccurred(tr("Invalid position: %1").arg(QString::fromStdString(err)));
        return false;
    }
    for (const QString &u : uciMoves) {
        const auto m = moveFromUci(p, u.toStdString());
        if (!m) {
            emit errorOccurred(tr("Illegal move in position: %1").arg(u));
            return false;
        }
        p.makeMove(*m);
    }
    m_position = std::move(p);
    return true;
}

quint64 BuiltinEngine::go(const GoParams &params)
{
    if (!m_thread)
        start();

    const quint64 id = ++m_lastId;
    GoParams p = params;
    if (p.level <= 0)
        p.level = m_level;

    BuiltinWorker *w = m_worker;
    QMetaObject::invokeMethod(
        w,
        [w, pos = m_position, p, id, hash = m_hashMb, mt = m_moveTimeMs] { w->run(pos, p, id, hash, mt); },
        Qt::QueuedConnection);
    return id;
}

quint64 BuiltinEngine::requestHint()
{
    GoParams p;
    p.purpose = SearchPurpose::Hint;
    p.movetimeMs = kHintTimeMs;
    return go(p);
}

void BuiltinEngine::stop()
{
    if (m_worker)
        m_worker->cancelUpTo(m_lastId);
}

void BuiltinEngine::setLevel(int level)
{
    m_level = std::clamp(level, kMinLevel, kMaxLevel);
}

void BuiltinEngine::setOption(const QString &name, const QVariant &value)
{
    const QString n = name.trimmed().toLower();
    bool ok = false;
    const int v = value.toInt(&ok);
    if (!ok)
        return;
    if (n == QLatin1String("level"))
        setLevel(v);
    else if (n == QLatin1String("hash"))
        m_hashMb = std::clamp(v, 1, 4096);
    else if (n == QLatin1String("movetime"))
        setMoveTimeMs(v);
}

} // namespace chess
