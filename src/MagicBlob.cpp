#include "MagicBlob.hpp"

#include <opencv2/imgproc.hpp>

#include <cmath>
#include <map>
#include <random>

namespace {

constexpr float COLOR_SPEED = 0.02f;
constexpr float GROUP_FORCE = 0.015f;
constexpr float SPREAD_INTERVAL = 3.0f;
constexpr int GLOW_SIGMA = 15;

cv::Scalar hue_to_bgr(float hue) {
    // Для CV_32F: H в градусах [0, 360], S и V в [0, 1]
    const cv::Mat hsv(1, 1, CV_32FC3, cv::Scalar(hue, 1.0, 1.0));
    cv::Mat bgr;
    cv::cvtColor(hsv, bgr, cv::COLOR_HSV2BGR);
    const cv::Vec3f c = bgr.at<cv::Vec3f>(0, 0) * 255.0f;
    return cv::Scalar(c[0], c[1], c[2]);
}

// Размытый круг с яркостью [0, 1]. Форма зависит только от радиуса, поэтому
// размытие выполняется один раз, а дальше маска лишь умножается на цвет пятна.
const cv::Mat& glow_mask(int radius) {
    static std::map<int, cv::Mat> cache;
    cv::Mat& mask = cache[radius];
    if (mask.empty()) {
        const int reach = 3 * GLOW_SIGMA;  // дальше 3 сигм свечение незаметно
        const int half = radius + reach + 1;
        mask = cv::Mat::zeros(2 * half + 1, 2 * half + 1, CV_32F);
        cv::circle(mask, cv::Point(half, half), radius, cv::Scalar(1.0), -1);
        cv::GaussianBlur(mask, mask, cv::Size(2 * reach + 1, 2 * reach + 1), GLOW_SIGMA);
    }
    return mask;
}

}  // namespace

std::vector<MagicBlob> create_blobs(int count) {
    std::vector<MagicBlob> blobs;
    std::mt19937 rng(std::random_device{}());
    std::uniform_real_distribution<float> dist(-MAX_SPEED, MAX_SPEED);

    for (int i = 0; i < count; ++i) {
        MagicBlob blob;
        blob.position = cv::Point2f(WIDTH/2, HEIGHT/2);
        blob.velocity = cv::Point2f(dist(rng), dist(rng));
        blob.hue = static_cast<float>(i * 360 / BLOBS_COUNT);
        blob.radius = 25.0f;
        blob.phase = static_cast<float>(i) * 2 * CV_PI / BLOBS_COUNT;
        blobs.push_back(blob);
    }
    return blobs;
}

void update_blobs(std::vector<MagicBlob>& blobs, float dt) {
    static float time_acc = 0;
    time_acc += dt;

    float group_phase = 0.5f * std::sin(time_acc * 2 * CV_PI / SPREAD_INTERVAL) + 0.5f;

    for (auto& blob : blobs) {
        blob.hue += COLOR_SPEED;
        if (blob.hue > 360) blob.hue -= 360;
        blob.color = hue_to_bgr(blob.hue) * (0.7 + 0.3 * std::sin(blob.phase + time_acc * 3));

        cv::Point2f to_center(WIDTH/2 - blob.position.x, HEIGHT/2 - blob.position.y);
        float dist = cv::norm(to_center);
        if (dist > 0) {
            blob.velocity += GROUP_FORCE * group_phase * to_center / dist;
        }

        blob.position += blob.velocity;

        // Направляем скорость внутрь кадра, а не меняем знак: иначе пятно,
        // не успевшее вернуться за один шаг, застревает за границей.
        if (blob.position.x < 0) blob.velocity.x = std::abs(blob.velocity.x);
        else if (blob.position.x > WIDTH) blob.velocity.x = -std::abs(blob.velocity.x);
        if (blob.position.y < 0) blob.velocity.y = std::abs(blob.velocity.y);
        else if (blob.position.y > HEIGHT) blob.velocity.y = -std::abs(blob.velocity.y);
    }
}

cv::Mat render_blobs(const std::vector<MagicBlob>& blobs, cv::Size size) {
    cv::Mat overlay = cv::Mat::zeros(size, CV_8UC3);
    const cv::Rect bounds(cv::Point(0, 0), size);

    for (const auto& blob : blobs) {
        const cv::Mat& glow = glow_mask(cvRound(blob.radius));
        const cv::Point top_left(cvRound(blob.position.x) - glow.cols / 2,
                                 cvRound(blob.position.y) - glow.rows / 2);
        const cv::Rect visible = cv::Rect(top_left, glow.size()) & bounds;

        for (int y = visible.y; y < visible.br().y; ++y) {
            const float* intensity = glow.ptr<float>(y - top_left.y);
            cv::Vec3b* row = overlay.ptr<cv::Vec3b>(y);
            for (int x = visible.x; x < visible.br().x; ++x) {
                const float k = intensity[x - top_left.x];
                for (int c = 0; c < 3; ++c) {
                    row[x][c] = cv::saturate_cast<uchar>(row[x][c] + k * static_cast<float>(blob.color[c]));
                }
            }
        }
    }
    return overlay;
}
