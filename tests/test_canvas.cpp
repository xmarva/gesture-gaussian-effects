#include <gtest/gtest.h>
#include "../src/GlowCanvas.hpp"

#include <limits>

namespace {

const cv::Size SIZE(400, 300);

cv::Mat light(const GlowCanvas& canvas) {
    return canvas.blend(cv::Mat::zeros(canvas.size(), CV_8UC3));
}

int brightness(const cv::Mat& image, int x, int y) {
    const cv::Vec3b p = image.at<cv::Vec3b>(y, x);
    return p[0] + p[1] + p[2];
}

}  // namespace

TEST(CanvasTests, EmptyCanvasKeepsFrame) {
    GlowCanvas canvas(SIZE);
    const cv::Mat frame(SIZE, CV_8UC3, cv::Scalar(10, 120, 250));
    EXPECT_EQ(cv::norm(canvas.blend(frame), frame, cv::NORM_INF), 0);

    canvas.splat({200, 150}, 80, {200, 200, 200});
    canvas.line({10, 10}, {390, 290}, {255, 255, 255}, 5);
    canvas.clear();
    EXPECT_EQ(cv::norm(canvas.blend(frame), frame, cv::NORM_INF), 0) << "clear() left some light";
}

TEST(CanvasTests, SplatFadesFromCenterToRadius) {
    GlowCanvas canvas(SIZE);
    canvas.splat({200, 150}, 80, {150, 150, 150});
    const cv::Mat image = light(canvas);
    EXPECT_GT(brightness(image, 200, 150), brightness(image, 230, 150));
    EXPECT_GT(brightness(image, 230, 150), brightness(image, 260, 150));
    EXPECT_NEAR(brightness(image, 160, 150), brightness(image, 240, 150), 12) << "Splat must be symmetric";
    // Свет гаснет плавно: у углов описанного квадрата не должно быть видно края
    EXPECT_EQ(brightness(image, 288, 150), 0);
    EXPECT_EQ(brightness(image, 270, 220), 0);
    EXPECT_LT(brightness(image, 276, 150), 20);  // по формуле около 11 на три канала
}

TEST(CanvasTests, SplatsAddUp) {
    GlowCanvas one(SIZE), two(SIZE);
    one.splat({200, 150}, 60, {0, 0, 80});
    two.splat({200, 150}, 60, {0, 0, 80});
    two.splat({200, 150}, 60, {0, 0, 80});
    EXPECT_GT(brightness(light(two), 200, 150), brightness(light(one), 200, 150) + 20);
}

TEST(CanvasTests, LinesGlow) {
    GlowCanvas canvas(SIZE);
    canvas.line({50, 150}, {350, 150}, {255, 80, 0}, 6);
    const cv::Mat image = light(canvas);
    EXPECT_GT(image.at<cv::Vec3b>(150, 200)[0], 200);
    EXPECT_GT(brightness(image, 200, 158), 0) << "No halo around the line";
}

TEST(CanvasTests, DrawingOutsideIsSafe) {
    GlowCanvas canvas(SIZE);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    for (cv::Point2f p : {cv::Point2f(-500, -500), cv::Point2f(1e9f, 0), cv::Point2f(nan, nan)}) {
        canvas.splat(p, 50, {255, 255, 255});
        canvas.dot(p, 5, {255, 255, 255});
        canvas.line(p, p + cv::Point2f(10, 10), {255, 255, 255}, 3);
        canvas.path({p, p + cv::Point2f(10, 10)}, {255, 255, 255}, 3);
    }
    EXPECT_EQ(cv::norm(light(canvas), cv::NORM_INF), 0);
}

TEST(CanvasTests, HsvMatchesPrimaries) {
    EXPECT_EQ(hsv(0, 1, 1), cv::Scalar(0, 0, 255));
    EXPECT_EQ(hsv(120, 1, 1), cv::Scalar(0, 255, 0));
    EXPECT_EQ(hsv(240, 1, 1), cv::Scalar(255, 0, 0));
    EXPECT_EQ(hsv(360, 1, 1), hsv(0, 1, 1));
    EXPECT_EQ(hsv(77, 0, 1), cv::Scalar(255, 255, 255));
}
