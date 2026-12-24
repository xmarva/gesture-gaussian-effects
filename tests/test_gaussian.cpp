#include <gtest/gtest.h>
#include <opencv2/opencv.hpp>
#include "../src/MagicBlob.hpp" 

TEST(BlobTests, Initialization) {
    auto blobs = create_blobs(5);
    ASSERT_EQ(blobs.size(), 5u);
    for (const auto& blob : blobs) {
        ASSERT_NEAR(blob.position.x, WIDTH/2, 1);
        ASSERT_NEAR(blob.position.y, HEIGHT/2, 1);
        ASSERT_GE(blob.velocity.x, -MAX_SPEED);
        ASSERT_LE(blob.velocity.x, MAX_SPEED);
    }
}

TEST(BlobTests, ColorConversion) {
    std::vector<MagicBlob> blobs = create_blobs(3);
    blobs[0].hue = 0;    // красный
    blobs[1].hue = 120;  // зелёный
    blobs[2].hue = 240;  // синий

    update_blobs(blobs, 0.1f);

    // Порядок каналов BGR: ведущий канал должен явно преобладать
    const int dominant[] = {2, 1, 0};
    for (int i = 0; i < 3; ++i) {
        for (int c = 0; c < 3; ++c) {
            if (c == dominant[i]) EXPECT_GT(blobs[i].color[c], 90) << "blob " << i;
            else EXPECT_LT(blobs[i].color[c], 5) << "blob " << i << " channel " << c;
        }
    }
}

TEST(BlobTests, PhysicsUpdate) {
    std::vector<MagicBlob> blobs = create_blobs(1);
    cv::Point2f initial_pos = blobs[0].position;
    cv::Point2f initial_vel = blobs[0].velocity;
    
    update_blobs(blobs, 1.0f); // dt=1.0
    
    EXPECT_NE(blobs[0].position, initial_pos) << "Position not updated";
    EXPECT_EQ(blobs[0].velocity, initial_vel) << "Velocity changed unexpectedly";
}

TEST(BlobTests, BorderBounce) {
    // Скорость должна смотреть внутрь кадра при любом исходном направлении
    for (float speed : {-1.0f, 1.0f}) {
        std::vector<MagicBlob> blobs = create_blobs(2);
        blobs[0].position = cv::Point2f(-10, HEIGHT+10);
        blobs[1].position = cv::Point2f(WIDTH+10, -10);
        blobs[0].velocity = blobs[1].velocity = cv::Point2f(speed, speed);

        update_blobs(blobs, 0.1f);

        EXPECT_GT(blobs[0].velocity.x, 0) << "Left border bounce failed";
        EXPECT_LT(blobs[0].velocity.y, 0) << "Bottom border bounce failed";
        EXPECT_LT(blobs[1].velocity.x, 0) << "Right border bounce failed";
        EXPECT_GT(blobs[1].velocity.y, 0) << "Top border bounce failed";
    }
}

TEST(BlobTests, GroupBehavior) {
    std::vector<MagicBlob> blobs = create_blobs(2);
    blobs[0].position = cv::Point2f(WIDTH/2 - 50, HEIGHT/2);
    blobs[1].position = cv::Point2f(WIDTH/2 + 50, HEIGHT/2);
    blobs[0].velocity = blobs[1].velocity = cv::Point2f(0, 0);
    
    // Сила пульсирует и временами близка к нулю, поэтому берём много шагов
    for (int i = 0; i < 50; ++i) update_blobs(blobs, 0.03f);

    EXPECT_GT(blobs[0].position.x, WIDTH/2 - 50) << "Group force not applied";
    EXPECT_LT(blobs[0].position.x, WIDTH/2) << "Group force too strong";
    EXPECT_LT(blobs[1].position.x, WIDTH/2 + 50) << "Group force direction error";
    EXPECT_GT(blobs[1].position.x, WIDTH/2) << "Group force too strong";
}
