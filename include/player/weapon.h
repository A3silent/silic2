#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <memory>
#include <array>
#include "engine/shader.h"
#include "engine/camera.h"
#include "engine/map.h"
#include "game/gameplay_types.h"

namespace silic2 {

class EnemyManager; // forward declaration
class Ascension;
class Riftspine;
struct AscensionInput;
struct AscensionSalvo;

struct WeaponUpdateResult {
    int hits = 0;
    int kills = 0;
    std::vector<EnemyType> killedEnemyTypes;
    int shots = 0;
    float heal = 0, selfDamage = 0;
    glm::vec3 impulse{0};
};

struct Bullet {
    glm::vec3 position;
    glm::vec3 prevPosition;  // Position last frame — used for swept collision
    glm::vec3 firingEye;     // Original eye for checking cover before an offset muzzle.
    glm::vec3 velocity;
    glm::vec3 direction;
    bool cameraCentered = false; // ADS sweeps from the eye immediately, without muzzle grace.
    float lifetime;
    float maxLifetime;
    float speed;
    glm::vec3 color;
    float intensity;
    float length;  // Visual length in meters; collision remains a swept point.

    // Absent for the classic path. A salvo shares one accuracy credit and split.
    std::shared_ptr<AscensionSalvo> salvo;
    std::array<uint32_t, 8> pierced{};
    int piercedCount = 0, remaining = 0, damage = 1;
    unsigned generation = 0, pellet = 0;
    bool reflected = false, fragment = false, piercedCore = false;

    Bullet(const glm::vec3& pos, const glm::vec3& dir, float spd = 50.0f)
        : position(pos), prevPosition(pos), firingEye(pos), direction(glm::normalize(dir)),
          lifetime(0.0f), maxLifetime(3.0f), speed(spd),
          color(0.12f, 0.30f, 0.42f), intensity(2.0f), length(0.75f) {  // Crystal blue after emission/rim intensity
        velocity = direction * speed;
    }

    void update(float deltaTime) {
        prevPosition = position;
        position += velocity * deltaTime;
        lifetime += deltaTime;
    }
    
    bool isAlive() const {
        return lifetime < maxLifetime;
    }
    
    // Get bullet data as light source
    glm::vec3 getLightPosition() const {
        return position;
    }
    
    glm::vec3 getLightColor() const {
        return color * intensity;
    }
    
    float getLightRange() const {
        return 3.0f; // Light range
    }
};

// Impact light effect structure
struct ImpactLight {
    glm::vec3 position;
    glm::vec3 color;
    float intensity;
    float lifetime;     // Remaining lifetime
    float maxLifetime;  // Maximum lifetime (for fading)
    
    ImpactLight(const glm::vec3& pos, const glm::vec3& col, float intens) 
        : position(pos), color(col), intensity(intens),
          lifetime(0.2f), maxLifetime(0.2f) {}
    
    void update(float deltaTime) {
        lifetime -= deltaTime;
    }
    
    bool isAlive() const {
        return lifetime > 0.0f;
    }
    
    // Get faded intensity
    float getFadedIntensity() const {
        return intensity * (lifetime / maxLifetime);
    }
};

class Weapon {
public:
    Weapon();
    ~Weapon();
    
    void init();
    WeaponUpdateResult update(float deltaTime, const Map* map,
                              EnemyManager* enemies = nullptr);
    WeaponUpdateResult updateAscension(float deltaTime, const Map* map, EnemyManager* enemies,
                                        Ascension& run, const Camera& camera,
                                        const AscensionInput& input, Riftspine* rift = nullptr);
    void render(const glm::mat4& view, const glm::mat4& projection);
    
    // Hip fire retains its muzzle offset; ADS originates on the camera center ray.
    bool fire(const Camera& camera, bool centeredAim = false);
    void reset();
    
    // Get active bullets' light source data
    std::vector<std::pair<glm::vec3, glm::vec3>> getActiveLights() const;
    
    // Get active bullet count
    size_t getActiveBulletCount() const { return bullets.size(); }
    const std::vector<Bullet>& getBullets() const { return bullets; }
    size_t getActiveImpactLightCount() const { return impactLights.size(); }
    
    // Control bullet lighting effects toggle
    void setBulletLightingEnabled(bool enabled) { bulletLightingEnabled = enabled; }
    bool isBulletLightingEnabled() const { return bulletLightingEnabled; }

private:
    std::vector<Bullet> bullets;
    std::vector<ImpactLight> impactLights;
    std::unique_ptr<Shader> bulletShader;
    std::unique_ptr<Shader> glowShader;
    
    // Bullet mesh data
    unsigned int bulletVAO, bulletVBO;
    // Glow mesh data
    unsigned int glowVAO, glowVBO;
    
    void setupBulletMesh();
    void setupGlowMesh();
    void cleanupDeadBullets();
    void cleanupDeadLights();
    static Bullet createBullet(const Camera& camera, bool centeredAim, float speed);
    float firstWallFraction(const Bullet& bullet, const Map* map) const;
    void createImpactLight(const glm::vec3& position, const glm::vec3& color, float intensity);
    
    // Fire cooldown
    float fireCooldown;
    float fireRate;
    
    // Bullet lighting effects toggle
    bool bulletLightingEnabled;
};

} // namespace silic2
