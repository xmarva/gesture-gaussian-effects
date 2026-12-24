#pragma once

#include <opencv2/core.hpp>

#include <algorithm>
#include <array>

// Индексы точек кисти в разметке MediaPipe Hands
enum HandPoint {
    WRIST = 0,
    THUMB_TIP = 4,
    INDEX_MCP = 5, INDEX_PIP = 6, INDEX_TIP = 8,
    MIDDLE_MCP = 9, MIDDLE_PIP = 10, MIDDLE_TIP = 12,
    RING_MCP = 13, RING_PIP = 14, RING_TIP = 16,
    PINKY_MCP = 17, PINKY_PIP = 18, PINKY_TIP = 20,
    HAND_POINTS = 21
};

enum class Gesture { None, Point, Victory, Palm, Fist, Pinch, Ok, Rock };

struct Hand {
    int id = 0;                                  // не меняется, пока рука в кадре
    float score = 0;
    Gesture gesture = Gesture::None;
    std::array<cv::Point3f, HAND_POINTS> points; // x, y в пикселях кадра, z - глубина

    cv::Point2f at(int i) const { return {points[i].x, points[i].y}; }
    cv::Point2f palm() const { return (at(WRIST) + at(INDEX_MCP) + at(PINKY_MCP)) / 3.0f; }

    // Длина ладони в пикселях, не зависит от позы пальцев. Из двух размеров
    // берём больший: при повороте кисти один из них сжимается.
    float size() const {
        return static_cast<float>(std::max(cv::norm(at(MIDDLE_MCP) - at(WRIST)),
                                           1.3 * cv::norm(at(INDEX_MCP) - at(PINKY_MCP))));
    }
};
