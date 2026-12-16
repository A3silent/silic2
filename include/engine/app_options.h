#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
namespace silic2 {
inline constexpr auto HollowMap = "res/maps/hollow_orbit_arena.json";
inline constexpr auto CrystalMap = "res/maps/starry_crystal_arena.json";
inline bool isRiftRoute(std::string_view mode) {
    return mode=="ascension-wake" || mode=="ascension-break" || mode=="ascension-jump";
}
inline bool isAscensionRoute(std::string_view mode) {
    return mode=="ascension-flow" || mode=="ascension-needler" || mode=="ascension-scatter" ||
           mode=="ascension-rail" || mode=="ascension-horde" || isRiftRoute(mode);
}
struct AppOptions {
    uint64_t seed = 42;
    std::string mapFile = HollowMap;
    bool vsync = true;
    bool crystalBundle = false;
    bool ascensionRequested = false;
    bool alternateBuild = false;
    bool offscreenBenchmark = false; // Explicit hidden-window Crystal timing routes only.
    std::string acceptance; // Empty for ordinary play.
    std::string outputDirectory = "artifacts/runs";
    std::filesystem::path configDirectory;
    int width = 1280, height = 720;
    int restartCycles = 50;
    unsigned captureAudioSeconds = 0;
};

// Resolve command-line paths in the launch directory, before entering Resources.
// A non-bundle launch returns an empty path and keeps the existing working directory.
std::filesystem::path resolveLaunchPaths(AppOptions& options, bool mapProvided, bool outputProvided,
                                        const std::filesystem::path& executable,
                                        const std::filesystem::path& home);
}
