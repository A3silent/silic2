#include "enemy/enemy_manager.h"
#include "enemy/crystal_combat.h"
#include "game/ascension.h"
#include "game/encounter_director.h"
#include "engine/shader.h"
#include "engine/collision.h"
#include "enemy/enemy_geometry.h"
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <algorithm>

namespace silic2 {

// Unit box: X[-0.5,0.5], Y[0,1], Z[-0.5,0.5] with per-face normals (36 vertices)
static const float BOX_VERTS[] = {
    // Front (Z+)
    -0.5f,0.0f, 0.5f,  0,0,1,   0.5f,0.0f, 0.5f,  0,0,1,   0.5f,1.0f, 0.5f,  0,0,1,
     0.5f,1.0f, 0.5f,  0,0,1,  -0.5f,1.0f, 0.5f,  0,0,1,  -0.5f,0.0f, 0.5f,  0,0,1,
    // Back (Z-)
     0.5f,0.0f,-0.5f,  0,0,-1, -0.5f,0.0f,-0.5f,  0,0,-1, -0.5f,1.0f,-0.5f,  0,0,-1,
    -0.5f,1.0f,-0.5f,  0,0,-1,  0.5f,1.0f,-0.5f,  0,0,-1,  0.5f,0.0f,-0.5f,  0,0,-1,
    // Left (X-)
    -0.5f,0.0f,-0.5f, -1,0,0,  -0.5f,0.0f, 0.5f, -1,0,0,  -0.5f,1.0f, 0.5f, -1,0,0,
    -0.5f,1.0f, 0.5f, -1,0,0,  -0.5f,1.0f,-0.5f, -1,0,0,  -0.5f,0.0f,-0.5f, -1,0,0,
    // Right (X+)
     0.5f,0.0f, 0.5f,  1,0,0,   0.5f,0.0f,-0.5f,  1,0,0,   0.5f,1.0f,-0.5f,  1,0,0,
     0.5f,1.0f,-0.5f,  1,0,0,   0.5f,1.0f, 0.5f,  1,0,0,   0.5f,0.0f, 0.5f,  1,0,0,
    // Top (Y+)
    -0.5f,1.0f, 0.5f,  0,1,0,   0.5f,1.0f, 0.5f,  0,1,0,   0.5f,1.0f,-0.5f,  0,1,0,
     0.5f,1.0f,-0.5f,  0,1,0,  -0.5f,1.0f,-0.5f,  0,1,0,  -0.5f,1.0f, 0.5f,  0,1,0,
    // Bottom (Y-)
    -0.5f,0.0f,-0.5f,  0,-1,0,  0.5f,0.0f,-0.5f,  0,-1,0,  0.5f,0.0f, 0.5f,  0,-1,0,
     0.5f,0.0f, 0.5f,  0,-1,0, -0.5f,0.0f, 0.5f,  0,-1,0, -0.5f,0.0f,-0.5f,  0,-1,0,
};

EnemyManager::EnemyManager() = default;

EnemyManager::~EnemyManager() {
    if (boxVAO) glDeleteVertexArrays(1, &boxVAO);
    if (boxVBO) glDeleteBuffers(1, &boxVBO);
}

void EnemyManager::init() {
    try {
        enemyShader = std::make_unique<Shader>(
            "res/shaders/enemy.vert",
            "res/shaders/enemy.frag"
        );
    } catch (const std::exception& e) {
        std::cerr << "EnemyManager: failed to load shader: " << e.what() << std::endl;
        throw;
    }
    setupBoxMesh();
}

void EnemyManager::setupBoxMesh() {
    glGenVertexArrays(1, &boxVAO);
    glGenBuffers(1, &boxVBO);

    glBindVertexArray(boxVAO);
    glBindBuffer(GL_ARRAY_BUFFER, boxVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(BOX_VERTS), BOX_VERTS, GL_STATIC_DRAW);

    // Position (location 0)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    // Normal (location 1)
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
}

void EnemyManager::spawnFromMap(const Map& map) {
    clear();
    setArenaDefinition(nullptr);
    for (const auto& entity : map.getEntities()) {
        if (entity.type == EntityType::ENEMY_SPAWN) {
            enemies.emplace_back(entity.position);
            enemies.back().setId(nextId++);
            std::cout << "Spawned enemy at ("
                      << entity.position.x << ", "
                      << entity.position.y << ", "
                      << entity.position.z << ")\n";
        }
    }
    spawnedEnemyCount = enemies.size();
    std::cout << "EnemyManager: " << enemies.size() << " enemy/enemies spawned.\n";
}

bool EnemyManager::spawn(EnemyType type,const glm::vec3& position) {
    size_t limit;
    int hp;
    switch(type) {
        case EnemyType::Chaser:limit=EncounterDirector::ChaserCap;hp=ChaserHp;break;
        case EnemyType::Sentry:limit=3;hp=12;break;
        case EnemyType::ForkHound:limit=2;hp=crystalCombat::HoundHp;break;
        case EnemyType::VeilRay:limit=2;hp=crystalCombat::RayHp;break;
        case EnemyType::HangingCenser:limit=1;hp=crystalCombat::CenserHp;break;
        case EnemyType::Spawner:limit=crystalCombat::SpawnerCap;hp=crystalCombat::SpawnerHp;break;
        case EnemyType::Anchor:limit=crystalCombat::AnchorCap;hp=crystalCombat::AnchorHp;break;
        case EnemyType::Harrier:limit=crystalCombat::HarrierCap;hp=crystalCombat::HarrierHp;break;
        case EnemyType::Hatchling:limit=crystalCombat::HatchlingCap;hp=crystalCombat::HatchlingHp;break;
        default:return false;
    }
    if(isAscensionEnemy(type)) {
        if(!ascensionActive) return false;
    } else if(arenaDefinition && arenaDefinition->encounterProfile==EncounterProfile::CrystalSurvival) {
        limit=EncounterDirector::crystalMaxAlive(type);
        hp+=crystalCombat::reinforcementHp(type,pressureStage);
    }
    if(count(type)>=limit) return false;
    addEnemy(type,position,hp);
    return true;
}
bool EnemyManager::spawnCrystalStressChaser(std::string_view acceptanceMode,const glm::vec3& position) {
    if (acceptanceMode!="stress" || !arenaEnabled || !arenaDefinition ||
        arenaDefinition->encounterProfile!=EncounterProfile::CrystalSurvival) return false;
    const auto live=count(EnemyType::Chaser);
    if (live<EncounterDirector::crystalMaxAlive(EnemyType::Chaser) ||
        live>=EncounterDirector::ChaserCap) return false;
    addEnemy(EnemyType::Chaser,position,ChaserHp);
    return true;
}
void EnemyManager::addEnemy(EnemyType type,const glm::vec3& position,int hp) {
    enemies.emplace_back(position,hp,type);
    enemies.back().setId(nextId++);
    enemies.back().setArenaDefinition(arenaDefinition);
    enemies.back().setArenaEnabled(arenaEnabled);
    ++spawnedEnemyCount;
}
void EnemyManager::setArenaEnabled(bool enabled) {
    arenaEnabled=enabled;
    for(auto& enemy:enemies) enemy.setArenaEnabled(enabled);
}
void EnemyManager::setArenaDefinition(std::shared_ptr<const ArenaDefinition> definition) {
    arenaDefinition=std::move(definition);
    arenaEnabled=bool(arenaDefinition);
    if(!arenaEnabled || arenaDefinition->encounterProfile!=EncounterProfile::CrystalSurvival)
        ascensionActive=false;
    for(auto& enemy:enemies) enemy.setArenaDefinition(arenaDefinition);
}
void EnemyManager::setAscension(bool enabled) {
    ascensionActive=enabled && arenaDefinition && arenaDefinition->encounterProfile==EncounterProfile::CrystalSurvival;
}
void EnemyManager::setPlayerFacing(glm::vec3 direction) {
    direction.y=0;
    const float length=glm::length(direction);
    if(length>.0001f && std::isfinite(length)) playerFacing=direction/length;
}
void EnemyManager::setShardSites(const std::vector<ShardView>& shards) {
    using namespace crystalCombat;
    if(!ascensionActive) return;
    for(auto& enemy:enemies) {
        if(enemy.getType()!=EnemyType::Spawner || enemy.isDead()) continue;
        std::optional<glm::vec3> site;
        float best=0;
        for(const auto& shard:shards) {
            const float distance=glm::distance(enemy.getPosition(),shard.landing);
            const float walk=std::max(0.f,distance-BroodOffset)/BroodSpeed;
            if(walk>SpawnerPeriod-SpawnerWindup || shard.ttl<=walk+SpawnerWindup) continue;
            const float score=distance-1.5f*shard.count;
            if(!site || score<best) { best=score; site=shard.landing; }
        }
        enemy.setBroodSite(site);
    }
}
size_t EnemyManager::count(EnemyType type) const {
    return std::count_if(enemies.begin(),enemies.end(),[&](const auto& e){return !e.isDead() && e.getType()==type;});
}
void EnemyManager::update(float deltaTime, const glm::vec3& playerPos, const Map* map,const AABB* playerBounds,size_t inFlightVolleys) {
    pendingActions.clear();
    if(deltaTime<=0) return;
    if(havePlayer) {
        auto v=(playerPos-lastPlayer)/deltaTime;v.y=0;
        if(glm::length(v)>18.f) v=glm::normalize(v)*18.f;
        filteredVelocity=glm::mix(filteredVelocity,v,1-std::exp(-deltaTime*12.f));
    }
    havePlayer=true;lastPlayer=playerPos;
    heavyCooldown=std::max(0.f,heavyCooldown-deltaTime);
    ascensionCooldown=std::max(0.f,ascensionCooldown-deltaTime);
    biteCooldown=std::max(0.f,biteCooldown-deltaTime);
    crossingCooldown=std::max(0.f,crossingCooldown-deltaTime);
    interceptCooldown=std::max(0.f,interceptCooldown-deltaTime);
    sustainedVelocity=glm::mix(sustainedVelocity,filteredVelocity,1-std::exp(-deltaTime*2.5f));
    const bool lateCrystal=pressureStage>=3 && arenaDefinition &&
        arenaDefinition->encounterProfile==EncounterProfile::CrystalSurvival;
    // Ignore sudden dodges, stops and reversals. The long and short estimates
    // must still agree within about thirty degrees when the warning begins.
    const float speed=glm::length(sustainedVelocity);
    const bool movingSteadily=speed>3.5f && speed<11.f &&
        glm::dot(sustainedVelocity,filteredVelocity)>.86f*speed*glm::length(filteredVelocity);
    // The slower estimate trails the fast one by roughly 1 / 2.5 seconds.
    // Their change in bearing distinguishes a bend from a straight sprint.
    float turn=0;
    if(ascensionActive && movingSteadily) {
        const float axis=sustainedVelocity.z*filteredVelocity.x-sustainedVelocity.x*filteredVelocity.z;
        turn=std::clamp(2.5f*std::atan2(axis,glm::dot(filteredVelocity,sustainedVelocity)),-.5f,.5f);
    }
    const bool steady=lateCrystal && movingSteadily;
    const AABB bounds=playerBounds ? *playerBounds : AABB(playerPos+glm::vec3(-.3f,0,-.3f),playerPos+glm::vec3(.3f,1.8f,.3f));
    auto heavy=[](const Enemy& e) {
        if(e.getType()==EnemyType::Spawner || e.getType()==EnemyType::Hatchling) return false;
        const auto phase=e.getAttackPhase();
        return !e.isDead() && (phase==AttackPhase::Windup || phase==AttackPhase::Attack);
    };
    int activeHeavy=static_cast<int>(inFlightVolleys)+static_cast<int>(std::count_if(enemies.begin(),enemies.end(),heavy));
    // Compute separation against the same snapshot for every actor.
    size_t chaser=0,hound=0;
    const bool pair=ascensionActive && count(EnemyType::Chaser)>1;
    for(auto& enemy:enemies) {
        if(!enemy.isDead() && (enemy.getType()==EnemyType::Chaser || enemy.getType()==EnemyType::ForkHound)) {
            // The driver keeps advancing while its partners cut off exits.
            // Refill a vacated role without cancelling any committed stride.
            using Role=Enemy::PackRole;
            constexpr Role formation[]={Role::Cut,Role::Drive,Role::Guard};
            Role role=Role::None;
            if(ascensionActive) {
                if(enemy.getType()==EnemyType::ForkHound) role=formation[hound++%3];
                else role=pair ? formation[chaser++%3] : Role::Drive;
            }
            enemy.setPackRole(role);
        }
        glm::vec3 separation(0);
        if(arenaEnabled && !enemy.isDead() &&
           (enemy.getType()==EnemyType::Chaser || enemy.getType()==EnemyType::Hatchling)) {
            const float spacing=pressureStage ? 1.35f : 1.f;
            const float push=pressureStage ? 3.8f : 1.2f;
            for(const auto& other:enemies) {
                if(other.getId()==enemy.getId() || other.isDead()) continue;
                auto offset=enemy.getPosition()-other.getPosition(); offset.y=0;
                if(std::abs(offset.x)>=spacing || std::abs(offset.z)>=spacing ||
                   std::abs(enemy.getPosition().y-other.getPosition().y)>2) continue;
                float distance=glm::length(offset);
                if(distance>=spacing) continue;
                if(distance<0.001f) {
                    // Paired opposite directions resolve exact spawn overlap.
                    const float angle=static_cast<float>(std::min(enemy.getId(),other.getId())%16)*0.392699f;
                    offset=glm::vec3(std::cos(angle),0,std::sin(angle))*(enemy.getId()<other.getId() ? 1.0f : -1.0f);
                } else offset/=distance;
                separation+=offset*(1-distance/spacing)*push;
            }
            if(glm::length(separation)>push) separation=glm::normalize(separation)*push;
        }
        enemy.setSeparation(separation);
    }
    constexpr int simultaneous[]={2,2,3,4,7};
    constexpr float spacing[]={crystalCombat::HeavySpacing,crystalCombat::HeavySpacing,1.05f,.65f,.36f};
    // Rotate attack permission past the previous attacker so the oldest pack
    // cannot starve the ray or censer when many creatures are ready together.
    auto first=pressureStage>=2 || ascensionActive ? std::upper_bound(enemies.begin(),enemies.end(),lastHeavyId,
        [](uint32_t id,const Enemy& enemy){return id<enemy.getId();}) : enemies.begin();
    // Teach each new telegraph on the first free heavy beat. A long-lived
    // hound must not monopolize the introductory window. No extra attack slot.
    if(ascensionActive && (!anchorIntroduced || !harrierIntroduced)) {
        const auto newcomer=std::find_if(enemies.begin(),enemies.end(),[&](const Enemy& e) {
            return !e.isDead() && ((!anchorIntroduced && e.getType()==EnemyType::Anchor) ||
                                  (!harrierIntroduced && e.getType()==EnemyType::Harrier));
        });
        if(newcomer!=enemies.end()) first=newcomer;
    }
    size_t start=static_cast<size_t>(first-enemies.begin());
    for (size_t i=0;i<enemies.size();++i) {
        auto& enemy=enemies[(start+i)%enemies.size()];
        const bool before=heavy(enemy);
        enemy.setPressureStage(pressureStage);
        auto velocity=filteredVelocity;
        if(ascensionActive && (enemy.getType()==EnemyType::Chaser || enemy.getType()==EnemyType::Hatchling ||
                                enemy.getType()==EnemyType::ForkHound))
            enemy.setRunnerPath(movingSteadily ? filteredVelocity : glm::vec3(0),turn);
        if (enemy.getType()==EnemyType::HangingCenser) {
            const bool intercept=steady && interceptCooldown<=0 &&
                (lateCenserWindups+1)%crystalCombat::InterceptInterval==0;
            velocity=intercept ? sustainedVelocity : glm::vec3(0);
        }
        bool permit=heavyCooldown<=0 && activeHeavy<simultaneous[pressureStage];
        if(isAscensionEnemy(enemy.getType())) {
            enemy.setPlayerFacing(playerFacing);
            if(enemy.getType()==EnemyType::Anchor) velocity=movingSteadily ? sustainedVelocity : glm::vec3(0);
            if(enemy.getType()==EnemyType::Hatchling) permit=biteCooldown<=0;
            else if(enemy.getType()==EnemyType::Spawner)
                permit=ascensionCooldown<=0 && count(EnemyType::Hatchling)+2<=crystalCombat::HatchlingCap;
            else permit=permit && ascensionCooldown<=0;
        }
        enemy.setAttackContext(permit,velocity,bounds,ascensionActive && crossingCooldown<=0);
        enemy.update(deltaTime, playerPos, map);
        activeHeavy+=int(heavy(enemy))-int(before);
        for(const auto& action:enemy.actions()) {
            if(action.kind==EnemyAction::Kind::Windup) {
                if(action.type==EnemyType::Hatchling) {
                    biteCooldown=.32f;
                    continue;
                }
                if(isAscensionEnemy(action.type)) ascensionCooldown=crystalCombat::SpawnerWindup;
                if(action.type==EnemyType::Spawner) continue;
                if(action.type==EnemyType::Anchor) anchorIntroduced=true;
                if(action.type==EnemyType::Harrier) harrierIntroduced=true;
                if(action.type==EnemyType::ForkHound && ascensionActive && action.target!=playerPos)
                    crossingCooldown=2.25f;
                if(lateCrystal && action.type==EnemyType::HangingCenser) {
                    ++lateCenserWindups;
                    const auto offset=action.target-playerPos;
                    if(glm::length(glm::vec2(offset.x,offset.z))>5.f)
                        interceptCooldown=crystalCombat::InterceptSpacing;
                }
                heavyCooldown=spacing[pressureStage];
                lastHeavyId=enemy.getId();
            }
            if(action.kind==EnemyAction::Kind::Release && action.type==EnemyType::HangingCenser) ++activeHeavy;
        }
        pendingActions.insert(pendingActions.end(),enemy.actions().begin(),enemy.actions().end());
    }
    removeDeadEnemies();
    if(ascensionActive) hatchPairs(playerPos);
}

// Spawning can invalidate every reference into enemies. Resolve after the
// actor loop and emit one notification for each actual, independently owned ID.
void EnemyManager::hatchPairs(glm::vec3 player) {
    using namespace crystalCombat;
    const size_t actionCount=pendingActions.size();
    for(size_t i=0;i<actionCount;++i) {
        const auto& event=pendingActions[i];
        if(event.type!=EnemyType::Spawner || event.kind!=EnemyAction::Kind::Release) continue;
        const auto parent=std::find_if(enemies.begin(),enemies.end(),
                                       [&](const auto& e){return e.getId()==event.sourceId;});
        if(parent==enemies.end()) continue;
        const auto origin=event.target;
        const auto left=parent->getSweepStart(), right=parent->getSweepEnd();
        auto clear=[&](glm::vec3 site) {
            auto offset=site-player;offset.y=0;
            if(glm::length(offset)<SpawnClearance) return false;
            const auto bounds=AABB::fromCenterHalfSize(site+glm::vec3(0,HatchlingSize.y*.5f,0),HatchlingSize*.5f);
            return std::none_of(enemies.begin(),enemies.end(),[&](const auto& other) {
                return other.getId()!=event.sourceId && bounds.intersects(other.getAABB());
            });
        };
        if(count(EnemyType::Hatchling)+2>HatchlingCap || !clear(left) || !clear(right)) {
            pendingActions[i].kind=EnemyAction::Kind::Interrupt;
            continue;
        }
        // The child already on the leading shoulder gets the longer ambush.
        // The other closes in short rushes. Each keeps its job after a kill.
        const bool leftAhead=glm::dot(left-right,sustainedVelocity)>0;
        for(auto site:{left,right}) {
            addEnemy(EnemyType::Hatchling,site,HatchlingHp);
            enemies.back().setPackRole((site==left)==leftAhead ? Enemy::PackRole::Ambush : Enemy::PackRole::Dart);
            pendingActions.push_back({EnemyAction::Kind::Hatch,enemies.back().getId(),site,
                                      enemies.back().getHeading(),EnemyType::Hatchling,origin});
        }
    }
}

void EnemyManager::render(const glm::mat4& view, const glm::mat4& projection,
                           const glm::vec3& ambientLight,
                           const std::vector<MapRenderer::LightData>& lights) {
    if (!enemyShader || enemies.empty()) return;

    enemyShader->use();
    enemyShader->setMat4("view", view);
    enemyShader->setMat4("projection", projection);
    enemyShader->setVec3("ambientLight", ambientLight);
    enemyShader->setVec3("enemyColor", glm::vec3(1.0f, 0.25f, 0.05f));

    // Upload the same light array the map uses
    int numLights = std::min(static_cast<int>(lights.size()), 128);
    enemyShader->setInt("numLights", numLights);
    for (int i = 0; i < numLights; ++i) {
        std::string base = "lights[" + std::to_string(i) + "]";
        enemyShader->setVec3(base + ".position",  lights[i].position);
        enemyShader->setVec3(base + ".color",     lights[i].color);
        enemyShader->setFloat(base + ".intensity", lights[i].intensity);
        enemyShader->setFloat(base + ".range",     lights[i].range);
    }

    glBindVertexArray(boxVAO);

    for (const auto& enemy : enemies) {
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, enemy.getPosition());
        model = glm::scale(model, enemy.getAABB().getSize());

        enemyShader->setMat4("model", model);
        glDrawArrays(GL_TRIANGLES, 0, 36);
    }

