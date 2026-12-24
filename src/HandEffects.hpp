#pragma once

#include "Hand.hpp"
#include "MagicBlob.hpp"

#include <map>
#include <random>
#include <vector>

struct Spark {
    cv::Point2f position;
    cv::Point2f velocity;
    cv::Scalar color;
    float life;  // от 1 до 0
};

// Пятна и искры, которыми управляют жесты:
//   Point   - за кончиком пальца тянется след из искр
//   Victory - фонтаны искр из двух пальцев
//   Palm    - вспышка, пятна разлетаются от ладони
//   Fist    - пятна закручиваются вихрем вокруг кулака
//   Pinch   - ближайшее пятно летит к пальцам, при отпускании его можно бросить
//   Ok      - пятна выстраиваются во вращающееся кольцо
//   Rock    - пятна пульсируют и быстро меняют цвет
class HandEffects {
public:
    explicit HandEffects(cv::Size area, int blob_count = BLOBS_COUNT);

    void update(const std::vector<Hand>& hands, float dt);
    cv::Mat render() const;

    std::vector<MagicBlob>& blobs() { return blobs_; }
    const std::vector<Spark>& sparks() const { return sparks_; }

private:
    void apply(const Hand& hand, bool started);
    void swirl(const Hand& hand);
    void push_away(const Hand& hand);
    void ring(const Hand& hand);
    void grab(const Hand& hand);
    void disco();
    void emit(cv::Point2f position, cv::Point2f velocity, float spread, int count);
    void update_sparks(float dt);

    cv::Size area_;
    float unit_;                      // масштаб скоростей: 1 для кадра шириной 1280
    float time_ = 0;
    std::vector<MagicBlob> blobs_;
    std::vector<Spark> sparks_;
    std::map<int, Gesture> gestures_; // жест каждой руки на прошлом кадре
    std::map<int, size_t> grabbed_;   // какое пятно держит рука
    std::mt19937 rng_{std::random_device{}()};
};
