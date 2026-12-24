#pragma once

#include <opencv2/core.hpp>

#include <vector>

// Холст, на котором рисуют светом. Чёткие линии и точки получают ореол,
// мягкий свет складывается из двумерных гауссовых пятен (сплатов).
class GlowCanvas {
public:
    explicit GlowCanvas(cv::Size size);

    cv::Size size() const { return sharp_.size(); }
    float unit() const { return unit_; }  // масштаб: 1 для кадра шириной 1280

    void clear();

    // Цвета в BGR, 0-255. Толщина и радиус точки в пикселях кадра шириной 1280,
    // координаты и радиус сплата - в пикселях текущего кадра.
    void splat(cv::Point2f center, float radius, const cv::Scalar& color);
    void line(cv::Point2f a, cv::Point2f b, const cv::Scalar& color, float width);
    void path(const std::vector<cv::Point2f>& points, const cv::Scalar& color, float width,
              bool closed = false);
    void dot(cv::Point2f center, float radius, const cv::Scalar& color);

    cv::Mat blend(const cv::Mat& frame) const;  // кадр со светом поверх

private:
    cv::Mat sharp_;  // CV_8UC3, полный размер
    cv::Mat soft_;   // CV_32FC3, вчетверо меньше: мягкому свету детали не нужны
    float unit_;
};

cv::Scalar hsv(float hue, float saturation, float value);  // hue в градусах, остальное 0-1
