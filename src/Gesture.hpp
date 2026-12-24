#pragma once

#include "Hand.hpp"

#include <map>
#include <vector>

const char* gesture_name(Gesture gesture);

// Жест по одному кадру. Не зависит от размера, положения и поворота кисти.
Gesture classify_gesture(const Hand& hand);

// Убирает мерцание: жест руки меняется, только если новый продержался
// несколько кадров подряд.
class GestureFilter {
public:
    explicit GestureFilter(int hold_frames = 3) : hold_frames_(hold_frames) {}

    void update(std::vector<Hand>& hands);

private:
    struct State {
        Gesture current = Gesture::None;
        Gesture candidate = Gesture::None;
        int frames = 0;
    };

    int hold_frames_;
    std::map<int, State> states_;
};
