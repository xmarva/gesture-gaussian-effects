#include "MagicBlob.hpp"

#include "GlowCanvas.hpp"

#include <cmath>
#include <random>

namespace {

constexpr float COLOR_SPEED = 0.02f;
constexpr float GROUP_FORCE = 0.015f;
constexpr float SPREAD_INTERVAL = 3.0f;

}  // namespace

std::vector<MagicBlob> create_blobs(int count, cv::Size area) {
    std::vector<MagicBlob> blobs;
    std::mt19937 rng(std::random_device{}());
    std::uniform_real_distribution<float> dist(-MAX_SPEED, MAX_SPEED);

    for (int i = 0; i < count; ++i) {
        MagicBlob blob;
        blob.position = cv::Point2f(area.width/2, area.height/2);
        blob.velocity = cv::Point2f(dist(rng), dist(rng));
        blob.hue = static_cast<float>(i * 360 / BLOBS_COUNT);
        blob.radius = BLOB_RADIUS;
        blob.phase = static_cast<float>(i) * 2 * CV_PI / BLOBS_COUNT;
        blobs.push_back(blob);
    }
    return blobs;
}

void update_blobs(std::vector<MagicBlob>& blobs, float dt, cv::Size area) {
    static float time_acc = 0;
    time_acc += dt;

    float group_phase = 0.5f * std::sin(time_acc * 2 * CV_PI / SPREAD_INTERVAL) + 0.5f;

    for (auto& blob : blobs) {
        blob.hue += COLOR_SPEED;
        if (blob.hue > 360) blob.hue -= 360;
        blob.color = hsv(blob.hue, 1, 1) * (0.7 + 0.3 * std::sin(blob.phase + time_acc * 3));

        cv::Point2f to_center(area.width/2 - blob.position.x, area.height/2 - blob.position.y);
        float dist = cv::norm(to_center);
        if (dist > 0) {
            blob.velocity += GROUP_FORCE * group_phase * to_center / dist;
        }

        blob.position += blob.velocity;

        // Направляем скорость внутрь кадра, а не меняем знак: иначе пятно,
        // не успевшее вернуться за один шаг, застревает за границей.
        if (blob.position.x < 0) blob.velocity.x = std::abs(blob.velocity.x);
        else if (blob.position.x > area.width) blob.velocity.x = -std::abs(blob.velocity.x);
        if (blob.position.y < 0) blob.velocity.y = std::abs(blob.velocity.y);
        else if (blob.position.y > area.height) blob.velocity.y = -std::abs(blob.velocity.y);
    }
}
