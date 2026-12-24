#include "GlowCanvas.hpp"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>

namespace {

constexpr int SOFT_SCALE = 4;
constexpr int SHIFT = 4;          // дробные координаты, чтобы движение было плавным
constexpr float EXPOSURE = 170;   // чем меньше, тем быстрее свет уходит в белый

cv::Point fixed(cv::Point2f p) { return {cvRound(p.x * (1 << SHIFT)), cvRound(p.y * (1 << SHIFT))}; }

bool drawable(cv::Point2f p) { return std::abs(p.x) < 1e5f && std::abs(p.y) < 1e5f; }

}  // namespace

GlowCanvas::GlowCanvas(cv::Size size)
    : sharp_(size, CV_8UC3),
      soft_((size.height + SOFT_SCALE - 1) / SOFT_SCALE, (size.width + SOFT_SCALE - 1) / SOFT_SCALE, CV_32FC3),
      unit_(std::max(size.width, size.height) / 1280.0f) {
    clear();
}

void GlowCanvas::clear() {
    sharp_.setTo(cv::Scalar::all(0));
    soft_.setTo(cv::Scalar::all(0));
}

void GlowCanvas::splat(cv::Point2f center, float radius, const cv::Scalar& color) {
    if (!drawable(center) || radius <= 0) return;
    // Один пиксель мягкого слоя накрывает SOFT_SCALE пикселей кадра: совмещаем их центры
    const cv::Point2f c = (center + cv::Point2f(0.5f, 0.5f)) / SOFT_SCALE - cv::Point2f(0.5f, 0.5f);
    const float r = std::max(radius / SOFT_SCALE, 1.0f);
    const float k = -3.0f / (r * r);
    const float edge = std::exp(-3.0f);  // вычитаем остаток на краю, чтобы пятно гасло до нуля
    const int x0 = std::max(0, cvCeil(c.x - r)), x1 = std::min(soft_.cols - 1, cvFloor(c.x + r));
    const int y0 = std::max(0, cvCeil(c.y - r)), y1 = std::min(soft_.rows - 1, cvFloor(c.y + r));
    if (x0 > x1 || y0 > y1) return;

    // Гауссиана разделима: экспоненты по x считаем один раз на все строки
    thread_local std::vector<float> across;
    across.resize(x1 - x0 + 1);
    for (int x = x0; x <= x1; ++x) across[x - x0] = std::exp(k * (x - c.x) * (x - c.x));

    const cv::Vec3f light(static_cast<float>(color[0]), static_cast<float>(color[1]), static_cast<float>(color[2]));
    for (int y = y0; y <= y1; ++y) {
        const float down = std::exp(k * (y - c.y) * (y - c.y));
        cv::Vec3f* row = soft_.ptr<cv::Vec3f>(y);
        for (int x = x0; x <= x1; ++x) {
            const float amount = down * across[x - x0] - edge;
            if (amount > 0) row[x] += light * amount;
        }
    }
}

void GlowCanvas::line(cv::Point2f a, cv::Point2f b, const cv::Scalar& color, float width) {
    if (!drawable(a) || !drawable(b)) return;
    cv::line(sharp_, fixed(a), fixed(b), color, std::max(1, cvRound(width * unit_)), cv::LINE_AA, SHIFT);
}

void GlowCanvas::path(const std::vector<cv::Point2f>& points, const cv::Scalar& color, float width, bool closed) {
    if (points.size() < 2 || !std::all_of(points.begin(), points.end(), drawable)) return;
    std::vector<cv::Point> shifted;
    for (const auto& p : points) shifted.push_back(fixed(p));
    cv::polylines(sharp_, shifted, closed, color, std::max(1, cvRound(width * unit_)), cv::LINE_AA, SHIFT);
}

void GlowCanvas::dot(cv::Point2f center, float radius, const cv::Scalar& color) {
    if (!drawable(center)) return;
    const int r = std::max(1 << (SHIFT - 1), cvRound(radius * unit_ * (1 << SHIFT)));
    cv::circle(sharp_, fixed(center), r, color, -1, cv::LINE_AA, SHIFT);
}

cv::Mat GlowCanvas::blend(const cv::Mat& frame) const {
    // Ореол чётких линий: узкий делает их неоновыми, широкий освещает всё вокруг
    cv::Mat small, narrow, wide;
    cv::resize(sharp_, small, soft_.size(), 0, 0, cv::INTER_AREA);
    small.convertTo(small, CV_32F);
    cv::GaussianBlur(small, narrow, cv::Size(0, 0), std::max(0.8f, 1.6f * unit_));
    cv::GaussianBlur(small, wide, cv::Size(0, 0), std::max(2.0f, 9.0f * unit_));

    // Свет не обрезается на 255, а плавно насыщается, как на плёнке
    cv::Mat light = (soft_ + narrow * 0.9 + wide * 1.5) * (-1.0 / EXPOSURE);
    cv::exp(light, light);
    light.convertTo(light, CV_8U, -255, 255);
    cv::resize(light, light, frame.size(), 0, 0, cv::INTER_LINEAR);

    light += frame;
    light += sharp_;
    return light;
}

cv::Scalar hsv(float hue, float saturation, float value) {
    auto channel = [&](float n) {
        const float k = std::fmod(n + hue / 60 + 600, 6.0f);
        return 255.0 * value * (1 - saturation * std::max(0.0f, std::min({k, 4 - k, 1.0f})));
    };
    return cv::Scalar(channel(1), channel(3), channel(5));
}
