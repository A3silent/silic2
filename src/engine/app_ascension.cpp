#include "engine/app.h"
#include "audio/audio_system.h"
#include "character/character_presentation.h"
#include "enemy/enemy_manager.h"
#include "engine/camera.h"
#include "engine/map_renderer.h"
#include "game/run_controller.h"
#include "game/seed_service.h"
#include "player/player.h"
#include "player/weapon.h"
#include <algorithm>
#include <sstream>
#include <stdexcept>

namespace silic2 {
namespace {
int choiceSlot(Control button) {
    switch (button) {
        case Control::One: return 0;
        case Control::Two: return 1;
        case Control::Three: return 2;
        default: return -1;
    }
}

uint64_t nextSeed(uint64_t seed) {
    // Replaying an explicit sequence of N presses is deterministic too.
    const auto next=SeedService::deriveSeed(seed,"ascension.next");
    return next==seed ? seed+1 : next;
}

void writeOffers(std::ostream& out,const Offers& cards) {
    out<<"[\""<<toString(cards[0])<<"\",\""<<toString(cards[1])<<"\",\""<<toString(cards[2])<<"\"]";
}
}

void App::startSelectedRun() {
    if (runController->state().active || !runController->startNewRun(selectedSeed,currentMapFile))
        throw std::runtime_error("Cannot start the selected Crystal run");
    resetRuntimeState();
    setState(GameState::PLAYING);
    audio->play(AudioCue::UiConfirm,{},0,false);
}

bool App::openDraft() {
    if (!ascensionMode || gameState!=GameState::PLAYING || !focused || !ascension.openDraft()) return false;
    consumeAscensionCues();
    input.consumePending();
    setState(GameState::PAUSED);
    return true;
}

bool App::chooseAugment(int index) {
    if (!ascensionMode || gameState!=GameState::PAUSED || !focused || !ascension.view().drafting) return false;
    const auto offers=ascension.view().offers;
    if (index<0 || index>2 || !ascension.choose(index)) return false;
    input.consumePending();
    setState(GameState::PLAYING);
    consumeAscensionCues(&offers);
    return true;
}

bool App::handleAscensionPress(Control button) {
    if (!focused) return true;
    const int slot=button==Control::Fire ? input.selectedCard() : choiceSlot(button);
    if (gameState==GameState::READY) {
        if (button==Control::Enter) {
            startSelectedRun();
            return true;
        }
        if (button==Control::SwitchMode) {
            ascensionMode=!ascensionMode;
            // Swapping banks clears the ambient voice, including at the title.
            audio->setAscensionMix(ascensionMode);
            audio->play(AudioCue::CrystalAmbience,{},0,false,.5f);
        }
        else if (button==Control::NewSeed) selectedSeed=nextSeed(selectedSeed);
        else if (ascensionMode && slot>=0) selectedLoadout=static_cast<Loadout>(slot);
        else return false;
        // Changing the preview must not advance run_index or the combat clock.
        if (ascensionMode) ascension.reset(selectedSeed,selectedLoadout);
        else ascension.clear();
        audio->play(AudioCue::UiSelect,{},0,false);
        return true;
    }
    if (gameState==GameState::PLAYER_DEAD || gameState==GameState::ROOM_CLEARED) {
        if (button!=Control::Retry && button!=Control::Fire && button!=Control::NewSeed) return false;
        if (stateTimer>=1.f) {
            if (button==Control::NewSeed) selectedSeed=nextSeed(selectedSeed);
            input.consumePending();
            startSelectedRun();
        }
        return true;
    }
    if (!ascensionMode) return false;
    if (gameState==GameState::PLAYING && button==Control::Draft) {
        openDraft();
        return true;
    }
    if (gameState!=GameState::PAUSED || !ascension.view().drafting) return false;
    // Draft input is modal, including the click which brings a window to front.
    if (draftFocusGuard) return true;
    if (button==Control::Escape) {
        const auto offers=ascension.view().offers;
        if (ascension.bankDraft()) {
            input.consumePending();
            setState(GameState::PLAYING);
            consumeAscensionCues(&offers);
        }
    } else if (button==Control::Retry) {
        if (ascension.reroll()) {
            input.consumePending();
            consumeAscensionCues();
        }
    } else if (slot>=0) {
        chooseAugment(slot);
    }
    return true;
}

WeaponUpdateResult App::updateAscensionWeapon(float dt) {
    auto& controls=ascensionInput;
    controls.feet=player->getPosition();
    controls.hp=player->getHp();
    controls.maxHp=player->getMaxHp();
    controls.airborne=!player->isOnGround();
    controls.sliding=player->getState()==PlayerState::SLIDING;
    controls.rolling=player->getState()==PlayerState::ROLLING;
    controls.aimed=aimHeld || aim.blend()>0;
    auto result=weapon->updateAscension(dt,currentMap.get(),enemyManager.get(),ascension,*camera,controls,&riftspine);
    for (int i=0;i<result.shots;++i) {
        runController->stats().recordShot();
        characters->onPrimaryShot();
    }
    const float healed=player->heal(result.heal);
    if (healed>0) runController->stats().recordHealing(healed);
    const float burn=result.selfDamage>0
        ? applyDamage(result.selfDamage,DamageSource::SelfDamage,camera->getPosition()) : 0.f;
    ascension.recordVitals(healed,burn);
    consumeAscensionCues();
    return result;
}

void App::consumeAscensionCues(const Offers* previous) {
    using Kind=AscensionCueKind;
    const auto& v=ascension.view();
    const auto& stats=runController->stats().snapshot();
    // Both consumers see the same unconsumed range, including the empty frame
    // that cancels a charge or clears a presentation layer.
    audio->consumeAscension(v,lastAscensionCue);
    if (mapRenderer) mapRenderer->consumeAscension(v,lastAscensionCue);
    for (const auto& cue:v.cues) {
        if (cue.id<=lastAscensionCue) continue;
        lastAscensionCue=cue.id;
        characters->emitAscension(cue);
        if (cue.kind==Kind::Pick) pickAge=0;
        if (cue.kind==Kind::Pickup || cue.kind==Kind::SlidePickup) {
            pickupAge=0;
            slidePickup=cue.kind==Kind::SlidePickup;
        }
        const bool selection=cue.kind==Kind::Open || cue.kind==Kind::Bank ||
                             cue.kind==Kind::Reroll || cue.kind==Kind::Pick;
        // Ordinary runs retain progression decisions and a compact final summary.
        if (!ascReplay && !selection && cue.kind!=Kind::Reward) continue;
        ascensionLog<<"{\"event\":\""<<toString(cue.kind)<<"\",\"run_index\":"<<stats.runIndex
                    <<",\"seed\":"<<stats.seed<<",\"loadout\":\""<<toString(v.loadout)
                    <<"\",\"seconds\":"<<stats.runTime<<",\"id\":"<<cue.id<<",\"value\":"<<cue.value
                    <<",\"enemy_id\":"<<cue.enemyId<<",\"augment\":\""
                    <<(cue.augment==Augment::Count ? "" : toString(cue.augment))
                    <<"\",\"picks\":"<<v.picks<<",\"pending\":"<<v.pending
                    <<",\"rerolls\":"<<v.stats.rerolls<<",\"charge\":"<<v.charge;
        if (selection) {
            ascensionLog<<",\"offered\":";
            writeOffers(ascensionLog,previous ? *previous : v.offers);
            if (cue.kind==Kind::Pick) ascensionLog<<",\"picked\":\""<<toString(v.stats.choices.at(v.picks-1))<<"\"";
        }
        ascensionLog<<"}\n";
    }
}

bool App::cleanAscension() const {
    const auto& v=ascension.view();
    const auto& s=v.stats;
    return v.rules && !riftspine.view().active && riftspine.stats().warnings==0 &&
           pickupAge==99.f && !slidePickup &&
           v.loadout==selectedLoadout && v.pending==0 && v.picks==0 && v.xp==0 &&
           v.rerolls==1 && !v.drafting && v.charge==v.rules->startCharge && v.flow==0 &&
           v.specialCooldown==0 && v.heat==0 && v.windup==0 && !v.specialWindup && !v.airJump &&
           !v.eclipse && !v.overheated && v.movementScale==1 && v.shards.empty() &&
           v.marks.empty() && v.cues.empty() && v.levels==BuildLevels{} &&
           s.shots==0 && s.hits==0 && s.kills==0 && s.damage==0 && s.specials==0 &&
           s.dropped==0 && s.collected==0 && s.expired==0 && s.slideCollected==0 &&
           s.derived==0 && s.suppressed==0 && s.rerolls==0 && s.healed==0 && s.selfDamage==0 &&
           std::all_of(s.effects.begin(),s.effects.end(),[](const auto& effect){
               return effect.triggers==0 && effect.damage==0 && effect.kills==0;
           });
}

void App::logProgressState() {
    const auto& v=ascension.view();
    acceptanceLog<<",\"ascension_clean\":"<<(cleanAscension() && v.elapsed==0 ? "true":"false")
                 <<",\"picks\":"<<v.picks<<",\"pending\":"<<v.pending<<",\"shards\":"<<v.shards.size()
                 <<",\"charge\":"<<v.charge<<",\"draft\":"<<(v.drafting?"true":"false")
                 <<",\"cues\":"<<v.cues.size()<<",\"specials\":"<<v.stats.specials
                 <<",\"xp\":"<<v.xp<<",\"progress_seconds\":"<<v.elapsed
                 <<",\"rift_passes\":"<<riftspine.stats().warnings
                 <<",\"rift_active\":"<<(riftspine.view().active?"true":"false");
}

void App::selectBenchmarkAugment() {
    // The real-time benchmark must keep measuring through upgrades. No menu
    // pause or state transition is inserted into its three 210-second samples.
    if (!ascension.openDraft()) throw std::runtime_error("Earned upgrade unavailable in benchmark");
    consumeAscensionCues();
    const auto cards=ascension.view().offers;
    if (!ascension.choose(ascension.view().picks%3))
        throw std::runtime_error("Ineligible Ascension benchmark choice");
    consumeAscensionCues(&cards);
}

std::string App::formatRunResult() const {
    auto row=runController->stats().formatRunResult();
    if (!ascensionMode) return row;
    const auto& v=ascension.view();
    const auto& stats=v.stats;
    int live=0;
    for (const auto& shard:v.shards) live+=shard.count;
    std::ostringstream out;
    row.pop_back(); // Append the build to the same run_end object.
    const auto& r=riftspine.stats();
    out<<row<<",\"riftspine\":{\"warnings\":"<<r.warnings<<",\"waves\":"<<r.waves
       <<",\"interruptions\":"<<r.interruptions<<",\"strikes\":"<<r.strikes
       <<",\"core_hits\":"<<r.coreHits<<",\"core_damage\":"<<r.coreDamage<<"}"
       <<",\"loadout\":\""<<toString(v.loadout)<<"\",\"ascension\":{\"picks\":"<<v.picks
       <<",\"pending\":"<<v.pending<<",\"xp\":"<<v.xp<<",\"charge\":"<<v.charge
       <<",\"rerolls\":"<<stats.rerolls<<",\"specials\":"<<stats.specials
       <<",\"damage\":"<<stats.damage<<",\"derived\":"<<stats.derived<<",\"suppressed\":"<<stats.suppressed
       <<",\"healed\":"<<stats.healed<<",\"self_damage\":"<<stats.selfDamage
       <<",\"shards\":{\"dropped\":"<<stats.dropped<<",\"collected\":"<<stats.collected
       <<",\"expired\":"<<stats.expired<<",\"live\":"<<live<<",\"slide_collected\":"<<stats.slideCollected
       <<"},\"choices\":[";
    for (int i=0;i<v.picks;++i) out<<(i?",":"")<<"\""<<toString(stats.choices.at(i))<<"\"";
    out<<"],\"effects\":{";
    for (int i=0;i<AugmentCount;++i) {
        const auto& effect=stats.effects[i];
        out<<(i?",":"")<<"\""<<toString(Augment(i))<<"\":{\"level\":"<<v.levels[i]
           <<",\"triggers\":"<<effect.triggers<<",\"damage\":"<<effect.damage<<",\"kills\":"<<effect.kills<<"}";
    }
    out<<"}}}";
    return out.str();
}
}
