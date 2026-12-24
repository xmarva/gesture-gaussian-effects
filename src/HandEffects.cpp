#include "HandEffects.hpp"

#include <algorithm>
#include <cmath>

namespace {

constexpr float IDLE_BRIGHTNESS = 0.8f;   // яркость видео без жестов
constexpr float SHOW_BRIGHTNESS = 0.42f;  // и в центре кадра во время эффекта

cv::Mat make_vignette(cv::Size size) {
    cv::Mat mask(size, CV_8UC3);
    for (int y = 0; y < size.height; ++y) {
        for (int x = 0; x < size.width; ++x) {
            const float dx = 2.0f * x / size.width - 1, dy = 2.0f * y / size.height - 1;
            mask.at<cv::Vec3b>(y, x) = cv::Vec3b::all(cv::saturate_cast<uchar>(255 * std::exp(-0.95f * (dx * dx + 0.6f * dy * dy))));
        }
    }
    return mask;
}

}  // namespace

HandEffects::HandEffects(cv::Size area, int blob_count)
    : area_(area), canvas_(area), vignette_(make_vignette(area)), blobs_(create_blobs(blob_count, area)) {
    // Пятна рождаются в центре: даём им разойтись до первого кадра
    for (int i = 0; i < 200; ++i) update_blobs(blobs_, 0.03f, area_);
}

void HandEffects::update(const std::vector<Hand>& hands, float dt) {
    dt = std::clamp(dt, 0.001f, 0.1f);  // после паузы эффекты не должны прыгать

    std::map<std::pair<int, Gesture>, const Hand*> current;
    for (const auto& hand : hands) {
        if (hand.gesture == Gesture::None) continue;
        const std::pair<int, Gesture> key(hand.id, hand.gesture);
        current[key] = &hand;
        if (!effects_.count(key)) effects_[key] = make_effect(hand.gesture, area_);
    }
    for (auto it = effects_.begin(); it != effects_.end();) {
        const auto found = current.find(it->first);
        it->second->update(found == current.end() ? nullptr : found->second, dt);
        it = it->second->finished() ? effects_.erase(it) : std::next(it);
    }

    // Свет возвращается, только когда догорит последний эффект
    show_ = std::clamp(show_ + (effects_.empty() ? -dt : dt) / 0.6f, 0.0f, 1.0f);
    update_blobs(blobs_, dt, area_);
}

cv::Mat HandEffects::render(const cv::Mat& frame) {
    canvas_.clear();
    for (const auto& blob : blobs_) {
        canvas_.splat(blob.position, 4 * blob.radius * canvas_.unit(), blob.color * (0.8 * (1 - show_)));
    }
    for (const auto& effect : effects_) effect.second->draw(canvas_);

    cv::Mat stage;
    cv::multiply(frame, vignette_, stage, 1.0 / 255);
    cv::addWeighted(frame, IDLE_BRIGHTNESS * (1 - show_), stage, SHOW_BRIGHTNESS * show_, 0, stage);
    return canvas_.blend(stage);
}
