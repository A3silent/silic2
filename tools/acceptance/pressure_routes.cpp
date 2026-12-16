// Trace the same player inputs through two versions of the Crystal enemy AI.
// CPU movement study only. No shooting, pickups, damage resolution, render or
// Riftspine. Keep a separate full game replay to measure actual combat outcomes.
#include "enemy/enemy_manager.h"
#include "engine/camera.h"
#include "engine/spatial_world.h"
#include "game/encounter_director.h"
#include "player/player.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace silic2;
namespace {
constexpr float Step = 1.f / 60;
using Vec = glm::vec3;

void trace(const Map& map, const std::shared_ptr<const ArenaDefinition>& arena,
           std::ostream& csv, const std::string& route, bool ascension, uint64_t seed) {
    EnemyManager enemies;
    enemies.setArenaDefinition(arena);
    enemies.setAscension(ascension);
    EncounterDirector director(*arena);
    director.reset(seed, ascension);
    Player player(map.getPlayerStart()->position);
    Camera camera(player.getEyePosition());
    camera.setDirection({0, 0, -1});
    for (int frame=0; frame<45*60; ++frame) {
        PlayerInput keys;
        const auto feet = player.getPosition();
        // The turning run shares the first six seconds with the circle.
        if (route!="hold") {
            const int second = frame/60;
            const bool reverse = route=="turn" &&
                ((second>=6 && second<15) || (second>=26 && second<35));
            const float angle = std::atan2(feet.x, feet.z) + (reverse ? -.075f : .075f);
            const Vec goal{std::sin(angle)*40, feet.y, std::cos(angle)*40};
            camera.setDirection(goal-feet);
            keys.forward = true;
            keys.sprint = frame==0;
        }
        player.processInput(keys, &camera, Step);
        player.update(Step, &map);
        camera.setPosition(player.getEyePosition());
        camera.update();
        const auto p = player.getPosition();
        DirectorInput input;
        input.playerPosition = p;
        input.playerVelocity = player.getVelocity();
        input.occupiedRifts.resize(arena->rifts.size());
        for (const auto& e : enemies.getEnemies()) {
            const auto kind=e.getType();
            ++input.liveByType.at(size_t(kind));
            input.liveBounds.push_back(e.getAABB());
            if (kind==EnemyType::Sentry) {
                for (size_t i=0; i<arena->sentryPositions.size(); ++i)
                    if (glm::distance(arena->sentryPositions[i], e.getPosition())<1)
                        input.occupiedSentrySlots[i]=true;
            }
            if (kind!=EnemyType::VeilRay && kind!=EnemyType::HangingCenser)
                for (size_t i=0; i<arena->rifts.size(); ++i)
                    if (glm::distance(arena->rifts[i], e.getPosition())<2)
                        input.occupiedRifts[i]=true;
        }
        for (const auto& event : director.update(Step,input))
            if (event.kind==DirectorEvent::Kind::Spawn && !enemies.spawn(event.type,event.position))
                throw std::runtime_error("Unexpected spawn failure");
        enemies.setPressureStage(director.pressureStage());
        if (ascension) enemies.setPlayerFacing(camera.getFront());
        const auto bounds = player.getAABB();
        enemies.update(Step,p,&map,&bounds);
        if ((frame+1)%6) continue;
        for (const auto& e : enemies.getEnemies()) {
            const auto a=e.getPosition();
            const auto phase=e.getAttackPhase();
            const bool walking = phase==AttackPhase::Idle || phase==AttackPhase::Approach;
            const bool los=!arena->spatialWorld->raycast(
                player.getEyePosition(), e.getAABB().getCenter()).hit;
            csv << (ascension ? "ascension" : "endless") << ',' << route << ',' << (frame+1)/6
                << ',' << p.x << ',' << p.z << ',' << e.getId() << ',' << toString(e.getType())
                << ',' << a.x << ',' << a.z << ',' << walking << ',' << los << '\n';
        }
    }
}
} // namespace
int main(int argc,char** argv) try {
    if (argc!=3) throw std::runtime_error("Use pressure-routes OUTPUT.csv SEED");
    Map map;
    if (!map.loadFromFile("res/maps/starry_crystal_arena.json"))
        throw std::runtime_error(map.getLastError());
    auto arena = std::make_shared<const ArenaDefinition>(ArenaDefinition::fromMap(map));
    std::ofstream out(argv[1]);
    out << "mode,route,tenth,px,pz,id,actor,x,z,walking,los\n";
    for (bool ascension : {false,true})
        for (const auto& route : {"circle","turn","hold"})
            trace(map,arena,out,route,ascension,std::stoull(argv[2]));
    out.close();
    if (!out) throw std::runtime_error("Cannot save movement trace");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
