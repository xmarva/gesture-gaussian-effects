#pragma once

#include <opencv2/core.hpp>
#include <vector>

constexpr int WIDTH = 1280;
constexpr int HEIGHT = 720;
constexpr int BLOBS_COUNT = 15;
constexpr float MAX_SPEED = 2.5f;
constexpr float BLOB_RADIUS = 25.0f;

struct MagicBlob {
    cv::Point2f position;
    cv::Point2f velocity;
    cv::Scalar color;
    float radius;
    float hue;
    float phase;
};

// area - размер кадра, в котором движутся пятна
std::vector<MagicBlob> create_blobs(int count, cv::Size area = cv::Size(WIDTH, HEIGHT));
void update_blobs(std::vector<MagicBlob>& blobs, float dt, cv::Size area = cv::Size(WIDTH, HEIGHT));
void draw_blobs(cv::Mat& overlay, const std::vector<MagicBlob>& blobs);
cv::Mat render_blobs(const std::vector<MagicBlob>& blobs, cv::Size size);

cv::Scalar hue_to_bgr(float hue);  // hue в градусах

// Прибавляет к overlay (CV_8UC3) размытый круг: чем больше sigma, тем мягче край
void draw_glow(cv::Mat& overlay, cv::Point2f position, int radius, int sigma, const cv::Scalar& color);
