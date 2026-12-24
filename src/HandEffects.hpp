#pragma once

#include "GestureEffect.hpp"
#include "GlowCanvas.hpp"
#include "Hand.hpp"
#include "MagicBlob.hpp"

#include <map>
#include <memory>
#include <utility>
#include <vector>

// Сцена целиком. Пока жестов нет, по кадру плавают пятна света. Когда рука
// показывает жест, свет в кадре приглушается и начинается эффект этого жеста.
class HandEffects {
public:
    explicit HandEffects(cv::Size area, int blob_count = BLOBS_COUNT);

    void update(const std::vector<Hand>& hands, float dt);
    cv::Mat render(const cv::Mat& frame);

    size_t active() const { return effects_.size(); }  // сколько эффектов ещё видно

private:
    cv::Size area_;
    GlowCanvas canvas_;
    cv::Mat vignette_;  // затемнение к краям кадра, CV_8UC3
    std::vector<MagicBlob> blobs_;
    std::map<std::pair<int, Gesture>, std::unique_ptr<GestureEffect>> effects_;  // по руке и жесту
    float show_ = 0;  // 0 - спокойный фон, 1 - идёт эффект
};
