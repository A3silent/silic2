#include "engine/app_options.h"
#include <stdexcept>

namespace silic2 {
namespace fs = std::filesystem;

fs::path resolveLaunchPaths(AppOptions& options, bool mapProvided, bool outputProvided,
                            const fs::path& executable, const fs::path& home) {
    const auto macOS = executable.parent_path();
    const auto contents = macOS.parent_path();
    const bool bundle = macOS.filename() == "MacOS" && contents.filename() == "Contents" &&
                        contents.parent_path().extension() == ".app";
    const bool acceptance = !options.acceptance.empty();
    options.crystalBundle = bundle;
    if (options.alternateBuild && options.acceptance!="ascension-needler" &&
        options.acceptance!="ascension-scatter" && options.acceptance!="ascension-rail")
        throw std::invalid_argument("--alternate-build requires an Ascension loadout route");
    if (options.ascensionRequested && acceptance && !isAscensionRoute(options.acceptance) &&
        options.acceptance!="performance" && options.acceptance!="restarts" && options.acceptance!="stress")
        throw std::invalid_argument("Use an ascension-* route, performance, restarts or stress with --ascension");
    if (options.offscreenBenchmark) {
        if (options.acceptance!="performance" && options.acceptance!="restarts" && options.acceptance!="stress")
            throw std::invalid_argument("--offscreen-benchmark requires performance, restarts or stress");
        // Use the actual shipped map, including when addressed through a symlink.
        std::error_code error;
        const auto crystal = (bundle ? contents / "Resources" : fs::path{}) / CrystalMap;
        if (mapProvided && !fs::equivalent(options.mapFile, crystal, error))
            throw std::invalid_argument("--offscreen-benchmark requires the Crystal arena");
    }
    if (!mapProvided && (bundle || options.acceptance=="rc-flow" ||
                         options.offscreenBenchmark || options.ascensionRequested || isAscensionRoute(options.acceptance)))
        options.mapFile = CrystalMap;
    fs::path dataRoot = "artifacts";
    if (bundle) {
        if (mapProvided) options.mapFile = fs::absolute(options.mapFile).string();
        if (outputProvided) options.outputDirectory = fs::absolute(options.outputDirectory).string();
        if (!home.is_absolute() && !(acceptance && outputProvided))
            throw std::runtime_error("Silic2 needs an absolute HOME for Application Support");
        dataRoot = home / "Library" / "Application Support" / "Silic2";
        options.configDirectory = dataRoot;
    }
    if (!outputProvided) {
        auto directory = acceptance ? dataRoot / "acceptance" / options.acceptance : dataRoot / "runs";
        if (options.offscreenBenchmark)
            directory = dataRoot / "acceptance" / "offscreen" /
                        (options.ascensionRequested ? "ascension-" + options.acceptance : options.acceptance);
        options.outputDirectory = directory.string();
    }
    if (acceptance) options.configDirectory = options.outputDirectory;
    return bundle ? contents / "Resources" : fs::path{};
}
} // namespace silic2
