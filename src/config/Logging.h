#pragma once
/**
 * @file Logging.h
 * @brief Категории логирования и файловый обработчик с ротацией.
 */
#include <QLoggingCategory>
#include <QString>

namespace chess {

Q_DECLARE_LOGGING_CATEGORY(lcCore)
Q_DECLARE_LOGGING_CATEGORY(lcEngine)
Q_DECLARE_LOGGING_CATEGORY(lcUci)
Q_DECLARE_LOGGING_CATEGORY(lcGui)

namespace logging {

/**
 * Устанавливает qInstallMessageHandler: вывод в stderr и в файл
 * <logDir>/chess.log с ротацией (1 МБ, хранится chess.log.1 … chess.log.3).
 *
 * Уровень задаётся переменной окружения CHESS_LOG_LEVEL:
 * debug | info (по умолчанию) | warning | critical.
 *
 * @return true, если файл лога удалось открыть (вывод в stderr работает всегда).
 */
bool install(const QString &logDir);

/** Возвращает путь к текущему файлу лога (пусто, если не установлен). */
QString currentLogFile();

/** Принудительно закрывает файл лога (для тестов/завершения). */
void shutdown();

} // namespace logging
} // namespace chess
