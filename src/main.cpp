#include "Gesture.hpp"
#include "HandEffects.hpp"
#include "HandTracker.hpp"
#include "config.h"

#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>

#include <algorithm>
#include <iostream>
#include <memory>
#include <string>

namespace {

const char* USAGE =
    "Usage: MagicSplats [--video FILE] [--output FILE] [--debug]\n"
    "  --video FILE   read a video file instead of the webcam\n"
    "  --output FILE  write the result to a video file; with --video, no window is opened\n"
    "  --debug        draw hand points and gesture names\n"
    "Keys: Esc - quit, D - toggle debug view\n";

void draw_hand(cv::Mat& frame, const Hand& hand) {
    const cv::Scalar line(255, 255, 255), dot(0, 200, 255);
    for (int finger = 1; finger < HAND_POINTS; finger += 4) {
        cv::line(frame, hand.at(WRIST), hand.at(finger), line, 1, cv::LINE_AA);
        for (int i = finger; i < finger + 3; ++i) {
            cv::line(frame, hand.at(i), hand.at(i + 1), line, 1, cv::LINE_AA);
        }
    }
    for (int i = 0; i < HAND_POINTS; ++i) cv::circle(frame, hand.at(i), 3, dot, -1, cv::LINE_AA);
    cv::putText(frame, gesture_name(hand.gesture), hand.at(WRIST) + cv::Point2f(12, 0),
                cv::FONT_HERSHEY_SIMPLEX, 0.7, dot, 2, cv::LINE_AA);
}

int run(const std::string& video, const std::string& output, bool debug) {
    HandTracker tracker(MODEL_DIR);
    GestureFilter filter;

    const bool camera = video.empty();
    cv::VideoCapture cap;
    if (camera) {
        cap.open(0);
        cap.set(cv::CAP_PROP_FRAME_WIDTH, WIDTH);
        cap.set(cv::CAP_PROP_FRAME_HEIGHT, HEIGHT);
    } else {
        cap.open(video);
    }
    if (!cap.isOpened()) {
        std::cerr << "Cannot open " << (camera ? "the webcam" : video) << "\n";
        return 1;
    }

    double fps = cap.get(cv::CAP_PROP_FPS);
    if (!(fps > 0 && fps <= 240)) fps = 30;

    std::unique_ptr<HandEffects> effects;
    cv::VideoWriter writer;
    cv::Mat frame;
    int frames = 0, written = 0;
    const int64 first = cv::getTickCount();
    int64 previous = first;

    while (cap.read(frame) && !frame.empty()) {
        const int64 started = cv::getTickCount();
        // Камера отдаёт кадры неравномерно, поэтому для неё берём настоящее время
        const double dt = camera ? (started - previous) / cv::getTickFrequency() : 1.0 / fps;
        previous = started;
        if (camera) cv::flip(frame, frame, 1);  // как в зеркале: так проще управлять рукой
        if (!effects) effects = std::make_unique<HandEffects>(frame.size());

        std::vector<Hand> hands = tracker.track(frame);
        filter.update(hands);
        effects->update(hands, static_cast<float>(dt));
        frame = effects->render(frame);
        if (debug) for (const auto& hand : hands) draw_hand(frame, hand);
        ++frames;

        if (!output.empty()) {
            if (!writer.isOpened() &&
                !writer.open(output, cv::VideoWriter::fourcc('m', 'p', '4', 'v'), fps, frame.size())) {
                std::cerr << "Cannot write " << output << "\n";
                return 1;
            }
            // В записи с камеры повторяем кадры, чтобы скорость совпала с настоящей
            const double seconds = (cv::getTickCount() - first) / cv::getTickFrequency();
            const int due = camera ? std::max(written + 1, cvRound(seconds * fps)) : written + 1;
            for (; written < due; ++written) writer.write(frame);
            if (!camera) continue;
        }

        cv::imshow("Magic Splats", frame);
        int delay = 1;  // камера сама задаёт темп, а файл надо притормаживать
        if (!camera) {
            const double spent = (cv::getTickCount() - started) * 1000.0 / cv::getTickFrequency();
            delay = std::max(1, cvRound(1000.0 / fps - spent));
        }
        const int key = cv::waitKey(delay) & 0xFF;
        if (key == 27) break;
        if (key == 'd' || key == 'D') debug = !debug;
    }
    if (!output.empty()) std::cout << "Wrote " << written << " frames to " << output << "\n";
    return frames > 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    std::string video, output;
    bool debug = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--video" && i + 1 < argc) video = argv[++i];
        else if (arg == "--output" && i + 1 < argc) output = argv[++i];
        else if (arg == "--debug") debug = true;
        else {
            const bool help = arg == "--help" || arg == "-h";
            (help ? std::cout : std::cerr) << USAGE;
            return help ? 0 : 1;
        }
    }
    try {
        return run(video, output, debug);
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
