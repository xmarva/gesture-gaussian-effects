#pragma once

#include "GlowCanvas.hpp"
#include "Hand.hpp"

#include <memory>

// Эффект одного жеста одной руки. Разгорается, пока жест держат, а после
// него ещё живёт: искры догорают, пузыри улетают.
class GestureEffect {
public:
    virtual ~GestureEffect() = default;

    void update(const Hand* hand, float dt);  // hand == nullptr: жест закончился
    virtual void draw(GlowCanvas& canvas) const = 0;
    bool finished() const { return !active_ && level_ <= 0 && empty(); }

protected:
    virtual void step(const Hand* hand, float dt) = 0;
    virtual bool empty() const = 0;           // не осталось летящих частиц

    float level_ = 0;                         // 0-1, плавное появление и исчезновение
    float time_ = 0;
    float size_ = 1;                          // длина ладони, пиксели
    bool active_ = false;
};

// Point   - световая лента за пальцем и спираль вокруг него
// Victory - молнии между двумя пальцами
// Palm    - вращающийся магический круг
// Fist    - пламя
// Pinch   - звезда с орбитами, которую можно бросить
// Ok      - мыльные пузыри
// Rock    - фейерверк
std::unique_ptr<GestureEffect> make_effect(Gesture gesture, cv::Size area);