    glBindVertexArray(0);
}

EnemyManager::BulletHitResult EnemyManager::checkBulletHit(
    const glm::vec3& prevPos, const glm::vec3& pos, int damage,float maxFraction,
    const uint32_t* ignored,size_t ignoredCount) {
    Enemy* nearest=nullptr; float fraction=maxFraction; bool gland=false;
    for(auto& enemy:enemies) {
        if(enemy.isDead()) continue;
        if(ignored && std::find(ignored,ignored+ignoredCount,enemy.getId())!=ignored+ignoredCount) continue;
        float t;
        bool weak;
        if(enemy.intersectShot(prevPos,pos,t,weak) && t<fraction) {
            nearest=&enemy;fraction=t;gland=weak;
        }
    }
    if(!nearest) return {};
    const int before=nearest->getHp();
    nearest->receiveShot(damage,gland);
    return {true,nearest->isDead(),nearest->getType(),nearest->getId(),glm::mix(prevPos,pos,fraction),
            nearest->getAABB().getCenter(),before-nearest->getHp(),fraction};
}

EnemyManager::BulletHitResult EnemyManager::damageEnemy(uint32_t id,int damage) {
    if(damage<=0) return {};
    for(auto& enemy:enemies) if(!enemy.isDead() && enemy.getId()==id) {
        const int before=enemy.getHp();
        const auto center=enemy.getAABB().getCenter();
        enemy.takeDamage(damage);
        return {true,enemy.isDead(),enemy.getType(),id,center,center,before-enemy.getHp(),0};
    }
    return {};
}

