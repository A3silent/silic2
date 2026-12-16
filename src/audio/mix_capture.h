#pragma once

#include "audio/audio_system.h"
#include "../../third_party/miniaudio/miniaudio.h"
#include <algorithm>
#include <fstream>
#include <vector>

namespace silic2 {
// Opt-in acceptance probe. Construct and save on the game thread, outside the
// mixer lock. Event frames refer to the same clock as the WAV, including pauses.
class MixCapture {
    struct Event {
        size_t frame;
        const char* kind;
        const char* file;
        uint32_t source;
        bool spatial;
        float initialPan; // [-1,1] if measured, 2 otherwise
    };
    std::vector<int16_t> pcm;
    std::vector<Event> events;
    size_t frames = 0, eventCount = 0, droppedEvents = 0;
    bool truncated = false;
public:
    explicit MixCapture(unsigned seconds)
        : pcm(seconds * AudioSystem::SampleRate * 2), events(seconds * 128) {}

    // Both appending PCM and marking a restored loop use preallocated storage.
    void append(const float* stereo, size_t count) {
        const auto take = std::min(count, pcm.size()/2 - frames);
        if (take != count) truncated = true;
        if (take) ma_pcm_f32_to_s16(pcm.data() + frames*2, stereo, take*2, ma_dither_mode_none);
        frames += take;
    }
    void note(const char* kind, const char* file = nullptr, uint32_t source = 0, bool spatial = false,
              float initialPan = 2.f) {
        if (frames == pcm.size()/2) return;
        if (eventCount == events.size()) { ++droppedEvents; return; }
        events[eventCount++] = {frames,kind,file,source,spatial,initialPan};
    }
    bool save(const std::string& path, bool offline) const {
        if (path.empty() || !frames) return false;
        const auto cfg = ma_encoder_config_init(ma_encoding_format_wav, ma_format_s16, 2, AudioSystem::SampleRate);
        ma_encoder encoder{};
        if (ma_encoder_init_file(path.c_str(), &cfg, &encoder) != MA_SUCCESS) return false;
        ma_uint64 written = 0;
        const auto result = ma_encoder_write_pcm_frames(&encoder, pcm.data(), frames, &written);
        ma_encoder_uninit(&encoder);
        if (result != MA_SUCCESS || written != frames) return false;

        std::ofstream log(path + ".jsonl");
        log << std::boolalpha << "{\"event\":\"capture\",\"offline\":" << offline
            << ",\"frames\":" << frames << ",\"sample_rate\":" << AudioSystem::SampleRate
            << ",\"truncated\":" << truncated << ",\"dropped_events\":" << droppedEvents << "}\n";
        for (size_t i = 0; i < eventCount; ++i) {
            const auto& e = events[i];
            log << "{\"frame\":" << e.frame << ",\"event\":\"" << e.kind << "\"";
            if (e.file) log << ",\"clip\":\"" << e.file << "\",\"spatial\":" << e.spatial;
            if (e.source) log << ",\"source\":" << e.source;
            if (e.initialPan<=1) log << ",\"initial_pan\":" << e.initialPan;
            log << "}\n";
        }
        log.close();
        return bool(log);
    }
};
} // namespace silic2
