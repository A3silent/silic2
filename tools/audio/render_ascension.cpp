// Deterministic listening and contrast fixtures using the shipping mixer and
// read-only cue types. These are synthetic events, not recorded game sessions.
#include "audio/audio_system.h"
#include "enemy/enemy.h"
#include "game/ascension.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace silic2;
using Kind = EnemyAction::Kind;
using Cue = AscensionCueKind;
using Type = EnemyType;
using Path = std::filesystem::path;
constexpr int Block = AudioSystem::SampleRate/100;
void check(bool pass,const char* message) { if (!pass) throw std::runtime_error(message); }

struct Scene {
    AudioSystem audio;
    AscensionView view;
    uint64_t id = 0;
    std::array<float,Block*2> pcm{};
    size_t maxVoices = 0;
    float peak = 0;
    Scene() {
        check(audio.initialize("res/audio",false),"base bank");
        audio.setCrystalMix(true);
        audio.setAscensionMix(true);
        audio.setListener({0,0,0},{0,0,-1});
    }
    void step() {
        check(audio.renderOffline(pcm.data(),Block),"offline render failed");
        maxVoices=std::max(maxVoices,audio.diagnostics().activeVoices);
        for (float sample:pcm) {
            check(std::isfinite(sample) && std::abs(sample)<.96f,"limiter");
            peak=std::max(peak,std::abs(sample));
        }
    }
    void bed() { check(audio.play(AudioCue::CrystalAmbience,{},0,false,.5f),"Crystal ambience"); }
    void local(AudioCue cue) { audio.play(cue,{},0,false); }
    void enemy(Type type, Kind kind, uint32_t source, float x, float targetX=0) {
        audio.playAscensionAction({kind,source,{x,0,0},{},type,{targetX,0,0}},source);
    }
    void send(Cue kind,float value=0,float x=0) {
        if (kind==Cue::Windup) {
            view.specialWindup=view.loadout==Loadout::ScatterCannon;
            view.windup=.01f;
        }
        if (kind==Cue::Primary || (kind==Cue::Special && view.specialWindup)) {
            view.specialWindup=false; view.windup=0;
        }
        if (kind==Cue::Warning) view.overheated=true;
        if (kind==Cue::EclipseIn || kind==Cue::EclipseOut) view.eclipse=kind==Cue::EclipseIn;
        view.cues={{++id,kind,{x,0,0},{},value}};
        audio.consumeAscension(view,id-1);
    }
};

