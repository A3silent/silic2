// Standalone CPU check. Uses the shipping rules, simulation and render instance builder.
#include "environment/shard_field.h"
#include <glm/gtc/matrix_transform.hpp>
#include <stdexcept>
#include <iostream>

using namespace silic2;

namespace {
void check(bool ok) { if (!ok) throw std::runtime_error("Shard presentation check failed"); }
const auto camera = glm::lookAt(glm::vec3(0,1.5f,0),glm::vec3(0,1.5f,-1),glm::vec3(0,1,0));
const auto lens = glm::perspective(glm::radians(80.f),1.6f,.1f,600.f);
const auto rear = glm::lookAt(glm::vec3(0,1.5f,0),glm::vec3(0,1.5f,1),glm::vec3(0,1,0));

void drop(Ascension& run, int hz) {
    ShardField field;
    run.reset(42,Loadout::Needler);
    const auto& state = run.view();
    field.bind(&state);
    check(field.build(camera,lens)==0);
    run.onKill(EnemyType::Spawner,{.4f,4,-11},false);
    check(state.shards.size()==1 && state.shards.front().count==4);
    check(field.build(rear,lens)==0);
    bool falling=false, settled=false, fading=false, pulse=false;
    while (!state.shards.empty() && state.elapsed <= run.rules().shardLife+.1f) {
        const auto& s=state.shards.front();
        auto n=field.build(camera,lens);
        check(n==4 || n==6);
        auto gem=field.data()[0];
        check(gem.center.x==s.position.x && gem.center.z==s.position.z);
        check(std::abs(gem.center.y-s.position.y)<.031f);
        if (s.ttl > 3) check(gem.face.z==1.f);
        if (s.ttl < 3 && gem.face.z<.50f) pulse=true;
        if (n==6) falling=true;
        if (n==4 && s.fallSpeed>30) settled=true;
        for (std::size_t i=0;i<n;++i)
            check(field.data()[i].center.y-field.data()[i].center.w >= s.landing.y);
        run.advance(1.f/hz,{});
        for (const auto& event:state.cues) if (event.kind==AscensionCueKind::Fading) fading=true;
    }
    check(falling && settled && fading && pulse);
    check(field.build(camera,lens)==0 && state.stats.expired==4);
}

void collect(Ascension& run, bool sliding, bool rolling) {
    ShardField field;
    run.reset(42,Loadout::Needler);
    const auto& state=run.view();
    field.bind(&state);
    const bool boosted = sliding || rolling;
    run.onKill(EnemyType::Sentry,{0,.65f,boosted?-2.f:-1.1f},false);
    AscensionInput input;
    if (boosted) {
        run.advance(.03f,input);
        check(state.stats.collected==0);
    }
    input.sliding=sliding;
    input.rolling=rolling;
    run.advance(.03f,input);
    check(state.shards.empty() && state.stats.collected==2);
    field.consume(state,0);
    field.consume(state,state.cues.back().id);
    run.advance(.10f,input);
    const std::size_t size=field.build(camera,lens);
    check(size==(boosted?6:4));
    const auto before=field.data()[0];
    check(field.build(camera,lens)==size);
    check(field.data()[0].center==before.center && field.data()[0].face==before.face);
    run.advance(.4f,input);
    check(field.build(camera,lens)==0);
    field.reset();
    check(field.build(camera,lens)==0 && field.radius()==0 && field.eclipse()==0);
}

void eclipse(Ascension& run) {
    ShardField field;
    const auto& state=run.view();
    const auto& rules=run.rules();
    // Earn Eclipse through an ordinary first deck containing the card.
    for (int seed=0;seed<100;++seed) {
        run.reset(seed,Loadout::Needler);
        field.bind(&state);
        check(field.radius()==0);
        for (int n=0;n<rules.xp.front();n+=rules.killXp)
            run.onKill(EnemyType::Chaser,{0,.5f,-5},false);
        check(run.openDraft());
        const auto& hand=state.offers;
        const auto it=std::find(hand.begin(),hand.end(),Augment::Eclipse);
        if (it!=hand.end()) {
            const bool ok=run.choose(static_cast<int>(it-hand.begin()));
            check(ok);
            break;
        }
    }
    const float r=rules.eclipseRadius;
    check(field.radius()==r && field.eclipse()==0);
    auto move=[&](float x,float t) {
        AscensionInput input;
        input.feet={x,0,0};
        run.advance(t,input);
        field.consume(state,0);
    };
    move(r-.01f,.02f); check(!state.eclipse);
    move(r,.02f); check(state.eclipse && field.eclipse()==0);
    move(r,.14f); check(std::abs(field.eclipse()-.5f)<.001f);
    move(r-.01f,.001f); check(!state.eclipse && std::abs(field.eclipse()-.5f)<.01f);
    move(r-.01f,.3f); check(field.eclipse()==0);
    move(r,.01f); move(r,.3f); check(field.eclipse()==1);
    field.bind(nullptr);
    check(field.radius()==0 && field.eclipse()==0 && field.build(camera,lens)==0);
}
}

int main() {
    Ascension run;
    run.load();
    for (int hz:{30,60,144}) drop(run,hz);
    collect(run,false,false);
    collect(run,false,true);
    collect(run,true,false);
    eclipse(run);
    std::cout<<"PASS Crystal shard lifetime 30/60/144 Hz, culling, fading, pickup, roll, slide, pause, Eclipse, reset\n";
}
