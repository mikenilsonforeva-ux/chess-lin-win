#pragma once
/**
 * @file UciEngine.h
 * @brief Внешний UCI-движок как IEngine: QProcess + QTimer поверх чистого автомата UciSession.
 *        Сбой/зависание процесса приводит к errorOccurred и readyChanged(false), GUI не падает.
 */
#include "config/EngineProfile.h"
#include "engine/IEngine.h"
#include "engine/uci/UciSession.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QProcess>
#include <QTimer>

#include <memory>

namespace chess {

class UciEngine : public IEngine
{
    Q_OBJECT
public:
    explicit UciEngine(const EngineProfile &profile, QObject *parent = nullptr);
    ~UciEngine() override;

    QString name() const override;
    bool isReady() const override;

    void start() override;
    void shutdown() override;
    void newGame() override;
    bool setPosition(const QString &fen, const QStringList &uciMoves) override;
    quint64 go(const GoParams &params) override;
    void stop() override;
    void setOption(const QString &name, const QVariant &value) override;

    const EngineProfile &profile() const { return m_profile; }
    /** Опции, объявленные движком (после рукопожатия). */
    const std::vector<uci::OptionDecl> &declaredOptions() const { return m_session->options(); }
    QString author() const { return QString::fromStdString(m_session->engineAuthor()); }
    void setDefaultMoveTimeMs(int ms) { m_session->setDefaultMoveTimeMs(ms); }

    /** Проверка пути перед запуском: пустая строка — всё в порядке, иначе текст ошибки. */
    static QString checkExecutable(const QString &path);

signals:
    /** Рукопожатие завершено: имя и список опций известны. */
    void handshakeFinished();

private slots:
    void onReadyRead();
    void onProcessError(QProcess::ProcessError err);
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);
    void onTick();

private:
    qint64 now() const { return m_clock.elapsed(); }
    void applyProfileOptions();
    void emitFailure(const QString &message);

    EngineProfile m_profile;
    std::unique_ptr<UciSession> m_session;
    QProcess *m_process = nullptr;
    QTimer *m_timer = nullptr;
    QElapsedTimer m_clock;
    QByteArray m_buffer;
    bool m_shuttingDown = false;
    bool m_failed = false;
};

} // namespace chess
