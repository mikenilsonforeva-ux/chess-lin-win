#pragma once
/**
 * @file EngineDiscovery.h
 * @brief Поиск установленных UCI-движков (Stockfish и др.) в типичных каталогах и PATH.
 *        Чистый C++17 (std::filesystem), без Qt — проверяется юнит-тестами.
 */
#include <filesystem>
#include <string>
#include <vector>

namespace chess {

struct DiscoveredEngine
{
    std::string name; ///< "Stockfish", "Komodo", ...
    std::filesystem::path path;
};

namespace discovery {

/** Имена исполняемых файлов известных движков в нижнем регистре, без расширения. */
const std::vector<std::string> &knownEngineNames();

/** Файл существует, обычный и (на POSIX) имеет бит исполнения. */
bool isExecutableFile(const std::filesystem::path &p);

/** Подходит ли имя файла под известный движок (stockfish, stockfish_16, Stockfish-x64-avx2.exe). */
bool matchesKnownName(const std::string &fileName, std::string *engineName = nullptr);

/** Разбивает PATH-подобную строку (':' на POSIX, ';' на Windows). */
std::vector<std::filesystem::path> splitPathList(const std::string &list, char sep);

/**
 * Ищет движки в каталогах `dirs` (не рекурсивно, + один уровень вложенных папок).
 * Результат без дубликатов, отсортирован по пути.
 */
std::vector<DiscoveredEngine> scanDirectories(const std::vector<std::filesystem::path> &dirs);

/** Типичные каталоги ОС + PATH. */
std::vector<std::filesystem::path> defaultSearchDirs();

} // namespace discovery
} // namespace chess
