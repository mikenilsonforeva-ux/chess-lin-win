#include "engine/UciEngine.h"

#include "config/Logging.h"
#include "engine/uci/EngineDiscovery.h"

#include <QFileInfo>

namespace chess {

namespace {
constexpr int kTickMs = 250;
constexpr int kQuitWaitMs = 1500;
} // namespace

UciEngine::UciEngine(const EngineProfile &profile, QObject *parent) : IEngine(parent), m_profile(profile)
{
    UciSession::Callbacks cb;
    cb.send = [this](const std::string &line) {
        if (!m_process || m_process->state() != QProcess::Running)
            return;
        qCDebug(lcEngine) << "->" << QString::fromStdString(line);
        m_process->write(QByteArray::fromStdString(line) + '\n');
    };
    cb.kill = [this] {
        if (m_process && m_process->state() != QProcess::NotRunning)
            m_process->kill();
    };
    cb.onInfo = [this](const EngineInfo &i) { emit infoUpdated(i); };
    cb.onBestMove = [this](const BestMoveInfo &b) { emit bestMoveReady(b); };
    cb.onAnalysis = [this](const AnalysisInfo &a) { emit analysisReady(a); };
    cb.onError = [this](const std::string &e) { emitFailure(QString::fromStdString(e)); };
    cb.onReadyChanged = [this](bool r) { emit readyChanged(r); };
    cb.onHandshake = [this] {
        applyProfileOptions();
        emit handshakeFinished();
    };
    m_session = std::make_unique<UciSession>(std::move(cb));
}

UciEngine::~UciEngine()
{
    shutdown();
}

QString UciEngine::name() const
{
    const std::string &n = m_session->engineName();
    if (!n.empty())
        return QString::fromStdString(n);
    return m_profile.name.isEmpty() ? QFileInfo(m_profile.path).completeBaseName() : m_profile.name;
}

bool UciEngine::isReady() const
{
    return m_session->isReady();
}

QString UciEngine::checkExecutable(const QString &path)
{
    if (path.trimmed().isEmpty())
        return tr("Engine path is empty");
    const QFileInfo fi(path);
    if (!fi.exists())
        return tr("File not found: %1").arg(path);
    if (!fi.isFile())
        return tr("Not a file: %1").arg(path);
    if (!discovery::isExecutableFile(fi.filesystemFilePath()))
        return tr("File is not executable: %1").arg(path);
    return QString();
}

void UciEngine::applyProfileOptions()
{
    for (auto it = m_profile.options.cbegin(); it != m_profile.options.cend(); ++it)
        setOption(it.key(), it.value());
}

void UciEngine::emitFailure(const QString &message)
{
    qCWarning(lcEngine) << m_profile.name << ":" << message;
    emit errorOccurred(message);
}

void UciEngine::start()
{
    if (m_process)
        return;
    const QString err = checkExecutable(m_profile.path);
    if (!err.isEmpty()) {
        m_failed = true;
        emitFailure(err);
        return;
    }
    m_shuttingDown = false;
    m_failed = false;
    m_buffer.clear();

    m_process = new QProcess(this);
    m_process->setProgram(m_profile.path);
    m_process->setArguments(m_profile.arguments);
    m_process->setWorkingDirectory(QFileInfo(m_profile.path).absolutePath());
    m_process->setProcessChannelMode(QProcess::SeparateChannels);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &UciEngine::onReadyRead);
    connect(m_process, &QProcess::errorOccurred, this, &UciEngine::onProcessError);
    connect(m_process, &QProcess::finished, this, &UciEngine::onProcessFinished);
    // stderr читаем и отбрасываем в лог, чтобы буфер канала не переполнился.
    connect(m_process, &QProcess::readyReadStandardError, this, [this] {
        const QByteArray e = m_process->readAllStandardError();
        qCDebug(lcEngine) << "stderr:" << e.trimmed();
    });

    m_clock.start();
    m_timer = new QTimer(this);
    m_timer->setInterval(kTickMs);
    connect(m_timer, &QTimer::timeout, this, &UciEngine::onTick);
    m_timer->start();

    // Соединение до start(): на некоторых платформах started() приходит синхронно.
    connect(m_process, &QProcess::started, this, [this] { m_session->begin(now()); });
    m_process->start();
}

void UciEngine::shutdown()
{
    if (!m_process)
        return;
    m_shuttingDown = true;
    if (m_timer) {
        m_timer->stop();
        m_timer->deleteLater();
        m_timer = nullptr;
    }
    QProcess *p = m_process;
    m_process = nullptr;
    p->disconnect(this);
    if (p->state() == QProcess::Running) {
        m_session->quit(); // callback send() уже не пишет (m_process == nullptr), поэтому шлём вручную
        p->write("stop\nquit\n");
        if (!p->waitForFinished(kQuitWaitMs)) {
            p->kill();
            p->waitForFinished(1000);
        }
    }
    p->deleteLater();
    m_session->processExited(QStringLiteral("shutdown").toStdString());
    emit readyChanged(false);
}

void UciEngine::newGame()
{
    m_session->newGame();
}

bool UciEngine::setPosition(const QString &fen, const QStringList &uciMoves)
{
    std::vector<std::string> mv;
    mv.reserve(std::size_t(uciMoves.size()));
    for (const QString &m : uciMoves)
        mv.push_back(m.toStdString());
    std::string err;
    if (!m_session->setPosition(fen.toStdString(), mv, &err)) {
        emitFailure(QString::fromStdString(err));
        return false;
    }
    return true;
}

quint64 UciEngine::go(const GoParams &params)
{
    return m_session->go(params, now());
}

void UciEngine::stop()
{
    m_session->stop();
}

void UciEngine::setOption(const QString &name, const QVariant &value)
{
    if (value.isNull() || !value.isValid()) {
        m_session->setOption(name.toStdString(), std::nullopt);
        return;
    }
    std::string v;
    if (value.typeId() == QMetaType::Bool)
        v = uci::boolToUci(value.toBool());
    else
        v = value.toString().toStdString();
    m_session->setOption(name.toStdString(), v);
}

void UciEngine::onReadyRead()
{
    if (!m_process)
        return;
    m_buffer += m_process->readAllStandardOutput();
    int nl;
    while ((nl = m_buffer.indexOf('\n')) >= 0) {
        QByteArray line = m_buffer.left(nl);
        m_buffer.remove(0, nl + 1);
        if (line.endsWith('\r'))
            line.chop(1);
        if (line.isEmpty())
            continue;
        qCDebug(lcEngine) << "<-" << line;
        m_session->feed(line.toStdString(), now());
    }
    if (m_buffer.size() > (1 << 20)) // защита от «бесконечной строки»
        m_buffer.clear();
}

void UciEngine::onProcessError(QProcess::ProcessError err)
{
    if (m_shuttingDown)
        return;
    if (err == QProcess::FailedToStart) {
        m_failed = true;
        emitFailure(tr("Could not start engine: %1").arg(m_process ? m_process->errorString() : QString()));
    }
    // Остальные ошибки сопровождаются finished() — обработаем там.
}

void UciEngine::onProcessFinished(int exitCode, QProcess::ExitStatus status)
{
    if (m_shuttingDown)
        return;
    const QString reason = status == QProcess::CrashExit ? tr("crashed") : tr("exit code %1").arg(exitCode);
    m_session->processExited(reason.toStdString());
}

void UciEngine::onTick()
{
    m_session->checkTimeouts(now());
}

} // namespace chess
