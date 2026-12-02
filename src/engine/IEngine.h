#pragma once
/**
 * @file IEngine.h
 * @brief Единый интерфейс шахматного движка для GUI. Реализации: BuiltinEngine
 *        (встроенный, рабочий поток) и UciEngine (внешний процесс, часть 4).
 *        GUI общается с движком только через этот интерфейс.
 *
 * Протокол:
 *  1. start() — подготовка (поток/процесс); по готовности readyChanged(true).
 *  2. setPosition(fen, ходы) → go(params) → вернёт requestId.
 *  3. Во время поиска — infoUpdated(info) (requestId совпадает).
 *  4. Итог: для Play/Hint — bestMoveReady, для Analysis — analysisReady.
 *     Сигналы устаревших запросов (requestId != последнего go()) не приходят.
 *  5. stop() досрочно завершает поиск: приходит итог по лучшему найденному
 *     (если поиск ещё не начался — без итога). После stop() можно сразу вызывать go().
 *  6. Сбои (процесс упал, нелегальный ход и т.д.) — errorOccurred(текст); GUI не падает.
 */
#include "engine/EngineTypes.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>

namespace chess {

class IEngine : public QObject
{
    Q_OBJECT
public:
    explicit IEngine(QObject *parent = nullptr);
    ~IEngine() override;

    /** Отображаемое имя движка. */
    virtual QString name() const = 0;
    virtual bool isReady() const = 0;

    virtual void start() = 0;
    /** Останавливает поиск и освобождает ресурсы (поток/процесс). Идемпотентно. */
    virtual void shutdown() = 0;
    virtual void newGame() = 0;

    /**
     * Позиция = FEN + ходы в UCI-записи ("e2e4"). Ходы нужны для правильного
     * учёта повторений. @return false при некорректных данных (errorOccurred тоже придёт).
     */
    virtual bool setPosition(const QString &fen, const QStringList &uciMoves) = 0;

    /** Запускает поиск; возвращает requestId (> 0). */
    virtual quint64 go(const GoParams &params) = 0;
    virtual void stop() = 0;

    /** Опция движка (UCI setoption). Неизвестные имена игнорируются. */
    virtual void setOption(const QString &name, const QVariant &value) = 0;

    /** Регистрирует типы для queued-соединений между потоками (безопасно вызывать многократно). */
    static void registerMetaTypes();

signals:
    void readyChanged(bool ready);
    void bestMoveReady(const chess::BestMoveInfo &info);
    void analysisReady(const chess::AnalysisInfo &info);
    void infoUpdated(const chess::EngineInfo &info);
    void errorOccurred(const QString &message);
};

} // namespace chess

Q_DECLARE_METATYPE(chess::EngineInfo)
Q_DECLARE_METATYPE(chess::BestMoveInfo)
Q_DECLARE_METATYPE(chess::AnalysisInfo)
