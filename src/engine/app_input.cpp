#include <GLFW/glfw3.h>
#include "engine/app.h"
#include "engine/app_ascension_routes.h"
#include "hud/hud_view_model.h"
#include "audio/audio_system.h"
#include "engine/camera.h"
#include "game/run_controller.h"
#include "player/player.h"
#include <iostream>
#if defined(__APPLE__) && defined(__OBJC__)
#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3native.h>
#include <cmath>
#endif

namespace silic2 {
namespace {
Control keyControl(int key) {
    switch (key) {
        case GLFW_KEY_W: return Control::Forward;
        case GLFW_KEY_S: return Control::Backward;
        case GLFW_KEY_A: return Control::Left;
        case GLFW_KEY_D: return Control::Right;
        case GLFW_KEY_SPACE: return Control::Jump;
        case GLFW_KEY_LEFT_SHIFT: return Control::Sprint;
        case GLFW_KEY_LEFT_CONTROL: return Control::Crouch;
        case GLFW_KEY_C: return Control::Roll;
        case GLFW_KEY_ESCAPE: return Control::Escape;
        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER: return Control::Enter;
        case GLFW_KEY_M: return Control::Menu;
        case GLFW_KEY_R: return Control::Retry;
        case GLFW_KEY_TAB: return Control::SwitchMode;
        case GLFW_KEY_N: return Control::NewSeed;
        case GLFW_KEY_E: return Control::Draft;
        case GLFW_KEY_F: return Control::Ability;
        case GLFW_KEY_1:
        case GLFW_KEY_KP_1: return Control::One;
        case GLFW_KEY_2:
        case GLFW_KEY_KP_2: return Control::Two;
        case GLFW_KEY_3:
        case GLFW_KEY_KP_3: return Control::Three;
        case GLFW_KEY_V: return Control::Lens;
        case GLFW_KEY_LEFT_BRACKET: return Control::WeakerLens;
        case GLFW_KEY_RIGHT_BRACKET: return Control::StrongerLens;
        default: return Control::Count;
    }
}
}

void App::keyCallback(GLFWwindow* window, int key, int, int action, int) {
    auto* app = static_cast<App*>(glfwGetWindowUserPointer(window));
    if (!app || action == GLFW_REPEAT) return;
    const auto button=keyControl(key);
    if (!app->crystalSurvival) {
        if (action==GLFW_PRESS && (app->gameState==GameState::READY || app->gameState==GameState::PLAYING ||
            app->gameState==GameState::PAUSED) &&
            (button==Control::Lens || button==Control::WeakerLens || button==Control::StrongerLens))
            app->updateLensSetting(button);
        return;
    }
    if (!app->focused || (!app->options.acceptance.empty() && app->options.acceptance!="rc-flow" && !app->ascReplay)) return;
    if (button!=Control::Count) app->input.queue(button,action==GLFW_PRESS);
}

namespace {
void cardPointer(GLFWwindow* window, bool pressed, double& x, double& y) {
#if defined(__APPLE__) && defined(__OBJC__)
    // A poll can deliver a press after the cursor has already left its card.
    // Use the dispatched event only for that window's physical left press.
    if (pressed) {
        NSEvent* event=NSApp.currentEvent;
        if (event.type==NSEventTypeLeftMouseDown && event.window &&
            event.window==glfwGetCocoaWindow(window)) {
            NSView* view=event.window.contentView;
            if (view && !NSIsEmptyRect(view.bounds)) {
                const NSPoint point=[view convertPoint:event.locationInWindow fromView:nil];
                x=point.x-NSMinX(view.bounds);
                y=view.isFlipped ? point.y-NSMinY(view.bounds) : NSMaxY(view.bounds)-point.y;
                if (std::isfinite(x) && std::isfinite(y)) return;
            }
        }
    }
#else
    (void)pressed;
#endif
    glfwGetCursorPos(window,&x,&y);
}

int pointerCard(GLFWwindow* window, GameState state, bool drafting,
                const AscensionReplay* replay, bool pressed) {
    if (state!=GameState::READY && !drafting) return -1;
    int width=0,height=0;
    glfwGetWindowSize(window,&width,&height);
    if (width<=0 || height<=0) return -1;
    double x,y;
    if (replay) { x=replay->cursor.x;y=replay->cursor.y; }
    else cardPointer(window,pressed,x,y);
    const auto hit=state==GameState::READY ? hudLoadoutHit : hudDraftHit;
    return hit(float(x),float(y),width,height).value_or(-1);
}
}

int App::cardAtCursor() const {
    if (!ascensionMode || !focused) return -1;
    return pointerCard(window,gameState,ascension.view().drafting,ascReplay.get(),false);
}

void App::mouseButtonCallback(GLFWwindow* window, int button, int action, int) {
    auto* app = static_cast<App*>(glfwGetWindowUserPointer(window));
    if (!app || !app->crystalSurvival || !app->focused ||
        (!app->options.acceptance.empty() && app->options.acceptance!="rc-flow" && !app->ascReplay)) return;
    if (button==GLFW_MOUSE_BUTTON_LEFT) {
        const bool pressed=action==GLFW_PRESS;
        const int slot=pressed && app->ascensionMode
            ? pointerCard(window,app->gameState,app->ascension.view().drafting,
                          app->ascReplay.get(),app->options.acceptance.empty()) : -1;
        app->input.queue(Control::Fire,pressed,slot);
    }
    if (button==GLFW_MOUSE_BUTTON_RIGHT) app->input.queue(Control::Aim,action==GLFW_PRESS);
}

void App::processLegacyInput(){
    bool esc=glfwGetKey(window,GLFW_KEY_ESCAPE)==GLFW_PRESS;
    bool enter=glfwGetKey(window,GLFW_KEY_ENTER)==GLFW_PRESS;
    const bool r=glfwGetKey(window,GLFW_KEY_R)==GLFW_PRESS;
    bool left=glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_LEFT)==GLFW_PRESS;
    if(options.acceptance=="flow") {
        const double t=flowPlaybackSeconds;
        enter=t>=.3&&t<.45;
        esc=(t>=.8&&t<.95)||(t>=1.3&&t<1.45)||(t>=2.2&&t<2.35);
        left=(t>=2.4&&t<4.2)||(t>=4.4&&t<4.55);
    }
    if(esc&&!escWasPressed){if(gameState==GameState::PLAYING)setState(GameState::PAUSED);else if(gameState==GameState::PAUSED)setState(GameState::PLAYING);}
    if(enter&&!enterWasPressed&&gameState==GameState::READY){setState(GameState::PLAYING);audio->play(AudioCue::UiConfirm,{},0,false);}
    if((gameState==GameState::ROOM_CLEARED||gameState==GameState::PLAYER_DEAD)&&stateTimer>=1&&((r&&!rWasPressed)||(left&&!leftMouseWasPressed)))restartCurrentRun();
    escWasPressed=esc;enterWasPressed=enter;rWasPressed=r;leftMouseWasPressed=left;
    if(gameState==GameState::PLAYING && options.acceptance!="rifle-ads" && !isCrystalRoute())
        aimHeld=glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_RIGHT)==GLFW_PRESS;
    if(gameState==GameState::PLAYING&&(options.acceptance.empty()||options.acceptance=="flow")){
        player->processInput(window,camera.get(),deltaTime);if(left)firePrimary();
    }
}

