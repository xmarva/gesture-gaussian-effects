#include <gtest/gtest.h>
#include "../src/Gesture.hpp"
#include "synthetic_hand.hpp"

#include <utility>
#include <vector>

namespace {

std::vector<std::pair<Gesture, Hand>> samples() {
    return {
        {Gesture::Point, make_hand(true, false, false, false)},
        {Gesture::Victory, make_hand(true, true, false, false)},
        {Gesture::Palm, make_hand(true, true, true, true)},
        {Gesture::Fist, make_hand(false, false, false, false)},
        {Gesture::Rock, make_hand(true, false, false, true)},
        {Gesture::Pinch, make_touching_hand(false)},
        {Gesture::Ok, make_touching_hand(true)},
    };
}

}  // namespace

TEST(GestureTests, RecognizesEachGesture) {
    for (const auto& s : samples()) {
        EXPECT_EQ(classify_gesture(s.second), s.first)
            << gesture_name(s.first) << " taken for " << gesture_name(classify_gesture(s.second));
    }
}

TEST(GestureTests, IgnoresRotationScaleAndMirroring) {
    for (const auto& s : samples())
        for (float degrees : {-120.0f, -45.0f, 30.0f, 90.0f, 180.0f})
            for (float scale : {0.3f, 2.5f})
                for (bool mirror : {false, true}) {
                    EXPECT_EQ(classify_gesture(transformed(s.second, degrees, scale, mirror)), s.first)
                        << gesture_name(s.first) << " at " << degrees << " x" << scale << " mirror " << mirror;
                }
}

TEST(GestureTests, UnknownPosesAreNone) {
    Hand thumbs_up = make_hand(false, false, false, false);
    set_point(thumbs_up, THUMB_TIP, thumbs_up.at(WRIST) + cv::Point2f(-130, -120));
    EXPECT_EQ(classify_gesture(thumbs_up), Gesture::None);

    EXPECT_EQ(classify_gesture(make_hand(false, true, false, false)), Gesture::None);
    EXPECT_EQ(classify_gesture(Hand()), Gesture::None) << "Degenerate hand";
}

TEST(GestureTests, FilterIgnoresFlicker) {
    GestureFilter filter(3);
    auto feed = [&](Hand hand) {
        std::vector<Hand> hands{hand};
        filter.update(hands);
        return hands[0].gesture;
    };
    const Hand palm = make_hand(true, true, true, true), fist = make_hand(false, false, false, false);

    EXPECT_EQ(feed(palm), Gesture::None);
    EXPECT_EQ(feed(palm), Gesture::None);
    EXPECT_EQ(feed(palm), Gesture::Palm);
    EXPECT_EQ(feed(fist), Gesture::Palm) << "One odd frame must not switch the gesture";
    EXPECT_EQ(feed(palm), Gesture::Palm);
    EXPECT_EQ(feed(fist), Gesture::Palm);
    EXPECT_EQ(feed(fist), Gesture::Palm);
    EXPECT_EQ(feed(fist), Gesture::Fist);

    std::vector<Hand> nobody;
    filter.update(nobody);
    EXPECT_EQ(feed(fist), Gesture::None) << "A lost hand must start over";
}
