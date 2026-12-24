#include "GestureEffect.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <random>
#include <vector>

namespace {

constexpr float PI = static_cast<float>(CV_PI);
constexpr float RISE = 0.45f, FALL = 0.4f;  // за сколько секунд эффект разгорается и гаснет

float random(float low, float high) {
    static std::mt19937 rng(std::random_device{}());
    return std::uniform_real_distribution<float>(low, high)(rng);
}

float mix(float a, float b, float t) { return a + (b - a) * t; }
cv::Point2f mix(cv::Point2f a, cv::Point2f b, float t) { return a + (b - a) * t; }
float length(cv::Point2f v) { return std::hypot(v.x, v.y); }
cv::Point2f polar(float angle, float radius = 1) { return {std::cos(angle) * radius, std::sin(angle) * radius}; }
cv::Point2f normal(cv::Point2f v) { return {-v.y, v.x}; }
cv::Point2f unit(cv::Point2f v) {
    const float l = length(v);
    return l > 1e-3f ? v / l : cv::Point2f(0, -1);
}
// Плавное появление с лёгким перелётом
float ease_out_back(float t) {
    const float s = t - 1;
    return 1 + 2.2f * s * s * s + 1.2f * s * s;
}

struct Particle {
    cv::Point2f position;
    cv::Point2f velocity;   // пикселей в секунду
    float lifetime;         // секунды
    float size = 1;
    float hue = 0;
    float age = 0;

    float life() const { return 1 - age / lifetime; }  // от 1 до 0
};

void advance(std::vector<Particle>& particles, float dt, float drag, cv::Point2f gravity) {
    const float keep = std::exp(-drag * dt);
    for (auto& p : particles) {
        p.velocity = p.velocity * keep + gravity * dt;
        p.position += p.velocity * dt;
        p.age += dt;
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(),
                                   [](const Particle& p) { return p.age >= p.lifetime; }),
                    particles.end());
}

// Сколько частиц родить за кадр при rate штук в секунду
int births(float rate, float dt) {
    const float expected = rate * dt;
    const int whole = static_cast<int>(expected);
    return whole + (random(0, 1) < expected - whole);
}

// Искра: чёрточка вдоль скорости
void draw_streak(GlowCanvas& canvas, const Particle& p, const cv::Scalar& color, float seconds, float width) {
    canvas.line(p.position, p.position - p.velocity * seconds, color, width);
}

void draw_flare(GlowCanvas& canvas, cv::Point2f center, float radius, float angle, int rays,
                const cv::Scalar& color, float width) {
    for (int i = 0; i < rays; ++i) {
        const float reach = i % 2 ? 0.45f * radius : radius;
        const cv::Point2f tip = center + polar(angle + 2 * PI * i / rays, reach);
        canvas.line(center, tip, color * 0.55, width);
        canvas.line(center, mix(center, tip, 0.55f), color, width * 1.6f);
    }
}

// ---------------------------------------------------------------- Point

class LightRibbon : public GestureEffect {
    struct Node {
        cv::Point2f position;
        float age;
    };
    static constexpr float LIFETIME = 0.95f;
    static constexpr int COMETS = 3;

    // Кометы ходят восьмёрками вокруг кончика пальца. Их следы остаются на
    // месте, поэтому движение руки вытягивает их в длинные ленты.
    // back - на какую долю последнего кадра вернуться назад
    cv::Point2f comet(int i, float back = 0) const {
        const float time = time_ - back * dt_;
        const float reach = 0.95f * size_ * mix(level_, previous_level_, back);
        const cv::Point2f loop(std::cos(4.4f * time), 0.55f * std::sin(8.8f * time));
        const float tilt = 0.6f * time + 2 * PI * i / COMETS;
        return tip_ + cv::Point2f(loop.x * std::cos(tilt) - loop.y * std::sin(tilt),
                                  loop.x * std::sin(tilt) + loop.y * std::cos(tilt)) * reach;
    }

    static float hue(int i) { return i == 0 ? 180.0f : i == 1 ? 292.0f : 330.0f; }

