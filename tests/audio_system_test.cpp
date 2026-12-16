#include "audio/audio_system.h"
#include "enemy/crystal_combat.h"
#include "enemy/enemy.h"
#include "game/ascension.h"
#include "game/riftspine.h"
#include "test_support.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <utility>
#include <vector>
using silic2::AudioSystem;
using silic2::AudioCue;
using silic2::test::require;
namespace {
double energy(const std::vector<float>& pcm, int channel) {
    double result=0;
    for (size_t i=channel;i<pcm.size();i+=2) result+=pcm[i]*pcm[i];
    return result;
}
void checkAscension(AudioSystem& audio) {
    using namespace silic2;
    using namespace silic2::crystalCombat;
    using Kind = EnemyAction::Kind;
    using Cue = AscensionCueKind;
    audio.reset();
    audio.setListener({0,0,0},{0,0,-1});
    require(!audio.play(AudioCue::SpawnerCore),"Endless cannot trigger Ascension clips");
    const auto before=audio.diagnostics().loadedFrames;
    audio.setAscensionMix(true);
    const auto resident=audio.diagnostics().loadedFrames;
    require(resident>before,"separate bank preloaded for first Ascension run");
    std::vector<float> pcm;
    auto render=[&](size_t frames) {
        pcm.resize(frames*2);
        require(audio.renderOffline(pcm.data(),frames),"Ascension offline render");
        require(std::all_of(pcm.begin(),pcm.end(),[](float v){return std::isfinite(v) && std::abs(v)<.96f;}),
                "Ascension output remains bounded");
    };
    auto enemy=[&](EnemyType type, Kind kind, unsigned id=1) {
        audio.playAscensionAction({kind,id,{-8,0,0},{},type,{5,0,0}},id);
    };
    const struct { EnemyType type; float time; } threats[] = {
        {EnemyType::Spawner,SpawnerWindup},{EnemyType::Anchor,AnchorWindup},
        {EnemyType::Harrier,HarrierWindup},{EnemyType::Hatchling,HatchlingWindup}
    };
    for (auto threat:threats) {
        audio.reset();
        enemy(threat.type,Kind::Windup);
        render(size_t(std::lround(threat.time*AudioSystem::SampleRate))-1);
        require(audio.diagnostics().criticalVoices==1,"warning lasts to the frame before actual release");
        render(1);
        require(!audio.diagnostics().activeVoices,"warning ends at attack boundary");
        enemy(threat.type,Kind::Release);
        render(4800);
        require(energy(pcm,threat.type==EnemyType::Anchor ? 1 : 0)>0,"release at actor or anchor target");
        audio.stopSource(1);
        enemy(threat.type,Kind::Windup);
        render(1200);
        audio.stopSource(1);
        render(480);
        require(energy(pcm,0)+energy(pcm,1)==0,"death cancels all pending attack audio");
    }
    audio.reset();
    enemy(EnemyType::Anchor,Kind::Windup);
    render(14400); // Actor tick has decayed. The lock must stay on the right.
    audio.setSourcePosition(1,{-15,0,0});
    render(4800);
    require(energy(pcm,1)>1 && energy(pcm,0)==0,"anchor countdown stays at the locked point");
    enemy(EnemyType::Anchor,Kind::Release);
    audio.setSourcePosition(1,{-15,0,0});
    render(4800);
    require(energy(pcm,1)>1 && energy(pcm,0)==0,"anchor pulse stays at the locked point");
    audio.reset();
    enemy(EnemyType::Harrier,Kind::Windup);
    render(4800);
    require(energy(pcm,0)>1 && energy(pcm,1)==0,"harrier warning is directional");
    enemy(EnemyType::Harrier,Kind::Release);
    render(4800);
    audio.setSourcePosition(1,{3,0,0});
    render(4800);
    require(energy(pcm,1)>10*energy(pcm,0),"harrier follows the dive, without retrigger");
    render(size_t(std::lround(HarrierDiveTime*AudioSystem::SampleRate))-9600);
    require(!audio.diagnostics().activeVoices,"dive ends at landing");
    for (auto type:{EnemyType::Spawner,EnemyType::Harrier}) {
        enemy(type,Kind::Windup);
        render(3200);
        enemy(type,Kind::Interrupt);
        require(audio.diagnostics().activeVoices==1,"interruption replaces the telegraph");
        render(18000);
        require(!audio.diagnostics().activeVoices,"no latent attack after interruption");
    }
    audio.reset();
    for (unsigned id=1;id<=HatchlingCap;++id) enemy(EnemyType::Hatchling,Kind::Windup,id);
    for (unsigned i=0;i<150;++i) {
        audio.play(AudioCue::Needler,{},0,false);
        audio.play(AudioCue::Hit,{},0,false);
        audio.play(AudioCue::Kill,{},0,false);
        audio.play(AudioCue::Pickup,{},0,false);
        audio.play(AudioCue::Split,{},0,false);
    }
    require(audio.diagnostics().played==HatchlingCap+5 && audio.diagnostics().criticalVoices==HatchlingCap,
            "pellet and shard clusters merge, independent threats remain audible");
    render(960);
    audio.reset();
    for (unsigned i=0;i<AudioSystem::VoiceCount-AudioSystem::CriticalVoiceCount;++i)
        audio.play(AudioCue::Scatter,{},0,false);
    require(audio.play(AudioCue::Transform,{},0,false),"one-time transformation survives a full effects pool");
    for (int i=0;i<24;++i) audio.play(AudioCue::Scatter,{},0,false);
    render(24000);
    require(audio.diagnostics().activeVoices==1,"repeated shots cannot steal transformation");
    audio.reset();
    AscensionView v;
    v.loadout=Loadout::RailLance;
    auto consume=[&](Cue kind,float value=0) {
        const uint64_t previous=v.cues.size();
        v.cues.push_back({previous+1,kind,{},{},value});
        audio.consumeAscension(v,previous);
    };
    v.windup=.3f;
    consume(Cue::Windup,.625f);
    render(29999);
    require(audio.diagnostics().activeVoices==1,"build-scaled windup still active");
    render(1);
    require(!audio.diagnostics().activeVoices,"build-scaled windup length");
    consume(Cue::Windup,.48f);
    consume(Cue::Special);
    require(audio.diagnostics().activeVoices==2,"Rail dash preserves simultaneous charge");
    v.windup=0;
    v.cues.clear();
    audio.consumeAscension(v,0);
    require(audio.diagnostics().activeVoices==1,"releasing primary cancels only the windup");
    audio.reset();
    v.overheated=true;
    consume(Cue::Warning,.7f);
    require(audio.diagnostics().criticalVoices==1,"overheat warns before burn");
    v.overheated=false;
    audio.consumeAscension(v,1);
    require(!audio.diagnostics().activeVoices,"cooling ends the warning early");
    v.windup=.5f;
    consume(Cue::Windup,.48f);
    audio.setPaused(true);
    consume(Cue::Open); consume(Cue::Reroll);
    render(2400);
    require(!audio.diagnostics().activeVoices && energy(pcm,0)+energy(pcm,1)==0,
            "pause cancels charge and leaves drafting silent");
    audio.setPaused(false);
    consume(Cue::Bank);
    consume(Cue::Pick);
    require(audio.diagnostics().activeVoices==2,"draft results play after resumption");
    // No transition event here. Exercise just the phase-locked sustained
    // layer at the current view state, then compare with the unbroken bed.
    audio.reset();
    audio.play(AudioCue::CrystalAmbience,{},0,false);
    render(96000);
    const auto bed=pcm;
    audio.reset();
    audio.play(AudioCue::CrystalAmbience,{},0,false);
    v.cues.clear();
    v.eclipse=true;
    audio.consumeAscension(v,0);
    render(48000);
    require(audio.diagnostics().activeVoices==1 && !std::equal(pcm.begin(),pcm.end(),bed.begin()),
            "Eclipse changes the bed without spending another voice");
    audio.setPaused(true);
    render(4800);
    require(audio.diagnostics().renderedFrames==48000 && energy(pcm,0)+energy(pcm,1)==0,
            "paused Eclipse is silent and phase locked");
    audio.setPaused(false);
    v.eclipse=false;
    audio.consumeAscension(v,0);
    render(48000);
    require(std::equal(pcm.end()-4800,pcm.end(),bed.end()-4800),
            "leaving the outer ring returns to the uninterrupted Crystal bed");
    for (int i=0;i<50;++i) {
        audio.reset();
        audio.setAscensionMix(i%2);
        require(audio.diagnostics().loadedFrames==resident && !audio.diagnostics().activeVoices,
                "retries retain bank without retaining voices");
        require(audio.play(AudioCue::Needler,{},0,false)==bool(i%2),"mode isolates Ascension playback");
        audio.setPaused(true);
    }
    audio.reset();
    audio.setAscensionMix(false);
}
void checkRiftspine(AudioSystem& audio) {
    using silic2::RiftspineView;
    audio.reset();
    audio.setListener({0,1.58f,0},{0,0,-1});
    RiftspineView tell;
    tell.active=tell.warning=tell.exposed=true;
    tell.passId=1;
    tell.emerge={-20,0,-31};
    tell.dive={20,0,-33};
    tell.origin=tell.front={0,0,-24};
    tell.core={-5,1.58f,-24};
    audio.consumeRiftspine(tell,{});
    require(!audio.diagnostics().played,"Endless ignores crossings");
    audio.setAscensionMix(true);
    require(!audio.play(AudioCue::EclipseLayer),"Eclipse sustain remains private to the bed");
    std::vector<float> pcm(4800*2);
    auto render=[&] { require(audio.renderOffline(pcm.data(),pcm.size()/2),"Riftspine render"); };
    audio.play(AudioCue::RiftWarning,{20,0,0},1);
    audio.consumeRiftspine(tell,{});
    audio.setSourcePosition(1,{10,0,0});
    audio.stopSource(1);
    render();
    require(audio.diagnostics().activeVoices==1 && energy(pcm,0)>3*energy(pcm,1),
            "spawn request sharing pass number cannot move or cancel the underground tell");
    auto crest=tell;
    crest.age=crest.emergeAt;
    crest.spine.front()=tell.emerge;
    audio.consumeRiftspine(crest,tell);
    render();
    require(energy(pcm,0)>3*energy(pcm,1),"skull starts at the opening");
    audio.setPaused(true);
    render();
    require(audio.diagnostics().renderedFrames==9600 && energy(pcm,0)+energy(pcm,1)==0,
            "draft or pause freezes the crossing");
    audio.setPaused(false);
    auto arch=crest;
    arch.age=3.f;
    arch.spine.front()={19,4,-31};
    audio.consumeRiftspine(arch,crest);
    render();
    require(energy(pcm,1)>2*energy(pcm,0) && audio.diagnostics().played==3,
            "bone voice follows the moving head without replay");
    auto broken=arch;
    broken.broken=true;
    broken.warning=broken.exposed=false;
    audio.consumeRiftspine(broken,arch);
    auto quiet=broken;
    quiet.age=quiet.launchAt;
    audio.consumeRiftspine(quiet,broken);
    require(audio.diagnostics().played==4 && audio.diagnostics().activeVoices==2,
            "fracture plays once, keeps the skull and suppresses launch");
    audio.consumeRiftspine({},quiet);
    require(!audio.diagnostics().activeVoices,"withdrawal stops crossing sources");

    audio.reset();
    auto launch=tell;
    launch.warning=launch.exposed=false;
    launch.wave=true;
    launch.age=launch.launchAt;
    audio.consumeRiftspine(launch,arch);
    auto dive=launch;
    dive.age=dive.diveAt;
    audio.consumeRiftspine(dive,launch);
    require(audio.diagnostics().played==2 && audio.diagnostics().criticalVoices==1,
            "launch has priority over decorative dive");
    auto near=dive;
    near.age=4.57f;
    near.front.z=-8.7f;
    auto far=near;
    far.age=4.5f;
    far.front.z=-9.75f;
    audio.consumeRiftspine(far,dive);
    for (float x : {near.gap,near.halfWidth+1.f,0.f}) {
        audio.setListener({x,1.58f,0},{0,0,-1});
        if (x==0) near.clearance.fill(14.f);
        audio.consumeRiftspine(near,far);
    }
    require(audio.diagnostics().played==2,"no early LOW, or LOW in gap, on flank or behind cover");
    near.clearance.fill(0);
    audio.consumeRiftspine(near,far);
    audio.consumeRiftspine(near,near);
    require(audio.diagnostics().played==3 && audio.diagnostics().criticalVoices==2,
            "one LOW cue when the open arm is about to cross the listener");
    audio.stopAll();
    render();
    require(!audio.diagnostics().activeVoices && energy(pcm,0)+energy(pcm,1)==0,
            "death clears the crossing");
    audio.setMuted(true);
    audio.consumeRiftspine(tell,{});
    require(!audio.diagnostics().activeVoices,"muted crossing starts no voice");
    audio.setMuted(false);
    audio.reset();
    audio.consumeRiftspine(near,far);
    require(audio.diagnostics().criticalVoices==1,"retry can warn again on the same pass number");
    audio.reset();
    auto retreat=near;
    retreat.playerVelocity=retreat.travel*8.f;
    audio.consumeRiftspine(retreat,far);
    require(!audio.diagnostics().played,"running with the front delays LOW past the stationary threshold");
    auto closing=retreat;
    closing.front.z=-4.44f; // 4 m / (15 - 8) m/s, within 580 ms.
    audio.consumeRiftspine(closing,retreat);
    require(audio.diagnostics().criticalVoices==1,"retreating player still hears LOW within wave reach");
    audio.reset();
    far.playerVelocity=far.travel*(-8.f);
    audio.consumeRiftspine(far,dive);
    require(audio.diagnostics().criticalVoices==1,"approaching the front advances LOW");

    audio.reset();
    auto rush=arch;
    rush.age=rush.launchAt-.22f;
    audio.setListener({0,1.58f,-16},{0,0,-1});
    audio.consumeRiftspine(rush,arch);
    rush.playerVelocity=-rush.travel*8.f;
    rush.clearance.fill(2.f);
    audio.consumeRiftspine(rush,arch);
    rush.clearance.fill(0);
    audio.setListener({rush.gap,1.58f,-16},{0,0,-1});
    audio.consumeRiftspine(rush,arch);
    require(!audio.diagnostics().played,"before release, no early LOW or warning through cover or gap");
    audio.setListener({0,1.58f,-16},{0,0,-1});
    audio.consumeRiftspine(rush,arch);
    require(audio.diagnostics().criticalVoices==1,"rushing the seam warns before launch");
    auto interrupt=broken;
    interrupt.age=rush.age+.05f;
    audio.consumeRiftspine(interrupt,rush);
    require(!audio.diagnostics().criticalVoices && audio.diagnostics().activeVoices==1,
            "breaking the core immediately replaces LOW with fracture");
    audio.reset();
    rush.age=rush.launchAt-.10f;
    audio.setListener({0,1.58f,-21.5f},{0,0,-1});
    audio.consumeRiftspine(rush,arch);
    render();
    launch.playerVelocity=rush.playerVelocity;
    audio.setListener({0,1.58f,-22.3f},{0,0,-1});
    audio.consumeRiftspine(launch,rush);
    render();
    auto passed=launch;
    passed.age=launch.age+.10f;
    passed.front.z=-22.5f;
    audio.setListener({0,1.58f,-23.1f},{0,0,-1});
    audio.consumeRiftspine(passed,launch);
    require(audio.diagnostics().played==2 && audio.diagnostics().criticalVoices==2,
            "launch does not repeat LOW and crossing does not cut its tail");
    for (int i=0;i<3;++i) render();
    require(audio.diagnostics().criticalVoices==1,"LOW finishes naturally after the crossing");
    audio.setAscensionMix(false);
}
void checkCrystalBedUnderPressure(AudioSystem& audio) {
    constexpr size_t frames=480;
    std::vector<float> block(frames*2), reference(60*frames*2);
    auto start=[&] {
        audio.reset();
        require(audio.play(AudioCue::CrystalAmbience,{},100,false,.5f),"Crystal ambience started");
    };
    auto step=[&] {
        audio.renderOffline(block.data(),frames);
        require(audio.diagnostics().activeVoices<=AudioSystem::VoiceCount,"fixed voice limit under pressure");
        require(std::all_of(block.begin(),block.end(),[](float s){return std::isfinite(s) && std::abs(s)<.96f;}),
                "Crystal pressure mix respects limiter");
    };
    start();
    audio.renderOffline(reference.data(),reference.size()/2);
    // RC1 capture, frames 9639360..9647520. The last impact used to evict
    // the only loop, even though the reserved warning slots remained free.
    start();
    for (int tick=0; tick<60; ++tick) {
        if (tick==0 || tick==3 || tick==7 || tick==10 || tick==14 || tick==17) {
            audio.play(AudioCue::PlayerShot,{},0,false);
            const int hits=tick==10 ? 3 : (tick==7 || tick==14 ? 2 : 1);
            for (int i=0;i<hits;++i) audio.play(AudioCue::Hit,{},0,false);
            if (tick==10 || tick==14) audio.play(AudioCue::Kill,{},0,false);
        }
        if (tick==3) audio.play(AudioCue::CenserBurst,{-17,3,0},1);
        step();
    }
    require(audio.diagnostics().stolen==1 && audio.diagnostics().activeVoices==1 &&
            std::equal(block.begin(),block.end(),reference.end()-block.size()),
            "RC1 dense hit cluster retains the original Crystal loop phase");

    auto overload=[&] {
        for (uint32_t id=1;id<=AudioSystem::VoiceCount;++id)
            require(audio.play(AudioCue::SentryCharge,{4,0,1},id),"critical cue takes precedence over bed");
        require(audio.diagnostics().criticalVoices==AudioSystem::VoiceCount,"all slots available to threats");
    };
    start(); step(); overload(); step();
    audio.setPaused(true); step();
    require(energy(block,0)+energy(block,1)==0,"paused overload is silent");
    audio.setPaused(false); step();
    for (uint32_t id=1;id<=AudioSystem::VoiceCount;++id) audio.stopSource(id);
    step(); step(); // First returning block ramps up, then compare against uninterrupted PCM.
    require(audio.diagnostics().activeVoices==1 &&
            std::equal(block.begin(),block.end(),reference.begin()+4*block.size()),
            "bed returns at the running unpaused sample after all slots were critical");
    overload(); audio.stopSource(100);
    for (uint32_t id=1;id<=AudioSystem::VoiceCount;++id) audio.stopSource(id);
    step();
    require(!audio.diagnostics().activeVoices,"cancelled loop stays stopped after overload");
    // Let every charge expire naturally across the 16-second loop seam.
    // The bed should return at 0.01 s, then finish its ramp before 0.02 s.
    start();
    std::vector<float> advance(1501*frames*2);
    audio.renderOffline(advance.data(),advance.size()/2);
    overload();
    for (int tick=0;tick<100;++tick) step();
    step(); step();
    require(audio.diagnostics().activeVoices==1 &&
            std::equal(block.begin(),block.end(),reference.begin()+2*block.size()),
            "natural expiry restores the loop across its wrap point");
    for (int retry=0;retry<50;++retry) {
        start(); overload(); audio.setPaused(true);
        if (retry%2) audio.reset();
        else { audio.stopAll(); audio.setPaused(false); }
        step();
        require(!audio.diagnostics().activeVoices && energy(block,0)+energy(block,1)==0,
                "death and retry discard deferred ambience");
    }
}
}
void runAudioTests() {
    AudioSystem audio;
    require(!audio.initialize("res/audio/does-not-exist",false),"missing asset fails visibly");
    require(!audio.available() && std::string(audio.statusText())=="AUDIO UNAVAILABLE","failure status");
    require(!audio.play(AudioCue::Hit),"failed audio is safe no-op");
    require(!audio.beginCapture(),"no recording on failed backend");
    require(audio.initialize("res/audio",false),"all WAVs preload");
    require(!audio.available() && std::string(audio.statusText())=="AUDIO OFFLINE TEST","offline is not device success");
    require(audio.diagnostics().loadedFrames > 48000*10,"all PCM resident");
    audio.setListener({0,0,0},{0,0,-1});
    std::vector<float> block(4800*2);
    require(!audio.endCapture("") && !audio.beginCapture(0) && !audio.beginCapture(241),
            "capture is opt-in with a bounded duration");
    require(audio.beginCapture(1) && !audio.beginCapture(1),"cannot replace an active recording");
    audio.renderOffline(block.data(),4800);
    require(!audio.endCapture("") && audio.beginCapture(1),"failed export releases probe");
    require(!audio.endCapture(""),"cannot export an empty recording");
    audio.reset();
    require(audio.play(AudioCue::SentryCharge,{10,0,0},1),"right cue accepted");
    audio.renderOffline(block.data(),4800);
    require(energy(block,1)>1 && energy(block,0)<1e-9,"right source renders right");
    const double nearEnergy=energy(block,1);
    audio.reset();
    audio.play(AudioCue::SentryCharge,{30,0,0},1);
    audio.renderOffline(block.data(),4800);
    require(energy(block,1)<nearEnergy*.4,"distance attenuates");
    audio.reset();
    audio.play(AudioCue::SentryCharge,{-10,0,0},1);
    audio.renderOffline(block.data(),4800);
    require(energy(block,0)>1 && energy(block,1)<1e-9,"left source renders left");
    const auto baseFrames=audio.diagnostics().loadedFrames;
    require(!audio.play(AudioCue::Roll,{},0,false),"Crystal cues disabled on legacy maps");
    audio.setCrystalMix(true);
    const auto crystalFrames=audio.diagnostics().loadedFrames;
    require(crystalFrames>baseFrames && !audio.diagnostics().activeVoices,"preload isolated Crystal bank");
    // An active fly-by moves across the listener without replaying its onset.
    audio.reset(); audio.play(AudioCue::RayFold,{-10,0,0},1);
    audio.renderOffline(block.data(),4800);
    audio.setSourcePosition(1,{10,0,0});
    audio.renderOffline(block.data(),4800);
    require(energy(block,1)>10*energy(block,0) && audio.diagnostics().played==1,
            "source follows actor across stereo field");
    audio.setListener({0,0,0},{0,0,1});
    audio.renderOffline(block.data(),4800);
    require(energy(block,0)>10*energy(block,1),"listener turning reverses apparent direction");
    audio.setListener({0,0,0},{0,0,-1});
    audio.stopSource(1);
    audio.renderOffline(block.data(),4800);
    require(energy(block,0)+energy(block,1)==0,"cancelled windup leaves no tail");
    // Paused output is silent and resumes at exactly the same sample.
    audio.reset(); audio.play(AudioCue::SentryCharge,{},1,false);
    audio.setPaused(true); audio.renderOffline(block.data(),4800);
    require(energy(block,0)==0 && audio.diagnostics().renderedFrames==0,"pause freezes cursor");
    audio.setPaused(false); audio.renderOffline(block.data(),4800);
    auto resumed=block;
    audio.reset(); audio.play(AudioCue::SentryCharge,{},1,false); audio.renderOffline(block.data(),4800);
    require(block==resumed,"pause preserves waveform position");
    audio.renderOffline(block.data(),4800);
    const auto second=block;
    audio.reset(); audio.play(AudioCue::SentryCharge,{},1,false); audio.renderOffline(block.data(),4800);
    audio.setPaused(true);
    require(!audio.play(AudioCue::Roll,{},0,false),"pause rejects actions");
    audio.renderOffline(block.data(),4800);
    audio.setPaused(false); audio.renderOffline(block.data(),4800);
    require(block==second,"resume midway preserves exact samples");
    audio.reset();
    for(int i=0;i<40;++i) audio.play(AudioCue::PlayerShot,{},0,false);
    require(audio.diagnostics().activeVoices==16,"ordinary sounds preserve 8 reserved voices");
    for(int i=1;i<=8;++i) require(audio.play(AudioCue::SentryCharge,{},i),"critical voice admitted");
    require(audio.diagnostics().activeVoices==24 && audio.diagnostics().criticalVoices==8,"voice budget");
    audio.play(AudioCue::Transform);
    require(audio.diagnostics().criticalVoices==8,"decoration cannot steal threat cues");
    audio.renderOffline(block.data(),4800);
    require(std::all_of(block.begin(),block.end(),[](float s){return std::isfinite(s)&&std::abs(s)<1;}),"overlap bounded");
    audio.stopSource(1);
    require(audio.diagnostics().criticalVoices==7,"source cancellation stops warning");
    audio.stopAll(); require(audio.diagnostics().activeVoices==0,"death clears voices");
    // Force enough aligned energy to exercise the stereo-linked limiter. At
    // pan +0.6 the right/left amplitude ratio should stay 2:1 even at overload.
    for (size_t i=1;i<=AudioSystem::VoiceCount;++i)
        require(audio.play(AudioCue::RayFold,{3,0,-4},static_cast<uint32_t>(i)),"priority windup accepted");
    require(!audio.play(AudioCue::ChaserNear,{1,0,0},100),"nearby footsteps cannot steal attack windups");
    audio.renderOffline(block.data(),4800);
    require(*std::max_element(block.begin(),block.end())>.75f,"overload exercises soft limiter");
    for (size_t i=0;i<block.size();i+=2)
        require(std::abs(block[i+1])<.96f && std::abs(block[i+1]-2*block[i])<.00001f,
                "linked limiter preserves pan and headroom");
    audio.stopAll();
    audio.play(AudioCue::PlayerDeath,{},0,false);
    std::vector<float> longBlock(48000*4);
    audio.renderOffline(longBlock.data(),96000);
    require(audio.diagnostics().activeVoices==0,"death cue finishes");
    for (const auto& [cue,ms] : {std::pair{AudioCue::UiSelect,125}, {AudioCue::UiConfirm,180},
             {AudioCue::Roll,320}, {AudioCue::ChaserNear,330}, {AudioCue::HoundBrace,700},
             {AudioCue::HoundDash,240}, {AudioCue::RayFold,850}, {AudioCue::RaySweep,270},
             {AudioCue::CenserOpen,1200}, {AudioCue::CenserBurst,390}, {AudioCue::SentryCharge,1000}}) {
        audio.reset();
        require(audio.play(cue,{},0,false),"new interaction plays");
        const size_t frames = ms*48;
        longBlock.assign(frames*2,0.f);
        audio.renderOffline(longBlock.data(),frames-1);
        require(audio.diagnostics().activeVoices==1 && energy(longBlock,0)>0,"cue reaches final frame");
        audio.renderOffline(longBlock.data(),1);
        require(audio.diagnostics().activeVoices==0,"exact cue duration frees slot");
    }
    audio.play(AudioCue::Ambience,{},0,false); audio.setMuted(true);
    audio.renderOffline(block.data(),4800);
    require(energy(block,0)==0 && std::string(audio.statusText())=="AUDIO MUTED","visible mute");
    audio.setMuted(false);
    const auto loaded=audio.diagnostics().loadedFrames;
    for(int i=0;i<50;++i) {
        audio.reset(); require(audio.diagnostics().activeVoices==0,"restart clears all voices");
        require(audio.diagnostics().loadedFrames==loaded,"restart reuses PCM");
        audio.play(AudioCue::Ambience,{},0,false); audio.play(AudioCue::RiftWarning,{},1);
        audio.setPaused(true); audio.reset();
        require(audio.play(AudioCue::PlayerShot,{},0,false),"restart clears pause");
        audio.renderOffline(block.data(),4800);
    }
    // Horror bed/transform must preserve measurable lateral threat contrast.
    // This checks mix routing/headroom, not a human audibility threshold.
    audio.setCrystalMix(false);
    std::vector<float> warmup(72000*2), warningBlock(48000*2);
    for (const auto cue : {AudioCue::RiftWarning, AudioCue::SentryCharge,
                           AudioCue::HoundBrace, AudioCue::RayFold, AudioCue::CenserOpen}) {
        for (const float side : {-1.0f, 1.0f}) {
            audio.reset();
            audio.play(AudioCue::Ambience,{},0,false);
            audio.play(AudioCue::Transform,{},0,false);
            audio.renderOffline(warmup.data(),72000);
            audio.play(cue,{15*side,0,0},1,true);
            audio.renderOffline(warningBlock.data(),48000);
            const int nearChannel=side>0?1:0;
            const double contrast=energy(warningBlock,nearChannel)/energy(warningBlock,1-nearChannel);
            require(contrast>4,"15m warning keeps >6dB lateral contrast under transform and ambience");
        }
    }
    audio.reset(); audio.play(AudioCue::Ambience,{},0,false);
    std::vector<float> loopA(384000*2), loopB(384000*2);
    audio.renderOffline(loopA.data(),384000); audio.renderOffline(loopB.data(),384000);
    require(loopA==loopB,"ambient loop preserves exact repeated PCM across eight-second boundary");
    require(audio.diagnostics().activeVoices==1,"ambient loop remains active");
    audio.reset();
    audio.setCrystalMix(true);
    require(audio.diagnostics().loadedFrames==crystalFrames,"Crystal bank reused on return");
    require(audio.play(AudioCue::UiSelect,{},0,false),"unpaused READY select");
    audio.reset();
    audio.play(AudioCue::CrystalAmbience,{},0,false);
    audio.play(AudioCue::CrystalAmbience,{},0,false);
    loopA.resize(768000*2); loopB.resize(loopA.size());
    audio.renderOffline(loopA.data(),768000); audio.renderOffline(loopB.data(),768000);
    require(loopA==loopB && audio.diagnostics().activeVoices==1,"one seamless 16-second Crystal loop");
    checkCrystalBedUnderPressure(audio);
    checkAscension(audio);
    checkRiftspine(audio);
    audio.reset(); audio.renderOffline(block.data(),4800);
    require(energy(block,0)+energy(block,1)==0,"return to READY clears atmosphere");
    require(audio.beginCapture(1),"can start another recording");
    audio.shutdown(); audio.shutdown();
    require(!audio.endCapture(""),"shutdown discards unfinished probe");
    require(audio.diagnostics().loadedFrames==0 && !audio.available(),"shutdown frees PCM and is idempotent");
    std::cout << "Audio offline tests passed (headphone/runtime acceptance pending).\n";
}
#ifdef SILIC2_AUDIO_TEST_MAIN
int main() { try {runAudioTests();return 0;} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;} }
#endif
