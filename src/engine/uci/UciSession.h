#pragma once
/**
 * @file UciSession.h
 * @brief Клиентская сторона UCI как конечный автомат без Qt: рукопожатие
 *        (uci → uciok, isready → readyok), применение опций, очередь запросов,
 *        остановка поиска, сопоставление bestmove с запросом, тайм-ауты и сбои.
 *
 * Класс ничего не знает о процессах и потоках: команды уходят через callback `send`,
 * строки движка подаются в feed(), время передаётся параметром (nowMs) — поэтому
 * всю логику можно проверять юнит-тестами, подключив к сессии даже встроенный
 * движок вместо внешнего процесса. UciEngine (Qt) — тонкая обёртка над ней.
 */
#include "core/Position.h"
#include "engine/EngineTypes.h"
#include "engine/uci/UciProtocol.h"

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace chess {

class UciSession
{
public:
    enum class State {
        Idle,       ///< процесс не запущен
        Handshake,  ///< послали "uci", ждём "uciok"
        Syncing,    ///< ждём "readyok" (после опций / ucinewgame)
        Ready,
        Searching,
        Failed
    };

    struct Callbacks
    {
        std::function<void(const std::string &)> send;           ///< команда движку (без '\n')
        std::function<void()> kill;                              ///< убить процесс (тайм-аут)
        std::function<void(const EngineInfo &)> onInfo;
        std::function<void(const BestMoveInfo &)> onBestMove;    ///< Play / Hint
        std::function<void(const AnalysisInfo &)> onAnalysis;    ///< Analysis
        std::function<void(const std::string &)> onError;
        std::function<void(bool)> onReadyChanged;
        std::function<void()> onHandshake;                       ///< получен uciok (имя и опции известны)
    };

    explicit UciSession(Callbacks cb);

    // --- жизненный цикл ---------------------------------------------------
    /** Процесс запущен: отправляет "uci" и ждёт uciok. Из Failed/Idle можно вызывать повторно. */
    void begin(std::int64_t nowMs);
    /** Просит движок завершиться ("quit"); дальнейшие сбои процесса не считаются ошибкой. */
    void quit();
    /** Процесс завершился (код/причина для сообщения об ошибке). */
    void processExited(const std::string &reason);
    /** Строка из stdout движка. */
    void feed(const std::string &line, std::int64_t nowMs);
    /** Периодически (≈250 мс): тайм-ауты рукопожатия и поиска. */
    void checkTimeouts(std::int64_t nowMs);

    // --- запросы GUI ------------------------------------------------------
    bool setPosition(const std::string &fen, const std::vector<std::string> &uciMoves, std::string *error = nullptr);
    /** Ставит поиск в очередь/запускает его. Возвращает requestId. */
    std::uint64_t go(const GoParams &params, std::int64_t nowMs);
    void stop();
    void newGame();
    /** Значение опции (std::nullopt — кнопка). Применяется, когда движок свободен. */
    void setOption(const std::string &name, const std::optional<std::string> &value);

    /** Время на ход по умолчанию (мс), если вызов go() не задал ограничений. */
    void setDefaultMoveTimeMs(int ms) { m_defaultMoveTimeMs = ms > 0 ? ms : 1000; }

    // --- состояние --------------------------------------------------------
    State state() const { return m_state; }
    bool isReady() const { return m_state == State::Ready || m_state == State::Searching; }
    const std::string &engineName() const { return m_name; }
    const std::string &engineAuthor() const { return m_author; }
    const std::vector<uci::OptionDecl> &options() const { return m_options; }
    const uci::OptionDecl *findOption(const std::string &name) const;

    static constexpr std::int64_t kHandshakeTimeoutMs = 10'000;
    static constexpr std::int64_t kSearchGraceMs = 5'000;  ///< запас сверх movetime
    static constexpr std::int64_t kStopGraceMs = 3'000;    ///< сколько ждём bestmove после stop

private:
    struct Request
    {
        std::uint64_t id = 0;
        GoParams params;
        std::string fen;
        std::vector<std::string> moves;
        Position position; ///< позиция на момент запроса — нужна для разбора pv/bestmove
    };

    void send(const std::string &cmd);
    void fail(const std::string &message, bool killProcess);
    void setReadyNotify(bool ready);
    void startSearch(Request r, std::int64_t nowMs);
    void becomeReady(std::int64_t nowMs);
    bool flushOptions();             ///< true, если что-то отправлено
    void syncWait();                 ///< послать isready и перейти в Syncing
    void handleBestMove(const uci::BestMoveLine &bm, std::int64_t nowMs);
    void handleInfo(const uci::InfoLine &info);
    std::vector<Move> convertPv(const Position &base, const std::vector<std::string> &pv) const;
    GoParams withDefaults(const GoParams &p) const;

    Callbacks m_cb;
    State m_state = State::Idle;
    bool m_quitting = false;
    bool m_notifiedReady = false;

    std::string m_name, m_author;
    std::vector<uci::OptionDecl> m_options;
    std::map<std::string, std::optional<std::string>> m_savedOptions; ///< ждут отправки
    std::vector<std::string> m_optionOrder;

    // Текущая позиция (для следующего go).
    std::string m_fen = Position::kStartFen;
    std::vector<std::string> m_moves;
    Position m_pos;

    std::uint64_t m_lastId = 0;
    std::optional<Request> m_pending;   ///< ждёт, пока движок освободится
    std::optional<Request> m_active;    ///< идущий поиск
    bool m_stopSent = false;
    bool m_newGameAfterSearch = false;
    int m_readyExpected = 0;            ///< сколько "readyok" ещё должно прийти
    EngineInfo m_lastInfo;
    bool m_haveInfo = false;

    std::int64_t m_deadlineMs = 0;      ///< 0 = нет
    int m_defaultMoveTimeMs = 1000;
    std::int64_t m_now = 0;
    static constexpr int kHintTimeMs = 1000;
};

} // namespace chess