    void step(const Hand* hand, float dt) override {
        for (auto& ribbon : ribbons_) {
            for (auto& node : ribbon) node.age += dt;
            while (!ribbon.empty() && ribbon.front().age > LIFETIME) ribbon.pop_front();
        }
        if (hand) {
            const cv::Point2f tip = hand->at(INDEX_TIP), before = tip_;
            tip_ = placed_ ? mix(tip_, tip, 0.55f) : tip;
            base_ = hand->at(INDEX_MCP);
            const cv::Point2f moved = placed_ ? tip_ - before : cv::Point2f(0, 0);
            placed_ = true;
            dt_ = dt;
            // Несколько точек за кадр, иначе лента получается угловатой
            constexpr int STEPS = 5;
            for (int i = 0; i < COMETS; ++i) {
                for (int k = 1; k <= STEPS; ++k) {
                    const float back = 1 - static_cast<float>(k) / STEPS;
                    ribbons_[i].push_back({comet(i, back) - moved * back, back * dt});
                }
            }
            for (int i = births(70, dt); i > 0; --i) {
                const int from = i % COMETS;
                dust_.push_back({comet(from), polar(random(0, 2 * PI), random(0.05f, 0.6f) * size_),
                                 random(0.5f, 1.4f), random(1, 2.6f), hue(from)});
            }
        }
        previous_level_ = level_;
        advance(dust_, dt, 1.8f, {0, 0.7f * size_});
    }

    bool empty() const override {
        return dust_.empty() && std::all_of(ribbons_, ribbons_ + COMETS, [](const auto& r) { return r.empty(); });
    }

    void draw(GlowCanvas& canvas) const override {
        // Лента: широкая цветная, поверх неё тонкая почти белая
        for (int pass = 0; pass < 2; ++pass) {
            for (int r = 0; r < COMETS; ++r) {
                for (size_t i = 1; i < ribbons_[r].size(); ++i) {
                    const float life = 1 - ribbons_[r][i].age / LIFETIME;
                    canvas.line(ribbons_[r][i - 1].position, ribbons_[r][i].position,
                                pass ? hsv(hue(r), 0.35f, life * life) : hsv(hue(r) + 25 * (1 - life), 0.95f, 0.75f * life),
                                pass ? 3.5f * life : 1 + 9 * life);
                }
            }
        }
        // Спираль вокруг пальца: дальняя от зрителя половина витка тусклее
        const cv::Point2f end = base_ + (tip_ - base_) * 1.05f;
        const cv::Point2f side = normal(unit(tip_ - base_));
        for (int strand = 0; strand < 2; ++strand) {
            cv::Point2f previous;
            for (int i = 0; i <= 60; ++i) {
                const float t = i / 60.0f;
                const float phase = 2 * PI * 2.2f * t - 5.5f * time_ + PI * strand;
                const cv::Point2f p = mix(base_, end, t) + side * (std::sin(phase) * size_ * mix(0.30f, 0.12f, t));
                const float front = 0.5f + 0.5f * std::cos(phase);
                const float light = level_ * mix(0.08f, 0.9f, front) * std::min(1.0f, 6 * t);
                if (i) canvas.line(previous, p, hsv(strand ? 325 - 45 * t : 188 + 40 * t, 0.85f, light), mix(1.0f, 3.2f, front));
                previous = p;
            }
        }
        for (const auto& p : dust_) {
            const float twinkle = 0.6f + 0.4f * std::sin(25 * p.age + p.size * 40);
            canvas.dot(p.position, p.size, hsv(p.hue, 0.5f, p.life() * twinkle));
        }
        if (active_) {
            for (int i = 0; i < COMETS; ++i) {
                canvas.dot(comet(i), 5, hsv(hue(i), 0.12f, level_));
                canvas.splat(comet(i), 0.6f * size_, hsv(hue(i), 0.85f, 0.8f * level_));
            }
        }
        canvas.splat(tip_, 0.5f * size_, hsv(325, 0.35f, 0.7f * level_));
        canvas.splat(tip_, 2.6f * size_, hsv(318, 0.85f, 0.32f * level_));
    }

    std::deque<Node> ribbons_[COMETS];
    std::vector<Particle> dust_;
    cv::Point2f tip_, base_;
    float previous_level_ = 0, dt_ = 0;
    bool placed_ = false;
};

// -------------------------------------------------------------- Victory

class Lightning : public GestureEffect {
    struct Bolt {
        std::vector<cv::Point2f> points;
        float width;
    };

    // Ломаная от a до b, выгнутая вбок на bulge
    std::vector<cv::Point2f> jagged(cv::Point2f a, cv::Point2f b, cv::Point2f bulge, float roughness) const {
        std::vector<cv::Point2f> points{a, (a + b) / 2 + bulge, b};
        float spread = roughness;
        for (int pass = 0; pass < 4; ++pass, spread *= 0.52f) {
            std::vector<cv::Point2f> finer;
            for (size_t i = 0; i + 1 < points.size(); ++i) {
                finer.push_back(points[i]);
                finer.push_back(mix(points[i], points[i + 1], random(0.35f, 0.65f)) +
                                normal(unit(points[i + 1] - points[i])) * random(-spread, spread));
            }
            finer.push_back(points.back());
            points = finer;
        }
        return points;
    }

