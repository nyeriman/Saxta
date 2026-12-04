#include "snow.h"

bool Snow::GrabBall(float x, float y) {
    if (heldBall_ >= 0) return false;
    for (size_t i = balls_.size(); i-- > 0;) {
        auto& ball = balls_[i];
        if (std::hypot(x - ball.x, y - ball.y) > ball.radius + 4) continue;
        if (ball.level > 0 && std::any_of(balls_.begin(), balls_.end(), [&](const Snowball& upper) {
            return upper.level == ball.level + 1 && upper.x == ball.x && upper.y < ball.y &&
                   ball.y - upper.y <= ball.radius + upper.radius + 1;
        })) return false;
        heldBall_ = (int)i;
        ball.level = 0;
        ball.vy = 0;
        return true;
    }
    if (balls_.size() >= 24) return false;
    balls_.push_back({x, y, 0, 0});
    heldBall_ = (int)balls_.size() - 1;
    DragBall(x, y);
    if (balls_.back().mass > 0) return true;
    balls_.pop_back();
    heldBall_ = -1;
    return false;
}

void Snow::DragBall(float x, float y) {
    if (heldBall_ < 0) return;
    auto& ball = balls_[heldBall_];
    const float sc = ScaleAt(x, y);
    const float diameterLimit = 46 * sc;
    float capacity = diameterLimit * diameterLimit - ball.mass;
    const float pickup = std::max(12 * sc, ball.radius);
    for (auto& s : surfaces) {
        if (x + pickup < s.left || x - pickup >= s.left + s.width ||
            y > s.top + pickup || y < s.top - s.maxH - pickup) continue;
        const int first = std::max(0, (int)std::floor((x - pickup - s.left) / kCell));
        const int end = std::min(s.cells, (int)std::ceil((x + pickup - s.left) / kCell));
        for (int i = first; i < end && capacity > 0; ++i) {
            if (s.h[i] <= s.hideBelow[i] || std::abs(y - (s.top - s.h[i])) > pickup) continue;
            const float taken = std::min(capacity / kCell, std::min(s.h[i] - s.hideBelow[i], 1.9f * sc));
            s.h[i] -= taken;
            ball.mass += taken * kCell;
            capacity -= taken * kCell;
        }
    }
    ball.x = x;
    ball.y = y;
    if (ball.mass > 0) ball.radius = std::max(4 * sc, std::sqrt(ball.mass) * 0.5f);
}

void Snow::ReleaseBall() {
    heldBall_ = -1;
}

bool Snow::BallsFalling() const {
    for (size_t i = 0; i < balls_.size(); ++i)
        if ((int)i != heldBall_ && !balls_[i].level) return true;
    return false;
}

bool Snow::UpdateBalls(float dt, int bottom) {
    bool changed = false;
    for (size_t i = 0; i < balls_.size(); ++i) {
        auto& ball = balls_[i];
        if ((int)i == heldBall_ || ball.level) continue;
        changed = true;
        const float prev = ball.y + ball.radius;
        ball.vy += 860.0f * ScaleAt(ball.x, ball.y) * dt;
        ball.y += ball.vy * dt;
        const float next = ball.y + ball.radius;
        float floor = next;
        int level = 0;
        float snapX = ball.x;
        for (const auto& s : surfaces) {
            if (!s.ground || ball.x < s.left || ball.x >= s.left + s.width ||
                s.top < prev - ball.radius || s.top > floor) continue;
            floor = (float)s.top;
            level = 1;
        }
        for (const auto& lower : balls_) {
            if (!lower.level || lower.level >= 3 || ball.radius > lower.radius ||
                std::abs(ball.x - lower.x) > lower.radius + ball.radius * 0.35f) continue;
            const float top = lower.y - lower.radius;
            if (top < prev - ball.radius || top > floor) continue;
            floor = top;
            snapX = lower.x;
            level = lower.level + 1;
        }
        if (level) {
            ball.x = snapX;
            ball.y = floor - ball.radius;
            ball.level = level;
            ball.vy = 0;
        }
    }
    if (heldBall_ < 0) {
        balls_.erase(std::remove_if(balls_.begin(), balls_.end(), [&](const Snowball& ball) {
            return ball.y - ball.radius > bottom;
        }), balls_.end());
    }
    return changed;
}
