#include "engine/uci/EngineDiscovery.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>
#include <system_error>

#ifndef _WIN32
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace chess {
namespace discovery {

const std::vector<std::string> &knownEngineNames()
{
    static const std::vector<std::string> names = {"stockfish", "komodo", "lc0", "leela", "berserk",
                                                   "ethereal",  "rubichess", "igel", "obsidian"};
    return names;
}

bool isExecutableFile(const fs::path &p)
{
    std::error_code ec;
    if (!fs::is_regular_file(p, ec) || ec)
        return false;
#ifdef _WIN32
    std::string ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return ext == ".exe" || ext == ".bat" || ext == ".cmd";
#else
    return ::access(p.c_str(), X_OK) == 0;
#endif
}

bool matchesKnownName(const std::string &fileName, std::string *engineName)
{
    std::string n = fileName;
    std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    for (const auto &k : knownEngineNames()) {
        if (n.rfind(k, 0) != 0)
            continue;
        // После имени допустим конец, версия или суффикс сборки; исключаем, например, "stockfish.txt".
        const std::string rest = n.substr(k.size());
        if (!rest.empty() && rest[0] != '_' && rest[0] != '-' && rest[0] != '.' && !std::isdigit((unsigned char)rest[0]))
            continue;
        const auto dot = rest.rfind('.');
        if (dot != std::string::npos && rest.substr(dot) != ".exe" && !std::isdigit((unsigned char)rest[dot + 1]))
            continue;
        if (engineName) {
            *engineName = k;
            (*engineName)[0] = char(std::toupper((unsigned char)(*engineName)[0]));
        }
        return true;
    }
    return false;
}

std::vector<fs::path> splitPathList(const std::string &list, char sep)
{
    std::vector<fs::path> out;
    std::string cur;
    for (char c : list + sep) {
        if (c == sep) {
            if (!cur.empty())
                out.emplace_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    return out;
}

namespace {
void scanOne(const fs::path &dir, std::set<fs::path> &seen, std::vector<DiscoveredEngine> &out, bool descend)
{
    std::error_code ec;
    if (!fs::is_directory(dir, ec) || ec)
        return;
    for (fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end;
         it.increment(ec)) {
        const fs::path p = it->path();
        std::error_code e2;
        if (it->is_directory(e2) && descend) {
            scanOne(p, seen, out, false);
            continue;
        }
        std::string eng;
        if (matchesKnownName(p.filename().string(), &eng) && isExecutableFile(p)) {
            const fs::path canon = fs::weakly_canonical(p, e2);
            if (seen.insert(e2 ? p : canon).second)
                out.push_back({eng, p});
        }
    }
}
} // namespace

std::vector<DiscoveredEngine> scanDirectories(const std::vector<fs::path> &dirs)
{
    std::set<fs::path> seen;
    std::vector<DiscoveredEngine> out;
    for (const auto &d : dirs)
        scanOne(d, seen, out, true);
    std::sort(out.begin(), out.end(), [](const DiscoveredEngine &a, const DiscoveredEngine &b) { return a.path < b.path; });
    return out;
}

std::vector<fs::path> defaultSearchDirs()
{
    std::vector<fs::path> d;
    if (const char *path = std::getenv("PATH")) {
#ifdef _WIN32
        auto v = splitPathList(path, ';');
#else
        auto v = splitPathList(path, ':');
#endif
        d.insert(d.end(), v.begin(), v.end());
    }
#ifdef _WIN32
    for (const char *env : {"ProgramFiles", "ProgramFiles(x86)", "LOCALAPPDATA"})
        if (const char *v = std::getenv(env))
            d.emplace_back(v);
    d.emplace_back("C:/Engines");
    d.emplace_back("C:/stockfish");
#else
    d.emplace_back("/usr/games");
    d.emplace_back("/usr/local/games");
    d.emplace_back("/usr/local/bin");
    d.emplace_back("/opt");
    if (const char *home = std::getenv("HOME")) {
        d.emplace_back(fs::path(home) / "engines");
        d.emplace_back(fs::path(home) / ".local/bin");
    }
#endif
    return d;
}

} // namespace discovery
} // namespace chess