    void strike(const Hand& hand) {
        bolts_.clear();
        const cv::Point2f a = hand.at(INDEX_TIP), b = hand.at(MIDDLE_TIP);
        const cv::Point2f up_a = unit(a - hand.at(INDEX_MCP)), up_b = unit(b - hand.at(MIDDLE_MCP));
        const cv::Point2f up = unit(up_a + up_b);

        for (int i = 0; i < 3; ++i) {
            bolts_.push_back({jagged(a, b, up * (random(0.05f, 0.55f) * size_), 0.13f * size_), i ? 2.0f : 5.0f});
        }
        for (int finger = 0; finger < 2; ++finger) {
            const cv::Point2f from = finger ? b : a, along = finger ? up_b : up_a;
            const float lean = finger ? random(0.0f, 0.9f) : random(-0.9f, 0.0f);
            const cv::Point2f to = from + (along + normal(along) * lean) * (random(0.7f, 1.7f) * size_);
            const auto main = jagged(from, to, {0, 0}, 0.2f * size_);
            for (int branch = 0; branch < 2; ++branch) {
                const cv::Point2f start = main[main.size() * (branch + 1) / 4];
                const cv::Point2f way = unit(to - from) + normal(unit(to - from)) * random(-1.4f, 1.4f);
                bolts_.push_back({jagged(start, start + way * (random(0.3f, 0.7f) * size_), {0, 0}, 0.1f * size_), 1.2f});
            }
            bolts_.push_back({main, 3.5f});
            // Разряд ползёт по пальцу к ладони
            bolts_.push_back({jagged(from, hand.at(finger ? MIDDLE_MCP : INDEX_MCP), {0, 0}, 0.12f * size_), 1.4f});
        }
    }

    void step(const Hand* hand, float dt) override {
        until_strike_ -= dt;
        if (hand) {
            tips_[0] = hand->at(INDEX_TIP);
            tips_[1] = hand->at(MIDDLE_TIP);
            if (until_strike_ <= 0) {
                strike(*hand);
                until_strike_ = random(0.04f, 0.09f);
                flash_ = random(0.55f, 1.0f);
            }
            for (int i = births(35, dt); i > 0; --i) {
                sparks_.push_back({tips_[i % 2], polar(random(-PI, 0), random(0.8f, 3.0f) * size_), random(0.25f, 0.6f)});
            }
        }
        advance(sparks_, dt, 1.0f, {0, 5 * size_});
    }

    bool empty() const override { return sparks_.empty(); }

    void draw(GlowCanvas& canvas) const override {
        const float light = level_ * flash_;
        for (const auto& bolt : bolts_) canvas.path(bolt.points, hsv(226, 0.85f, light), bolt.width * 1.9f + 1);
        for (const auto& bolt : bolts_) canvas.path(bolt.points, hsv(215, 0.18f, light), bolt.width * 0.6f);
        for (const auto& p : sparks_) draw_streak(canvas, p, hsv(220, 0.35f, p.life()), 0.035f, 1.5f);
        for (const auto& tip : tips_) canvas.splat(tip, 1.1f * size_, hsv(228, 0.8f, 0.9f * light));
        canvas.splat((tips_[0] + tips_[1]) / 2, 3.2f * size_, hsv(232, 0.85f, 0.35f * light));
    }

    std::vector<Bolt> bolts_;
    std::vector<Particle> sparks_;
    cv::Point2f tips_[2];
    float until_strike_ = 0;
    float flash_ = 1;
};

// ----------------------------------------------------------------- Palm

class MagicCircle : public GestureEffect {
public:
    MagicCircle() {
        // Каждая руна - три случайных штриха по узлам сетки 3x3
        for (auto& rune : runes_) {
            for (auto& stroke : rune) {
                const int from = static_cast<int>(random(0, 8.99f));
                const int to = (from + static_cast<int>(random(1, 8.99f))) % 9;
                stroke = {cv::Point2f(from % 3 - 1.0f, from / 3 - 1.0f), cv::Point2f(to % 3 - 1.0f, to / 3 - 1.0f)};
            }
        }
    }

private:
    static constexpr int RUNES = 18;

