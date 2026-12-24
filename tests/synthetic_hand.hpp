#pragma once

#include "../src/Hand.hpp"

#include <cmath>

// Рисованная кисть пальцами вверх: ладонь длиной 100 px, запястье в точке wrist.
// Для каждого пальца от указательного до мизинца задаётся, прямой ли он.
inline Hand make_hand(bool index, bool middle, bool ring, bool pinky,
                      cv::Point2f wrist = cv::Point2f(640, 360)) {
    Hand hand;
    hand.id = 1;
    hand.score = 1;
    const bool straight[] = {index, middle, ring, pinky};
    auto set = [&](int i, float x, float y) { hand.points[i] = cv::Point3f(wrist.x + x, wrist.y + y, 0); };

    set(WRIST, 0, 0);
    for (int f = 0; f < 4; ++f) {
        const int mcp = INDEX_MCP + 4 * f;
        const float x = -30.0f + 20.0f * f;
        set(mcp, x, -100);
        set(mcp + 1, x, -140);
        set(mcp + 2, x, straight[f] ? -165.0f : -125.0f);
        set(mcp + 3, x, straight[f] ? -190.0f : -95.0f);
    }
    // Большой палец лежит поперёк согнутых пальцев
    set(1, -30, -25);
    set(2, -45, -55);
    set(3, -40, -85);
    set(THUMB_TIP, -15, -115);
    return hand;
}

inline void set_point(Hand& hand, int i, cv::Point2f p) { hand.points[i] = cv::Point3f(p.x, p.y, 0); }

// Большой и указательный соприкасаются перед ладонью
inline Hand make_touching_hand(bool others_straight) {
    Hand hand = make_hand(false, others_straight, others_straight, others_straight);
    const cv::Point2f mcp = hand.at(INDEX_MCP);
    set_point(hand, INDEX_PIP, mcp + cv::Point2f(-30, -40));
    set_point(hand, INDEX_PIP + 1, mcp + cv::Point2f(-50, -20));
    set_point(hand, INDEX_TIP, mcp + cv::Point2f(-55, 5));
    set_point(hand, THUMB_TIP, mcp + cv::Point2f(-55, 15));
    return hand;
}

inline Hand transformed(Hand hand, float degrees, float scale, bool mirror) {
    const float a = degrees * static_cast<float>(CV_PI) / 180;
    for (auto& p : hand.points) {
        const float x = (mirror ? -p.x : p.x) * scale, y = p.y * scale;
        p = cv::Point3f(x * std::cos(a) - y * std::sin(a), x * std::sin(a) + y * std::cos(a), p.z * scale);
    }
    return hand;
}
