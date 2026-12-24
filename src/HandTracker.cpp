#include "HandTracker.hpp"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <stdexcept>
#include <sys/stat.h>
#include <utility>

namespace {

constexpr int PALM_INPUT = 192;
constexpr int HAND_INPUT = 224;
constexpr int PALM_VALUES = 18;          // рамка (4) + 7 точек ладони (14)
constexpr float PALM_THRESHOLD = 0.5f;
constexpr float HAND_THRESHOLD = 0.7f;
constexpr float NMS_THRESHOLD = 0.3f;
constexpr int SEARCH_INTERVAL = 10;      // как часто искать вторую руку, кадров

cv::dnn::Net load_net(const std::string& path) {
    struct stat info;
    if (stat(path.c_str(), &info) != 0) {
        throw std::runtime_error("Model not found: " + path + "\nRun ./download_models.sh first.");
    }
    return cv::dnn::readNet(path);
}

// Сети обучены на RGB [0, 1] с раскладкой NHWC, которую blobFromImage не умеет
cv::Mat to_blob(const cv::Mat& bgr) {
    cv::Mat rgb;
    cv::cvtColor(bgr, rgb, cv::COLOR_BGR2RGB);
    const int shape[] = {1, bgr.rows, bgr.cols, 3};
    cv::Mat blob(4, shape, CV_32F);
    cv::Mat view(bgr.rows, bgr.cols, CV_32FC3, blob.ptr<float>());
    rgb.convertTo(view, CV_32F, 1.0 / 255.0);
    return blob;
}

cv::Point2f unit(cv::Point2f v) {
    const float length = std::hypot(v.x, v.y);
    return length > 1e-6f ? v / length : cv::Point2f(0, -1);
}

float length(cv::Point2f v) { return std::hypot(v.x, v.y); }

}  // namespace

HandTracker::HandTracker(const std::string& model_dir, int max_hands)
    : palm_net_(load_net(model_dir + "/palm_detection_mediapipe_2023feb.onnx")),
      hand_net_(load_net(model_dir + "/handpose_estimation_mediapipe_2023feb.onnx")),
      max_hands_(max_hands) {
    // Сетка якорей детектора: 24x24 по 2 на ячейку и 12x12 по 6
    for (const auto& layer : {std::pair<int, int>{24, 2}, std::pair<int, int>{12, 6}}) {
        for (int y = 0; y < layer.first; ++y)
            for (int x = 0; x < layer.first; ++x)
                for (int k = 0; k < layer.second; ++k)
                    anchors_.emplace_back((x + 0.5f) / layer.first, (y + 0.5f) / layer.first);
    }
}

std::vector<Hand> HandTracker::track(const cv::Mat& frame) {
    std::vector<Hand> hands;
    std::vector<Track> tracks;

    auto add = [&](const Roi& roi, int id) {
        Hand hand;
        if (static_cast<int>(hands.size()) >= max_hands_ || !find_points(frame, roi, hand)) return;
        for (const auto& other : hands) {
            if (length(hand.palm() - other.palm()) < 0.5f * other.size()) return;
        }
        hand.id = id ? id : next_id_++;
        hands.push_back(hand);
        tracks.push_back({hand.id, roi_from_hand(hand)});
    };

    for (const auto& track : tracks_) add(track.roi, track.id);

    ++frames_since_search_;
    const bool has_room = static_cast<int>(hands.size()) < max_hands_;
    if (hands.empty() || (has_room && frames_since_search_ >= SEARCH_INTERVAL)) {
        frames_since_search_ = 0;
        for (const auto& roi : detect_palms(frame)) add(roi, 0);
    }

    tracks_ = tracks;
    return hands;
}