void App::processInput() {
    if (!crystalSurvival) {
        processLegacyInput();
        return;
    }
    if (options.acceptance=="flow") {
        const double t=flowPlaybackSeconds;
        input.queue(Control::Enter,t>=.3&&t<.45);
        input.queue(Control::Escape,(t>=.8&&t<.95)||(t>=1.3&&t<1.45)||(t>=2.2&&t<2.35));
        input.queue(Control::Fire,(t>=2.4&&t<4.2)||(t>=4.4&&t<4.55));
    }
    for (auto button=input.nextPress(); button!=Control::Count; button=input.nextPress()) {
        handlePress(button);
        if (glfwWindowShouldClose(window)) break;
    }
    if (gameState==GameState::PLAYING && focused &&
        (options.acceptance.empty() || options.acceptance=="flow" || options.acceptance=="rc-flow" || ascReplay)) {
        aimHeld=input.down(Control::Aim);
        PlayerInput keys, edges;
        keys.forward=input.down(Control::Forward);
        keys.backward=input.down(Control::Backward);
        keys.left=input.down(Control::Left);
        keys.right=input.down(Control::Right);
        keys.jump=input.down(Control::Jump);
        keys.crouch=input.down(Control::Crouch);
        keys.sprint=input.down(Control::Sprint);
        keys.roll=input.down(Control::Roll);
        edges.jump=input.pressed(Control::Jump);
        edges.crouch=input.pressed(Control::Crouch);
        edges.sprint=input.pressed(Control::Sprint);
        edges.roll=input.pressed(Control::Roll);
        if (ascensionMode) {
            const bool airPress=edges.jump && !player->isOnGround() && player->getState()!=PlayerState::ROLLING;
            player->processInput(keys,camera.get(),deltaTime,edges,ascension.view().movementScale);
            if (airPress && ascension.consumeAirJump()) player->airJump();
            ascensionInput.primary=input.down(Control::Fire);
            ascensionInput.special=input.pressed(Control::Ability);
            ascensionInput.strafe=float(keys.right)-float(keys.left);
        } else {
            player->processInput(keys,camera.get(),deltaTime,edges);
            if (input.down(Control::Fire)) firePrimary();
        }
    }
    input.endFrame();
    if (focused) draftFocusGuard=false;
}

