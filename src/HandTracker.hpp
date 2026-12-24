#pragma once

#include "Hand.hpp"

#include <opencv2/core.hpp>
#include <opencv2/dnn.hpp>

#include <string>
#include <vector>

// Поиск и сопровождение кистей: детектор ладони находит новую руку, дальше
// область поиска берётся из точек предыдущего кадра, и детектор не нужен.
class HandTracker {
public:
    explicit HandTracker(const std::string& model_dir, int max_hands = 2);

    std::vector<Hand> track(const cv::Mat& frame);

private:
    struct Roi {              // квадрат, повёрнутый так, что пальцы смотрят вверх
        cv::Point2f center;
        cv::Point2f up;       // единичный вектор от запястья к пальцам
        float size;
    };
    struct Track {
        int id;
        Roi roi;
    };

    std::vector<Roi> detect_palms(const cv::Mat& frame);
    bool find_points(const cv::Mat& frame, const Roi& roi, Hand& hand);
    static Roi make_roi(const std::vector<cv::Point2f>& points, cv::Point2f up,
                        float shift, float scale);
    static Roi roi_from_hand(const Hand& hand);

    cv::dnn::Net palm_net_;
    cv::dnn::Net hand_net_;
    std::vector<cv::Point2f> anchors_;
    std::vector<Track> tracks_;
    int max_hands_;
    int next_id_ = 1;
    int frames_since_search_ = 0;
};
