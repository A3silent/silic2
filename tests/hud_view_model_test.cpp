#include "hud/bitmap_font_renderer.h"
#include "test_support.h"
#include "game/ascension.h"
#include "game/riftspine.h"
#include <algorithm>
#include <cmath>
#include <limits>
#ifdef SILIC2_HUD_TEST_MAIN
#include <iostream>
#endif
using namespace silic2;
using silic2::test::require;

namespace {
// Match the actual batched masks, independent of where the layout placed them.
// A string in the view model alone is not evidence that a prompt was drawn.
const glm::vec4* textColor(const HudBatch& frame,std::string_view label,float pixel=2) {
    HudBatch glyphs;
    BitmapFontRenderer::append(glyphs,label,0,0,pixel,glm::vec4(1));
    if(glyphs.vertices.empty()) return nullptr;
    for(size_t i=0;i+glyphs.vertices.size()<=frame.vertices.size();i+=3) {
        const auto origin=frame.vertices[i].position-glyphs.vertices.front().position;
        size_t j=0;
        for(;j<glyphs.vertices.size();++j) {
            const auto& v=frame.vertices[i+j];
            if(v.color.a<=0 || v.position!=origin+glyphs.vertices[j].position) break;
        }
        if(j==glyphs.vertices.size()) return &frame.vertices[i].color;
    }
    return nullptr;
}
bool draws(const HudBatch& frame,std::string_view label,float pixel=2) {
    return textColor(frame,label,pixel)!=nullptr;
}
bool same(const HudBatch& a,const HudBatch& b) {
    return std::equal(a.vertices.begin(),a.vertices.end(),b.vertices.begin(),b.vertices.end(),
        [](const auto& x,const auto& y){return x.position==y.position && x.color==y.color;});
}

void checkCrystalHealth() {
    HudViewModel m;
    m.endlessSurvival=true;m.mapName="CRYSTAL";
    HudBatch frame;
    struct Example { float hp; const char* shown; bool low; };
    const Example examples[]={
        {100,"100",false}, {std::nextafter(100.f,0.f),"99",false}, {99.3f,"99",false},
        {std::nextafter(30.f,31.f),"31",false}, {30,"30",true}, {29.7f,"30",true},
        {.05f,"1",true}, {0,"0",true}
    };
    const glm::vec4 warning(1,.48f,.28f,1);
    for(const auto& e:examples) {
        m.hp=e.hp;
        m.phase=HudPhase::Playing;
        buildHudGeometry(frame,m,1280,720);
        const auto* playing=textColor(frame,std::string(e.shown)+" / 100");
        require(playing && (*playing==warning)==e.low,"Crystal combat HP or low-health color is wrong");
        m.phase=HudPhase::Paused;
        buildHudGeometry(frame,m,800,600);
        const auto* paused=textColor(frame,std::string("HP ")+e.shown);
        require(paused && (*paused==warning)==e.low,"paused Crystal HP differs from combat");
    }
}

void checkMenuPrompts(int width,int height) {
    HudViewModel m;
    HudBatch frame;
    auto draw=[&]() { buildHudGeometry(frame,m,width,height); };
    draw();
    require(draws(frame,"READY",5) && draws(frame,"SURVIVE 90 SECONDS. CLEAR THE ARENA.") &&
            draws(frame,"ENTER  BEGIN") && !draws(frame,"QUIT"),"original arena prompts changed");
    m.phase=HudPhase::Paused;
    draw();
    require(draws(frame,"COMBAT AND SOUND ARE FROZEN") && draws(frame,"ESC  RESUME") &&
            !draws(frame,"END RUN / MENU"),"original pause prompts changed");
    m.phase=HudPhase::Ready;m.endlessSurvival=true;m.mapName="CRYSTAL";m.nextSurgeSeconds=45;
    draw();
    require(draws(frame,"ENDLESS") && draws(frame,"FIRST SURGE IN 45 SECONDS.") &&
            draws(frame,"MOVE OUT OF ORANGE RINGS.") && !draws(frame,"ARENA"),
            "Crystal must show the survival objective without an arena selector");
    require(draws(frame,"ENTER") && draws(frame,"BEGIN") && draws(frame,"ESC") && draws(frame,"QUIT") &&
            draws(frame,"TOGGLE SPRINT") && draws(frame,"HOLD TO AIM"),"Crystal control guide missing");
    m.phase=HudPhase::Paused;m.fisheyeEnabled=false;m.fisheyeHipStrength=1.50f;
    draw();
    require(draws(frame,"RESUME") && draws(frame,"END RUN / MENU") && !draws(frame,"BEGIN"),
            "pause must show both available exits");
    require(draws(frame,"FISHEYE OFF") && draws(frame,"HIP 1.50") && draws(frame,"[ ]") &&
            draws(frame,"WASD + C") && draws(frame,"TAP SPACE"),"paused view lacks settings or roll guidance");

    m.phase=HudPhase::Dead;m.resultLockRemaining=.75f;m.fatalSource="hound_dash";
    m.kills=12;m.actualHpLoss=99.75f;m.shotsHit=2;m.shotsFired=3;
    draw();
    require(draws(frame,"HOUND DASH") && draws(frame,"99.8") && draws(frame,"67%") &&
            draws(frame,"RETRY IN 0.8 S") && !draws(frame,"R / LEFT CLICK") && draws(frame,"MENU"),
            "result lock, damage, accuracy or immediate menu prompt missing");
    m.resultLockRemaining=0;
    draw();
    require(draws(frame,"R / LEFT CLICK") && draws(frame,"SAME SEED  42") && !draws(frame,"RETRY IN"),
            "unlocked same-seed replay control missing");
    m.phase=HudPhase::Won;
    draw();
    require(draws(frame,"NONE") && !draws(frame,"HOUND DASH"),"victory retained a previous fatal event");
}

// Compare hit testing to actual painted card backgrounds. The same logical
// rectangle must still be selected after scaling to a 2x Retina framebuffer.
void checkChoices(const HudBatch& frame,glm::ivec2 size,bool draft) {
    const auto hit=draft?hudDraftHit:hudLoadoutHit;
    int count=0;
    const float scale=std::min({1.f,size.x/640.f,size.y/480.f});
    for(size_t i=0;i+5<frame.vertices.size();i+=3) {
        const auto* v=frame.vertices.data()+i;
        const auto a=v[0].position,z=v[2].position;
        if(z.x-a.x<160*scale || z.y-a.y<65*scale || z.x-a.x>size.x*.94f ||
           v[0].color!=v[2].color || v[3].position!=a || v[4].position!=z ||
           v[1].position!=glm::vec2(z.x,a.y) || v[5].position!=glm::vec2(a.x,z.y)) continue;
        const auto mid=(a+z)*.5f;
        for(float density:{1.f,2.f}) {
            const auto framebuffer=glm::round(mid*density);
            require(hit(framebuffer.x/density,framebuffer.y/density,size.x,size.y)==count,
                    "painted card center missed in logical window");
        }
        for(float x:{a.x+.1f,z.x-.1f}) for(float y:{a.y+.1f,z.y-.1f})
            require(hit(x,y,size.x,size.y)==count,"card inset corner selected another offer");
        require(!hit(a.x-.1f,mid.y,size.x,size.y) && !hit(z.x+.1f,mid.y,size.x,size.y) &&
                !hit(mid.x,a.y-.1f,size.x,size.y) && !hit(mid.x,z.y+.1f,size.x,size.y),
                "space outside a painted card is clickable");
        ++count;
    }
    require(count==3,"expected exactly three painted choices");
}

void checkShardRecovery(const AscensionRules& rules) {
    HudViewModel m;
    AscensionView v;
    v.rules=&rules;v.charge=rules.maxCharge;
    m.endlessSurvival=m.ascensionMode=true;m.ascension=&v;
    m.phase=HudPhase::Playing;
    auto snapshot=[&](float age,bool slide) {
        m.pickupAge=age;m.slidePickup=slide;
        HudBatch b;
        buildHudGeometry(b,m,800,600);
        return b;
    };
    const auto rest=snapshot(m.pickupAge,false),pickup=snapshot(0,false),slide=snapshot(0,true);
    require(!same(rest,pickup) && !same(pickup,slide) && !same(slide,snapshot(.16f,true)),
            "normal and slide pickups need distinct moving feedback at full charge");
    require(same(rest,snapshot(.34f,false)) && !same(rest,snapshot(.34f,true)) &&
            same(rest,snapshot(.46f,true)) && same(rest,snapshot(-1,true)),
            "pickup glow persisted after expiration or appeared early");
    const auto label=std::to_string(v.charge)+"/"+std::to_string(rules.maxCharge);
    require(draws(pickup,label) && draws(slide,label),"recovery hid the actual charge");
    // At this size the entire pickup cue must fit within the top right of the
    // existing F panel. Compare every other vertex, including the crosshair.
    auto outside=[](HudBatch b) {
        auto& vertices=b.vertices;
        vertices.erase(std::remove_if(vertices.begin(),vertices.end(),[](const auto& v) {
            const auto p=v.position;
            return p.x>=676 && p.x<=780 && p.y>=502 && p.y<=540;
        }),vertices.end());
        return b;
    };
    require(same(outside(rest),outside(pickup)) && same(outside(rest),outside(snapshot(.31f,true))),
            "pickup disturbed another part of the HUD");
    m.phase=HudPhase::Paused;
    require(same(snapshot(0,true),snapshot(99,false)),"pickup pulse leaked into pause");
}

void checkRiftspine(const AscensionRules& rules) {
    AscensionView v;
    v.rules=&rules;v.pending=1;
    HudViewModel m;
    m.endlessSurvival=m.ascensionMode=true;m.ascension=&v;
    m.phase=HudPhase::Playing;m.nextSurgeSeconds=45;
    m.playerXZ={0,24};m.damageAge=.1f;m.lastDamageSource="harrier_dive";m.hitAge=.05f;
    RiftspineView r;
    r.active=r.exposed=r.warning=true;r.coreHp=4;r.passId=1;
    m.riftspine=&r;m.riftCoreVisible=true;
    auto draw=[&](int w=1280,int h=720) {
        HudBatch frame;
        buildHudGeometry(frame,m,w,h);
        return frame;
    };
    const auto first=draw();
    require(draws(first,"SHOOT ORANGE EYE OR JUMP") && draws(first,"RIFTSPINE",1.5f) &&
            !draws(first,"NEXT SURGE"),"first visible Riftspine counter missing");
    for(auto size:{glm::ivec2(1280,720),glm::ivec2(800,600),glm::ivec2(640,480),glm::ivec2(320,240)}) {
        const float scale=std::min(1.f,size.x/640.f);
        // Every vertex outside the original objective slot, including the
        // reticle, damage direction, radar and banked pick, must be identical.
        auto outside=[&]() {
            auto frame=draw(size.x,size.y);
            auto& vertices=frame.vertices;
            vertices.erase(std::remove_if(vertices.begin(),vertices.end(),[&](const auto& vertex) {
                const auto p=vertex.position;
                return p.y>=0 && p.y<=73*scale && p.x>=185*scale && p.x<=size.x-185*scale;
            }),vertices.end());
            return frame;
        };
        const auto withRift=outside();
        m.riftspine=nullptr;
        require(same(withRift,outside()),"Riftspine changed another HUD instrument");
        m.riftspine=&r;
    }
    m.phase=HudPhase::Paused;v.drafting=true;
    const auto draft=draw();
    m.riftspine=nullptr;
    require(same(draft,draw()),"Riftspine prompt leaked into the draft");
    m.riftspine=&r;v.drafting=false;m.phase=HudPhase::Playing;
    r.passId=2;
    require(draws(draw(),"SHOOT THE EYE"),"later eye warning missing");
    // Sprinting into the seam leaves little reaction time after release.
    r.age=r.launchAt-.2f;r.playerVelocity=-10.f*r.travel;m.playerXZ.y=9;
    const auto closing=draw();
    require(draws(closing,"SPACE  JUMP") && !draws(closing,"SHOOT"),
            "visible eye overrode an urgent jump before launch");
    m.playerXZ.x=r.gap;
    require(draws(draw(),"SHOOT THE EYE"),"urgent jump appeared in the safe gap");
    m.playerXZ={0,24};r.playerVelocity=glm::vec3(0);r.age=0;
    r.passId=1;m.riftCoreVisible=false;m.playerForwardXZ={1,0};
    require(!draws(draw(),"SHOOT") && draws(draw(),"WAVE FROM LEFT",1.5f),
            "occluded eye revealed or incoming direction reversed");
    m.playerForwardXZ={-1,0};
    require(draws(draw(),"WAVE FROM RIGHT",1.5f),"right-side wave direction missing");
    m.playerForwardXZ={0,1};
    require(draws(draw(),"WAVE FROM BEHIND",1.5f),"rear wave direction missing");
    m.riftCoreVisible=true;r.warning=r.exposed=false;r.broken=true;r.breakAge=.05f;
    require(draws(draw(),"WAVE STOPPED") && !draws(draw(),"SHOOT"),"confirmed interrupt missing");
    r.breakAge=1;
    const auto normal=draw();
    require(draws(normal,"NEXT SURGE"),"interruption did not expire");
    r.broken=false;r.wave=true;r.age=r.launchAt;
    require(draws(draw(),"JUMP OR USE THE GAP") && !draws(draw(),"SHOOT"),
            "released wave still invites a shot");
    r.age+=1.2f;r.front=r.origin+r.travel*1.2f*r.speed;
    require(draws(draw(),"SPACE  JUMP"),"approaching crest lacks jump prompt");
    // At 5.56 m the stationary crossing is 0.37 s away. Running with the
    // wave buys another 0.42 s without shortening the front's actual range.
    r.playerVelocity=r.travel*8.f;
    require(draws(draw(),"JUMP OR USE THE GAP"),"running with the wave prompted an early jump");
    m.playerXZ.y=22;
    require(draws(draw(),"SPACE  JUMP"),"receding player lost the closing wave prompt");
    m.playerXZ.y=24;r.playerVelocity=glm::vec3(0);
    m.riftFeetY=r.height+.1f;
    require(same(draw(),normal),"jump cue persisted above the wave");
    m.riftFeetY=0;
    for(glm::vec2 safe:{glm::vec2(r.gap,24),glm::vec2(-r.halfWidth-1,24),
                       glm::vec2(0,16),glm::vec2(0,50)}) {
        m.playerXZ=safe;
        const auto clear=draw();
        m.riftspine=nullptr;
        require(same(clear,draw()),"jump ordered outside wave path");
        m.riftspine=&r;
    }
    m.playerXZ={0,24};r.clearance.fill(21.f);
    require(same(draw(),normal),"jump ordered behind the spire");
    r.clearance.fill(0);r.struck=true;r.wave=false;m.lastDamageSource="riftspine_wake";
    require(draws(draw(),"RIFTSPINE WAKE") && !draws(draw(),"SPACE  JUMP"),
            "actual wave damage attribution missing");
    m.phase=HudPhase::Dead;m.fatalSource=m.lastDamageSource;
    require(draws(draw(800,600),"FATAL SOURCE  /  RIFTSPINE WAKE"),"fatal wave attribution missing");
}

void checkAscension() {
    const auto rules=loadAscensionRules();
    checkRiftspine(rules);
    checkShardRecovery(rules);
    HudBatch frame;
    HudViewModel m;
    AscensionView v;
    v.rules=&rules;
    m.endlessSurvival=m.ascensionMode=m.selectableMode=true;
    m.mapName="CRYSTAL";m.ascension=&v;m.seed=UINT64_MAX;
    auto draw=[&]() { buildHudGeometry(frame,m,1280,720); };
    draw();
    require(draws(frame,"ASCENSION",3) && draws(frame,"TAB") && draws(frame,"ENDLESS") &&
            draws(frame,"NEW SEED") && draws(frame,"ENTER") && draws(frame,"QUIT") &&
            draws(frame,"SEED "+std::to_string(m.seed)),"Ascension READY controls or seed missing");
    for(const auto& emitter:rules.emitters)
        require(draws(frame,emitter.name,3) && draws(frame,emitter.primaryText) &&
                draws(frame,emitter.specialText),"selected and alternate loadout details missing");
    m.ascensionMode=false;
    draw();
    require(draws(frame,"TAB  ASCENSION") && draws(frame,"N  NEW SEED") &&
            !draws(frame,rules.emitters.front().name,3),"ENDLESS missing rule switch or showing loadouts");
    m.ascensionMode=true;
    m.phase=HudPhase::Paused;v.drafting=true;v.pending=1;
    for(int i=0;i<AugmentCount;i+=3) {
        for(int slot=0;slot<3;++slot) v.offers[slot]=Augment((i+slot)%AugmentCount);
        draw();
        for(auto id:v.offers) {
            const auto& card=rules.card(id);
            require(draws(frame,card.name,3) && draws(frame,toString(card.rarity)),"draft card identity missing");
            for(const auto& line:card.description)
                require(draws(frame,line),"card effect or tradeoff missing");
        }
    }
    v.offers={Augment::Ricochet,Augment::HeavyChamber,Augment::Aftershock};
    v.levels[int(Augment::HeavyChamber)]=1;v.picks=1;v.stats.choices[0]=Augment::HeavyChamber;
    draw();
    require(draws(frame,"LV 2/2") && draws(frame,"REROLL ONCE") && draws(frame,"SAVE FOR LATER") &&
            !draws(frame,"RESUME"),"draft level, reroll or banking prompt missing");
    m.hoveredCard=1;m.focused=false;v.rerolls=0;
    draw();
    require(draws(frame,"REFOCUS TO CHOOSE") && !draws(frame,"REROLL ONCE") &&
            !draws(frame,"TAKE"),"inactive draft invites an input");
    m.focused=true;
    draw();
    require(draws(frame,"REROLL USED") && !draws(frame,"REROLL ONCE"),"spent reroll still available");
    v.drafting=false;m.hp=99.9f;
    draw();
    require(draws(frame,"HP 99") && draws(frame,"HEAVY CHAMBER") && draws(frame,"LV 1") &&
            draws(frame,"RESUME THEN E") && draws(frame,"END RUN / MENU"),"paused build or controls missing");
    v.pending=0;
    draw();
    require(draws(frame,"E WHEN READY") && !draws(frame,"RESUME THEN E"),"pause invites an unearned choice");
    v.pending=1;
    m.phase=HudPhase::Playing;
    m.pickAge=.4f;v.charge=rules.startCharge;v.nextXp=130;v.nextAt=48;v.elapsed=40;
    m.combatSeconds=m.transformationStart;
    draw();
    require(draws(frame,"SHIFTING") && draws(frame,"E  AUGMENT X1") &&
            draws(frame,"+ HEAVY CHAMBER  LV 1") && draws(frame,"OR 8S TO PICK",1.5f) &&
            draws(frame,"READY") && draws(frame,"VISIBLE CONTACTS",1.5f),"combat award or skill state missing");
    m.pickAge=2;m.damageAge=.1f;m.lastDamageSource="harrier_dive";
    v.eclipse=true;v.overheated=true;v.airJump=true;v.flow=50;
    draw();
    require(!draws(frame,"+ HEAVY CHAMBER") && draws(frame,"RADAR OFF") && !draws(frame,"VISIBLE CONTACTS",1.5f)
            && draws(frame,"HARRIER DIVE") && draws(frame,"HOT  RELEASE LMB",1.5f)
            && draws(frame,"SPACE  AIR JUMP",1.5f) && draws(frame,"SLIDE/ROLL",1.5f),
            "Eclipse, warning or choice expiry incorrect");
    const size_t hidden=frame.vertices.size();
    HudEnemy enemy;
    enemy.inView=enemy.unobstructed=true;enemy.hp=2;enemy.maxHp=3;
    m.enemies={enemy};
    draw();
    require(frame.vertices.size()==hidden,"Eclipse leaked an enemy via radar");
    m.enemies[0].secondsSinceDamage=.1f;
    draw();
    require(frame.vertices.size()>hidden,"Eclipse hid the visible hit confirmation");
    m.phase=HudPhase::Dead;m.resultLockRemaining=.8f;m.fatalSource="anchor_pulse";
    draw();
    require(draws(frame,"ANCHOR PULSE") && draws(frame,"RETRY IN 0.8 S") && draws(frame,"MENU") &&
            !draws(frame,"NEW SEED") && !draws(frame,"R / LMB"),"Ascension result lock incorrect");
    m.resultLockRemaining=0;m.fatalSource="self_damage";v.levels[int(Augment::Redline)]=1;
    draw();
    require(draws(frame,"REDLINE BURN") && draws(frame,"R / LMB") && draws(frame,"SAME SEED") &&
            draws(frame,"NEW SEED") && draws(frame,"MENU"),"actual self damage or retry prompts missing");
    m.fatalSource="hatchling_bite";draw();
    require(draws(frame,"HATCHLING BITE"),"new enemy bite source missing");

    for(auto hit:{hudDraftHit,hudLoadoutHit}) {
        require(!hit(0,0,800,600) && !hit(30,30,0,800) && !hit(0,0,600,0) &&
                !hit(NAN,100,640,480) && !hit(50,INFINITY,640,480),"invalid pointer selects an option");
    }
    m.audioStatus=HudAudioStatus::Unavailable;m.pickupAge=.08f;m.slidePickup=true;
    for(auto size:{glm::ivec2(1280,720),glm::ivec2(800,600),glm::ivec2(640,480),glm::ivec2(540,720),
                   glm::ivec2(1260,540),glm::ivec2(320,320),glm::ivec2(640,639),glm::ivec2(757,640),
                   glm::ivec2(400,300),glm::ivec2(960,680),glm::ivec2(1920,1080)}) {
        for(auto phase:{HudPhase::Ready,HudPhase::Playing,HudPhase::Paused,HudPhase::Won,HudPhase::Dead}) {
            m.phase=phase;v.drafting=phase==HudPhase::Paused;
            buildHudGeometry(frame,m,size.x,size.y);
            if(phase==HudPhase::Ready || v.drafting) checkChoices(frame,size,v.drafting);
            for(const auto& vertex:frame.vertices) {
                const auto& q=vertex.position;
                require(q.x>=0 && q.x<=size.x+.001f && q.y>=0 && q.y<=size.y+.001f,
                        "Ascension content outside logical viewport");
            }
        }
    }
}
} // namespace

