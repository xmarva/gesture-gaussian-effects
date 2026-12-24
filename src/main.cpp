#include "MagicBlob.hpp"

#include <opencv2/highgui.hpp>
#include <opencv2/videoio.hpp>

int main() {
    cv::VideoCapture cap(0);
    if (!cap.isOpened()) return -1;
    
    cap.set(cv::CAP_PROP_FRAME_WIDTH, WIDTH);
    cap.set(cv::CAP_PROP_FRAME_HEIGHT, HEIGHT);
    
    auto blobs = create_blobs(BLOBS_COUNT);
    cv::Mat frame;
    
    while (true) {
        cap >> frame;
        if (frame.empty()) break;
        
        float dt = 0.03f;
        update_blobs(blobs, dt);
        
        cv::addWeighted(frame, 0.7, render_blobs(blobs, frame.size()), 0.6, 0, frame);
        
        cv::imshow("Magic Blobs", frame);
        if (cv::waitKey(30) == 27) break;
    }
    return 0;
}
