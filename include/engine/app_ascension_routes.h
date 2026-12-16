#pragma once

#include "game/ascension.h"
#include <array>
#include <cstddef>
#include <cstdint>

namespace silic2 {

// Exists only while explicitly replaying an ascension-* acceptance route.
struct AscensionReplay {
    enum class Step {
        Ready, Scatter, Rail, Needler, Endless, Ascension, Start, Earn, Open,
        Redraw, Exhausted, LostFocus, Refocus, Bank, Reopen, Click, Pause,
        Resume, Die, Locked, Retry, Reearn, Keyboard, RetryRedraw, Picked,
        RefocusCombat, HoldFire, Overheat, Burn, Cool, DieAgain,
        NewSeed, DieForClick, ClickRetry, PauseMenu, Menu, ReadySeed, Exit
    } step=Step::Ready;
    int frame=0, entered=0, draftFrames=0;
    bool complete=false, started=false;
    bool riftBurst=false;
    uint64_t previousSeed=0, frozenAudio=0;
    float frozenSeconds=0, frozenProgress=0, frozenHp=0, frozenTtl=0;
    int frozenShots=0, frozenEnemies=0;
    glm::vec2 cursor{-1,-1};
    glm::vec3 frozenFeet{};
    Offers first{}, redrawn{};
    float nextAbility=0, nextSlide=0, nextRoll=0, eclipseSince=-1;
    float pickupFollow=-1, slideFollow=-1, shardsFollow=-1;
    float heldSince=0, warnedAt=0, burnedAt=0, hpBeforeBurn=0;
    int shotsBeforeHeat=0, shotsAtBurn=0;
    std::array<int,static_cast<size_t>(EnemyType::Count)> windups{};
};
}
