// Поиск UCI-движков: сопоставление имён, PATH, сканирование каталога.
#include <catch2/catch_test_macros.hpp>

#include "engine/uci/EngineDiscovery.h"

#include <filesystem>
#include <fstream>

#ifndef _WIN32
#include <sys/stat.h>
#endif

namespace fs = std::filesystem;
using namespace chess;

TEST_CASE("discovery: имена", "[discovery]")
{
    std::string n;
    CHECK(discovery::matchesKnownName("stockfish", &n));
    CHECK(n == "Stockfish");
    CHECK(discovery::matchesKnownName("Stockfish-x64-avx2.exe"));
    CHECK(discovery::matchesKnownName("stockfish_16.1"));
    CHECK(discovery::matchesKnownName("stockfish16"));
    CHECK_FALSE(discovery::matchesKnownName("stockfish.txt"));
    CHECK_FALSE(discovery::matchesKnownName("stockfishify"));
    CHECK_FALSE(discovery::matchesKnownName("python3"));
}

TEST_CASE("discovery: список путей", "[discovery]")
{
    const auto v = discovery::splitPathList("/a:/b::/c", ':');
    REQUIRE(v.size() == 3);
    CHECK(v[2] == fs::path("/c"));
    CHECK(discovery::splitPathList("", ':').empty());
}

#ifndef _WIN32
TEST_CASE("discovery: сканирование каталога", "[discovery]")
{
    const fs::path root = fs::temp_directory_path() / "chess_discovery_test";
    fs::remove_all(root);
    fs::create_directories(root / "sub");
    auto touch = [](const fs::path &p, bool exec) {
        std::ofstream(p) << "#!/bin/sh\n";
        ::chmod(p.c_str(), exec ? 0755 : 0644);
    };
    touch(root / "stockfish", true);
    touch(root / "sub" / "stockfish_16", true);
    touch(root / "komodo", false);      // нет бита исполнения
    touch(root / "readme", true);       // неизвестное имя

    const auto found = discovery::scanDirectories({root, root /* дубликат */, root / "missing"});
    REQUIRE(found.size() == 2);
    CHECK(found[0].name == "Stockfish");
    CHECK(discovery::isExecutableFile(root / "stockfish"));
    CHECK_FALSE(discovery::isExecutableFile(root / "komodo"));
    CHECK_FALSE(discovery::isExecutableFile(root / "sub")); // каталог
    fs::remove_all(root);
}
#endif