void App::handlePress(Control button) {
    if (selectableMode && handleAscensionPress(button)) return;
    const bool result=gameState==GameState::ROOM_CLEARED || gameState==GameState::PLAYER_DEAD;
    if (button==Control::Escape) {
        if (gameState==GameState::READY) glfwSetWindowShouldClose(window,GL_TRUE);
        else if (gameState==GameState::PLAYING) setState(GameState::PAUSED);
        else if (gameState==GameState::PAUSED && focused) setState(GameState::PLAYING);
    } else if (button==Control::Menu && (gameState==GameState::PAUSED || result)) {
        returnToReady();
    } else if (result) {
        if (stateTimer>=1 && (button==Control::Retry || button==Control::Fire))
            restartCurrentRun();
    } else if (button==Control::Enter && gameState==GameState::READY) {
        setState(GameState::PLAYING);
        audio->play(AudioCue::UiConfirm,{},0,false);
    } else if (button==Control::Lens || button==Control::WeakerLens || button==Control::StrongerLens) {
        updateLensSetting(button);
    }
}

void App::updateLensSetting(Control button) {
    bool changed=true;
    if (button==Control::Lens) fisheye.enabled=!fisheye.enabled;
    else changed=fisheye.adjustHip(button==Control::StrongerLens);
    fisheyeFeedbackSeconds=2.f;
    if (changed) {
        if (crystalSurvival && gameState!=GameState::PAUSED)
            audio->play(AudioCue::UiSelect,{},0,false);
        try {
            fisheye.save(generalConfigFile);
        } catch (const std::exception& e) {
            std::cerr << "Could not save " << generalConfigFile << ": " << e.what() << '\n';
        }
    }
}

void App::mouseCallback(GLFWwindow* window,double x,double y) {
    auto* app=static_cast<App*>(glfwGetWindowUserPointer(window));
    if (!app || !app->focused || app->gameState!=GameState::PLAYING || !app->options.acceptance.empty()) return;
    app->processMousePosition(x,y);
}
void App::processMousePosition(double x,double y) {
    if(camera->isFirstMouse()){camera->setLastMousePos(x,y);camera->setFirstMouse(false);return;}
    const float dx=static_cast<float>(x)-camera->getLastX(),dy=camera->getLastY()-static_cast<float>(y);
    camera->setLastMousePos(x,y);
    const float scale=aim.mouseScale(player->getCurrentFov());
    player->processMouseMovement(camera.get(),dx*scale,dy*scale);
}
void App::scrollCallback(GLFWwindow* window,double,double y) {
    auto* app=static_cast<App*>(glfwGetWindowUserPointer(window));
    if(app && app->gameState==GameState::PLAYING &&
       (!app->crystalSurvival || (app->focused && app->options.acceptance.empty())))
        app->camera->processMouseScroll(y);
}
void App::focusCallback(GLFWwindow* window,int hasFocus) {
    auto* app=static_cast<App*>(glfwGetWindowUserPointer(window));
    if(!app) return;
    if(app->options.acceptance=="rifle-ads")
        app->acceptanceLog<<"{\"event\":\"focus_callback\",\"focused\":"<<hasFocus<<",\"seconds\":"<<app->flowPlaybackSeconds<<"}\n";
    if (app->crystalSurvival) {
        app->focused=hasFocus!=0;
        if (app->ascensionMode && app->ascension.view().drafting)
            app->draftFocusGuard=true;
        if (!app->focused) app->input.loseFocus();
        app->audio->setPaused(!app->focused || app->gameState==GameState::PAUSED);
    }
    if (!hasFocus && app->gameState==GameState::PLAYING) app->setState(GameState::PAUSED);
    app->camera->setFirstMouse(true);
    app->refocused=true;
}
} // namespace silic2
