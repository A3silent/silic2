// Render a reproducible acceptance sequence through the real mixer. No device.
#include "audio/audio_system.h"
#include "../../third_party/miniaudio/miniaudio.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace silic2;
namespace {
void check(bool value, const char* message) { if (!value) throw std::runtime_error(message); }

// Measure lateral contrast in the mix, with and without 30 ms fire and impacts.
// Matching background in the opposite channel gives an objective energy floor.
void contrast(AudioSystem& audio, const std::filesystem::path& dir) {
    std::ofstream report(dir/"contrast.csv");
    report << "bed,cue,distance,rapid_fire,right_over_left_db\n";
    std::vector<float> warmup(72000*2), block(480*2);
    const struct { AudioCue cue; const char* name; } threats[] = {
        {AudioCue::RiftWarning,"rift_warning"}, {AudioCue::SentryCharge,"sentry_charge"},
        {AudioCue::HoundBrace,"hound_brace"}, {AudioCue::RayFold,"ray_fold"},
        {AudioCue::CenserOpen,"censer_open"}
    };
    for (const auto& threat : threats) for (bool fire : {false,true}) {
            audio.reset();
            audio.play(AudioCue::CrystalAmbience,{},0,false,.5f);
            audio.play(AudioCue::Transform,{},0,false);
            audio.renderOffline(warmup.data(),72000);
            audio.play(threat.cue,{15,0,0},1);
            double left = 0, right = 0;
            for (int tick=0; tick<70; ++tick) {
                if (fire && tick%3==0) audio.play(AudioCue::PlayerShot,{},0,false);
                if (fire && tick%12==0) audio.play(AudioCue::Hit,{},0,false);
                audio.renderOffline(block.data(),480);
                for (size_t i=0; i<block.size(); i+=2) {
                    left += block[i]*block[i];
                    right += block[i+1]*block[i+1];
                }
            }
            const double db=10*std::log10(right/left);
            report << "crystal," << threat.name << ",15," << fire << ',' << db << '\n';
            check(std::isfinite(db) && db>6,"lost warning contrast");
    }
    check(bool(report),"cannot save contrast metrics");
}

void verifyWave(const std::filesystem::path& path, const std::vector<float>& original, size_t frames) {
    auto cfg = ma_decoder_config_init(ma_format_s16,2,AudioSystem::SampleRate);
    ma_uint64 read = 0;
    void* data = nullptr;
    check(ma_decode_file(path.string().c_str(),&cfg,&read,&data)==MA_SUCCESS && read==frames,
          "capture duration or format is wrong");
    const auto* pcm = static_cast<const int16_t*>(data);
    float error = 0;
    for (size_t i=0; i<frames*2; ++i) {
        check(std::isfinite(original[i]) && std::abs(original[i])<1,"invalid output");
        error = std::max(error,std::abs(original[i]*32767-pcm[i]));
    }
    ma_free(data,nullptr);
    check(error<=1.01f,"capture differs from mixer output");
}

void preview(AudioSystem& audio, const std::filesystem::path& dir) {
    audio.reset();
    check(audio.beginCapture(22),"capture start failed");
    std::vector<float> stereo(22*AudioSystem::SampleRate*2);
    auto local = [&](AudioCue cue) { check(audio.play(cue,{},0,false),"missing local cue"); };
    auto world = [&](AudioCue cue,float x,uint32_t id) { check(audio.play(cue,{x,0,0},id),"missing world cue"); };
    for (int tick=0; tick<2200; ++tick) { // 10 ms/tick
        switch (tick) {
            case 0: local(AudioCue::UiSelect); break;
            case 50: audio.play(AudioCue::CrystalAmbience,{},0,false,.5f); local(AudioCue::UiConfirm); break;
            case 150: local(AudioCue::Roll); break;
            case 200: world(AudioCue::RiftWarning,-8,1); break;
            case 220: local(AudioCue::Slide); break;
            case 340: world(AudioCue::SentryCharge,9,2); break;
            case 370: world(AudioCue::ChaserNear,-2,3); break;
            case 390: audio.setPaused(true); break;
            case 430: audio.setPaused(false); break;
            case 480: audio.stopSource(2); world(AudioCue::SentryFire,9,2); break;
            case 500: local(AudioCue::PlayerHurt); break;
            case 570: audio.stopAll(); local(AudioCue::PlayerDeath); break;
            case 725: audio.reset(); local(AudioCue::UiSelect); break;
            case 750: audio.play(AudioCue::CrystalAmbience,{},0,false,.5f); local(AudioCue::UiConfirm); break;
            case 850: local(AudioCue::Transform); break;
            case 900: world(AudioCue::HoundBrace,-8,4); break;
            case 970: audio.stopSource(4); world(AudioCue::HoundDash,-8,4); break;
            case 1000: world(AudioCue::RayFold,10,5); break;
            case 1085: audio.stopSource(5); world(AudioCue::RaySweep,5,5); break;
            case 1125: world(AudioCue::CenserOpen,-19,6); break;
            case 1245: audio.stopSource(6); world(AudioCue::CenserBurst,-19,6); break;
            case 1320: world(AudioCue::CenserOpen,16,7); break;
            case 1375: audio.stopSource(7); world(AudioCue::CenserBreak,16,7); break;
            case 1400: world(AudioCue::ChaserNear,-2,8); break;
            case 1450: world(AudioCue::SentryCharge,7,9); break;
            case 1510: world(AudioCue::RiftWarning,-9,10); break;
            case 1550: audio.stopSource(9); world(AudioCue::SentryFire,7,9); break;
            case 1580: local(AudioCue::Roll); break;
            case 1600: world(AudioCue::HoundBrace,-8,11); break;
            case 1650: audio.stopSource(11); local(AudioCue::Kill); break;
            case 1700: audio.stopAll(); local(AudioCue::Victory); break;
            case 1900: audio.reset(); audio.play(AudioCue::CrystalAmbience,{},0,false,.5f); break;
            case 2050: audio.setMuted(true); break;
            case 2080: audio.setMuted(false); break;
            case 2160: audio.reset(); break;
        }
        if (tick>=1000 && tick<1085) audio.setSourcePosition(5,{10-(tick-1000)*.06f,5,-2});
        if (tick>=1450 && tick<1650 && tick%3==0) {
            local(AudioCue::PlayerShot);
            if (tick%9==0) local(AudioCue::Hit);
        }
        check(audio.renderOffline(stereo.data()+tick*960,480),"offline render failed");
    }
    const auto path = dir/"mix.wav";
    check(audio.endCapture(path.string()),"preview write failed");
    verifyWave(path,stereo,stereo.size()/2);

    // An oversized final callback must not grow the recording, or truncate the mix.
    check(audio.beginCapture(1),"second capture failed");
    local(AudioCue::Victory);
    audio.renderOffline(stereo.data(),AudioSystem::SampleRate+23);
    check(audio.endCapture((dir/"capped.wav").string()),"bounded capture failed");
    verifyWave(dir/"capped.wav",stereo,AudioSystem::SampleRate);
    check(audio.diagnostics().renderedFrames>=AudioSystem::SampleRate+23,"capture stopped normal playback");
}
} // namespace

int main(int argc,char** argv) {
    try {
        const std::filesystem::path dir = argc>1 ? argv[1] : "artifacts/acceptance/rc/sound";
        std::filesystem::create_directories(dir);
        AudioSystem audio;
        check(audio.initialize("res/audio",false),"offline preload failed");
        audio.setCrystalMix(true);
        audio.setListener({0,0,0},{0,0,-1});
        contrast(audio,dir);
        preview(audio,dir);
        std::cout << "Offline preview, contrast and PCM16 capture comparison passed. Resident frames: "
                  << audio.diagnostics().loadedFrames << '\n';
    } catch(const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
