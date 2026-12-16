#pragma once

#include <vector>
#include <memory>
#include <string_view>
#include <glad/glad.h>
#include <glm/glm.hpp>
#include "enemy/enemy.h"
#include "engine/map.h"
#include "engine/map_renderer.h"

namespace silic2 {

class Shader;
struct ShardView;

class EnemyManager {
public:
    struct BulletHitResult {
        bool hit = false;
        bool killed = false;
        EnemyType enemyType = EnemyType::Unknown;
        uint32_t id = 0;
        glm::vec3 position{}, center{};
        int damage = 0;
        float fraction = 0;
    };

    EnemyManager();
    ~EnemyManager();

    // Call once after OpenGL is ready
    void init();

    // Spawn enemies from all enemy_spawn entities in the map
    void spawnFromMap(const Map& map);

    bool spawn(EnemyType type,const glm::vec3& position);
    // Only the explicit Crystal stress replay may add the eight load-test actors.
    bool spawnCrystalStressChaser(std::string_view acceptanceMode,const glm::vec3& position);
    void setArenaEnabled(bool enabled);
    void setArenaDefinition(std::shared_ptr<const ArenaDefinition> definition);
    void setAscension(bool enabled);
    void setPlayerFacing(glm::vec3 direction);
    // A hint for the next brood only. Pickups and their lifetime stay in Ascension.
    void setShardSites(const std::vector<ShardView>& shards);
    void setPressureStage(unsigned stage) { pressureStage=std::min(stage,4u); }
    size_t count(EnemyType type) const;
    const std::vector<EnemyAction>& actions() const { return pendingActions; }

    void update(float deltaTime, const glm::vec3& playerPos, const Map* map,const AABB* playerBounds=nullptr,size_t inFlightVolleys=0);

    // Render all live enemies with the same point-light pipeline as the map
    void render(const glm::mat4& view, const glm::mat4& projection,
                const glm::vec3& ambientLight,
                const std::vector<MapRenderer::LightData>& lights);

    // Tests the swept bullet segment and reports the single affected enemy.
    BulletHitResult checkBulletHit(const glm::vec3& prevPos, const glm::vec3& pos, int damage,float maxFraction=2,
                                   const uint32_t* ignored=nullptr,size_t ignoredCount=0);
    // Area effects neither pierce cover nor count as precise weak-point hits.
    // The caller checks visibility before selecting an enemy by ID.
    BulletHitResult damageEnemy(uint32_t id,int damage);
    bool displaceEnemy(uint32_t id,glm::vec3 displacement,const Map* map);

    // Returns total contact damage per second from all touching enemies
    float getContactDps(const glm::vec3& playerPos) const;

    bool allEnemiesDead() const;
    bool hasSpawnedEnemies() const { return spawnedEnemyCount > 0; }
    size_t getLiveCount()  const;
    size_t getTotalCount() const { return spawnedEnemyCount; }

    // Returns XZ positions of all live enemies (used by minimap)
    std::vector<glm::vec3> getEnemyPositions() const;

    const std::vector<Enemy>& getEnemies() const { return enemies; }

    void clear();

private:
    std::vector<Enemy> enemies;
    std::unique_ptr<Shader> enemyShader;
    GLuint boxVAO = 0;
    GLuint boxVBO = 0;
    size_t spawnedEnemyCount = 0;
    uint32_t nextId=1;
    float heavyCooldown=0;
    unsigned pressureStage=0;
    uint32_t lastHeavyId=0;
    glm::vec3 lastPlayer{}, filteredVelocity{};
    bool havePlayer=false;
    // Late Crystal volleys occasionally intercept sustained movement. Keep the
    // cadence shared across the group so concurrent censers cannot all lead.
    glm::vec3 sustainedVelocity{};
    unsigned lateCenserWindups=0;
    float interceptCooldown=0;
    bool arenaEnabled=false;
    bool ascensionActive=false;
    glm::vec3 playerFacing{0,0,-1};
    float ascensionCooldown=0, biteCooldown=0, crossingCooldown=0;
    bool anchorIntroduced=false, harrierIntroduced=false;
    std::shared_ptr<const ArenaDefinition> arenaDefinition;
    std::vector<EnemyAction> pendingActions;

    void setupBoxMesh();
    void addEnemy(EnemyType type,const glm::vec3& position,int hp);
    void hatchPairs(glm::vec3 player);
    void removeDeadEnemies();

    static constexpr int ChaserHp = 6;
    static constexpr float CONTACT_DPS = 20.0f; // HP/s per touching enemy
};

} // namespace silic2
