#include <gtest/gtest.h>
#include "../src/Gesture.hpp"
#include "../src/HandEffects.hpp"
#include "synthetic_hand.hpp"

#include <map>

namespace {

const cv::Size AREA(1280, 720);
constexpr float DT = 1 / 30.0f;
const Gesture ALL[] = {Gesture::Point, Gesture::Victory, Gesture::Palm, Gesture::Fist,
                       Gesture::Pinch, Gesture::Ok,      Gesture::Rock};

// Рука в позе, которая соответствует жесту
Hand hand_with(Gesture gesture, cv::Point2f wrist = cv::Point2f(640, 520)) {
    Hand hand;
    switch (gesture) {
        case Gesture::Point:   hand = make_hand(true, false, false, false, wrist); break;
        case Gesture::Victory: hand = make_hand(true, true, false, false, wrist); break;
        case Gesture::Fist:    hand = make_hand(false, false, false, false, wrist); break;
        case Gesture::Rock:    hand = make_hand(true, false, false, true, wrist); break;
        case Gesture::Pinch:
        case Gesture::Ok:      hand = transformed(make_touching_hand(gesture == Gesture::Ok), 0, 1, false);
                               for (auto& p : hand.points) p += cv::Point3f(wrist.x - 640, wrist.y - 360, 0);
                               break;
        default:               hand = make_hand(true, true, true, true, wrist); break;
    }
    hand.gesture = gesture;
    return hand;
}

void run(HandEffects& effects, const std::vector<Hand>& hands, int frames) {
    for (int i = 0; i < frames; ++i) effects.update(hands, DT);
}

// Чистый свет эффекта, без видео и без фоновых пятен
cv::Mat light(HandEffects& effects) {
    cv::Mat image = effects.render(cv::Mat::zeros(AREA, CV_8UC3));
    image.convertTo(image, CV_32F);
    return image;
}

// Средний свет за секунду: сглаживает мерцание и случайные частицы
cv::Mat average_light(Gesture gesture) {
    HandEffects effects(AREA, 0);
    run(effects, {hand_with(gesture)}, 30);
    cv::Mat sum = cv::Mat::zeros(AREA, CV_32FC3);
    for (int i = 0; i < 10; ++i) {
        run(effects, {hand_with(gesture)}, 3);
        sum += light(effects) / 10;
    }
    return sum;
}

}  // namespace

TEST(EffectTests, IdleSceneHasOnlyBlobs) {
    HandEffects effects(AREA), empty(AREA, 0);
    run(effects, {hand_with(Gesture::None)}, 10);
    EXPECT_EQ(effects.active(), 0u);
    EXPECT_GT(cv::norm(light(effects), cv::NORM_INF), 0);
    EXPECT_EQ(cv::norm(light(empty), cv::NORM_INF), 0);
}

TEST(EffectTests, GesturesLookDifferent) {
    std::map<Gesture, cv::Mat> looks;
    for (Gesture gesture : ALL) {
        cv::Mat look = average_light(gesture);
        ASSERT_GT(cv::mean(look)[0] + cv::mean(look)[1] + cv::mean(look)[2], 3) << gesture_name(gesture) << " is too dark";
        cv::normalize(look.reshape(1), look);
        looks[gesture] = look;
    }
    for (const auto& a : looks)
        for (const auto& b : looks) {
            if (a.first >= b.first) continue;
            // Косинус угла между картинками. Один и тот же эффект в двух прогонах
            // даёт 0.99, самые похожие разные (Point и Victory) - около 0.86
            EXPECT_LT(a.second.dot(b.second), 0.92) << gesture_name(a.first) << " looks like " << gesture_name(b.first);
        }
}

TEST(EffectTests, PaletteFitsTheEffect) {
    auto tint = [](Gesture gesture) { return cv::mean(average_light(gesture)); };  // B, G, R
    const cv::Scalar lightning = tint(Gesture::Victory), circle = tint(Gesture::Palm);
    const cv::Scalar flame = tint(Gesture::Fist), star = tint(Gesture::Pinch);
    EXPECT_GT(lightning[0], 1.2 * lightning[2]) << "Lightning must be blue";
    EXPECT_GT(circle[2], 1.5 * circle[0]) << "Magic circle must be golden";
    EXPECT_GT(flame[2], 1.4 * flame[1]) << "Flame must be red";
    EXPECT_GT(star[1], 1.5 * star[2]) << "Star must be green";
}

