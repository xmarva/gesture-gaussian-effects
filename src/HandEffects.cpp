#include "HandEffects.hpp"

#include <algorithm>
#include <cmath>

namespace {

constexpr size_t MAX_SPARKS = 400;
constexpr float SPARK_LIFETIME = 1.2f;   // секунды
constexpr float SPARK_GRAVITY = 0.12f;
constexpr float CALM_SPEED = 4.0f;       // быстрее этого пятна тормозят после эффекта

float length(cv::Point2f v) { return std::hypot(v.x, v.y); }

cv::Point2f direction(cv::Point2f v) {
    const float l = length(v);
    return l > 1e-3f ? v / l : cv::Point2f(0, -1);
}

}  // namespace

HandEffects::HandEffects(cv::Size area, int blob_count)
    : area_(area),
      unit_(std::max(area.width, area.height) / 1280.0f),
      blobs_(create_blobs(blob_count, area)) {}

void HandEffects::update(const std::vector<Hand>& hands, float dt) {
    time_ += dt;
    for (auto& blob : blobs_) blob.radius = BLOB_RADIUS;

    std::map<int, Gesture> gestures;
    for (const auto& hand : hands) {
        const auto previous = gestures_.find(hand.id);
        const bool started = previous == gestures_.end() || previous->second != hand.gesture;
        if (hand.gesture != Gesture::Pinch) grabbed_.erase(hand.id);
        apply(hand, started);
        gestures[hand.id] = hand.gesture;
    }
    gestures_ = gestures;
    for (auto it = grabbed_.begin(); it != grabbed_.end();) {
        it = gestures_.count(it->first) ? std::next(it) : grabbed_.erase(it);
    }

    for (auto& blob : blobs_) {
        if (length(blob.velocity) > CALM_SPEED * unit_) blob.velocity *= 0.97f;
    }
    update_blobs(blobs_, dt, area_);
    update_sparks(dt);
}

cv::Mat HandEffects::render() const {
    cv::Mat overlay = render_blobs(blobs_, area_);
    for (const auto& spark : sparks_) {
        draw_glow(overlay, spark.position, 2, 2, spark.color * (2.5 * spark.life));
    }
    return overlay;
}

void HandEffects::apply(const Hand& hand, bool started) {
    switch (hand.gesture) {
        case Gesture::Point:
            emit(hand.at(INDEX_TIP), {0, 0}, 0.8f, 4);
            break;
        case Gesture::Victory:
            for (int tip : {INDEX_TIP, MIDDLE_TIP}) {
                const cv::Point2f along = direction(hand.at(tip) - hand.at(tip - 2));
                emit(hand.at(tip), along * 8.0f * unit_, 1.5f, 2);
            }
            break;
        case Gesture::Palm:
            if (started) emit(hand.palm(), {0, 0}, 9.0f, 80);
            push_away(hand);
            break;
        case Gesture::Fist:  swirl(hand); break;
        case Gesture::Pinch: grab(hand); break;
        case Gesture::Ok:    ring(hand); break;
        case Gesture::Rock:  disco(); break;
        case Gesture::None:  break;
    }
}

void HandEffects::swirl(const Hand& hand) {
    for (auto& blob : blobs_) {
        const cv::Point2f to_hand = hand.palm() - blob.position;
        const cv::Point2f inward = direction(to_hand);
        const cv::Point2f sideways(-inward.y, inward.x);
        const float pull = std::min(1.0f, length(to_hand) / hand.size());
        blob.velocity = blob.velocity * 0.92f + (inward * 1.4f * pull + sideways * 0.8f) * unit_;
    }
}

void HandEffects::push_away(const Hand& hand) {
    const float reach = 4 * hand.size();
    for (auto& blob : blobs_) {
        const cv::Point2f from_hand = blob.position - hand.palm();
        const float distance = length(from_hand);
        if (distance < reach) {
            blob.velocity += direction(from_hand) * (2.0f * unit_ * (1 - distance / reach));
        }
    }
}

void HandEffects::ring(const Hand& hand) {
    const float radius = 1.6f * hand.size();
    for (size_t i = 0; i < blobs_.size(); ++i) {
        const float angle = static_cast<float>(2 * CV_PI * i / blobs_.size()) + 2 * time_;
        const cv::Point2f target = hand.palm() + cv::Point2f(std::cos(angle), std::sin(angle)) * radius;
        blobs_[i].velocity = (target - blobs_[i].position) * 0.25f;
    }
}

void HandEffects::grab(const Hand& hand) {
    if (blobs_.empty()) return;
    const cv::Point2f fingers = (hand.at(THUMB_TIP) + hand.at(INDEX_TIP)) / 2;

    if (!grabbed_.count(hand.id)) {
        size_t nearest = 0;
        float best = -1;
        for (size_t i = 0; i < blobs_.size(); ++i) {
            const bool taken = std::any_of(grabbed_.begin(), grabbed_.end(),
                                           [i](const auto& g) { return g.second == i; });
            const float distance = length(blobs_[i].position - fingers);
            if (!taken && (best < 0 || distance < best)) {
                best = distance;
                nearest = i;
            }
        }
        if (best < 0) return;
        grabbed_[hand.id] = nearest;
    }
    // Скорость следует за пальцами, поэтому отпущенное пятно летит дальше само
    MagicBlob& blob = blobs_[grabbed_[hand.id]];
    blob.velocity = (fingers - blob.position) * 0.35f;
    blob.radius = 1.3f * BLOB_RADIUS;
}

void HandEffects::disco() {
    for (auto& blob : blobs_) {
        blob.hue = std::fmod(blob.hue + 8.0f, 360.0f);
        blob.radius = BLOB_RADIUS * (1.0f + 0.5f * std::abs(std::sin(5 * time_ + blob.phase)));
    }
}

void HandEffects::emit(cv::Point2f position, cv::Point2f velocity, float spread, int count) {
    std::uniform_real_distribution<float> angle(0, static_cast<float>(2 * CV_PI));
    std::uniform_real_distribution<float> share(0.2f, 1.0f);
    for (int i = 0; i < count && sparks_.size() < MAX_SPARKS; ++i) {
        const float a = angle(rng_);
        const cv::Point2f jitter = cv::Point2f(std::cos(a), std::sin(a)) * (spread * share(rng_) * unit_);
        const float hue = std::fmod(120 * time_ + 40 * share(rng_), 360.0f);
        sparks_.push_back({position, velocity + jitter, hue_to_bgr(hue), 1.0f});
    }
}

void HandEffects::update_sparks(float dt) {
    for (auto& spark : sparks_) {
        spark.velocity = spark.velocity * 0.97f + cv::Point2f(0, SPARK_GRAVITY * unit_);
        spark.position += spark.velocity;
        spark.life -= dt / SPARK_LIFETIME;
    }
    sparks_.erase(std::remove_if(sparks_.begin(), sparks_.end(),
                                 [](const Spark& s) { return s.life <= 0; }),
                  sparks_.end());
}