    void step(const Hand* hand, float dt) override {
        if (hand) {
            const cv::Point2f center = mix(hand->at(WRIST), hand->at(MIDDLE_MCP), 0.85f);
            center_ = placed_ ? mix(center_, center, 0.4f) : center;
            placed_ = true;
            radius_ = 1.3f * size_;
            for (int i = births(150, dt); i > 0; --i) {
                const float angle = random(0, 2 * PI);
                const cv::Point2f out = project(polar(angle)) - center_;
                sparks_.push_back({center_ + out, (normal(unit(out)) * random(0.8f, 2.4f) + unit(out) * random(0.2f, 1.3f)) * size_,
                                   random(0.3f, 0.9f), random(1, 2), random(22, 48)});
            }
        }
        advance(sparks_, dt, 1.2f, {0, 2.2f * size_});
    }

    bool empty() const override { return sparks_.empty(); }

    // Точка единичного круга на экране: круг слегка покачивается в объёме
    cv::Point2f project(cv::Point2f p) const {
        const float tilt_x = 0.30f * std::sin(0.9f * time_), tilt_y = 0.38f * std::cos(0.7f * time_);
        const float depth = p.x * std::sin(tilt_y) + p.y * std::sin(tilt_x);
        const float scale = radius_ * ease_out_back(level_) / (1 - 0.28f * depth);
        return center_ + cv::Point2f(p.x * std::cos(tilt_y), p.y * std::cos(tilt_x)) * scale;
    }

    void ring(GlowCanvas& canvas, float radius, const cv::Scalar& color, float width) const {
        std::vector<cv::Point2f> points;
        const int count = 1 + cvRound(120 * level_);  // круг прочерчивается при появлении
        for (int i = 0; i <= count; ++i) points.push_back(project(polar(2 * PI * i / 121 - PI / 2, radius)));
        canvas.path(points, color, width, level_ >= 1);
    }

    // Звезда {corners/step}: вершины соединяются через step
    void star(GlowCanvas& canvas, int corners, int step, float radius, float angle, const cv::Scalar& color, float width) const {
        for (int i = 0; i < corners; ++i) {
            canvas.line(project(polar(angle + 2 * PI * i / corners, radius)),
                        project(polar(angle + 2 * PI * (i + step) / corners, radius)), color, width);
        }
    }

    void draw(GlowCanvas& canvas) const override {
        const cv::Scalar gold = hsv(33, 0.88f, level_), bright = hsv(42, 0.45f, level_), dim = hsv(28, 0.95f, 0.6f * level_);

        for (int wave = 0; wave < 2; ++wave) {
            const float t = std::fmod(time_ / 1.6f + 0.5f * wave, 1.0f);
            ring(canvas, 1 + 0.75f * t, hsv(28, 0.95f, 0.55f * level_ * (1 - t) * (1 - t)), 2.5f);
        }
        ring(canvas, 1.0f, gold, 5);
        ring(canvas, 1.0f, bright, 1.6f);
        ring(canvas, 0.93f, gold, 1.6f);
        for (int i = 0; i < 72; ++i) {
            const float angle = 2 * PI * i / 72 + 0.25f * time_;
            canvas.line(project(polar(angle, 0.93f)), project(polar(angle, i % 6 ? 0.96f : 1.0f)), gold, 1.4f);
        }
        for (int i = 0; i < RUNES; ++i) {
            const float angle = 2 * PI * i / RUNES - 0.35f * time_;
            const float glow = 0.55f + 0.45f * std::sin(3 * time_ + 2.4f * i);
            for (const auto& stroke : runes_[i]) {
                auto place = [&](cv::Point2f cell) { return project(polar(angle + 0.055f * cell.x, 0.83f - 0.05f * cell.y)); };
                canvas.line(place(stroke.first), place(stroke.second), hsv(40, 0.6f, level_ * glow), 2);
            }
        }
        ring(canvas, 0.74f, gold, 2.5f);
        star(canvas, 8, 3, 0.74f, 0.5f * time_, gold, 2.2f);
        for (int i = 0; i < 8; ++i) {
            const cv::Point2f corner = polar(0.5f * time_ + 2 * PI * i / 8, 0.74f);
            std::vector<cv::Point2f> small;
            for (int k = 0; k < 14; ++k) small.push_back(project(corner + polar(2 * PI * k / 14, 0.055f)));
            canvas.path(small, bright, 1.6f, true);
        }
        ring(canvas, 0.36f, gold, 2);
        star(canvas, 6, 2, 0.36f, -0.9f * time_, dim, 2);
        star(canvas, 3, 1, 0.24f, 1.4f * time_, bright, 1.6f);

        for (const auto& p : sparks_) draw_streak(canvas, p, hsv(p.hue, 0.75f, p.life()), 0.045f, p.size);
        canvas.splat(center_, 1.9f * radius_, hsv(28, 0.9f, 0.28f * level_));
    }

