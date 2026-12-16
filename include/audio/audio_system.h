#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <glm/vec3.hpp>

namespace silic2 {
struct AscensionView;
struct RiftspineView;
struct EnemyAction;
enum class AudioCue : uint8_t {
    PlayerShot, Hit, Kill, PlayerHurt, PlayerDeath, RiftWarning, SentryCharge,
    SentryFire, Slide, Transform, Ambience, UiConfirm, Victory,
    HoundBrace, RayFold, CenserOpen, CenserBreak,
    UiSelect, Roll, CrystalAmbience, ChaserNear, HoundDash, RaySweep, CenserBurst,
    SpawnerCore, SpawnerOpen, Hatch, AnchorCast, AnchorLock, AnchorPulse,
    HarrierWing, HarrierDive, HatchlingTell, HatchlingBite, Interrupt,
    Needler, NeedleFan, Scatter, ScatterCharge, ScatterFocus, RailCharge,
    RailPierce, RailShift, Empty, Pickup, SlidePickup, Reward, Bank, Pick,
    Overheat, Burn, Bounce, Split, Shock, Mark, Pull, Reload, Heal, AirReady,
    AirJump, Cold, Last, EclipseIn, EclipseOut, EclipseLayer,
    RiftTell, RiftBreach, RiftLaunch, RiftLow, RiftBreak, RiftDive, Count
};
struct AudioDiagnostics {
    size_t activeVoices = 0, criticalVoices = 0, loadedFrames = 0;
    uint64_t played = 0, dropped = 0, stolen = 0, renderedFrames = 0;
};
// Control methods are called on the game thread. The backend owns its callback.
// No filesystem access, decoding or dynamic allocation occurs during play/mix.
class AudioSystem {
public:
    static constexpr size_t VoiceCount = 24, CriticalVoiceCount = 8;
    static constexpr unsigned SampleRate = 48000;
    AudioSystem();
    ~AudioSystem();
    AudioSystem(const AudioSystem&) = delete;
    AudioSystem& operator=(const AudioSystem&) = delete;
    bool initialize(const std::string& assetDirectory = "res/audio", bool openDevice = true);
    void shutdown();
    // Select after reset(), before READY. Default false keeps the original mix.
    void setCrystalMix(bool enabled);
    // Ascension is opt-in within Crystal. Preload after setCrystalMix at reset.
    void setAscensionMix(bool enabled);
    // Call even on empty action frames to cancel windups and track Eclipse.
    void consumeAscension(const AscensionView& view, uint64_t afterId);
    // Compare the pre-shot and post-step crossing, including the withdrawal frame.
    void consumeRiftspine(const RiftspineView& current, const RiftspineView& previous);
    void playAscensionAction(const EnemyAction& action, uint32_t source);
    bool play(AudioCue cue, glm::vec3 position = {}, uint32_t sourceId = 0,
              bool spatial = true, float gain = 1.0f);
    void setSourcePosition(uint32_t sourceId, glm::vec3 position); // Move without retriggering.
    void stopSource(uint32_t sourceId); // 0 denotes anonymous and is never matched.
    void stopAll();
    void reset(); // Clears voices/counters/pause; retains preloaded PCM and mute choice.
    void setPaused(bool paused);
    void setMuted(bool muted);
    void setListener(glm::vec3 position, glm::vec3 forward, glm::vec3 up = {0,1,0});
    bool available() const; // Real device only; offline tests do not pass audio acceptance.
    bool muted() const;
    const char* statusText() const;
    AudioDiagnostics diagnostics() const;
    // Optional acceptance probe. Preallocate 1..240 s before play. Captures the
    // post-limiter output, including paused silence and transitions across reset().
    // End after the run to write stereo PCM16 and a wavPath + ".jsonl" event log.
    bool beginCapture(unsigned seconds = 60);
    bool endCapture(const std::string& wavPath);
    // Deterministic integration test/export hook; rejected while a device is active.
    bool renderOffline(float* interleavedStereo, size_t frameCount);
private:
    bool playTimed(AudioCue cue, glm::vec3 position, uint32_t source, bool spatial,
                   float gain, float duration);
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace silic2
