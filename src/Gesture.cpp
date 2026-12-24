#include "Gesture.hpp"

namespace {

// Косинус сгиба пальца: 1 - прямой, -1 - полностью согнут. Между порогами
// палец считается полусогнутым и ни к одному жесту не подходит.
constexpr double STRAIGHT_COS = 0.85;
constexpr double CURLED_COS = 0.3;
// Расстояния в долях длины ладони
constexpr double TOUCH_DISTANCE = 0.3;      // большой и указательный соприкасаются
constexpr double INDEX_REACH = 0.35;        // указательный не прижат к ладони, как в кулаке
constexpr double THUMB_TUCKED = 0.7;        // большой прижат: отличает кулак от «класса»

double bend_cos(const Hand& hand, int mcp) {
    const cv::Point3f base = hand.points[mcp + 1] - hand.points[mcp];
    const cv::Point3f tip = hand.points[mcp + 3] - hand.points[mcp + 1];
    const double lengths = cv::norm(base) * cv::norm(tip);
    return lengths > 0 ? base.dot(tip) / lengths : 0;
}

}  // namespace

const char* gesture_name(Gesture gesture) {
    switch (gesture) {
        case Gesture::Point:   return "Point";
        case Gesture::Victory: return "Victory";
        case Gesture::Palm:    return "Palm";
        case Gesture::Fist:    return "Fist";
        case Gesture::Pinch:   return "Pinch";
        case Gesture::Ok:      return "Ok";
        case Gesture::Rock:    return "Rock";
        case Gesture::None:    break;
    }
    return "None";
}

Gesture classify_gesture(const Hand& hand) {
    const double size = hand.size();
    if (size <= 0) return Gesture::None;

    const int bases[] = {INDEX_MCP, MIDDLE_MCP, RING_MCP, PINKY_MCP};
    bool straight[4], curled[4];
    for (int i = 0; i < 4; ++i) {
        const double c = bend_cos(hand, bases[i]);
        straight[i] = c > STRAIGHT_COS;
        curled[i] = c < CURLED_COS;
    }
    auto distance = [&](int a, int b) { return cv::norm(hand.points[a] - hand.points[b]) / size; };

    if (distance(THUMB_TIP, INDEX_TIP) < TOUCH_DISTANCE && distance(INDEX_TIP, INDEX_MCP) > INDEX_REACH) {
        return straight[1] && straight[2] && straight[3] ? Gesture::Ok : Gesture::Pinch;
    }
    if (straight[0] && straight[1] && straight[2] && straight[3]) return Gesture::Palm;
    if (straight[0] && straight[1] && curled[2] && curled[3]) return Gesture::Victory;
    if (straight[0] && curled[1] && curled[2] && straight[3]) return Gesture::Rock;
    if (straight[0] && curled[1] && curled[2] && curled[3]) return Gesture::Point;
    if (curled[0] && curled[1] && curled[2] && curled[3] &&
        distance(THUMB_TIP, INDEX_PIP) < THUMB_TUCKED) return Gesture::Fist;
    return Gesture::None;
}

void GestureFilter::update(std::vector<Hand>& hands) {
    std::map<int, State> states;
    for (auto& hand : hands) {
        State state = states_[hand.id];
        const Gesture raw = classify_gesture(hand);
        if (raw != state.candidate) {
            state.candidate = raw;
            state.frames = 0;
        }
        if (++state.frames >= hold_frames_) state.current = raw;
        hand.gesture = state.current;
        states[hand.id] = state;
    }
    states_ = states;  // руки, пропавшие из кадра, забываем
}