bool EnemyManager::displaceEnemy(uint32_t id,glm::vec3 displacement,const Map* map) {
    for(auto& enemy:enemies) if(enemy.getId()==id) return enemy.displace(displacement,map);
    return false;
}

float EnemyManager::getContactDps(const glm::vec3& playerPos) const {
    float total = 0.0f;
    for (const auto& enemy : enemies) {
        if (!enemy.isDead() && enemy.isTouchingPlayer(playerPos)) {
            total += CONTACT_DPS;
        }
    }
    return total;
}

bool EnemyManager::allEnemiesDead() const {
    for (const auto& enemy : enemies) {
        if (!enemy.isDead()) return false;
    }
    return true;
}

size_t EnemyManager::getLiveCount() const {
    size_t count = 0;
    for (const auto& enemy : enemies) {
        if (!enemy.isDead()) ++count;
    }
    return count;
}

std::vector<glm::vec3> EnemyManager::getEnemyPositions() const {
    std::vector<glm::vec3> positions;
    for (const auto& enemy : enemies) {
        if (!enemy.isDead()) positions.push_back(enemy.getPosition());
    }
    return positions;
}

void EnemyManager::clear() {
    enemies.clear();
    spawnedEnemyCount = 0;
    nextId=1;heavyCooldown=0;lastHeavyId=0;pressureStage=0;havePlayer=false;lastPlayer=filteredVelocity=glm::vec3(0);
    sustainedVelocity=glm::vec3(0);lateCenserWindups=0;interceptCooldown=0;
    ascensionActive=false;ascensionCooldown=biteCooldown=crossingCooldown=0;playerFacing={0,0,-1};
    anchorIntroduced=harrierIntroduced=false;
    pendingActions.clear();
}

void EnemyManager::removeDeadEnemies() {
    enemies.erase(
        std::remove_if(enemies.begin(), enemies.end(),
            [](const Enemy& e) { return e.isDead(); }),
        enemies.end()
    );
}

} // namespace silic2