void preview(Scene& s,const Path& out) {
    auto& audio=s.audio;
    check(audio.beginCapture(30),"cannot start preview");
    for (int t=0;t<3000;++t) {
        switch (t) {
            case 0: s.local(AudioCue::UiSelect); break;
            case 40: s.bed(); s.local(AudioCue::UiConfirm); break;
            case 95: s.enemy(Type::Spawner,Kind::Windup,1,-9); break;
            case 113: s.send(Cue::Bounce,0,4); break;
            case 156: s.send(Cue::Mark,0,-5); break;
            case 245:
                s.enemy(Type::Spawner,Kind::Release,1,-9);
                s.enemy(Type::Hatchling,Kind::Hatch,2,-11);
                s.enemy(Type::Hatchling,Kind::Hatch,3,-7);
                break;
            case 273: s.send(Cue::Special); s.local(AudioCue::Kill); break;
            case 298: s.send(Cue::Pickup); break;
            case 320: s.send(Cue::SlidePickup); break;
            case 334: s.send(Cue::Reward); break;
            case 370: s.send(Cue::Open); audio.setPaused(true); break;
            case 389: s.send(Cue::Reroll); break;
            case 413: audio.setPaused(false); s.send(Cue::Bank); break;
            case 452: s.enemy(Type::Anchor,Kind::Windup,4,-15,4); break;
            case 587: s.enemy(Type::Anchor,Kind::Release,4,-15,4); break;
            case 627: s.send(Cue::Open); audio.setPaused(true); break;
            case 670: audio.setPaused(false); s.send(Cue::Pick); break;
            case 730: s.view.loadout=Loadout::ScatterCannon; s.send(Cue::Windup,.26f); break;
            case 756: s.send(Cue::Special); s.send(Cue::Cold); break;
            case 811: s.send(Cue::Primary); s.send(Cue::Last); s.send(Cue::Split,0,3); break;
            case 826: s.enemy(Type::Spawner,Kind::Windup,5,7); break;
            case 863: s.enemy(Type::Spawner,Kind::Interrupt,5,7); break;
            case 887: s.enemy(Type::Hatchling,Kind::Windup,2,-1); break;
            case 927: s.enemy(Type::Hatchling,Kind::Release,2,-1); break;
            case 951: s.enemy(Type::Harrier,Kind::Windup,6,10); break;
            case 1036: s.enemy(Type::Harrier,Kind::Release,6,10); break;
            case 1110: s.enemy(Type::Harrier,Kind::Windup,7,-6); break;
            case 1155: s.enemy(Type::Harrier,Kind::Interrupt,7,-6); break;
            case 1210: s.view.loadout=Loadout::RailLance; s.send(Cue::Windup,.48f); break;
            case 1228: s.send(Cue::Special); break;
            case 1258: s.send(Cue::Primary); s.send(Cue::Pull,0,5); break;
            case 1311: s.send(Cue::Windup,.48f); break;
            case 1334: audio.setPaused(true); s.view.windup=0; break;
            case 1379: audio.setPaused(false); break;
            case 1398: s.send(Cue::AirReady); break;
            case 1439: s.send(Cue::AirJump); break;
            case 1481: s.send(Cue::Reload); break;
            case 1513: s.send(Cue::Heal); break;
            case 1570: s.send(Cue::EclipseIn); break;
            case 1660: s.send(Cue::Warning,.7f); break;
            case 1730: s.send(Cue::Burn); s.local(AudioCue::PlayerHurt); break;
            case 1770: s.view.overheated=false; s.send(Cue::Empty); break;
            case 1840: s.send(Cue::EclipseOut); break;
            case 1915: s.view.loadout=Loadout::Needler; s.local(AudioCue::Transform); break;
            case 1940: s.enemy(Type::Harrier,Kind::Windup,8,-13); break;
            case 1990: s.enemy(Type::Anchor,Kind::Windup,9,13,4); break;
            case 2025: s.enemy(Type::Harrier,Kind::Release,8,-13); break;
            case 2070: s.send(Cue::Shock,0,-6); break;
            case 2125: s.enemy(Type::Anchor,Kind::Release,9,13,4); break;
            case 2170: s.enemy(Type::Spawner,Kind::Windup,10,11); break;
            case 2200: s.enemy(Type::Hatchling,Kind::Windup,3,-1); break;
            case 2240: s.enemy(Type::Hatchling,Kind::Release,3,-1); break;
            case 2320:
                s.enemy(Type::Spawner,Kind::Release,10,11);
                s.enemy(Type::Hatchling,Kind::Hatch,11,9);
                s.enemy(Type::Hatchling,Kind::Hatch,12,13);
                break;
            case 2450: s.send(Cue::Special); break;
            case 2510: audio.stopAll(); s.local(AudioCue::PlayerDeath); break;
            case 2680: audio.reset(); s.local(AudioCue::UiSelect); break;
            case 2740: s.bed(); s.local(AudioCue::UiConfirm); break;
            case 2900: audio.reset(); break;
        }
        if (t>=1036 && t<1076) audio.setSourcePosition(6,{10-.28f*(t-1036),0,-1});
        if (t>=2025 && t<2065) audio.setSourcePosition(8,{-13+.32f*(t-2025),0,-1});
        if (t>=70 && t<185 && t%3==0) s.send(Cue::Primary);
        if (t>=1920 && t<2440) {
            if (t%2==0) s.send(Cue::Primary);
            if (t%4==0) for (int pellet=0;pellet<11;++pellet) s.local(AudioCue::Hit);
            if (t%17==0) { s.local(AudioCue::Kill); s.send(Cue::Pickup); }
        }
        s.step();
    }
    check(audio.endCapture((out/"ascension.wav").string()),"preview export");
    std::cout<<"30 s preview, peak "<<s.peak<<", max active voices "<<s.maxVoices<<"\n";
}

void contrast(Scene& s,const Path& out) {
    const struct { Type type; const char* name; int ticks; float x; } threats[] = {
        {Type::Spawner,"spawner",150,15}, {Type::Anchor,"anchor",135,4},
        {Type::Harrier,"harrier",85,15}, {Type::Hatchling,"hatchling",40,1.1f}
    };
    std::ofstream stream(out/"ascension-contrast.csv");
    stream<<"threat,side,distance_m,rapid_fire,near_over_far_db\n";
    double minimum=100;
    for (auto& threat:threats) for (int side:{-1,1}) for (bool fire:{false,true}) {
        s.audio.reset();
        s.bed();
        s.view.loadout=Loadout::Needler;
        s.view.eclipse=true;
        s.send(Cue::EclipseIn);
        s.local(AudioCue::Transform);
        for (int t=0;t<150;++t) s.step();
        s.enemy(threat.type,Kind::Windup,1,side*(threat.type==Type::Anchor ? 21 : threat.x),side*threat.x);
        double near=0,far=0;
        for(int t=0;t<threat.ticks;++t) {
            if (fire && t%2==0) s.send(Cue::Primary);
            if (fire && t%4==0) s.local(AudioCue::Hit);
            if (fire && t%18==0) { s.local(AudioCue::Kill); s.send(Cue::Pickup); }
            s.step();
            for (int i=0;i<Block;++i) {
                double a=s.pcm[i*2+(side>0)], b=s.pcm[i*2+(side<0)];
                near+=a*a; far+=b*b;
            }
        }
        const double db=10*std::log10(near/far);
        minimum=std::min(db,minimum);
        stream<<threat.name<<','<<side<<','<<threat.x<<','<<fire<<','<<db<<'\n';
    }
    std::cout<<"Minimum lateral contrast "<<minimum<<" dB\n";
    check(bool(stream) && std::isfinite(minimum) && minimum>6,"Ascension warning contrast");
}
}
int main(int argc,char** argv) {
    try {
        if(argc!=2) throw std::runtime_error("Provide output directory");
        const Path dir=argv[1];
        std::filesystem::create_directories(dir);
        Scene scene;
        preview(scene,dir);
        contrast(scene,dir);
    } catch (const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