    std::pair<cv::Point2f, cv::Point2f> runes_[RUNES][3];
    std::vector<Particle> sparks_;
    cv::Point2f center_;
    float radius_ = 1;
    bool placed_ = false;
};

// ----------------------------------------------------------------- Fist

class Flame : public GestureEffect {
    void step(const Hand* hand, float dt) override {
        if (hand) {
            // Огонь идёт от костяшек и от ладони
            const cv::Point2f left = hand->at(INDEX_PIP), right = hand->at(PINKY_PIP), wrist = hand->at(WRIST);
            center_ = (left + right) / 3 + wrist / 3;
            for (int i = births(420, dt); i > 0; --i) {
                cv::Point2f from = mix(left, right, random(-0.18f, 1.18f));
                if (random(0, 1) < 0.3f) from = mix(from, wrist, random(0.0f, 0.6f));
                flames_.push_back({from, cv::Point2f(random(-0.3f, 0.3f), random(-3.4f, -1.1f)) * size_,
                                   random(0.4f, 1.1f), random(0.14f, 0.30f), random(0, 2 * PI)});
            }
            for (int i = births(30, dt); i > 0; --i) {
                embers_.push_back({mix(left, right, random(-0.2f, 1.2f)),
                                   cv::Point2f(random(-0.8f, 0.8f), random(-3.4f, -1.6f)) * size_,
                                   random(0.8f, 1.8f), random(1.2f, 2.6f), random(0, 2 * PI)});
            }
        }
        // Завихрения: соседние языки качаются вместе, потому что фаза зависит от места
        for (auto* particles : {&flames_, &embers_}) {
            for (auto& p : *particles) {
                p.velocity.x += std::sin(p.position.y / (0.24f * size_) + 9 * time_ + 0.25f * p.hue) * 6.0f * size_ * dt;
                p.velocity.x += (center_.x - p.position.x) * 3.2f * dt * (1 - p.life());
            }
        }
        advance(flames_, dt, 0.7f, {0, -1.2f * size_});
        advance(embers_, dt, 0.8f, {0, -0.4f * size_});
    }

    bool empty() const override { return flames_.empty() && embers_.empty(); }

    void draw(GlowCanvas& canvas) const override {
        canvas.splat(center_, 2.8f * size_, hsv(12, 0.95f, 0.40f * level_ * (0.9f + 0.1f * std::sin(17 * time_))));
        for (const auto& p : flames_) {
            const float life = p.life();
            const float appear = std::min(1.0f, p.age * 12);
            // Остывая, пламя краснеет, темнеет и сужается
            const cv::Scalar color = hsv(mix(0, 34, life), mix(1.0f, 0.9f, life), 0.42f * appear * std::pow(life, 1.6f));
            const float radius = p.size * size_ * mix(0.35f, 1.0f, life);
            // Два сплата друг за другом вытягивают язык по движению
            canvas.splat(p.position, radius, color);
            canvas.splat(p.position - p.velocity * 0.045f, 0.8f * radius, color);
        }
        for (const auto& p : embers_) {
            draw_streak(canvas, p, hsv(mix(8, 40, p.life()), 0.7f, p.life()), 0.03f, p.size);
        }
    }

    std::vector<Particle> flames_, embers_;
    cv::Point2f center_;
};

// ---------------------------------------------------------------- Pinch

class ThrownStar : public GestureEffect {
    static constexpr float FLIGHT = 0.55f;

    void step(const Hand* hand, float dt) override {
        if (hand) {
            const cv::Point2f fingers = (hand->at(THUMB_TIP) + hand->at(INDEX_TIP)) / 2;
            if (!held_) {
                star_ = fingers;
                velocity_ = {0, 0};
                flight_ = -1;
            }
            held_ = true;
            const cv::Point2f before = star_;
            star_ = mix(star_, fingers, 0.6f);
            velocity_ = mix(velocity_, (star_ - before) / dt, 0.4f);
            // Пылинки слетаются к звезде по спирали
            for (int i = births(60, dt); i > 0; --i) {
                const cv::Point2f out = polar(random(0, 2 * PI), random(1.2f, 2.0f) * size_);
                motes_.push_back({star_ + out, normal(out) * 1.3f - out * 0.6f, random(0.7f, 1.1f), random(1, 2.2f), random(145, 185)});
            }
        } else if (held_) {
            held_ = false;
            flight_ = 0;
            if (length(velocity_) < 1.5f * size_) velocity_ += cv::Point2f(0, -2.2f) * size_;
        }

        if (flight_ >= 0 && flight_ < FLIGHT) {
            flight_ += dt;
            star_ += velocity_ * dt;
            for (int i = births(120, dt); i > 0; --i) {
                burst_.push_back({star_, polar(random(0, 2 * PI), random(0, 0.5f) * size_), random(0.3f, 0.8f), random(1, 2.4f), random(140, 190)});
            }
            if (flight_ >= FLIGHT) {
                for (int i = 0; i < 130; ++i) {
                    burst_.push_back({star_, polar(random(0, 2 * PI), random(0.6f, 5.5f) * size_), random(0.4f, 1.1f), random(1, 2.6f), random(135, 195)});
                }
            }
        }
        for (auto& p : motes_) p.velocity += (star_ - p.position) * 9 * dt;
        advance(motes_, dt, 1.5f, {0, 0});
        advance(burst_, dt, 2.6f, {0, 0.8f * size_});
    }

