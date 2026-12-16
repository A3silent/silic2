#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "engine/app.h"
#include "audio/audio_system.h"
#include "character/character_presentation.h"
#include "enemy/enemy_manager.h"
#include "enemy/enemy_projectile_system.h"
#include "engine/camera.h"
#include "engine/map_renderer.h"
#include "game/encounter_director.h"
#include "game/run_controller.h"
#include "hud/hud_view_model.h"
#include "player/player.h"
#include "player/weapon.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace silic2 {

void App::populateStressEnemies() {
    const auto& arenaDefinition=director->arenaDefinition();
    const auto crystalCap=EncounterDirector::crystalMaxAlive(EnemyType::Chaser);
    for (size_t i=enemyManager->count(EnemyType::Chaser);i<EncounterDirector::ChaserCap;++i) {
        glm::vec3 position{float(i%6)*2-5,0,-12};
        if (crystalSurvival) {
            position.y=arenaDefinition.floorY;
            position.z-=float(i/6)*2;
        }
        const bool extra=crystalSurvival && i>=crystalCap;
        const bool spawned=extra ? enemyManager->spawnCrystalStressChaser(options.acceptance,position)
                                 : enemyManager->spawn(EnemyType::Chaser,position);
        if (!spawned) throw std::runtime_error("Stress chaser population incomplete");
        if (extra) ++stressExtraChasers;
    }
    for (size_t i=enemyManager->count(EnemyType::Sentry);i<EncounterDirector::SentryCap;++i)
        if (!enemyManager->spawn(EnemyType::Sentry,arenaDefinition.sentryPositions.at(i)))
            throw std::runtime_error("Stress sentry population incomplete");
}

void App::fillStressProjectiles() {
    // Replenish projectiles that expired or collided in this step before drawing.
    for (size_t i=hostileProjectiles->size();i<EnemyProjectileSystem::CAP;++i) {
        const float z=crystalSurvival ? -8.f-float(i/8) : -8.f;
        if (!hostileProjectiles->spawn({float(i%8)-4,1,z},{0,0,1}))
            throw std::runtime_error("Stress projectile population incomplete");
    }
}

void App::checkCrystalStressLoad(size_t chasers,size_t sentries,bool rendered) {
    const auto shots=hostileProjectiles->size();
    // EnvironmentRenderer skips the point draw on scenes without a floor.
    const auto particles=currentMap->getArenaLayout().hasFloor ? mapRenderer->getEnvironmentParticleCount() : 0;
    if (chasers!=18 || sentries!=3 || shots!=32 || particles!=2000) {
        acceptanceLog<<"{\"event\":\"stress_load_failure\",\"passed\":false,\"phase\":\""
                     <<(rendered?"render":"update")<<"\",\"seconds\":"<<runController->stats().snapshot().runTime
                     <<",\"chasers\":"<<chasers<<",\"sentries\":"<<sentries
                     <<",\"hostile_projectiles\":"<<shots<<",\"environment_particles\":"<<particles<<"}\n";
        throw std::runtime_error("Crystal stress workload dropped during playback");
    }
    if (rendered) ++stressRenderedFrames;
    else ++stressUpdatedFrames;
}

