#pragma once
#include <bitset>
#include <cstddef>
#include <deque>

namespace silic2 {

enum class Control : std::size_t {
    Forward, Backward, Left, Right, Jump, Sprint, Crouch, Roll, Fire, Aim,
    Escape, Enter, Retry, Menu, Lens, WeakerLens, StrongerLens,
    SwitchMode, NewSeed, Ability, Draft, One, Two, Three,
    Count
};

// GLFW can deliver both halves of a tap between two frames. Process commands
// in event order and latch a tap for one simulation step, even after release.
class InputBuffer {
public:
    // Snapshot the card under the cursor at press time, before a resize or move.
    void queue(Control button, bool down, int card = -1) { events.push_back({button,down,card}); }

    Control nextPress() {
        while (!events.empty()) {
            const auto event = events.front();
            events.pop_front();
            const auto i = index(event.button);
            if (physical[i] == event.down) continue;
            physical[i] = event.down;
            active[i] = event.down;
            if (event.down) {
                taps.set(i);
                cardIndex = event.card;
                return event.button;
            }
        }
        return Control::Count;
    }
    bool pressed(Control button) const { return taps[index(button)]; }
    int selectedCard() const { return cardIndex; }
    bool down(Control button) const { return active[index(button)] || pressed(button); }
    void endFrame() { taps.reset(); cardIndex=-1; }

    // A held click that starts a run is consumed until a fresh press. Commands
    // later in this same frame still belong to the newly entered state.
    void changeState() { taps.reset(); active.reset(); cardIndex=-1; }
    // A new/replaced offer must be displayed before the next selection. Retain
    // physical state so a held button cannot cross the transition into combat.
    void consumePending() {
        for (const auto& event : events) physical[index(event.button)]=event.down;
        events.clear();
        changeState();
    }
    void resumeMovement() {
        for (auto key : {Control::Forward, Control::Backward, Control::Left, Control::Right})
            active[index(key)]=physical[index(key)];
    }
    void loseFocus() { events.clear(); physical.reset(); changeState(); }

private:
    struct Event { Control button; bool down; int card; };
    int cardIndex=-1;
    static constexpr std::size_t index(Control button) { return static_cast<std::size_t>(button); }
    std::deque<Event> events;
    std::bitset<static_cast<std::size_t>(Control::Count)> physical, active, taps;
};
} // namespace silic2
