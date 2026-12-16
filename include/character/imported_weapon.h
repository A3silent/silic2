#pragma once
#include "character/weapon_asset.h"
#include "game/augment.h"
#include <memory>
namespace silic2 {
struct EmitterPose {
    Loadout variant=Loadout::Needler;
    float windup=0, heat=0, special=0, cooldown=0;
    float recoil=0, surge=0;
};
// Cached rigid mesh renderer with a private depth attachment. No world depth
// clearing, no sorting/uploading imported triangles in the combat frame loop.
class ImportedWeapon {
public:
    ImportedWeapon();
    ~ImportedWeapon();
    bool init(const WeaponAsset& asset, std::string& status);
    void prepare(Loadout variant);
    bool render(const glm::mat4& root, const glm::mat4& projection, float reticleContrast = 0.f,
                const EmitterPose& pose = {});
    glm::vec3 muzzlePosition(const glm::mat4& root) const;
    glm::vec3 muzzleDirection(const glm::mat4& root) const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
}