// Only selected by --acceptance rc-flow. Exercise the real input callbacks,
// damage, state machine and Crystal HUD. A tap spans zero polls by design.
void App::updateRcFlow() {
    const int frame=acceptanceFrames++;
    const auto& stats=runController->stats().snapshot();
    auto tap=[&](int key) {
        keyCallback(window,key,0,GLFW_PRESS,0);
        keyCallback(window,key,0,GLFW_RELEASE,0);
    };
    auto click=[&](int button) {
        mouseButtonCallback(window,button,GLFW_PRESS,0);
        mouseButtonCallback(window,button,GLFW_RELEASE,0);
    };
    auto check=[&](const char* test,bool passed) {
        acceptanceLog<<"{\"event\":\"rc_flow_check\",\"check\":\""<<test<<"\",\"passed\":"<<(passed?"true":"false")
                     <<",\"frame\":"<<frame<<",\"run\":"<<stats.runIndex<<",\"seconds\":"<<stats.runTime<<"}\n";
        acceptanceLog.flush();
        acceptanceFailed|=!passed;
        if (!passed) glfwSetWindowShouldClose(window,GL_TRUE);
    };
    auto cleanReady=[&] {
        const auto warnings=director->warningProgress();
        const auto hud=makeHud(camera->getViewMatrix(),glm::mat4(1));
        const auto voices=audio->diagnostics();
        return crystalSurvival && director->isEndless() && hud.mapName=="CRYSTAL" &&
            hud.endlessSurvival && hud.phase==HudPhase::Ready &&
            gameState==GameState::READY && stats.runTime==0 && stats.seed==options.seed &&
            stats.damageTaken==0 && stats.shotsFired==0 && stats.kills==0 &&
            stats.fatalSource==DamageSource::Unknown && director->combatSeconds()==0 &&
            std::none_of(warnings.begin(),warnings.end(),[](float p){return p>=0;}) &&
            mapRenderer->hasEnvironment() && mapRenderer->getEnvironmentTime()==0 &&
            !player->isGodMode() && player->getHp()==player->getMaxHp() &&
            player->getRollCooldownRemaining()==0 && aim.blend()==0 && !aimHeld &&
            enemyManager->getLiveCount()==0 && hostileProjectiles->size()==0 &&
            weapon->getActiveBulletCount()==0 && weapon->getActiveImpactLightCount()==0 &&
            characters->activeEffectCount()==0 && voices.activeVoices<=voices.played &&
            voices.played<=(frame==0 ? 1u : 2u) && // Crystal ambience plus the return cue.
            glfwGetInputMode(window,GLFW_CURSOR)==GLFW_CURSOR_NORMAL;
    };
    auto checkSize=[&](int expectedWidth,int expectedHeight) {
        int w,h,fw,fh;
        glfwGetWindowSize(window,&w,&h);
        glfwGetFramebufferSize(window,&fw,&fh);
        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT,viewport);
        acceptanceLog<<"{\"event\":\"window_size\",\"logical_width\":"<<w<<",\"logical_height\":"<<h
                     <<",\"framebuffer_width\":"<<fw<<",\"framebuffer_height\":"<<fh
                     <<",\"viewport_width\":"<<viewport[2]<<",\"viewport_height\":"<<viewport[3]<<"}\n";
        check("resize_matches_framebuffer",w==expectedWidth && h==expectedHeight &&
              fw>0 && fh>0 && viewport[2]==fw && viewport[3]==fh);
    };
    if (frame==0) {
        check("fresh_crystal_ready",cleanReady() && stats.runIndex==1 &&
              runController->stats().getRoomId()==currentMapFile);
        flowInitialLens=fisheye;
        pendingScreenshot="rc-ready-crystal";
    }
    if (frame==12) {
        checkSize(options.width,options.height);
        tap(GLFW_KEY_LEFT);
        tap(GLFW_KEY_RIGHT);
        tap(GLFW_KEY_ENTER);
        focusCallback(window,0);
        tap(GLFW_KEY_ESCAPE);
        tap(GLFW_KEY_ENTER);
    }
    if (frame==16) {
        focusCallback(window,1);
        check("ready_focus_loss_clears_input",cleanReady() && stats.runIndex==1 && stateTimer>0);
        tap(GLFW_KEY_LEFT);
        tap(GLFW_KEY_RIGHT);
    }
    if (frame==25)
        check("arrows_keep_crystal_ready",cleanReady() && stats.runIndex==1);
    if (frame==33) glfwSetWindowSize(window,800,600);
    if (frame==40) {
        checkSize(800,600);
        pendingScreenshot="rc-ready-800";
    }
    const bool increase=flowInitialLens.hipStrength<1.4;
    if (frame==43) {
        tap(GLFW_KEY_V);
        tap(increase?GLFW_KEY_RIGHT_BRACKET:GLFW_KEY_LEFT_BRACKET);
    }
    if (frame==45) {
        const auto saved=FisheyeSettings::load(generalConfigFile);
        check("lens_menu_persists",fisheye.enabled!=flowInitialLens.enabled &&
              std::abs(fisheye.hipStrength-flowInitialLens.hipStrength-(increase?.05:-.05))<1e-6 &&
              saved.enabled==fisheye.enabled && std::abs(saved.hipStrength-fisheye.hipStrength)<1e-6);
        pendingScreenshot="rc-lens-800";
    }
    if (frame==53) tap(GLFW_KEY_ENTER);
    if (frame==57) pendingScreenshot="rc-enter-800";
    if (frame==63) {
        check("enter_starts_crystal",gameState==GameState::PLAYING && director->isEndless() &&
              stats.runTime>0 && stats.runTime<.2f && glfwGetInputMode(window,GLFW_CURSOR)==GLFW_CURSOR_DISABLED);
        tap(GLFW_KEY_G);
        tap(GLFW_KEY_C);
        tap(GLFW_KEY_D);
        click(GLFW_MOUSE_BUTTON_LEFT);
    }
    if (frame==68) {
        const auto hud=makeHud(camera->getViewMatrix(),glm::mat4(1));
        check("short_roll_and_fire_pulses",player->getState()==PlayerState::ROLLING &&
              hud.rolling && hud.rollCooldownRemaining>0 && hud.rollCooldownDuration>=hud.rollCooldownRemaining &&
              stats.shotsFired==1 && !player->isGodMode());
        pendingScreenshot="rc-roll-800";
    }
    if (frame==71) tap(GLFW_KEY_ESCAPE);
    if (frame==72) {
        check("escape_pauses",gameState==GameState::PAUSED && glfwGetInputMode(window,GLFW_CURSOR)==GLFW_CURSOR_NORMAL);
        flowFrozenTime=stats.runTime;
        flowFrozenPosition=player->getPosition();
        flowAudioFrames=audio->diagnostics().renderedFrames;
        pendingScreenshot="rc-paused-800";
    }
    if (frame==82) {
        check("pause_freezes_simulation_and_mixer",stats.runTime==flowFrozenTime &&
              player->getPosition()==flowFrozenPosition && audio->diagnostics().renderedFrames==flowAudioFrames);
        tap(increase?GLFW_KEY_LEFT_BRACKET:GLFW_KEY_RIGHT_BRACKET);
        tap(GLFW_KEY_V);
    }
    if (frame==85) {
        const auto saved=FisheyeSettings::load(generalConfigFile);
        check("paused_lens_restores_initial_settings",saved.enabled==flowInitialLens.enabled &&
              std::abs(saved.hipStrength-flowInitialLens.hipStrength)<1e-6);
        tap(GLFW_KEY_ESCAPE);
    }
    if (frame==92) {
        check("escape_resumes",gameState==GameState::PLAYING && stats.runTime>flowFrozenTime);
        keyCallback(window,GLFW_KEY_W,0,GLFW_PRESS,0);
        mouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
        mouseButtonCallback(window,GLFW_MOUSE_BUTTON_RIGHT,GLFW_PRESS,0);
    }
    if (frame==99) {
        check("live_input_before_focus_loss",stats.shotsFired>1 && aim.blend()>0);
        combatLastShots=stats.shotsFired;
        // A pending Escape and presses during focus loss must not auto-resume.
        tap(GLFW_KEY_ESCAPE);
        focusCallback(window,0);
        tap(GLFW_KEY_ESCAPE);
    }
    if (frame==104) {
        focusCallback(window,1);
        check("focus_return_stays_paused",gameState==GameState::PAUSED && camera->isFirstMouse() &&
              glfwGetInputMode(window,GLFW_CURSOR)==GLFW_CURSOR_NORMAL);
        tap(GLFW_KEY_ESCAPE);
    }
    if (frame==119) {
        check("resume_releases_stale_buttons",gameState==GameState::PLAYING && !aimHeld && aim.blend()==0 &&
              stats.shotsFired==combatLastShots && !input.down(Control::Forward) && camera->isFirstMouse());
        tap(GLFW_KEY_ESCAPE);
    }
    if (frame==120) {
        focusCallback(window,0);
        tap(GLFW_KEY_M);
    }
    if (frame==123) {
        focusCallback(window,1);
        check("paused_menu_requires_focused_press",gameState==GameState::PAUSED && stats.runIndex==1);
        tap(GLFW_KEY_M);
    }
    if (frame==125) {
        check("pause_menu_returns_to_same_arena",cleanReady() && stats.runIndex==2);
        pendingScreenshot="rc-return-800";
    }
    if (frame==133) glfwSetWindowSize(window,options.width,options.height);
    if (frame==145) {
        checkSize(options.width,options.height);
        check("resize_preserves_crystal_ready",cleanReady() && stats.runIndex==2);
        tap(GLFW_KEY_ENTER);
    }
    if (frame<=145) return;
    if (frame>60*160) { check("bounded_natural_death_route",false);return; }

    // Stand still to die naturally three times. A held R or fire button must
    // never restart after the one-second lock. Exercise both fresh edges and M.
    if (flowStep==0 && gameState==GameState::PLAYING) {
        if (acceptanceRuns==0) {
            if (screenshotStage==0 && stats.runTime>=2.f) {
                pendingScreenshot="rc-playing";
                ++screenshotStage;
            } else if (screenshotStage==1 && stats.damageTaken>0) {
                pendingScreenshot="rc-hurt";
                ++screenshotStage;
            } else if (screenshotStage==2 && player->getHp()<=30.f) {
                pendingScreenshot="rc-low-hp";
                ++screenshotStage;
            }
        } else if (acceptanceRuns==1 && stats.damageTaken>0 && !input.down(Control::Fire)) {
            // Hold through the fatal hit as well as the complete result lock.
            keyCallback(window,GLFW_KEY_R,0,GLFW_PRESS,0);
            mouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
        } else if (acceptanceRuns==2 && stats.runTime>.25f && screenshotStage<4) {
            glfwSetWindowSize(window,800,600);
            screenshotStage=4;
        }
    } else if (flowStep==0 && gameState==GameState::PLAYER_DEAD) {
        const auto hud=makeHud(camera->getViewMatrix(),glm::mat4(1));
        acceptanceLog<<"{\"event\":\"crystal_death\",\"seconds\":"<<stats.runTime
                     <<",\"hp_lost\":"<<stats.damageTaken<<",\"fatal_source\":\""<<hud.fatalSource
                     <<"\",\"display\":\""<<hudFatalSource(hud.fatalSource)<<"\",\"retry_lock\":"<<hud.resultLockRemaining<<"}\n";
        check("natural_death_with_source",std::abs(stats.damageTaken-player->getMaxHp())<.01f &&
              stats.fatalSource!=DamageSource::Unknown && stats.fatalSource==stats.lastDamageSource &&
              hud.phase==HudPhase::Dead && hud.fatalSource==toString(stats.fatalSource) &&
              hud.lastDamageSource==hud.fatalSource && hudFatalSource(hud.fatalSource)!="UNKNOWN" &&
              hud.resultLockRemaining==1.f && !player->isGodMode() && player->isDead() &&
              stats.runIndex==static_cast<unsigned>(2+acceptanceRuns));
        if (acceptanceRuns==0) pendingScreenshot="rc-dead-locked";
        keyCallback(window,GLFW_KEY_R,0,GLFW_PRESS,0);
        mouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
        flowStep=1;
    } else if (flowStep==1) {
        if (gameState!=GameState::PLAYER_DEAD) { check("held_action_did_not_skip",false);return; }
        if (stateTimer>=1.15f) {
            check("held_actions_remain_locked_until_release",stats.runIndex==static_cast<unsigned>(2+acceptanceRuns));
            if (acceptanceRuns==0) pendingScreenshot="rc-dead";
            if (acceptanceRuns==2) {
                checkSize(800,600);
                pendingScreenshot="rc-dead-800";
            }
            flowStep=2;
        }
    } else if (flowStep==2) {
        keyCallback(window,GLFW_KEY_R,0,GLFW_RELEASE,0);
        mouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);
        if (acceptanceRuns==0) tap(GLFW_KEY_R);
        else if (acceptanceRuns==1) click(GLFW_MOUSE_BUTTON_LEFT);
        else tap(GLFW_KEY_M);
        flowStep=3;
    } else if (flowStep==3 && acceptanceRuns<2) {
        check(acceptanceRuns==0?"fresh_r_restarts":"fresh_click_restarts_without_shooting",
              gameState==GameState::PLAYING && stats.runIndex==static_cast<unsigned>(3+acceptanceRuns) &&
              stats.seed==options.seed && stats.runTime<.05f && stats.damageTaken==0 &&
              stats.fatalSource==DamageSource::Unknown && player->getHp()==player->getMaxHp() &&
              stats.shotsFired==0 && weapon->getActiveBulletCount()==0 && hostileProjectiles->size()==0);
        if (acceptanceRuns==0) pendingScreenshot="rc-restarted";
        ++acceptanceRuns;
        flowStep=0;
    } else if (flowStep==3) {
        check("result_menu_returns_to_crystal_ready",cleanReady() && stats.runIndex==5);
        pendingScreenshot="rc-result-return";
        tap(GLFW_KEY_ESCAPE);
        flowStep=4;
    } else if (flowStep==4) check("ready_escape_exits",false);
}

} // namespace silic2
