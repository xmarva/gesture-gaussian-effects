#include <gtest/gtest.h>
#include "../src/HandEffects.hpp"
#include "synthetic_hand.hpp"

#include <algorithm>

namespace {

const cv::Size AREA(1280, 720);
constexpr float DT = 0.03f;

Hand hand_with(Gesture gesture, cv::Point2f wrist = cv::Point2f(400, 400)) {
    Hand hand = make_hand(true, true, true, true, wrist);
    hand.gesture = gesture;
    return hand;
}

double mean_distance(HandEffects& effects, cv::Point2f to) {
    double sum = 0;
    for (const auto& blob : effects.blobs()) sum += cv::norm(blob.position - to);
    return sum / effects.blobs().size();
}

void run(HandEffects& effects, const std::vector<Hand>& hands, int frames) {
    for (int i = 0; i < frames; ++i) effects.update(hands, DT);
}

// Пятна сеткой по кадру, неподвижные
void spread_out(HandEffects& effects) {
    auto& blobs = effects.blobs();
    for (size_t i = 0; i < blobs.size(); ++i) {
        blobs[i].position = cv::Point2f(140 + 250 * (i % 5), 120 + 240 * (i / 5));
        blobs[i].velocity = cv::Point2f(0, 0);
    }
}

}  // namespace

TEST(EffectTests, NothingHappensWithoutGesture) {
    HandEffects effects(AREA);
    run(effects, {hand_with(Gesture::None)}, 50);
    EXPECT_TRUE(effects.sparks().empty());
    for (const auto& blob : effects.blobs()) {
        EXPECT_LT(cv::norm(blob.velocity), 6);
        EXPECT_EQ(blob.radius, BLOB_RADIUS);
    }
}

TEST(EffectTests, FistGathersBlobs) {
    HandEffects effects(AREA);
    spread_out(effects);
    const Hand hand = hand_with(Gesture::Fist);
    const double before = mean_distance(effects, hand.palm());
    run(effects, {hand}, 90);
    EXPECT_LT(mean_distance(effects, hand.palm()), before / 3);
}

TEST(EffectTests, PalmPushesBlobsAwayWithOneFlash) {
    HandEffects effects(AREA);
    const Hand hand = hand_with(Gesture::Palm);
    for (auto& blob : effects.blobs()) {
        blob.position = hand.palm() + blob.velocity * 10;  // рядом с ладонью
        blob.velocity = cv::Point2f(0, 0);
    }
    const double before = mean_distance(effects, hand.palm());
    run(effects, {hand}, 1);
    const size_t flash = effects.sparks().size();
    EXPECT_GT(flash, 0u);
    run(effects, {hand}, 20);
    EXPECT_GT(mean_distance(effects, hand.palm()), before + 100);
    EXPECT_LE(effects.sparks().size(), flash) << "Flash must not repeat while the palm is open";
}

TEST(EffectTests, PinchGrabsNearestBlobAndThrowsIt) {
    HandEffects effects(AREA);
    spread_out(effects);
    Hand hand = hand_with(Gesture::Pinch);
    auto move_to = [&](cv::Point2f p) { set_point(hand, THUMB_TIP, p); set_point(hand, INDEX_TIP, p); };

    move_to({150, 130});  // рядом с пятном 0
    run(effects, {hand}, 20);
    for (int x = 150; x <= 550; x += 20) {
        move_to(cv::Point2f(x, 130));
        run(effects, {hand}, 1);
    }
    const auto& blob = effects.blobs()[0];
    EXPECT_LT(cv::norm(blob.position - cv::Point2f(550, 130)), 80) << "Blob does not follow the fingers";
    EXPECT_LT(cv::norm(effects.blobs()[14].position - cv::Point2f(1140, 600)), 80) << "Extra blob moved";

    hand.gesture = Gesture::None;
    const float x = blob.position.x;
    run(effects, {hand}, 10);
    EXPECT_GT(blob.position.x, x + 80) << "Released blob must keep flying";
}

TEST(EffectTests, TwoHandsGrabDifferentBlobs) {
    HandEffects effects(AREA, 2);
    Hand left = hand_with(Gesture::Pinch, {300, 400}), right = hand_with(Gesture::Pinch, {1000, 400});
    right.id = 2;
    run(effects, {left, right}, 40);
    EXPECT_GT(cv::norm(effects.blobs()[0].position - effects.blobs()[1].position), 500);
}

TEST(EffectTests, OkBuildsRing) {
    HandEffects effects(AREA);
    const Hand hand = hand_with(Gesture::Ok, {640, 420});
    run(effects, {hand}, 60);
    for (const auto& blob : effects.blobs()) {
        EXPECT_NEAR(cv::norm(blob.position - hand.palm()), 1.6 * hand.size(), 0.2 * hand.size());
    }
}

TEST(EffectTests, RockPulsesAndShiftsColors) {
    HandEffects effects(AREA);
    const float hue = effects.blobs()[0].hue;
    float widest = 0;
    for (int i = 0; i < 30; ++i) {
        effects.update({hand_with(Gesture::Rock)}, DT);
        widest = std::max(widest, effects.blobs()[0].radius);
    }
    EXPECT_NEAR(effects.blobs()[0].hue, hue + 240, 2);
    EXPECT_GT(widest, 1.3f * BLOB_RADIUS);

    run(effects, {}, 1);
    EXPECT_EQ(effects.blobs()[0].radius, BLOB_RADIUS) << "Size must return to normal";
}

TEST(EffectTests, SparksAppearAtFingertipsAndFade) {
    for (Gesture gesture : {Gesture::Point, Gesture::Victory}) {
        HandEffects effects(AREA);
        const Hand hand = hand_with(gesture);
        run(effects, {hand}, 1);
        ASSERT_FALSE(effects.sparks().empty()) << static_cast<int>(gesture);
        for (const auto& spark : effects.sparks()) {
            const double distance = std::min(cv::norm(spark.position - hand.at(INDEX_TIP)),
                                             cv::norm(spark.position - hand.at(MIDDLE_TIP)));
            EXPECT_LT(distance, 15);
        }
        run(effects, {hand}, 500);
        EXPECT_LE(effects.sparks().size(), 400u);
        run(effects, {}, 60);
        EXPECT_TRUE(effects.sparks().empty()) << "Sparks must fade out";
    }
}

TEST(EffectTests, RenderFitsAnyFrameSize) {
    for (cv::Size area : {cv::Size(500, 293), cv::Size(1920, 1080)}) {
        HandEffects effects(area);
        run(effects, {hand_with(Gesture::Point, {5, 5})}, 5);
        EXPECT_EQ(effects.render().size(), area);
        EXPECT_GT(cv::norm(effects.render(), cv::NORM_INF), 0);
    }
}