void runHudViewModelTests() {
    checkAscension();
    checkCrystalHealth();
    checkMenuPrompts(1280,720);
    checkMenuPrompts(800,600);
    HudEnemy enemy;
    enemy.hp=3;enemy.maxHp=6;enemy.secondsSinceDamage=0.1f;
    require(!hudEnemyVisible(enemy),"enemy visible without view/occlusion evidence");
    enemy.inView=true;
    require(!hudEnemyVisible(enemy),"occluded enemy leaked to minimap");
    enemy.unobstructed=true;
    require(hudEnemyVisible(enemy) && hudEnemyBarVisible(enemy),"visible damaged enemy not shown");
    enemy.secondsSinceDamage=2;
    require(hudEnemyBarVisible(enemy),"bar removed before two second boundary");
    enemy.secondsSinceDamage=2.001f;
    require(hudEnemyVisible(enemy) && !hudEnemyBarVisible(enemy),"expired bar remained or contact disappeared");
    enemy.secondsSinceDamage=-1;
    require(!hudEnemyBarVisible(enemy),"future damage produced a bar");
    enemy.secondsSinceDamage=std::numeric_limits<float>::quiet_NaN();
    require(!hudEnemyBarVisible(enemy),"invalid damage age produced a bar");
    enemy.secondsSinceDamage=0;enemy.alive=false;
    require(!hudEnemyVisible(enemy) && !hudEnemyBarVisible(enemy),"dead contact remained");
    require(hudClock(90.9f)=="01:30" && hudClock(-1)=="00:00","combat clock wrong");
    require(hudAccuracy(0,0)=="--" && hudAccuracy(1,3)=="33%","accuracy rounds incorrectly");
    require(hudAccuracy(4,3)=="100%","accuracy outside percentage bounds");
    require(hudHpLoss(19.24f)=="19.2","actual fractional damage lost in result display");
    require(hudFatalSource("enemy_projectile")=="SENTRY PROJECTILE","raw damage enum leaked into result UI");

    HudViewModel labels;
    labels.arenaSurvival=false;labels.livingEnemies=3;labels.combatSeconds=60;
    require(hudPhaseLabel(labels)=="CLEAR" && hudObjectiveLabel(labels)=="3 HOSTILES LEFT", "legacy HUD describes existing hostiles without survival timer");
    require(hudReadyObjective(labels).find("90")==std::string::npos, "legacy READY has no fixed wave duration");
    labels.livingEnemies=0;
    require(hudPhaseLabel(labels)=="EXPLORE" && hudObjectiveLabel(labels)=="EXPLORE THE MAP", "empty legacy map remains exploration");
    labels.arenaSurvival=true;labels.transformationStart=12;labels.transformationDuration=8;
    require(hudObjectiveLabel(labels)=="HOLD UNTIL 01:30", "classic map generation deadline");
    labels.endlessSurvival=true;labels.nextSurgeSeconds=45;
    require(hudReadyObjective(labels).find("45 SECONDS")!=std::string::npos &&
            hudObjectiveLabel(labels)=="NEXT SURGE 00:45" && hudPhaseLabel(labels)=="FIRST CONTACT",
            "Crystal begins with its actual escalation interval");
    labels.pressureStage=4;labels.nextSurgeSeconds=0;labels.livingEnemies=48;
    require(hudPhaseLabel(labels)=="OVERRUN" && hudObjectiveLabel(labels)=="48 HOSTILES ACTIVE",
            "final Crystal pressure displays the living horde");
    labels.endlessSurvival=false;
    labels.combatSeconds=11.9f;require(hudPhaseLabel(labels)=="SURVIVE", "authored transformation has not started");
    labels.combatSeconds=12;require(hudPhaseLabel(labels)=="SHIFTING", "authored transformation starts exactly at boundary");
    labels.combatSeconds=19.9f;require(hudPhaseLabel(labels)=="SHIFTING", "authored transformation duration retained");
    labels.combatSeconds=20;require(hudPhaseLabel(labels)=="AFTERSHIFT", "authored transformation ends exactly at boundary");
    labels.hasTransformation=false;require(hudPhaseLabel(labels)=="SURVIVE", "None preset has no fictitious transformation");
    labels.cleanup=true;require(hudPhaseLabel(labels)=="CLEANUP", "cleanup remains the encounter objective");
    HudViewModel model;model.phase=HudPhase::Playing;
    HudBatch empty,hidden,visible;
    buildHudGeometry(empty,model,800,600);
    enemy.alive=true;enemy.unobstructed=false;model.enemies={enemy};
    buildHudGeometry(hidden,model,800,600);
    require(empty.vertices.size()==hidden.vertices.size(),"hidden contact leaked geometry");
    model.enemies[0].unobstructed=true;
    buildHudGeometry(visible,model,800,600);
    require(visible.vertices.size()>hidden.vertices.size(),"visible contact produced no geometry");
    model.enemies[0].inView=false;
    buildHudGeometry(hidden,model,800,600);
    require(empty.vertices.size()==hidden.vertices.size(),"off-screen contact leaked geometry");
    model.enemies[0].inView=true;

    model.fisheyeEnabled = false;
    model.fisheyeHipStrength = 1.50f;
    model.showFisheyeFeedback = true;
    HudBatch lensFeedback;
    buildHudGeometry(lensFeedback,model,800,600);
    require(lensFeedback.vertices.size()>visible.vertices.size(),"toggle-off feedback missing during play");
    HudViewModel crystal=model;
    crystal.endlessSurvival=true;crystal.mapName="CRYSTAL";
    crystal.lastDamageSource="ray_sweep";crystal.damageAge=.2f;crystal.rolling=true;
    crystal.rollCooldownRemaining=.8f;crystal.crosshairOpacity=0;crystal.killAge=.1f;
    buildHudGeometry(lensFeedback,crystal,800,600);
    require(draws(lensFeedback,"ROLLING",1.5f) && draws(lensFeedback,"RAY SWEEP") &&
            draws(lensFeedback,"KILL",1.5f) && draws(lensFeedback,"FISHEYE OFF"),
            "roll, actual damage, ADS kill and lens feedback must coexist");
    crystal.damageAge=2;crystal.rolling=false;crystal.killAge=1;
    buildHudGeometry(lensFeedback,crystal,800,600);
    require(!draws(lensFeedback,"RAY SWEEP") && !draws(lensFeedback,"KILL",1.5f),
            "expired damage or kill feedback remained");

    crystal.enemies[0].unobstructed=false;
    buildHudGeometry(hidden,crystal,800,600);
    crystal.enemies.clear();
    buildHudGeometry(empty,crystal,800,600);
    require(empty.vertices.size()==hidden.vertices.size(),"occluded Crystal contact leaked geometry");

    for(bool endless:{false,true}) for(auto phase:{HudPhase::Ready,HudPhase::Playing,HudPhase::Paused,HudPhase::Won,HudPhase::Dead}) {
        model.endlessSurvival=endless;model.mapName=endless?"CRYSTAL":"HOLLOW ORBIT";
        model.phase=phase;model.audioStatus=HudAudioStatus::Unavailable;model.resultLockRemaining=0.75f;
        model.fatalSource="ENEMY_PROJECTILE";model.kills=32;model.combatSeconds=123;
        model.hitAge=0;model.damageAge=0;model.killAge=0;
        for(auto size:{glm::ivec2(1280,720),glm::ivec2(800,600),glm::ivec2(640,480),glm::ivec2(320,240),
                       glm::ivec2(778,540),glm::ivec2(1127,601),glm::ivec2(1920,1080),glm::ivec2(800,1024)}) {
            HudBatch a,b;
            buildHudGeometry(a,model,size.x,size.y);buildHudGeometry(b,model,size.x,size.y);
            require(!a.vertices.empty() && a.vertices.size()==b.vertices.size(),"HUD not deterministic");
            for(size_t i=0;i<a.vertices.size();++i) {
                const auto& v=a.vertices[i];
                require(std::isfinite(v.position.x) && std::isfinite(v.position.y),"invalid geometry");
                require(v.position.x>=0 && v.position.x<=size.x && v.position.y>=0 && v.position.y<=size.y,"HUD outside logical window");
                require(v.position==b.vertices[i].position && v.color==b.vertices[i].color,"identical paused snapshot changed presentation");
            }
        }
    }
    HudBatch zero;buildHudGeometry(zero,model,0,600);
    require(zero.vertices.empty(),"minimized window generated geometry");
    for(char c='A';c<='Z';++c) {
        bool ink=false;for(auto row:BitmapFontRenderer::glyph(c)) { require(row<32,"glyph exceeds five columns");ink|=row!=0; }
        require(ink,"missing uppercase glyph");
    }
}
#ifdef SILIC2_HUD_TEST_MAIN
int main() {
    try { runHudViewModelTests();std::cout<<"HUD snapshot/visibility/layout tests passed\n";return 0; }
    catch(const std::exception& error) { std::cerr<<error.what()<<'\n';return 1; }
}
#endif
