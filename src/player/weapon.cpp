#include "player/weapon.h"
#include "enemy/enemy_manager.h"
#include "enemy/enemy_geometry.h"
#include <limits>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <algorithm>

namespace silic2 {

Weapon::Weapon()
    : bulletVAO(0), bulletVBO(0), glowVAO(0), glowVBO(0),
      fireCooldown(0.0f), fireRate(0.03f), bulletLightingEnabled(false) {
}

Weapon::~Weapon() {
    if (bulletVAO) {
        glDeleteVertexArrays(1, &bulletVAO);
    }
    if (bulletVBO) {
        glDeleteBuffers(1, &bulletVBO);
    }
    if (glowVAO) {
        glDeleteVertexArrays(1, &glowVAO);
    }
    if (glowVBO) {
        glDeleteBuffers(1, &glowVBO);
    }
}

void Weapon::init() {
    // Initialize bullet shaders
    try {
        bulletShader = std::make_unique<Shader>("res/shaders/bullet.vert", "res/shaders/bullet.frag");
        glowShader = std::make_unique<Shader>("res/shaders/glow.vert", "res/shaders/glow.frag");
    } catch (const std::exception& e) {
        std::cerr << "Failed to load shaders: " << e.what() << std::endl;
        throw;
    }
    
    setupBulletMesh();
    setupGlowMesh();
}

void Weapon::setupBulletMesh() {
    // Create elongated bullet mesh (rectangular box along Z axis)
    float bulletVertices[] = {
        // Front face
        -0.02f, -0.02f,  0.15f,  0.0f,  0.0f,  1.0f,
         0.02f, -0.02f,  0.15f,  0.0f,  0.0f,  1.0f,
         0.02f,  0.02f,  0.15f,  0.0f,  0.0f,  1.0f,
         0.02f,  0.02f,  0.15f,  0.0f,  0.0f,  1.0f,
        -0.02f,  0.02f,  0.15f,  0.0f,  0.0f,  1.0f,
        -0.02f, -0.02f,  0.15f,  0.0f,  0.0f,  1.0f,
        
        // Back face
        -0.02f, -0.02f, -0.15f,  0.0f,  0.0f, -1.0f,
         0.02f, -0.02f, -0.15f,  0.0f,  0.0f, -1.0f,
         0.02f,  0.02f, -0.15f,  0.0f,  0.0f, -1.0f,
         0.02f,  0.02f, -0.15f,  0.0f,  0.0f, -1.0f,
        -0.02f,  0.02f, -0.15f,  0.0f,  0.0f, -1.0f,
        -0.02f, -0.02f, -0.15f,  0.0f,  0.0f, -1.0f,
        
        // Left face
        -0.02f,  0.02f,  0.15f, -1.0f,  0.0f,  0.0f,
        -0.02f,  0.02f, -0.15f, -1.0f,  0.0f,  0.0f,
        -0.02f, -0.02f, -0.15f, -1.0f,  0.0f,  0.0f,
        -0.02f, -0.02f, -0.15f, -1.0f,  0.0f,  0.0f,
        -0.02f, -0.02f,  0.15f, -1.0f,  0.0f,  0.0f,
        -0.02f,  0.02f,  0.15f, -1.0f,  0.0f,  0.0f,
        
        // Right face
         0.02f,  0.02f,  0.15f,  1.0f,  0.0f,  0.0f,
         0.02f,  0.02f, -0.15f,  1.0f,  0.0f,  0.0f,
         0.02f, -0.02f, -0.15f,  1.0f,  0.0f,  0.0f,
         0.02f, -0.02f, -0.15f,  1.0f,  0.0f,  0.0f,
         0.02f, -0.02f,  0.15f,  1.0f,  0.0f,  0.0f,
         0.02f,  0.02f,  0.15f,  1.0f,  0.0f,  0.0f,
        
        // Top face
        -0.02f,  0.02f, -0.15f,  0.0f,  1.0f,  0.0f,
         0.02f,  0.02f, -0.15f,  0.0f,  1.0f,  0.0f,
         0.02f,  0.02f,  0.15f,  0.0f,  1.0f,  0.0f,
         0.02f,  0.02f,  0.15f,  0.0f,  1.0f,  0.0f,
        -0.02f,  0.02f,  0.15f,  0.0f,  1.0f,  0.0f,
        -0.02f,  0.02f, -0.15f,  0.0f,  1.0f,  0.0f,
        
        // Bottom face
        -0.02f, -0.02f, -0.15f,  0.0f, -1.0f,  0.0f,
         0.02f, -0.02f, -0.15f,  0.0f, -1.0f,  0.0f,
         0.02f, -0.02f,  0.15f,  0.0f, -1.0f,  0.0f,
         0.02f, -0.02f,  0.15f,  0.0f, -1.0f,  0.0f,
        -0.02f, -0.02f,  0.15f,  0.0f, -1.0f,  0.0f,
        -0.02f, -0.02f, -0.15f,  0.0f, -1.0f,  0.0f
    };
    
    glGenVertexArrays(1, &bulletVAO);
    glGenBuffers(1, &bulletVBO);
    
    glBindVertexArray(bulletVAO);
    glBindBuffer(GL_ARRAY_BUFFER, bulletVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(bulletVertices), bulletVertices, GL_STATIC_DRAW);
    
    // Position attribute
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    // Normal attribute
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    
    glBindVertexArray(0);
}

void Weapon::setupGlowMesh() {
    // Create a larger billboard quad for glow effect
    float glowVertices[] = {
        // Position          // Texture coordinates
        -0.5f, -0.5f, 0.0f,  0.0f, 0.0f,
         0.5f, -0.5f, 0.0f,  1.0f, 0.0f,
         0.5f,  0.5f, 0.0f,  1.0f, 1.0f,
         0.5f,  0.5f, 0.0f,  1.0f, 1.0f,
        -0.5f,  0.5f, 0.0f,  0.0f, 1.0f,
        -0.5f, -0.5f, 0.0f,  0.0f, 0.0f
    };
    
    glGenVertexArrays(1, &glowVAO);
    glGenBuffers(1, &glowVBO);
    
    glBindVertexArray(glowVAO);
    glBindBuffer(GL_ARRAY_BUFFER, glowVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(glowVertices), glowVertices, GL_STATIC_DRAW);
    
    // Position attribute
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    // Texture coordinate attribute
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    
    glBindVertexArray(0);
}

WeaponUpdateResult Weapon::update(float deltaTime, const Map* map, EnemyManager* enemies) {
    WeaponUpdateResult result;

    // Update fire cooldown
    if (fireCooldown > 0.0f) {
        fireCooldown -= deltaTime;
    }
    
    // At 195 m/s, skipping the first 20 ms can skip several metres of
    // enemies and cover at high refresh rates. Keep legacy map timing intact.
    const bool crystal=deltaTime>0 && map && map->getEnvironmentPreset()==EnvironmentPreset::ForestCrystal &&
        map->getArenaLayout().encounterProfile==EncounterProfile::CrystalSurvival && map->getSpatialWorld();
    for (auto it = bullets.begin(); it != bullets.end(); ) {
        if (crystal && !it->cameraCentered && it->lifetime==0) {
            // The offset muzzle itself may be beyond a slanted or thin wall.
            // This short check only tests cover, leaving the shot path intact.
            const auto cover=map->getSpatialWorld()->raycast(it->firingEye,it->position);
            if (cover.hit) {
                if (bulletLightingEnabled) createImpactLight(cover.position, it->color, it->intensity);
                it=bullets.erase(it);
                continue;
            }
        }
        it->update(deltaTime);
        
        if (!crystal && !it->cameraCentered && it->lifetime<=.02f) {
            ++it;
            continue;
        }
        const float wallFraction = firstWallFraction(*it, map);
        const bool hitWall = wallFraction <= 1.0f;
        bool hitEnemy = false;
        if (enemies) {
            const auto hitResult = enemies->checkBulletHit(it->prevPosition, it->position, 1, wallFraction);
            hitEnemy = hitResult.hit;
            if (hitResult.hit) {
                ++result.hits;
            }
            if (hitResult.killed) {
                ++result.kills;
                result.killedEnemyTypes.push_back(hitResult.enemyType);
            }
        }

        if (hitWall && !hitEnemy && bulletLightingEnabled) {
            createImpactLight(glm::mix(it->prevPosition, it->position, wallFraction), it->color, it->intensity);
        }
        if (hitWall || hitEnemy) {
            it = bullets.erase(it);
        } else if (!it->isAlive()) {
            // Bullet timeout
            it = bullets.erase(it);
        } else {
            ++it;
        }
    }
    
    // Update impact lights
    for (auto& light : impactLights) {
        light.update(deltaTime);
    }
    
    // Clean up dead lights
    cleanupDeadLights();
    return result;
}

void Weapon::cleanupDeadBullets() {
    bullets.erase(
        std::remove_if(bullets.begin(), bullets.end(),
            [](const Bullet& b) { return !b.isAlive(); }),
        bullets.end()
    );
}

void Weapon::cleanupDeadLights() {
    impactLights.erase(
        std::remove_if(impactLights.begin(), impactLights.end(),
            [](const ImpactLight& l) { return !l.isAlive(); }),
        impactLights.end()
    );
}

float Weapon::firstWallFraction(const Bullet& bullet, const Map* map) const {
    float nearest = std::numeric_limits<float>::infinity();
    if (!map) return nearest;
    if (auto world = map->getSpatialWorld()) {
        const auto hit = world->raycast(bullet.prevPosition, bullet.position);
        return hit.hit ? hit.fraction : nearest;
    }
    for (const auto& brush : map->getBrushes()) {
        if (brush.vertices.empty()) continue;
        float fraction;
        if (enemyGeometry::segment(bullet.prevPosition, bullet.position, enemyGeometry::bounds(brush), fraction))
            nearest = std::min(nearest, fraction);
    }
    return nearest;
}

void Weapon::createImpactLight(const glm::vec3& position, const glm::vec3& color, float intensity) {
    impactLights.emplace_back(position, color, intensity);

}

Bullet Weapon::createBullet(const Camera& camera, bool centeredAim, float speed) {
    // Get camera position and direction
    glm::vec3 cameraPos = camera.getPosition();
    glm::vec3 cameraFront = camera.getFront();
    glm::vec3 cameraRight = camera.getRight();
    glm::vec3 cameraUp = camera.getUp();
    
    // Calculate bullet start position (slight visual offset from gun)
    glm::vec3 bulletStartPos = cameraPos;
    bulletStartPos += cameraFront * 0.3f;
    bulletStartPos += cameraRight * 0.2f;
    bulletStartPos -= cameraUp * 0.15f;

    // Aim toward crosshair (point on camera center line 100 units out)
    // This converges the bullet to screen center regardless of spawn offset
    glm::vec3 aimPoint = cameraPos + cameraFront * 100.0f;
    glm::vec3 bulletDirection = glm::normalize(aimPoint - bulletStartPos);
    
    // ADS has no lateral muzzle parallax and starts at the eye, so even a wall
    // closer than the old .3m muzzle offset remains in the swept collision path.
    if(centeredAim) { bulletStartPos=cameraPos;bulletDirection=cameraFront; }
    // Create new bullet
    Bullet bullet(bulletStartPos, bulletDirection, speed);
    bullet.firingEye = cameraPos;
    bullet.cameraCentered = centeredAim;
    return bullet;
}

bool Weapon::fire(const Camera& camera, bool centeredAim) {
    if (fireCooldown > 0.0f) {
        return false;
    }
    bullets.push_back(createBullet(camera, centeredAim, 195.0f));
    
    // Reset cooldown time
    fireCooldown = fireRate;
    return true;
}

void Weapon::reset() {
    bullets.clear();
    impactLights.clear();
    fireCooldown = 0.0f;
}

void Weapon::render(const glm::mat4& view, const glm::mat4& projection) {
    if (bullets.empty()) {
        return;
    }
    
    GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
    const float projectionPixels=.5f*viewport[3]*std::abs(projection[1][1]);
    // First render glow (behind bullets, using blending)
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE); // Additive blending
    glDepthMask(GL_FALSE); // Disable depth buffer writing
    
