#include "audio/audio_system.h"
#include "enemy/enemy.h"
#include "game/ascension.h"
#include "game/riftspine.h"
#include "mix_capture.h"
#include <glm/geometric.hpp>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>
#include <optional>
#include <vector>

namespace silic2 {
namespace {
constexpr size_t BaseCount = static_cast<size_t>(AudioCue::UiSelect);
constexpr size_t AscensionBegin = static_cast<size_t>(AudioCue::SpawnerCore);
constexpr size_t CrystalBed = static_cast<size_t>(AudioCue::CrystalAmbience);
constexpr size_t EclipseLayer = static_cast<size_t>(AudioCue::EclipseLayer);
// Spawn requests and actors already use both halves of the uint32 range.
// Keep pass IDs in a separate namespace, identified by the clip family.
constexpr bool isRiftspine(size_t cue) {
    return cue>=size_t(AudioCue::RiftTell) && cue<=size_t(AudioCue::RiftDive);
}
struct CueSpec {
    const char* file;
    float volume;
    int priority;
    bool loop;
    const char* crystalFile = nullptr;
    unsigned spacingMs = 0;
};
constexpr std::array<CueSpec, static_cast<size_t>(AudioCue::Count)> Specs{{
    {"player_shot.wav", .50f, 2, false, "crystal_player_shot.wav"},
    {"hit.wav", .48f, 2, false, "crystal_hit.wav"},
    {"kill.wav", .40f, 2, false}, {"player_hurt.wav", .65f, 4, false},
    {"player_death.wav", .7f, 5, false}, {"rift_warning.wav", .80f, 4, false},
    {"sentry_charge.wav", .90f, 5, false, "crystal_sentry_charge.wav"},
    {"sentry_fire.wav", .85f, 5, false, "crystal_sentry_fire.wav"},
    {"slide.wav", .38f, 1, false, "crystal_slide.wav"}, {"transform.wav", .22f, 1, false},
    {"ambience.wav", .18f, 0, true}, {"ui_confirm.wav", .32f, 2, false},
    {"victory.wav", .45f, 3, false}, {"hound_brace.wav", .95f, 5, false, "crystal_hound_brace.wav"},
    {"ray_fold.wav", .90f, 5, false, "crystal_ray_fold.wav"}, {"censer_open.wav", 1.f, 5, false},
    {"censer_break.wav", .86f, 4, false},
    {"ui_select.wav", .36f, 2, false}, {"roll.wav", .54f, 2, false},
    // Repeated shots and hit confirms may replace each other, never the bed.
    // The entire ordinary pool remains available to priority 4/5 warnings.
    {"crystal_ambience.wav", .20f, 3, true}, {"chaser_near.wav", .61f, 4, false},
    {"hound_dash.wav", .74f, 4, false}, {"ray_sweep.wav", .72f, 4, false},
    {"censer_burst.wav", .90f, 4, false},
    // Only Ascension loads the entries below. No grouping of actual attacks,
    // including separate hatchlings starting a bite in the same callback.
    {"asc_spawner_core.wav", .91f, 5, false}, {"asc_spawner_open.wav", .65f, 3, false},
    {"asc_hatch.wav", .51f, 2, false}, {"asc_anchor_cast.wav", .7f, 4, false},
    {"asc_anchor_lock.wav", .72f, 5, false}, {"asc_anchor_pulse.wav", .73f, 4, false},
    {"asc_harrier_wing.wav", .94f, 5, false}, {"asc_harrier_dive.wav", .72f, 5, false},
    {"asc_hatchling_tell.wav", .64f, 5, false}, {"asc_hatchling_bite.wav", .47f, 4, false},
    {"asc_interrupt.wav", .76f, 4, false},
    {"asc_needler.wav", .41f, 2, false, nullptr, 17}, {"asc_needle_fan.wav", .6f, 3, false},
    {"asc_scatter.wav", .65f, 2, false}, {"asc_scatter_charge.wav", .46f, 3, false},
    {"asc_scatter_focus.wav", .70f, 3, false}, {"asc_rail_charge.wav", .47f, 3, false},
    {"asc_rail_pierce.wav", .72f, 3, false}, {"asc_rail_shift.wav", .65f, 3, false},
    {"asc_empty.wav", .46f, 2, false, nullptr, 250},
    {"asc_pickup.wav", .39f, 2, false, nullptr, 115},
    {"asc_slide_pickup.wav", .48f, 2, false, nullptr, 140},
    {"asc_reward.wav", .58f, 3, false, nullptr, 350},
    {"asc_bank.wav", .59f, 3, false}, {"asc_pick.wav", .61f, 3, false},
    {"asc_overheat.wav", .57f, 4, false}, {"asc_burn.wav", .47f, 3, false},
    {"asc_bounce.wav", .58f, 1, false, nullptr, 165},
    {"asc_split.wav", .59f, 1, false, nullptr, 180},
    {"asc_shock.wav", .79f, 2, false, nullptr, 175},
    {"asc_mark.wav", .62f, 1, false, nullptr, 255},
    {"asc_pull.wav", .75f, 2, false, nullptr, 230},
    {"asc_reload.wav", .48f, 2, false, nullptr, 160},
    {"asc_heal.wav", .50f, 2, false, nullptr, 240},
    {"asc_air_ready.wav", .43f, 2, false, nullptr, 230},
    {"asc_air_jump.wav", .56f, 2, false}, {"asc_cold.wav", .44f, 2, false},
    {"asc_last.wav", .39f, 2, false, nullptr, 170},
    {"asc_eclipse_in.wav", .48f, 3, false, nullptr, 900},
    {"asc_eclipse_out.wav", .44f, 3, false, nullptr, 900},
    {"asc_eclipse_layer.wav", 1.f, 3, true},
    {"asc_rift_tell.wav", .63f, 4, false}, {"asc_rift_breach.wav", .68f, 3, false},
    {"asc_rift_launch.wav", .73f, 4, false}, {"asc_rift_low.wav", .63f, 5, false},
    {"asc_rift_break.wav", .77f, 3, false}, {"asc_rift_dive.wav", .44f, 2, false}
}};
static_assert(Specs.back().file != nullptr, "Missing audio cue");
bool finite(glm::vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
using ClipBank = std::array<std::vector<float>, Specs.size()>;
enum class Bank { Base, Crystal, Ascension };
size_t loadBank(const std::string& directory, ClipBank& bank, Bank mode) {
    size_t total = 0;
    const auto first = mode==Bank::Ascension ? AscensionBegin : 0;
    const auto last = mode==Bank::Base ? BaseCount : mode==Bank::Crystal ? AscensionBegin : Specs.size();
    for (size_t i=first; i<last; ++i) {
        // The original seventeen files are sufficient for all legacy presets.
        const auto* file = mode==Bank::Crystal && i<BaseCount ? Specs[i].crystalFile : Specs[i].file;
        if (!file) continue;
        ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 1, AudioSystem::SampleRate);
        ma_uint64 frames = 0;
        void* data = nullptr;
        const auto path = directory + "/" + file;
        if (ma_decode_file(path.c_str(), &cfg, &frames, &data) != MA_SUCCESS || !data || frames == 0) {
            if (data) ma_free(data, nullptr);
            return 0;
        }
        const auto* samples = static_cast<float*>(data);
        bank[i].assign(samples, samples+frames);
        ma_free(data, nullptr);
        total += static_cast<size_t>(frames);
    }
    return total;
}
}
struct AudioSystem::Impl {
    struct Voice {
        bool active = false, spatial = false;
        size_t cue = 0, cursor = 0;
        uint32_t source = 0;
        uint64_t order = 0;
        glm::vec3 position{};
        float gain = 1;
        float previousLeft = -1, previousRight = -1;
        size_t duration = 0; // Output frames for time-scaled Ascension clips.
    };
    // When warnings need all 24 slots, retain only the loop's timing and
    // routing. renderedFrames advances during mute and freezes during pause.
    struct BedBookmark {
        uint64_t origin;
        uint32_t source;
        bool spatial;
        glm::vec3 position;
        float gain;
    };
    std::optional<BedBookmark> deferredBed;
    ClipBank clips, crystalClips;
    std::string directory;
    bool crystalMix = false, crystalLoaded = false;
    bool ascensionMix = false, ascensionLoaded = false;
    std::array<uint64_t, Specs.size()> nextAllowed{};
    bool eclipse = false;
    bool riftLowPlayed = false;
    float outerGain = 0;
    bool ready() const {
        return loaded && (!crystalMix || crystalLoaded) && (!ascensionMix || ascensionLoaded);
    }
    int admissionPriority(size_t cue) const {
        // Ascension can fill ordinary slots with a single cluster of effects.
        // Preserve the one-time transformation without raising its mix level.
        if (ascensionMix && cue==static_cast<size_t>(AudioCue::Transform)) return 3;
        return Specs[cue].priority;
    }
    const char* filename(size_t i) const {
        return crystalMix && Specs[i].crystalFile ? Specs[i].crystalFile : Specs[i].file;
    }
    std::array<Voice, VoiceCount> voices{};
    std::unique_ptr<MixCapture> capture;
    mutable std::mutex mutex;
    ma_device device{};
    bool deviceInitialized = false, loaded = false, offline = false;
    bool paused = false, mute = false;
    std::atomic<bool> lost{false};
    glm::vec3 listener{}, right{1,0,0};
    AudioDiagnostics stats{};
    uint64_t sequence = 0;
    void noteStart(const char* event, const Voice& v) {
        if (!capture) return;
        float pan = 2;
        if (ascensionMix && v.spatial) {
            const auto delta = v.position-listener;
            const float distance = glm::length(delta);
            pan = distance>.001f ? std::clamp(glm::dot(delta/distance,right),-1.f,1.f) : 0.f;
        }
        capture->note(event,filename(v.cue),v.source,v.spatial,pan);
    }
    void clearVoices() {
        voices = {};
        deferredBed.reset();
        nextAllowed = {};
        eclipse = false;
        riftLowPlayed = false;
        outerGain = 0;
    }
    void stop(Voice& v) {
        v.active = false;
        if (capture) capture->note("stop",filename(v.cue),v.source,v.spatial);
    }
    void cancelPlayerCues(bool charge, bool heat) {
        for (auto& v : voices) {
            if (!v.active) continue;
            const auto cue = static_cast<AudioCue>(v.cue);
            if ((charge && (cue==AudioCue::RailCharge || cue==AudioCue::ScatterCharge)) ||
                (heat && cue==AudioCue::Overheat)) stop(v);
        }
    }
    void restoreBed() {
        const auto& bed = *deferredBed;
        for (size_t i=CriticalVoiceCount; i<VoiceCount; ++i) {
            if (voices[i].active) continue;
            const auto phase = (stats.renderedFrames-bed.origin) % crystalClips[CrystalBed].size();
            // Start with zero previous gain for the existing 2 ms ramp.
            voices[i] = {true,bed.spatial,CrystalBed,static_cast<size_t>(phase),bed.source,
                         ++sequence,bed.position,bed.gain,0,0};
            if (capture) capture->note("restore",filename(CrystalBed),bed.source,bed.spatial);
            deferredBed.reset();
            break;
        }
    }
    static void callback(ma_device* d, void* output, const void*, ma_uint32 frames) {
        static_cast<Impl*>(d->pUserData)->mix(static_cast<float*>(output), frames);
    }
    static void notification(const ma_device_notification* n) {
        auto* self = static_cast<Impl*>(n->pDevice->pUserData);
        if (n->type == ma_device_notification_type_stopped || n->type == ma_device_notification_type_interruption_began)
            self->lost.store(true);
        if (n->type == ma_device_notification_type_started || n->type == ma_device_notification_type_interruption_ended)
            self->lost.store(false);
    }
    void mix(float* output, size_t frames) {
        std::fill(output, output + frames * 2, 0.0f);
        std::lock_guard<std::mutex> guard(mutex);
        if (!ready() || paused) {
            if (capture) capture->append(output, frames);
            return;
        }
        if (deferredBed) restoreBed(); // Source cancelled between callbacks.
        bool warning = false;
        unsigned rifts = 0;
        constexpr size_t rift = static_cast<size_t>(AudioCue::RiftWarning);
        for (const auto& v : voices) if (v.active) {
            if (Specs[v.cue].priority >= 4) warning = true;
            if (crystalMix && v.cue == rift) ++rifts;
        }
        // Several rifts can open in the same sample. Balance them as a group
        // so they do not drown out a single imminent attack.
        const float riftScale = rifts ? 1.2f/std::sqrt(float(rifts)) : 1.f;
        for (auto& v : voices) {
            if (!v.active) continue;
            const auto& spec = Specs[v.cue];
            const auto& clip = crystalMix && !crystalClips[v.cue].empty() ? crystalClips[v.cue] : clips[v.cue];
            float pan = 0, attenuation = 1;
            if (v.spatial) {
                const auto delta = v.position - listener;
                const float distance = glm::length(delta);
                if (distance > .001f) pan = std::clamp(glm::dot(delta / distance, right), -1.0f, 1.0f);
                // The arch spans about 40 m across the court. Give it a
                // longer reach without changing the bearing of its head.
                const float rolloff = isRiftspine(v.cue) ? .04f : .12f;
                attenuation = 1.0f / (1.0f + rolloff * std::max(0.0f, distance - 2.0f));
            }
            const float duck = ascensionMix && spec.priority==3 && v.cue!=CrystalBed ? .66f : .40f;
            const float volume = v.gain * spec.volume * attenuation * (v.cue==rift ? riftScale : 1.f) *
                ((warning && spec.priority < 4) ? duck : 1.0f);
            const float left = std::sqrt((1-pan)*.5f)*volume;
            const float rightGain = std::sqrt((1+pan)*.5f)*volume;
            if (!crystalMix) {
                // Preserve the original callback's samples and slot lifetimes.
                for (size_t frame = 0; frame < frames; ++frame) {
                    if (v.cursor == clip.size()) {
                        if (spec.loop) v.cursor = 0;
                        else { v.active = false; break; }
                    }
                    const float sample = clip[v.cursor++];
                    if (!mute) { output[frame*2] += sample*left; output[frame*2+1] += sample*rightGain; }
                }
                continue;
            }
            // A 2 ms ramp softens sudden pan/duck changes without delaying
            // attack onset. New voices always start at the intended position.
            const size_t ramp = v.previousLeft >= 0 && (v.previousLeft != left || v.previousRight != rightGain)
                ? std::min<size_t>(frames, SampleRate/500) : 0;
            const size_t length = v.duration ? v.duration : clip.size();
            const double rate = v.duration ? double(clip.size()) / length : 1.;
            const bool layer = ascensionMix && v.cue==CrystalBed && (eclipse || outerGain>0);
            for (size_t frame = 0; frame < frames; ++frame) {
                float sample;
                if (v.duration) {
                    // Rail windup scales with the current build. Stop on the
                    // actual discharge/cancel cue even if the rate changes.
                    const double pos = v.cursor*rate;
                    const auto i = static_cast<size_t>(pos);
                    const float a = clip[i], b = clip[std::min(i+1,clip.size()-1)];
                    sample = a + float(pos-i)*(b-a);
                } else sample = clip[v.cursor];
                if (layer) {
                    // The Eclipse sustain shares the Crystal bed's voice and
                    // timeline. Fade between rings, never restart at crossings.
                    constexpr float slope = 1.f/(.65f*SampleRate);
                    outerGain = std::clamp(outerGain+(eclipse ? slope : -slope),0.f,1.f);
                    const auto& outer = crystalClips[EclipseLayer];
                    sample += .70f*outerGain*outer[v.cursor%outer.size()];
                }
                ++v.cursor;
                if (!mute) {
                    const float old = frame < ramp ? float(ramp-1-frame)/ramp : 0;
                    output[frame*2] += sample*(left + old*(v.previousLeft-left));
                    output[frame*2+1] += sample*(rightGain + old*(v.previousRight-rightGain));
                }
                if (v.cursor == length) {
                    if (spec.loop) v.cursor = 0;
                    else { v.active = false; break; }
                }
            }
            v.previousLeft = left;
            v.previousRight = rightGain;
        }
        // Keep quiet signals linear. Link both channels above the soft knee to
        // preserve the stereo image even when one side is heavily overloaded.
        constexpr float knee = .24f, ceiling = .96f;
        if (!crystalMix) {
            for (size_t i=0; i<frames*2; ++i) output[i] = output[i] / (1.0f + std::abs(output[i]));
        } else for (size_t i=0; i<frames*2; i+=2) {
            const float peak = std::max(std::abs(output[i]), std::abs(output[i+1]));
            if (peak>knee) {
                const float excess = peak-knee;
                const float scale = (knee + excess/(1.f+excess/(ceiling-knee)))/peak;
                output[i] *= scale;
                output[i+1] *= scale;
            }
        }
        if (capture) capture->append(output, frames);
        stats.renderedFrames += frames;
        if (deferredBed) restoreBed(); // A one-shot finished in this block.
    }
};
AudioSystem::AudioSystem() : impl(std::make_unique<Impl>()) {}
AudioSystem::~AudioSystem() { shutdown(); }
bool AudioSystem::initialize(const std::string& directory, bool openDevice) {
    shutdown();
    auto& p = *impl;
    p.directory = directory;
    p.stats.loadedFrames = loadBank(directory,p.clips,Bank::Base);
    if (!p.stats.loadedFrames) { shutdown(); return false; }
    p.loaded = true;
    p.offline = !openDevice;
    p.lost.store(false);
    if (!openDevice) return true;
    auto cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 2;
    cfg.sampleRate = SampleRate;
    cfg.dataCallback = Impl::callback;
    cfg.notificationCallback = Impl::notification;
    cfg.pUserData = &p;
    if (ma_device_init(nullptr, &cfg, &p.device) != MA_SUCCESS) { shutdown(); return false; }
    p.deviceInitialized = true;
    // A null backend discards audio and must never masquerade as audible success.
    if (p.device.pContext->backend == ma_backend_null) { shutdown(); return false; }
    if (ma_device_start(&p.device) != MA_SUCCESS) { shutdown(); return false; }
    return true;
}
void AudioSystem::setCrystalMix(bool enabled) {
    auto& p = *impl;
    if (enabled == p.crystalMix) return;
    // Preload once before the first Crystal READY. No device lock during I/O,
    // and no Crystal asset requirement for the original arena or older maps.
    ClipBank extra;
    const size_t frames = enabled && p.loaded && !p.crystalLoaded ? loadBank(p.directory,extra,Bank::Crystal) : 0;
    std::lock_guard<std::mutex> guard(p.mutex);
    if (frames) {
        p.crystalClips = std::move(extra);
        p.crystalLoaded = true;
        p.stats.loadedFrames += frames;
    }
    p.clearVoices();
    p.crystalMix = enabled;
    p.ascensionMix = false;
    if (p.capture) p.capture->note(enabled ? "crystal_mix" : "base_mix");
}
void AudioSystem::setAscensionMix(bool enabled) {
    auto& p = *impl;
    enabled = enabled && p.crystalMix;
    if (enabled==p.ascensionMix) return;
    ClipBank extra;
    const size_t frames = enabled && p.crystalLoaded && !p.ascensionLoaded
        ? loadBank(p.directory,extra,Bank::Ascension) : 0;
    std::lock_guard<std::mutex> guard(p.mutex);
    if (frames) {
        for (size_t i=AscensionBegin; i<Specs.size(); ++i) p.crystalClips[i]=std::move(extra[i]);
        p.ascensionLoaded = true;
        p.stats.loadedFrames += frames;
    }
    p.clearVoices();
    p.ascensionMix = enabled;
    if (p.capture) p.capture->note(enabled ? "ascension_mix" : "crystal_mix");
}
void AudioSystem::playAscensionAction(const EnemyAction& action, uint32_t source) {
    if (!impl->ascensionMix || !isAscensionEnemy(action.type) || !source) return;
    using Kind = EnemyAction::Kind;
    const auto atActor = [&](AudioCue cue) { play(cue,action.position,source); };
    if (action.kind==Kind::Hatch) {
        atActor(AudioCue::Hatch); // Each actual birth has the new actor's ID.
        return;
    }
    if (action.kind==Kind::Interrupt) {
        stopSource(source);
        atActor(AudioCue::Interrupt);
        return;
    }
    if (action.kind!=Kind::Windup && action.kind!=Kind::Release) return;
    const bool windup = action.kind==Kind::Windup;
    if (!windup) stopSource(source);
    switch (action.type) {
        case EnemyType::Spawner: atActor(windup ? AudioCue::SpawnerCore : AudioCue::SpawnerOpen); break;
        case EnemyType::Anchor:
            // A short tick at the actor identifies its direction. The longer
            // countdown and the pulse stay at the published ground target.
            if (windup) atActor(AudioCue::AnchorCast);
            play(windup ? AudioCue::AnchorLock : AudioCue::AnchorPulse,action.target,source);
            break;
        case EnemyType::Harrier: atActor(windup ? AudioCue::HarrierWing : AudioCue::HarrierDive); break;
        case EnemyType::Hatchling: atActor(windup ? AudioCue::HatchlingTell : AudioCue::HatchlingBite); break;
        default: break;
    }
}
void AudioSystem::consumeRiftspine(const RiftspineView& current, const RiftspineView& previous) {
    auto& p = *impl;
    const bool start = current.active && (!previous.active || previous.passId!=current.passId);
    const float before = start ? 0.f : previous.age;
    glm::vec3 lowPosition{};
    bool low = false;
    {
        std::lock_guard<std::mutex> guard(p.mutex);
        if (!p.ascensionMix || !p.ready() || p.paused) return;
        if (start || !current.active) p.riftLowPlayed = false;

        // Share the HUD's estimate even before launch, when a runner can
        // reach the seam in less than one warning interval.
        const auto eta = current.incomingAt(p.listener);
        low = !p.riftLowPlayed && eta && *eta>0.f && *eta<=.58f;
        if (low) p.riftLowPlayed = true;
        if (eta) lowPosition = current.front + current.side*glm::dot(p.listener-current.origin,current.side);
        for (auto& voice : p.voices) {
            if (!voice.active || !isRiftspine(voice.cue)) continue;
            const auto cue = static_cast<AudioCue>(voice.cue);
            // A destroyed core cancels LOW. Crossing the edge simply lets
            // the short tail decay at its last valid source position.
            if (start || !current.active || (cue==AudioCue::RiftLow && current.broken) ||
                (cue==AudioCue::RiftTell && current.age>=current.emergeAt) ||
                (cue==AudioCue::RiftBreach && current.age>=current.diveAt)) p.stop(voice);
            else if (cue==AudioCue::RiftBreach) voice.position = current.spine.front();
            else if (cue==AudioCue::RiftLow && eta) voice.position = lowPosition;
        }
    }
    if (!current.active) return;
    const auto crossed = [&](float time) { return before<time && current.age>=time; };
    const auto at = [&](AudioCue cue, glm::vec3 pos) { play(cue,pos,current.passId); };
    if (start && current.age<current.emergeAt)
        at(AudioCue::RiftTell,current.emerge-glm::vec3(0,2,0));
    if (crossed(current.emergeAt) && current.age<current.diveAt)
        at(AudioCue::RiftBreach,current.spine.front());
    // Breaking the core cancels the front, never the visible skeleton.
    if (current.broken && (start || !previous.broken)) at(AudioCue::RiftBreak,current.core);
    if (!current.broken && crossed(current.launchAt)) at(AudioCue::RiftLaunch,current.origin);
    if (crossed(current.diveAt)) at(AudioCue::RiftDive,current.dive);
    if (low) at(AudioCue::RiftLow,lowPosition);
}

void AudioSystem::consumeAscension(const AscensionView& view, uint64_t afterId) {
    auto& p = *impl;
    if (!p.ascensionMix || view.loadout>=Loadout::Count) return;
    using Kind = AscensionCueKind;
    const auto local = [&](AudioCue cue, float seconds=0.f) { playTimed(cue,{},0,false,1,seconds); };
    const auto cancelCharge = [&] {
        std::lock_guard<std::mutex> guard(p.mutex);
        p.cancelPlayerCues(true,false);
    };
    for (const auto& c : view.cues) {
        if (c.id<=afterId) continue;
        switch (c.kind) {
            case Kind::Primary: {
                constexpr AudioCue primary[] = {AudioCue::Needler,AudioCue::Scatter,AudioCue::RailPierce};
                if (view.loadout==Loadout::RailLance) cancelCharge();
                const auto cue = primary[static_cast<size_t>(view.loadout)];
                // Heavy Chamber lowers the body resonance as the cycle slows.
                const int heavy = view.level(Augment::HeavyChamber);
                const auto size = p.crystalClips[static_cast<size_t>(cue)].size();
                local(cue,heavy ? size*(1.f+.13f*heavy)/SampleRate : 0.f);
                break;
            }
            case Kind::Windup:
                cancelCharge();
                local(view.loadout==Loadout::RailLance ? AudioCue::RailCharge : AudioCue::ScatterCharge,c.value);
                break;
            case Kind::Special:
                if (view.loadout==Loadout::ScatterCannon) cancelCharge();
                // Rail dash and a held Rail primary can coexist.
                local(view.loadout==Loadout::Needler ? AudioCue::NeedleFan :
                      view.loadout==Loadout::ScatterCannon ? AudioCue::ScatterFocus : AudioCue::RailShift);
                break;
            case Kind::Empty: local(AudioCue::Empty); break;
            case Kind::Pickup: local(AudioCue::Pickup); break;
            case Kind::SlidePickup: local(AudioCue::SlidePickup); break;
            case Kind::Reward: local(AudioCue::Reward); break;
            case Kind::Bank: local(AudioCue::Bank); break;
            case Kind::Pick: local(AudioCue::Pick); break;
            case Kind::Warning: local(AudioCue::Overheat,c.value); break;
            case Kind::Burn: local(AudioCue::Burn); break;
            case Kind::Bounce: play(AudioCue::Bounce,c.position); break;
            case Kind::Split: play(AudioCue::Split,c.position); break;
            case Kind::Shock: play(AudioCue::Shock,c.position); break;
            case Kind::Mark: play(AudioCue::Mark,c.position); break;
            case Kind::Pull: play(AudioCue::Pull,c.position); break;
            case Kind::Reload: local(AudioCue::Reload); break;
            case Kind::Heal: local(AudioCue::Heal); break;
            case Kind::AirReady: local(AudioCue::AirReady); break;
            case Kind::AirJump: local(AudioCue::AirJump); break;
            case Kind::Cold: local(AudioCue::Cold); break;
            case Kind::Last: local(AudioCue::Last); break;
            case Kind::EclipseIn: local(AudioCue::EclipseIn); break;
            case Kind::EclipseOut: local(AudioCue::EclipseOut); break;
            // The app already confirms actual hits/kills. Shards only sound
            // upon collection. Drafting is paused until a bank or a pick.
            case Kind::Impact: case Kind::Drop: case Kind::Fading:
            case Kind::Open: case Kind::Reroll: break;
        }
    }
    std::lock_guard<std::mutex> guard(p.mutex);
    if (p.capture && p.eclipse!=view.eclipse)
        p.capture->note(view.eclipse ? "layer_in" : "layer_out",p.filename(EclipseLayer));
    p.eclipse = view.eclipse;
    p.cancelPlayerCues(!view.specialWindup && view.windup<=0, !view.overheated);
}
void AudioSystem::shutdown() {
    auto& p = *impl;
    // Stop/join callback before destroying the PCM it reads. Do not hold its lock.
    if (p.deviceInitialized) { ma_device_uninit(&p.device); p.deviceInitialized = false; }
    std::lock_guard<std::mutex> guard(p.mutex);
    p.clearVoices();
    p.capture.reset();
    for (auto& clip : p.clips) std::vector<float>().swap(clip);
    for (auto& clip : p.crystalClips) std::vector<float>().swap(clip);
    p.crystalMix = p.crystalLoaded = false;
    p.ascensionMix = p.ascensionLoaded = false;
    p.loaded = p.offline = p.paused = false;
    p.stats = {}; p.sequence = 0;
}
bool AudioSystem::play(AudioCue cue, glm::vec3 position, uint32_t source, bool spatial, float gain) {
    return playTimed(cue,position,source,spatial,gain,0);
}
bool AudioSystem::playTimed(AudioCue cue, glm::vec3 position, uint32_t source, bool spatial, float gain,
                            float duration) {
    auto& p = *impl;
    const size_t index = static_cast<size_t>(cue);
    if (index >= Specs.size() || index==EclipseLayer || !finite(position) ||
        !std::isfinite(gain) || !std::isfinite(duration)) return false;
    std::lock_guard<std::mutex> guard(p.mutex);
    if (!p.ready() || (!p.crystalMix && index>=BaseCount) || p.paused || p.mute || p.lost.load()) return false;
    if (!p.ascensionMix && index>=AscensionBegin) return false;
    const auto& spec = Specs[index];
    // Merge simultaneous pellets, shard clusters and repeated derived impacts
    // on the unpaused sample clock. Never gate separate enemy telegraphs.
    if (p.ascensionMix) {
        const unsigned gap = cue==AudioCue::Hit ? 64 : cue==AudioCue::Kill ? 130 : spec.spacingMs;
        if (gap) {
            if (p.stats.renderedFrames < p.nextAllowed[index]) return false;
            p.nextAllowed[index] = p.stats.renderedFrames+SampleRate*gap/1000;
        }
    }
    gain = std::clamp(gain,0.0f,2.0f);
    if (index==CrystalBed && p.deferredBed) {
        p.deferredBed->position = position;
        p.deferredBed->gain = gain;
        p.deferredBed->spatial = spatial;
        if (p.capture) p.capture->note("update",p.filename(index),source,spatial);
        return true;
    }
    // A source identifies a cancellable cue, not an entity's entire sound history.
    // Retriggering the same source/cue replaces it rather than stacking it.
    for (auto& v : p.voices) if (v.active && v.cue == index &&
        ((source && v.source == source) || spec.loop)) {
        v.position = position; v.gain = gain;
        if (p.crystalMix) v.spatial = spatial;
        if (!spec.loop) { v.cursor = 0; v.previousLeft = v.previousRight = -1; }
        if (p.capture) {
            if (spec.loop) p.capture->note("update",p.filename(index),source,spatial);
            else p.noteStart("retrigger",v);
        }
        return true;
    }
    // Keep the first shot clear and control accumulated energy during held fire.
    if (p.crystalMix && (cue==AudioCue::PlayerShot || cue==AudioCue::Hit || cue==AudioCue::Kill ||
                         cue==AudioCue::Needler || cue==AudioCue::HatchlingTell || cue==AudioCue::HatchlingBite)) {
        unsigned overlap = 1;
        for (const auto& v : p.voices) if (v.active && v.cue==index) ++overlap;
        gain /= std::sqrt(float(overlap));
    }
    Impl::Voice* slot = nullptr;
    const bool critical = spec.priority >= 4;
    const size_t begin = critical ? 0 : CriticalVoiceCount;
    for (size_t i=begin; i<VoiceCount; ++i) if (!p.voices[i].active) { slot=&p.voices[i]; break; }
    if (!slot) {
        // Critical overflow may steal ordinary voices; decoration never steals warnings.
        const int incoming = p.admissionPriority(index);
        for (size_t i=begin; i<VoiceCount; ++i) {
            auto& v = p.voices[i];
            const int priority = p.admissionPriority(v.cue);
            if (priority > incoming) continue;
            if (!slot || priority < p.admissionPriority(slot->cue) ||
                (priority == p.admissionPriority(slot->cue) && v.order < slot->order)) slot=&v;
        }
        if (slot) {
            ++p.stats.stolen;
            if (slot->cue==CrystalBed) {
                p.deferredBed = Impl::BedBookmark{p.stats.renderedFrames-slot->cursor,
                    slot->source,slot->spatial,slot->position,slot->gain};
            }
            if (p.capture) p.capture->note("steal",p.filename(slot->cue),slot->source,slot->spatial);
        }
    }
    if (!slot) {
        ++p.stats.dropped;
        if (p.capture) p.capture->note("drop",p.filename(index),source,spatial);
        return false;
    }
    *slot = {true, spatial, index, 0, source, ++p.sequence, position, gain};
    if (duration>0) slot->duration = static_cast<size_t>(std::round(std::clamp(duration,.01f,3.f)*SampleRate));
    if (p.capture) p.noteStart("play",*slot);
    ++p.stats.played;
    return true;
}
void AudioSystem::setSourcePosition(uint32_t source, glm::vec3 position) {
    if (!source || !finite(position)) return;
    std::lock_guard<std::mutex> guard(impl->mutex);
    if (impl->paused || !impl->crystalMix) return;
    if (impl->deferredBed && impl->deferredBed->spatial && impl->deferredBed->source==source)
        impl->deferredBed->position=position;
    for (auto& v : impl->voices) if (v.active && v.spatial && v.source == source && !isRiftspine(v.cue)) {
        const auto cue = static_cast<AudioCue>(v.cue);
        if (cue!=AudioCue::AnchorLock && cue!=AudioCue::AnchorPulse && cue!=AudioCue::Hatch)
            v.position=position;
    }
}
void AudioSystem::stopSource(uint32_t source) {
    if (!source) return;
    std::lock_guard<std::mutex> guard(impl->mutex);
    if (impl->deferredBed && impl->deferredBed->source==source) {
        if (impl->capture) impl->capture->note("stop",impl->filename(CrystalBed),source,impl->deferredBed->spatial);
        impl->deferredBed.reset();
    }
    for (auto& v : impl->voices)
        if (v.active && v.source == source && !isRiftspine(v.cue)) impl->stop(v);
}
void AudioSystem::stopAll() {
    std::lock_guard<std::mutex> guard(impl->mutex);
    impl->clearVoices();
    if (impl->capture) impl->capture->note("stop_all");
}
void AudioSystem::reset() {
    std::lock_guard<std::mutex> guard(impl->mutex);
    impl->clearVoices(); impl->paused=false; impl->sequence=0;
    if (impl->capture) impl->capture->note("reset");
    const auto loaded=impl->stats.loadedFrames; impl->stats={}; impl->stats.loadedFrames=loaded;
}
void AudioSystem::setPaused(bool value) {
    std::lock_guard<std::mutex> guard(impl->mutex);
    if (value && impl->ascensionMix) impl->cancelPlayerCues(true,false);
    if (impl->capture && impl->paused!=value) impl->capture->note(value ? "pause" : "resume");
    impl->paused=value;
}
void AudioSystem::setMuted(bool value) {
    std::lock_guard<std::mutex> guard(impl->mutex);
    if (impl->capture && impl->mute!=value) impl->capture->note(value ? "mute" : "unmute");
    impl->mute=value;
}
void AudioSystem::setListener(glm::vec3 position, glm::vec3 forward, glm::vec3 up) {
    if (!finite(position) || !finite(forward) || !finite(up)) return;
    auto r = glm::cross(forward,up);
    std::lock_guard<std::mutex> guard(impl->mutex);
    impl->listener=position;
    if (glm::length(r) > .0001f) impl->right=glm::normalize(r);
}
bool AudioSystem::available() const { return impl->deviceInitialized && impl->ready() && !impl->lost.load(); }
bool AudioSystem::muted() const { std::lock_guard<std::mutex> guard(impl->mutex); return impl->mute; }
const char* AudioSystem::statusText() const {
    if (muted()) return "AUDIO MUTED";
    if (impl->offline && impl->ready()) return "AUDIO OFFLINE TEST";
    return available() ? "" : "AUDIO UNAVAILABLE";
}
AudioDiagnostics AudioSystem::diagnostics() const {
    std::lock_guard<std::mutex> guard(impl->mutex);
    auto stats=impl->stats;
    for (const auto& v : impl->voices) if (v.active) {
        ++stats.activeVoices; if (Specs[v.cue].priority >= 4) ++stats.criticalVoices;
    }
    return stats;
}
bool AudioSystem::beginCapture(unsigned seconds) {
    if (!impl->ready() || impl->capture || !seconds || seconds>240) return false;
    try {
        auto capture = std::make_unique<MixCapture>(seconds);
        std::lock_guard<std::mutex> guard(impl->mutex);
        impl->capture = std::move(capture);
        return true;
    } catch (const std::bad_alloc&) { return false; }
}
bool AudioSystem::endCapture(const std::string& wavPath) {
    std::unique_ptr<MixCapture> capture;
    {
        std::lock_guard<std::mutex> guard(impl->mutex);
        capture = std::move(impl->capture);
    }
    return capture && capture->save(wavPath, impl->offline);
}
bool AudioSystem::renderOffline(float* output, size_t frames) {
    if (!output || !impl->offline || impl->deviceInitialized) return false;
    impl->mix(output,frames); return true;
}
} // namespace silic2
