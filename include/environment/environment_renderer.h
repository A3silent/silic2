#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <glad/glad.h>
#include <glm/glm.hpp>
#include "environment/environment_scene.h"

namespace silic2 {
class Shader;
class ShardField;
struct AscensionView;
// Visual-only arena presentation. Time is supplied by the simulation: no wall clock,
// collision mutation, file I/O during combat, or gameplay RNG consumption.
class EnvironmentRenderer {
public:
    explicit EnvironmentRenderer(const EnvironmentScene& scene);
    ~EnvironmentRenderer();
    EnvironmentRenderer(const EnvironmentRenderer&) = delete;
    EnvironmentRenderer& operator=(const EnvironmentRenderer&) = delete;
    void reset();
    void setTime(float seconds);
    void setObservationState(float progress, bool complete);
    void setAscension(const AscensionView* view);
    void consumeAscension(const AscensionView& view, std::uint64_t lastCueId);
    void setRiftWarnings(const std::vector<float>& progress);
    void setParticleCount(std::size_t count);
    float transformation() const;
    float time() const { return seconds_; }
    std::size_t particleCount() const { return particleCount_; }
    const std::vector<float>& warnings() const { return warnings_; }
    const EnvironmentScene& scene() const { return scene_; }
    void setMapUniforms(Shader& shader) const;
    void renderSky(const glm::mat4& view, const glm::mat4& projection);
    void renderDetails(const glm::mat4& view, const glm::mat4& projection);
private:
    EnvironmentScene scene_;
    std::unique_ptr<Shader> sky_, crystal_, particles_;
    std::unique_ptr<ShardField> shards_;
    std::unique_ptr<Shader> shardShader_;
    GLuint shardVao_ = 0, shardVbo_ = 0;
    GLuint emptyVao_ = 0, crystalVao_ = 0, crystalVbo_ = 0;
    GLsizei crystalVertices_ = 0;
    std::size_t particleCount_ = 256;
    float seconds_ = 0;
    float observationProgress_ = 0.f;
    bool observationComplete_ = false;
    void setObservatoryUniforms(Shader& shader) const;
    std::vector<float> warnings_;
    void buildCrystals();
    void renderShards(const glm::mat4& view,const glm::mat4& projection);
};
}
