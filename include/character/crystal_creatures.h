#pragma once

#include <array>
#include <memory>
#include <vector>
#include <glm/glm.hpp>

namespace silic2 {
struct CharacterView;
struct RiftspineRig;
class Shader;

// Mirrors the midpoint crossings in Enemy::updateStrike. Ground warnings and
// wing lights must retire together, even across a long frame.
int pendingSweepSection(float attackProgress);

// Each species is one immutable vertex stream. One palette of rigid transforms
// articulates all its pieces in a single draw per animal.
class CrystalCreatures {
public:
    CrystalCreatures();
    ~CrystalCreatures();
    bool init();
    void draw(const glm::mat4& view, const glm::mat4& projection,
              const std::vector<CharacterView>& characters, float time,
              const RiftspineRig* rift=nullptr);
private:
    struct Range { int first = 0, count = 0; };
    struct MinionInstance {
        glm::vec4 feetAndSinYaw, pose;
        float hit;
    };
    std::array<Range, 10> ranges{};
    std::array<std::vector<MinionInstance>, 2> minions;
    std::unique_ptr<Shader> shader;
    std::unique_ptr<Shader> minionShader;
    unsigned int vao = 0, buffer = 0, instanceBuffer = 0;
    int minionProjection = -1, minionSpecies = -1;
    int projectionLocation = -1, poseLocation = -1, rootLocation = -1;
    int attackLocation = -1, hitLocation = -1, marksLocation = -1;
};
}