TEST(EffectTests, LightStaysNearTheHand) {
    for (Gesture gesture : {Gesture::Point, Gesture::Victory, Gesture::Palm, Gesture::Fist, Gesture::Pinch}) {
        HandEffects effects(AREA, 0);
        const Hand hand = hand_with(gesture, {300, 520});
        run(effects, {hand}, 30);
        const cv::Mat image = light(effects);
        const cv::Scalar near = cv::mean(image(cv::Rect(100, 150, 400, 400)));
        const cv::Scalar far = cv::mean(image(cv::Rect(860, 150, 400, 400)));
        EXPECT_GT(near[0] + near[1] + near[2], 10 * (far[0] + far[1] + far[2]) + 1) << gesture_name(gesture);
    }
}

TEST(EffectTests, EffectsFadeAfterTheGesture) {
    for (Gesture gesture : ALL) {
        HandEffects effects(AREA, 0);
        run(effects, {hand_with(gesture)}, 60);
        EXPECT_EQ(effects.active(), 1u) << gesture_name(gesture);
        run(effects, {}, 1);
        EXPECT_EQ(effects.active(), 1u) << gesture_name(gesture) << " must not vanish at once";
        run(effects, {}, 150);
        EXPECT_EQ(effects.active(), 0u) << gesture_name(gesture) << " never ends";
        EXPECT_EQ(cv::norm(light(effects), cv::NORM_INF), 0);
    }
}

TEST(EffectTests, ReleasedStarFliesOn) {
    HandEffects effects(AREA, 0);
    for (int x = 200; x <= 500; x += 20) run(effects, {hand_with(Gesture::Pinch, cv::Point2f(x, 520))}, 1);
    auto center = [&] {  // центр зелёного света по горизонтали
        const cv::Mat image = light(effects);
        double sum = 0, weighted = 0;
        for (int y = 0; y < image.rows; ++y)
            for (int x = 0; x < image.cols; ++x) {
                const float green = image.at<cv::Vec3f>(y, x)[1];
                sum += green;
                weighted += green * x;
            }
        return weighted / sum;
    };
    const double before = center();
    run(effects, {hand_with(Gesture::None, {500, 520})}, 12);
    EXPECT_GT(center(), before + 100);
}

TEST(EffectTests, HandsHaveSeparateEffects) {
    HandEffects effects(AREA, 0);
    Hand left = hand_with(Gesture::Fist, {300, 520}), right = hand_with(Gesture::Pinch, {1000, 520});
    right.id = 2;
    run(effects, {left, right}, 30);
    EXPECT_EQ(effects.active(), 2u);
    const cv::Mat image = light(effects);
    const cv::Scalar fire = cv::mean(image(cv::Rect(150, 150, 350, 400)));
    const cv::Scalar star = cv::mean(image(cv::Rect(800, 150, 350, 400)));
    EXPECT_GT(fire[2], fire[1]);
    EXPECT_GT(star[1], star[2]);
}

TEST(EffectTests, SceneDimsDuringTheEffect) {
    HandEffects effects(AREA, 0);
    const cv::Mat frame(AREA, CV_8UC3, cv::Scalar::all(200));
    const cv::Rect corner(1200, 640, 80, 80);
    const double idle = cv::mean(effects.render(frame)(corner))[1];
    run(effects, {hand_with(Gesture::Point, {300, 400})}, 30);
    EXPECT_LT(cv::mean(effects.render(frame)(corner))[1], idle / 2);
    run(effects, {}, 200);
    EXPECT_NEAR(cv::mean(effects.render(frame)(corner))[1], idle, 1) << "Light must come back";
}

TEST(EffectTests, AnyFrameSizeAndHandPosition) {
    for (cv::Size area : {cv::Size(160, 120), cv::Size(500, 293), cv::Size(1920, 1080)})
        for (Gesture gesture : ALL)
            for (cv::Point2f wrist : {cv::Point2f(5, 5), cv::Point2f(-400, 3000)}) {
                HandEffects effects(area);
                run(effects, {hand_with(gesture, wrist)}, 12);
                EXPECT_EQ(effects.render(cv::Mat::zeros(area, CV_8UC3)).size(), area);
            }
}
