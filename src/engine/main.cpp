#include "engine/app.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

namespace {
std::filesystem::path executablePath() {
#ifdef __APPLE__
    uint32_t length = 0;
    _NSGetExecutablePath(nullptr, &length);
    std::string path(length, '\0');
    if (_NSGetExecutablePath(path.data(), &length) != 0)
        throw std::runtime_error("Cannot determine executable path");
    return std::filesystem::canonical(path.c_str());
#else
    return {};
#endif
}
uint64_t unsignedValue(const std::string& s) {
    if(s.empty() || !std::all_of(s.begin(),s.end(),[](unsigned char c){return std::isdigit(c);}))
        throw std::invalid_argument("Expected unsigned integer: "+s);
    return std::stoull(s);
}
}
int main(int argc,char** argv) {
    try {
        silic2::AppOptions options;
        bool mapProvided=false,seedProvided=false,outputProvided=false;
        for(int i=1;i<argc;++i) {
            std::string arg=argv[i];
            auto value=[&](){if(++i>=argc) throw std::invalid_argument("Missing value for "+arg); return std::string(argv[i]);};
            if(arg=="--help") {
                std::cout << "Silic2 [map.json] [--ascension] [--seed N] [--vsync on|off] [--width N] [--height N]\n"
                    "  --acceptance ascension-flow|ascension-needler|ascension-scatter|ascension-rail|ascension-horde\n"
                    "  --acceptance ascension-wake|ascension-break|ascension-jump\n"
                    "  --alternate-build changes only the card priorities in the three Ascension loadout routes.\n"
                    "  --ascension enables Crystal progression for performance, stress or restarts.\n"
                    "  --offscreen-benchmark uses a hidden Crystal window for performance, stress or restarts.\n"
                    "  --acceptance rc-flow|restarts|performance|stress|screenshots|flow|exploration|spatial-combat|camera-lean|rifle-ads|crystal-center|crystal-outer|crystal-ads|crystal-horde --output DIRECTORY [--restart-cycles 50..1000] [--capture-audio 1..240]\n"
                    "Acceptance modes use explicit synthetic input; ordinary gameplay is unchanged.\n";
                return 0;
            } else if(arg=="--seed") {
                if(seedProvided) throw std::invalid_argument("Duplicate --seed");
                options.seed=unsignedValue(value()); seedProvided=true;
            } else if(arg=="--vsync") {
                auto v=value(); if(v!="on"&&v!="off") throw std::invalid_argument("--vsync expects on|off"); options.vsync=v=="on";
            } else if(arg=="--alternate-build") {
                options.alternateBuild=true;
            } else if(arg=="--ascension") {
                options.ascensionRequested=true;
            } else if(arg=="--offscreen-benchmark") {
                options.offscreenBenchmark=true;
            } else if(arg=="--acceptance") {
                options.acceptance=value();
                if(options.acceptance!="restarts"&&options.acceptance!="performance"&&options.acceptance!="stress"&&options.acceptance!="screenshots"&&options.acceptance!="flow"&&options.acceptance!="exploration"&&options.acceptance!="spatial-combat"&&options.acceptance!="camera-lean"&&options.acceptance!="rifle-ads"
                   &&options.acceptance!="crystal-center"&&options.acceptance!="crystal-outer"&&options.acceptance!="crystal-ads"&&options.acceptance!="crystal-horde"
                   &&options.acceptance!="rc-flow"&&!silic2::isAscensionRoute(options.acceptance))
                    throw std::invalid_argument("Unknown acceptance mode");
            } else if(arg=="--capture-audio") {
                auto n=unsignedValue(value());
                if(n<1 || n>240) throw std::invalid_argument("Audio capture must be 1..240 seconds");
                options.captureAudioSeconds=static_cast<unsigned>(n);
            } else if(arg=="--restart-cycles") {
                auto n=unsignedValue(value());if(n<50||n>1000)throw std::invalid_argument("restart cycles must be 50..1000");options.restartCycles=static_cast<int>(n);
            } else if(arg=="--output") {options.outputDirectory=value();outputProvided=true;}
            else if(arg=="--width"||arg=="--height") {
                auto n=unsignedValue(value()); if(n<320||n>8192) throw std::invalid_argument("Window size out of range");
                (arg=="--width"?options.width:options.height)=static_cast<int>(n);
            } else if(arg.rfind("--",0)==0) throw std::invalid_argument("Unknown option: "+arg);
            else {if(mapProvided) throw std::invalid_argument("Only one map path allowed");options.mapFile=arg;mapProvided=true;}
        }
        if (options.captureAudioSeconds && options.acceptance.empty())
            throw std::invalid_argument("--capture-audio requires --acceptance");
        if (options.outputDirectory.empty() || options.mapFile.empty())
            throw std::invalid_argument("Expected a non-empty path");
        const auto* home=std::getenv("HOME");
        const auto resources=silic2::resolveLaunchPaths(options,mapProvided,outputProvided,
                                                       executablePath(),home ? home : "");
        if (!resources.empty()) std::filesystem::current_path(resources);
        silic2::App app(options);
        if(!app.loadMap(options.mapFile)) return 1;
        app.run();
    } catch(const std::exception& e) { std::cerr << "Error: " << e.what() << '\n'; return 1; }
}