    bool empty() const override { return motes_.empty() && burst_.empty() && (flight_ < 0 || flight_ >= FLIGHT); }

    void draw(GlowCanvas& canvas) const override {
        const bool flying = flight_ >= 0 && flight_ < FLIGHT;
        const float light = flying ? 1.0f : held_ ? level_ : 0.0f;
        if (light > 0) {
            const float pulse = 1 + 0.12f * std::sin(8 * time_);
            if (!flying) orbits(canvas, light);
            canvas.splat(star_, 2.4f * size_, hsv(165, 0.85f, 0.55f * light));
            canvas.splat(star_, 0.45f * size_ * pulse, hsv(152, 0.4f, 1.0f * light));
            draw_flare(canvas, star_, 1.35f * size_ * light * pulse, 0.6f * time_, 8, hsv(158, 0.55f, light), 1.4f);
            draw_flare(canvas, star_, 0.55f * size_ * light, -0.9f * time_, 10, hsv(170, 0.75f, 0.5f * light), 1.0f);
        }
        for (const auto& p : motes_) canvas.dot(p.position, p.size, hsv(p.hue, 0.5f, std::min(1.0f, 4 * p.age) * p.life() * level_));
        for (const auto& p : burst_) draw_streak(canvas, p, hsv(p.hue, 0.5f, p.life()), 0.05f, p.size);
    }

    // Три наклонные орбиты, по каждой бежит огонёк с хвостом
    void orbits(GlowCanvas& canvas, float light) const {
        for (int i = 0; i < 3; ++i) {
            const float turn = PI * i / 3 + 0.35f * time_;
            const cv::Point2f major = polar(turn, 0.95f * size_ * light), minor = polar(turn + PI / 2, 0.3f * size_ * light);
            auto at = [&](float a) { return star_ + major * std::cos(a) + minor * std::sin(a); };
            std::vector<cv::Point2f> orbit;
            for (int k = 0; k < 64; ++k) orbit.push_back(at(2 * PI * k / 64));
            canvas.path(orbit, hsv(168, 0.9f, 0.38f * light), 1.4f, true);
            const float head = 4.2f * time_ + 2.1f * i;
            for (int k = 0; k < 18; ++k) {
                canvas.line(at(head - 0.07f * k), at(head - 0.07f * (k + 1)), hsv(160, 0.55f, light * (1 - k / 18.0f)), 3.4f - 0.15f * k);
            }
            canvas.dot(at(head), 5, hsv(150, 0.15f, light));
        }
    }

    std::vector<Particle> motes_, burst_;
    cv::Point2f star_, velocity_;
    bool held_ = false;
    float flight_ = -1;  // секунды полёта, -1 - звезду ещё не бросали
};

// ------------------------------------------------------------------- Ok

class SoapBubbles : public GestureEffect {
    void step(const Hand* hand, float dt) override {
        if (hand) {
            // Кольцо из большого и указательного пальцев - рамка для пузырей
            cv::Point2f sum(0, 0);
            const int around[] = {2, 3, 4, 5, 6, 7, 8};
            for (int i : around) sum += hand->at(i);
            ring_ = sum / 7;
            ring_radius_ = 0;
            for (int i : around) ring_radius_ += 0.75f * length(hand->at(i) - ring_) / 7;

            until_next_ -= dt;
            if (until_next_ <= 0 && bubbles_.size() < 24) {
                until_next_ = random(0.13f, 0.3f);
                bubbles_.push_back({ring_, cv::Point2f(random(-1.7f, 2.4f), random(-2.4f, -0.7f)) * size_,
                                    random(1.8f, 3.4f), random(0.13f, 0.5f), random(0, 360)});
            }
        }
        for (auto& b : bubbles_) {
            b.velocity.x += std::sin(2.3f * b.age + b.hue) * 0.9f * size_ * dt;
            if (b.age + dt >= b.lifetime) pop(b);
        }
        advance(bubbles_, dt, 1.3f, {0, -0.38f * size_});
        advance(drops_, dt, 2.5f, {0, 1.5f * size_});
    }