    glowShader->use();
    glowShader->setMat4("view", view);
    glowShader->setMat4("projection", projection);
    
    glBindVertexArray(glowVAO);
    
    // Render glow for each bullet
    for (const auto& bullet : bullets) {
        float glowSize=.8f;
        if(bullet.cameraCentered) {
            const float depth=-(view*glm::vec4(bullet.position,1)).z;
            if(depth<=.1f)continue;
            // A centered .8m billboard can fill the reflex sight. Limit only ADS
            // glow to 3 internal pixels; distant glow naturally reaches its old size.
            glowSize=std::min(glowSize,3.f*depth/std::max(projectionPixels,1.f));
        }
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, bullet.position);
        
        // Billboard effect - always face camera
        glm::vec3 cameraRight = glm::vec3(view[0][0], view[1][0], view[2][0]);
        glm::vec3 cameraUp = glm::vec3(view[0][1], view[1][1], view[2][1]);
        
        model[0] = glm::vec4(cameraRight * glowSize, 0.0f); // Glow size
        model[1] = glm::vec4(cameraUp * glowSize, 0.0f);
        model[2] = glm::vec4(0.0f, 0.0f, glowSize, 0.0f);
        
        glowShader->setMat4("model", model);
        glowShader->setVec3("glowColor", bullet.color);
        glowShader->setFloat("intensity", bullet.intensity * 0.5f);
        
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }
    
    glBindVertexArray(0);
    
    // Restore depth writing and blend mode
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    
    // Then render bullet bodies
    bulletShader->use();
    bulletShader->setMat4("view", view);
    bulletShader->setMat4("projection", projection);
    
    glBindVertexArray(bulletVAO);
    
    // Render each bullet
    for (const auto& bullet : bullets) {
        // Calculate bullet model matrix
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, bullet.position);
        
        // Rotate according to bullet direction
        glm::vec3 forward = bullet.direction;
        glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);
        if (glm::abs(glm::dot(forward, up)) > 0.99f) {
            up = glm::vec3(1.0f, 0.0f, 0.0f);
        }
        glm::vec3 right = glm::normalize(glm::cross(up, forward));
        up = glm::cross(forward, right);
        
        glm::mat4 rotation = glm::mat4(1.0f);
        rotation[0] = glm::vec4(right, 0.0f);
        rotation[1] = glm::vec4(up, 0.0f);
        rotation[2] = glm::vec4(-forward, 0.0f);
        
        model = model * rotation;
        // The base mesh is 0.3m long; stretch only its local flight axis.
        model = glm::scale(model, glm::vec3(1.0f, 1.0f, bullet.length / 0.3f));
        if(bullet.cameraCentered) {
            const float depth=-(view*glm::vec4(bullet.position,1)).z;
            if(depth<=.1f)continue;
            const float widthScale=std::min(1.f,2.f*depth/std::max(.04f*projectionPixels,.001f));
            model=glm::scale(model,glm::vec3(widthScale,widthScale,1.f));
        }
        
        // Set shader parameters
        bulletShader->setMat4("model", model);
        bulletShader->setVec3("bulletColor", bullet.color);
        bulletShader->setFloat("intensity", bullet.intensity);
        
        // Draw bullet
        glDrawArrays(GL_TRIANGLES, 0, 36);
    }
    
    glBindVertexArray(0);
}

std::vector<std::pair<glm::vec3, glm::vec3>> Weapon::getActiveLights() const {
    std::vector<std::pair<glm::vec3, glm::vec3>> lights;
    
    // If bullet lighting is disabled, just return empty list (but bullet glows still show)
    if (!bulletLightingEnabled) {
        return lights;
    }
    
    // Add bullet light sources
    for (const auto& bullet : bullets) {
        lights.emplace_back(bullet.getLightPosition(), bullet.getLightColor());
    }
    
    // Add impact lights
    for (const auto& impact : impactLights) {
        // Use fading intensity
        glm::vec3 fadedColor = impact.color * impact.getFadedIntensity();
        lights.emplace_back(impact.position, fadedColor);
    }
    
    return lights;
}

} // namespace silic2
