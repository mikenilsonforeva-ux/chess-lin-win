#pragma once
/**
 * @file BuiltinEngine.h
 * @brief Встроенный движок как IEngine: поиск выполняется в отдельном QThread,
 *        GUI не блокируется. Остановка — через атомарный флаг (BuiltinCore::requestStop).
 */
#include "core/Position.h"
#include "engine/IEngine.h"

#include <QPointer>

class QThread;

namespace chess {

class BuiltinWorker;

class BuiltinEngine : public IEngine
{
    Q_OBJECT
public:
    explicit BuiltinEngine(QObject *parent = nullptr);
    ~BuiltinEngine() override;

    QString name() const override;
    bool isReady() const override { return m_ready; }

    void start() override;
    void shutdown() override;
    void newGame() override;
    bool setPosition(const QString &fen, const QStringList &uciMoves) override;
    quint64 go(const GoParams &params) override;
    void stop() override;

    /** Опции: "Level" (1..15), "Hash" (МБ), "MoveTime" (мс на ход, 0 = по таблице уровня). */
    void setOption(const QString &name, const QVariant &value) override;

    void setLevel(int level);
    int level() const { return m_level; }
    void setMoveTimeMs(int ms) { m_moveTimeMs = ms < 0 ? 0 : ms; }
    int moveTimeMs() const { return m_moveTimeMs; }

    /** Подсказка: максимальная сила, kHintTimeMs. Итог придёт в bestMoveReady с этим requestId. */
    quint64 requestHint();

private:
    void setReady(bool ready);

    QThread *m_thread = nullptr;
    BuiltinWorker *m_worker = nullptr; ///< принадлежит потоку; удаляется по QThread::finished
    Position m_position;
    quint64 m_lastId = 0;
    int m_level = 7;
    int m_hashMb = 64;
    int m_moveTimeMs = 0;
    bool m_ready = false;
};

} // namespace chess
