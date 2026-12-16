// CPU-only movement probe for the production Crystal map. Fixture starts are
// deliberately close to the geometry. All subsequent motion uses PlayerInput.
#include "engine/camera.h"
#include "engine/map.h"
#include "engine/spatial_world.h"
#include "player/player.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace silic2;
using Vec = glm::vec3;
namespace {
float radius(Vec p) { return std::hypot(p.x,p.z); }
int sector = -1, action = -1, rate = 0;
unsigned frames = 0;
Vec lastPos{};
bool testingRim=false;
float highest=0.f;
float closest = 100.f, farthest = 0.f;
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

struct Trial {
    const Map& map;
    Player player;
    Camera camera;
    bool jumped=false, rolled=false, slid=false;
    explicit Trial(const Map& map, Vec feet): map(map), player(feet), camera(player.getEyePosition()) {
        camera.setDirection({0,0,-1});
        for(int i=0; i<3; ++i) tick({});
        require(player.isOnGround() && !player.isGodMode(), "spawn off floor");
    }

    Vec tick(PlayerInput input) {
        static constexpr float steps[]={1.f/144,1.f/30,.05f,.010f,1.f/60};
        const float dt=rate ? 1.f/rate : steps[frames%5];
        const Vec before=camera.getPosition();
        player.processInput(input,&camera,dt);
        player.update(dt,&map);
        const Vec pos=player.getPosition();
        camera.setPosition(player.getEyePosition()+player.getCameraOffset());
        camera.update();
        lastPos=pos;
        highest=std::max(highest,pos.y);
        require(std::isfinite(glm::length(pos)) && pos.y>=-.03f && pos.y<2.1f,"feet outside play surface");
        require(camera.getPosition().y>.4f,"eye below floor");
        require(!map.getSpatialWorld()->raycast(before,camera.getPosition(),.015f).hit,
                "camera passed through geometry");
        jumped |= pos.y>.4f;
        slid |= player.getState()==PlayerState::SLIDING;
        rolled |= player.getState()==PlayerState::ROLLING;
        closest=std::min(closest,radius(pos));
        farthest=std::max(farthest,radius(pos));
        ++frames;
        return pos;
    }
};

void probe(const Map& map, bool rim) {
    testingRim=rim;
    const float a=glm::two_pi<float>()*sector/48;
    const Vec axis{std::cos(a),0,std::sin(a)};
    const Vec start=axis*(rim?93.f:16.f);
    const Vec direction=rim ? axis : -axis;
    const Vec eye=start+Vec(0,.75f,0);
    auto wall=map.getSpatialWorld()->raycast(eye,eye+direction*17.f);
    require(wall.hit && wall.objectId>=100, "missing collision surface");
    Trial trial(map,start);
    trial.camera.setDirection(direction);
    const float dt=rate ? 1.f/rate : .0234f;
    bool reached=false;
    const auto& shape=GameConfig::getInstance().player;
    for(int i=0; i*dt<2.3f; ++i) {
        PlayerInput input;
        input.forward=true;
        input.sprint=i==0;
        if (i*dt>=.34f && i*dt<.41f) {
            input.jump=action==1;
            input.crouch=action==2;
            input.roll=action==3;
        }
        if (action==3 && i*dt>=.59f && i*dt<.65f) input.jump=true;
        const Vec feet=trial.tick(input);
        const float r=radius(feet);
        if (rim) require(r<102, "crossed the rim");
        else require(r>2.5f, "crossed the spire");
        // A facet beside the head or feet can stop the capsule metres before
        // the centre ray. Test near-contact along the actual moving body.
        if (!reached && (rim ? r>96.f : r<12.f)) {
            for(int sample=0;sample<=6;++sample) {
                const float h=shape.radius+(shape.height-2*shape.radius)*sample/6.f;
                const Vec from=feet+Vec(0,h,0);
                const auto hit=map.getSpatialWorld()->raycast(from,from+direction*.2f,shape.radius);
                if(hit.hit && (rim ? hit.objectId>=100 && hit.objectId<500 : hit.objectId==500)) {
                    reached=true;
                    break;
                }
            }
        }
    }
    require(reached,"movement stopped before solid surface");
    require(action!=1 || trial.jumped,"jump not exercised");
    require(action!=2 || trial.slid,"slide not exercised");
    require(action!=3 || trial.rolled,"roll not exercised");
    trial.camera.setDirection(-direction);
    PlayerInput retreat;
    retreat.forward=true;
    for (int i=0;i*dt<1.8f;++i) trial.tick(retreat);
    require(trial.player.isOnGround(),"failed to land");
    require(rim ? radius(trial.player.getPosition())<95.f : radius(trial.player.getPosition())>13.f,
            "unable to leave contact");
}

void lap(const Map& map,float targetRadius) {
    Trial trial(map,map.getPlayerStart()->position);
    PlayerInput keys;
    keys.forward=true;
    float angle=0;
    for(int i=0; i<(rate?rate:60)*90 && angle<glm::two_pi<float>(); ++i) {
        const Vec before=trial.player.getPosition();
        const float yaw=std::atan2(before.x,before.z);
        const float goal=yaw+2.5f/targetRadius;
        trial.camera.setDirection(Vec{std::sin(goal)*targetRadius, before.y, std::cos(goal)*targetRadius}-before);
        keys.sprint=i==0;
        const auto feet=trial.tick(keys);
        if(std::abs(radius(feet)-targetRadius)<1.f)
            angle+=std::remainder(std::atan2(feet.x,feet.z)-yaw,glm::two_pi<float>());
    }
    require(angle>=glm::two_pi<float>(), "full sprint lap did not close");
    trial.player.respawn(map.getPlayerStart()->position);
    require(!trial.player.isSprinting() && trial.player.getRollCooldownRemaining()==0.f &&
            trial.player.getHp()==100.f,"respawn retained movement or damage");
}
}

int main(int argc, char** argv) {
    try {
        Map map;
        require(map.loadFromFile(argc>1?argv[1]:"res/maps/starry_crystal_arena.json"),"map load failed");
        require(map.getPlayerStart() && map.getSpatialWorld() &&
                map.getSpatialDiagnostics().empty() && map.getSpatialWorld()->navigationConnected(),
                "invalid production geometry");
        for(int hz:{30,60,144,0}) {
            rate=hz;
            for (sector=0;sector<48;++sector)
                for (action=0;action<4;++action) {probe(map,true);probe(map,false);}
            lap(map,22);
            lap(map,96);
            std::cout << (hz?std::to_string(hz):"irregular")
                      << " Hz: 48 directions x 4 actions x 2 obstacles, 2 full sprint laps passed\n";
        }
        std::cout<<"Crystal movement: "<<frames<<" physics steps, radius range "
                 <<closest<<" to "<<farthest<<" m\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"Crystal movement failure: "<<e.what()<<" sector="<<sector<<" action="<<action
                 <<" Hz="<<rate<<" step="<<frames<<" radii="<<closest<<","<<farthest
                 <<" rim="<<testingRim<<" position="<<lastPos.x<<","<<lastPos.y<<","<<lastPos.z<<'\n';
        return 1;
    }
}