    void pop(const Particle& b) {
        for (int i = 0; i < 14; ++i) {
            const cv::Point2f out = polar(2 * PI * i / 14 + random(-0.1f, 0.1f));
            drops_.push_back({b.position + out * (b.size * size_), out * (random(0.7f, 1.6f) * size_),
                              random(0.25f, 0.5f), random(1, 2.2f), b.hue + 25 * i});
        }
    }

    bool empty() const override { return bubbles_.empty() && drops_.empty(); }

    // Радужная плёнка: цвет бежит по окружности, форма слегка дышит
    void film(GlowCanvas& canvas, cv::Point2f center, float radius, float seed, float light, float width) const {
        auto at = [&](float a, float r) {
            const float wobble = 1 + 0.035f * std::sin(2 * a + 4 * time_ + seed) + 0.02f * std::sin(3 * a - 5 * time_);
            return center + polar(a, r * wobble);
        };
        constexpr int PARTS = 44;
        for (int i = 0; i < PARTS; ++i) {
            const float a = 2 * PI * i / PARTS, b = 2 * PI * (i + 1) / PARTS;
            const float hue = seed + 200 + 130 * std::sin(a + 0.9f * time_) + 60 * std::sin(2 * a - time_);
            const float shade = 0.65f + 0.35f * std::sin(a * 2 + seed + time_);
            canvas.line(at(a, radius), at(b, radius), hsv(hue, 0.5f, light * shade), width);
            canvas.line(at(a, 0.9f * radius), at(b, 0.9f * radius), hsv(hue + 80, 0.65f, 0.22f * light * shade), width);
        }
    }

    void draw(GlowCanvas& canvas) const override {
        if (level_ > 0) {
            film(canvas, ring_, ring_radius_, 40, level_, 2.5f);
            for (int i = 0; i < 5; ++i) {
                canvas.splat(ring_ + polar(1.7f * time_ + 1.26f * i, 0.45f * ring_radius_), 0.95f * ring_radius_,
                             hsv(72.0f * i + 70 * time_, 0.75f, 0.3f * level_));
            }
        }
        for (const auto& b : bubbles_) {
            const float grown = std::min(1.0f, b.age / 0.55f);
            const float radius = b.size * size_ * ease_out_back(grown);
            const float light = std::min(1.0f, 5 * b.age);
            film(canvas, b.position, radius, b.hue, light, 2.2f);
            canvas.splat(b.position + polar(0.8f, 0.45f * radius), 1.1f * radius, hsv(b.hue + 40 * time_, 0.6f, 0.2f * light));
            canvas.splat(b.position + polar(3.9f, 0.45f * radius), 1.1f * radius, hsv(b.hue + 150 + 40 * time_, 0.6f, 0.2f * light));
            // Блики: дужка сверху слева и точка снизу справа
            std::vector<cv::Point2f> shine;
            for (int k = 0; k <= 8; ++k) shine.push_back(b.position + polar(-2.75f + 0.11f * k, 0.72f * radius));
            canvas.path(shine, hsv(200, 0.05f, light), std::max(1.5f, 0.05f * radius / canvas.unit()));
            canvas.dot(b.position + polar(0.75f, 0.68f * radius), std::max(1.2f, 0.045f * radius / canvas.unit()), hsv(200, 0.05f, 0.8f * light));
        }
        for (const auto& p : drops_) canvas.dot(p.position, p.size, hsv(p.hue, 0.45f, p.life()));
    }

    std::vector<Particle> bubbles_, drops_;
    cv::Point2f ring_;
    float ring_radius_ = 1;
    float until_next_ = 0;
};

// ----------------------------------------------------------------- Rock

class Fireworks : public GestureEffect {
public:
    explicit Fireworks(cv::Size area) : area_(area) {}

private:
    struct Rocket {
        cv::Point2f from, to;
        float duration, hue;
        float age = 0;
        cv::Point2f position() const {
            const float t = std::min(1.0f, age / duration);
            return mix(from, to, 1 - (1 - t) * (1 - t));
        }
    };

