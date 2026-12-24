#include <gtest/gtest.h>
#include "../src/Gesture.hpp"
#include "../src/HandTracker.hpp"
#include "config.h"

#include <opencv2/videoio.hpp>

#include <fstream>
#include <map>

TEST(TrackerTests, MissingModelIsReported) {
    EXPECT_THROW(HandTracker("/no/such/dir"), std::runtime_error);
}

// Настоящая рука: на записи imgs/gestures.gif жесты подписаны, с ними и сверяемся
TEST(TrackerTests, RecognizesRecordedGestures) {
    if (!std::ifstream(MODEL_DIR "/handpose_estimation_mediapipe_2023feb.onnx")) {
        GTEST_SKIP() << "No models, run ./download_models.sh";
    }
    const std::map<int, Gesture> expected = {
        {8, Gesture::Point},  {22, Gesture::Palm}, {45, Gesture::Fist}, {63, Gesture::Ok},
        {72, Gesture::Rock},  {80, Gesture::Palm}, {88, Gesture::None},
    };

    cv::VideoCapture cap(TEST_IMAGES_DIR "/gestures.gif");
    ASSERT_TRUE(cap.isOpened());
    HandTracker tracker(MODEL_DIR);
    GestureFilter filter;
    cv::Mat frame;
    int first_id = 0;
    for (int i = 0; cap.read(frame); ++i) {
        auto hands = tracker.track(frame);
        filter.update(hands);
        ASSERT_LE(hands.size(), 1u) << "One hand is counted twice, frame " << i;
        if (!expected.count(i)) continue;

        ASSERT_EQ(hands.size(), 1u) << "Hand is lost, frame " << i;
        EXPECT_EQ(hands[0].gesture, expected.at(i))
            << "frame " << i << ": " << gesture_name(hands[0].gesture);
        if (!first_id) first_id = hands[0].id;
        if (i <= 45) EXPECT_EQ(hands[0].id, first_id) << "Track is broken, frame " << i;
    }
}

TEST(TrackerTests, EmptySceneHasNoHands) {
    if (!std::ifstream(MODEL_DIR "/handpose_estimation_mediapipe_2023feb.onnx")) {
        GTEST_SKIP() << "No models, run ./download_models.sh";
    }
    HandTracker tracker(MODEL_DIR);
    EXPECT_TRUE(tracker.track(cv::Mat(720, 1280, CV_8UC3, cv::Scalar(90, 90, 90))).empty());
}