std::vector<HandTracker::Roi> HandTracker::detect_palms(const cv::Mat& frame) {
    // Вписываем кадр в квадрат с сохранением пропорций
    const float scale = static_cast<float>(PALM_INPUT) / std::max(frame.cols, frame.rows);
    const cv::Size fitted(std::max(1, cvRound(frame.cols * scale)), std::max(1, cvRound(frame.rows * scale)));
    const cv::Point offset((PALM_INPUT - fitted.width) / 2, (PALM_INPUT - fitted.height) / 2);
    cv::Mat input = cv::Mat::zeros(PALM_INPUT, PALM_INPUT, CV_8UC3);
    cv::Mat target = input(cv::Rect(offset, fitted));
    cv::resize(frame, target, fitted, 0, 0, cv::INTER_AREA);

    std::vector<cv::Mat> out;
    palm_net_.setInput(to_blob(input));
    palm_net_.forward(out, std::vector<cv::String>{"Identity", "Identity_1"});
    const float* values = out[0].ptr<float>();
    const float* logits = out[1].ptr<float>();

    std::vector<cv::Rect2d> boxes;
    std::vector<float> scores;
    std::vector<int> ids;
    for (int i = 0; i < static_cast<int>(anchors_.size()); ++i) {
        const float score = 1.0f / (1.0f + std::exp(-logits[i]));
        if (score < PALM_THRESHOLD) continue;
        const float* v = values + i * PALM_VALUES;
        boxes.emplace_back(v[0] - v[2] / 2 + anchors_[i].x * PALM_INPUT,
                           v[1] - v[3] / 2 + anchors_[i].y * PALM_INPUT, v[2], v[3]);
        scores.push_back(score);
        ids.push_back(i);
    }

    std::vector<int> keep;
    if (!boxes.empty()) cv::dnn::NMSBoxes(boxes, scores, PALM_THRESHOLD, NMS_THRESHOLD, keep);

    std::vector<Roi> rois;
    for (int k : keep) {
        const float* v = values + ids[k] * PALM_VALUES;
        std::vector<cv::Point2f> points;
        for (int p = 0; p < 7; ++p) {
            const cv::Point2f in_input(v[4 + 2 * p] + anchors_[ids[k]].x * PALM_INPUT,
                                       v[5 + 2 * p] + anchors_[ids[k]].y * PALM_INPUT);
            points.push_back((in_input - cv::Point2f(offset)) / scale);
        }
        // Точка 0 - запястье, точка 2 - основание среднего пальца
        rois.push_back(make_roi(points, unit(points[2] - points[0]), 0.4f, 3.0f));
    }
    return rois;
}

bool HandTracker::find_points(const cv::Mat& frame, const Roi& roi, Hand& hand) {
    if (roi.size < 8) return false;

    // Оси вырезанного квадрата в координатах кадра
    const cv::Point2f down = -roi.up;
    const cv::Point2f right(down.y, -down.x);
    const float k = roi.size / HAND_INPUT;
    const cv::Point2f origin = roi.center - (right + down) * (roi.size / 2);
    const cv::Matx23f to_frame(right.x * k, down.x * k, origin.x,
                               right.y * k, down.y * k, origin.y);

    cv::Mat crop;
    cv::warpAffine(frame, crop, to_frame, cv::Size(HAND_INPUT, HAND_INPUT),
                   cv::INTER_LINEAR | cv::WARP_INVERSE_MAP);

    std::vector<cv::Mat> out;
    hand_net_.setInput(to_blob(crop));
    // Точки, уверенность, левая/правая, точки в метрах. Нужны первые два, но
    // OpenCV 5 требует запрашивать все выходы сразу.
    hand_net_.forward(out, std::vector<cv::String>{"Identity", "Identity_1", "Identity_2", "Identity_3"});

    hand.score = out[1].ptr<float>()[0];
    if (!(hand.score >= HAND_THRESHOLD)) return false;

    const float* p = out[0].ptr<float>();
    for (int i = 0; i < HAND_POINTS; ++i, p += 3) {
        const cv::Point2f point = origin + right * (p[0] * k) + down * (p[1] * k);
        hand.points[i] = cv::Point3f(point.x, point.y, p[2] * k);
    }
    return true;
}

// Квадрат вокруг точек: рамка строится в повёрнутых осях, сдвигается к пальцам
// на shift своей высоты и увеличивается в scale раз.
HandTracker::Roi HandTracker::make_roi(const std::vector<cv::Point2f>& points, cv::Point2f up,
                                       float shift, float scale) {
    const cv::Point2f down = -up;
    const cv::Point2f right(down.y, -down.x);
    cv::Point2f low(FLT_MAX, FLT_MAX), high(-FLT_MAX, -FLT_MAX);
    for (const auto& p : points) {
        const cv::Point2f q(p.dot(right), p.dot(down));
        low = {std::min(low.x, q.x), std::min(low.y, q.y)};
        high = {std::max(high.x, q.x), std::max(high.y, q.y)};
    }
    const cv::Point2f size = high - low;
    cv::Point2f center = (low + high) / 2;
    center.y -= shift * size.y;
    return {right * center.x + down * center.y, up, scale * std::max(size.x, size.y)};
}

HandTracker::Roi HandTracker::roi_from_hand(const Hand& hand) {
    // Кончики пальцев не берём: они двигаются сильнее всего и дёргали бы область
    std::vector<cv::Point2f> points;
    for (int i : {0, 1, 2, 3, 5, 6, 9, 10, 13, 14, 17, 18}) points.push_back(hand.at(i));
    const cv::Point2f knuckles = (hand.at(INDEX_PIP) + hand.at(RING_PIP)) / 4 + hand.at(MIDDLE_PIP) / 2;
    return make_roi(points, unit(knuckles - hand.at(WRIST)), 0.1f, 2.0f);
}