    void step(const Hand* hand, float dt) override {
        if (hand) {
            tips_[0] = hand->at(INDEX_TIP);
            tips_[1] = hand->at(PINKY_TIP);
            until_next_ -= dt;
            if (until_next_ <= 0 && rockets_.size() < 8) {
                until_next_ = random(0.16f, 0.34f);
                const cv::Point2f from = tips_[side_ = !side_];
                const float x = from.x + (side_ ? random(-0.4f, 2.6f) : random(-2.6f, 0.4f)) * size_ * (tips_[1].x > tips_[0].x ? 1 : -1);
                rockets_.push_back({from, {std::clamp(x, 0.08f * area_.width, 0.92f * area_.width), random(0.1f, 0.42f) * area_.height},
                                    random(0.35f, 0.6f), hue_ += 137.5f});  // золотой угол: соседние залпы разного цвета
            }
        }
        for (auto& rocket : rockets_) {
            rocket.age += dt;
            for (int i = births(70, dt); i > 0; --i) {
                stars_.push_back({rocket.position(), polar(random(0, 2 * PI), random(0, 0.4f) * size_), random(0.15f, 0.4f), 1.4f, 42});
            }
            if (rocket.age >= rocket.duration) explode(rocket);
        }
        rockets_.erase(std::remove_if(rockets_.begin(), rockets_.end(),
                                      [](const Rocket& r) { return r.age >= r.duration; }), rockets_.end());
        for (auto& flash : flashes_) flash.age += dt;
        flashes_.erase(std::remove_if(flashes_.begin(), flashes_.end(),
                                      [](const Particle& f) { return f.age >= f.lifetime; }), flashes_.end());
        advance(stars_, dt, 2.1f, {0, 1.3f * size_});
    }

    void explode(const Rocket& rocket) {
        const float power = random(2.6f, 4.6f) * size_;
        for (int i = 0; i < 130; ++i) {
            // Проекция сферы на экран: к краю шара звёзд больше
            const float across = std::sqrt(1 - std::pow(random(-1, 1), 2.0f));
            stars_.push_back({rocket.to, polar(random(0, 2 * PI), power * across * random(0.88f, 1.0f)),
                              random(0.8f, 1.6f), random(1.4f, 2.4f), rocket.hue + (i % 3 ? 0.0f : 40.0f)});
        }
        flashes_.push_back({rocket.to, {0, 0}, 0.35f, 1, rocket.hue});
    }

    bool empty() const override { return rockets_.empty() && stars_.empty(); }

    void draw(GlowCanvas& canvas) const override {
        for (const auto& f : flashes_) canvas.splat(f.position, 2.4f * size_, hsv(f.hue, 0.75f, 0.75f * f.life() * f.life()));
        for (const auto& p : stars_) {
            const float life = p.life();
            const float twinkle = life < 0.45f ? 0.55f + 0.45f * std::sin(40 * p.age + 9 * p.velocity.x) : 1.0f;
            draw_streak(canvas, p, hsv(p.hue, mix(0.95f, 0.55f, life * life), std::min(1.0f, 1.6f * life) * twinkle), 0.13f, p.size);
        }
        for (const auto& rocket : rockets_) canvas.dot(rocket.position(), 3.5f, hsv(45, 0.2f, 1));
        for (const auto& tip : tips_) {
            canvas.dot(tip, 3, hsv(45, 0.3f, level_));
            canvas.splat(tip, 0.6f * size_, hsv(38, 0.75f, 0.7f * level_));
        }
    }

    cv::Size area_;
    std::vector<Rocket> rockets_;
    std::vector<Particle> stars_, flashes_;
    cv::Point2f tips_[2];
    float until_next_ = 0;
    float hue_ = random(0, 360);
    bool side_ = false;
};

}  // namespace

void GestureEffect::update(const Hand* hand, float dt) {
    active_ = hand != nullptr;
    time_ += dt;
    level_ = std::clamp(level_ + (hand ? dt / RISE : -dt / FALL), 0.0f, 1.0f);
    if (hand) size_ = size_ > 1 ? mix(size_, hand->size(), 0.3f) : std::max(1.0f, hand->size());
    step(hand, dt);
}

std::unique_ptr<GestureEffect> make_effect(Gesture gesture, cv::Size area) {
    switch (gesture) {
        case Gesture::Point:   return std::make_unique<LightRibbon>();
        case Gesture::Victory: return std::make_unique<Lightning>();
        case Gesture::Palm:    return std::make_unique<MagicCircle>();
        case Gesture::Fist:    return std::make_unique<Flame>();
        case Gesture::Pinch:   return std::make_unique<ThrownStar>();
        case Gesture::Ok:      return std::make_unique<SoapBubbles>();
        case Gesture::Rock:    return std::make_unique<Fireworks>(area);
        case Gesture::None:    break;
    }
    return nullptr;
}
