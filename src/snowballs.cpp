#include "snow.h"

bool Snow::IsInteractiveAt(float x, float y) const {
    if (santa_.active) {
        const float s = santa_.scale;
        const float lx = (x - santa_.x) * santa_.dir;
        if (lx >= -45.0f * s && lx <= 175.0f * s && std::abs(y - santa_.y) <= 32.0f * s)
            return true;
    }
    for (const auto& g : gifts_) {
        if (std::hypot(x - g.x, y - (g.y - 6.0f * g.scale)) <= 15.0f * g.scale)
            return true;
    }
    for (const auto& st : stickmen_) {
        const float s = st.scale;
        if (std::abs(x - st.x) <= 14.0f * s && y >= st.y - 28.0f * s && y <= st.y + 4.0f * s)
            return true;
    }
    for (const auto& m : miniSnowmen_) {
        const float s = m.scale;
        if (std::abs(x - m.x) <= 12.0f * s && y >= m.y - 36.0f * s && y <= m.y + 4.0f * s)
            return true;
    }
    for (const auto& ball : balls_) {
        if (std::hypot(x - ball.x, y - ball.y) <= ball.radius + 6.0f * ScaleAt(ball.x, ball.y))
            return true;
    }
    for (const auto& s : surfaces) {
        if (s.cells <= 0 || x < s.left || x >= s.left + s.width) continue;
        const int cell = std::clamp((int)((x - s.left) / kCell), 0, s.cells - 1);
        const int c0 = std::max(0, cell - 2);
        const int c1 = std::min(s.cells - 1, cell + 2);
        for (int c = c0; c <= c1; ++c) {
            const float hb = (c < (int)s.hideBelow.size()) ? s.hideBelow[c] : 0.0f;
            const float vc = (c < (int)s.visCeil.size()) ? s.visCeil[c] : 1e9f;
            const float visibleTop = std::min(s.h[c], vc);
            if (visibleTop - hb < 1.0f * s.scale) continue;
            if (y >= s.top - visibleTop - 10.0f * s.scale && y <= s.top - hb + 2.0f * s.scale)
                return true;
        }
    }
    return false;
}

bool Snow::GrabInteractive(float x, float y) {
    if (HoldingAny()) return false;
    int bestStick = -1;
    int bestMini = -1;
    float bestDist = 1e9f;
    for (size_t i = stickmen_.size(); i-- > 0;) {
        const Stickman& st = stickmen_[i];
        const float s = st.scale;
        if (std::abs(x - st.x) <= 14.0f * s && y >= st.y - 28.0f * s && y <= st.y + 4.0f * s) {
            const float d = std::hypot(x - st.x, y - (st.y - 12.0f * s));
            if (d < bestDist) { bestDist = d; bestStick = (int)i; bestMini = -1; }
        }
    }
    for (size_t i = miniSnowmen_.size(); i-- > 0;) {
        const MiniSnowman& m = miniSnowmen_[i];
        const float s = m.scale;
        if (std::abs(x - m.x) <= 12.0f * s && y >= m.y - 36.0f * s && y <= m.y + 4.0f * s) {
            const float d = std::hypot(x - m.x, y - (m.y - 14.0f * s));
            if (d < bestDist) { bestDist = d; bestMini = (int)i; bestStick = -1; }
        }
    }
    if (bestStick >= 0) {
        Stickman& st = stickmen_[bestStick];
        if (st.giftId != 0) {
            for (auto& g : gifts_) {
                if (g.id == st.giftId) {
                    g.carried = false;
                    g.carrierId = 0;
                    g.landed = false;
                    g.vy = 0;
                    break;
                }
            }
        }
        st.state = STICK_HELD;
        st.vy = 0;
        st.vx = 0;
        st.stateTimer = 0;
        st.ballId = 0;
        st.buildId = 0;
        st.giftId = 0;
        st.hasParachute = false;
        st.surface = 0;
        heldKind_ = HELD_STICKMAN;
        heldEntityId_ = st.id;
        return true;
    }
    if (bestMini >= 0) {
        MiniSnowman& m = miniSnowmen_[bestMini];
        m.held = true;
        m.falling = false;
        m.vy = 0;
        m.surface = 0;
        m.ballId = 0;
        for (auto& st : stickmen_) {
            if (st.buildId == m.id) {
                st.buildId = 0;
                st.state = STICK_WALK;
                st.stateTimer = 1.2f;
            }
        }
        heldKind_ = HELD_MINI;
        heldEntityId_ = m.id;
        return true;
    }
    if (GrabBall(x, y)) {
        heldKind_ = HELD_BALL;
        return true;
    }
    return false;
}

void Snow::DragInteractive(float x, float y) {
    if (heldKind_ == HELD_STICKMAN) {
        for (auto& st : stickmen_) {
            if (st.id == heldEntityId_) {
                st.x = x;
                st.y = y + 12.0f * st.scale;
                st.anim += 0.35f;
                return;
            }
        }
        return;
    }
    if (heldKind_ == HELD_MINI) {
        for (auto& m : miniSnowmen_) {
            if (m.id == heldEntityId_) {
                m.x = x;
                m.y = y + 10.0f * m.scale;
                return;
            }
        }
        return;
    }
    if (heldKind_ == HELD_BALL || heldBall_ >= 0) DragBall(x, y);
}

void Snow::ReleaseInteractive() {
    if (heldKind_ == HELD_STICKMAN) {
        for (auto& st : stickmen_) {
            if (st.id == heldEntityId_) {
                st.state = STICK_FALLING;
                st.vx = 0;
                st.vy = 0;
                st.stateTimer = 0;
                st.hasParachute = false;
                st.surface = 0;
                st.ballId = 0;
                break;
            }
        }
    } else if (heldKind_ == HELD_MINI) {
        for (auto& m : miniSnowmen_) {
            if (m.id == heldEntityId_) {
                m.held = false;
                m.falling = true;
                m.vy = 0;
                m.surface = 0;
                m.ballId = 0;
                break;
            }
        }
    } else if (heldKind_ == HELD_BALL || heldBall_ >= 0) {
        ReleaseBall();
    }
    heldKind_ = HELD_NONE;
    heldEntityId_ = 0;
}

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
        ball.vx = 0;
        ball.vy = 0;
        ballDragVx_ = ballDragVy_ = 0;
        prevBallX_ = x;
        prevBallY_ = y;
        prevBallMs_ = GetTickCount64();
        havePrevBall_ = true;
        return true;
    }
    if (balls_.size() >= 24) return false;
    balls_.push_back({x, y, 0, 0, 0, 0, 0, nextEntityId_++});
    heldBall_ = (int)balls_.size() - 1;
    ballDragVx_ = ballDragVy_ = 0;
    prevBallX_ = x;
    prevBallY_ = y;
    prevBallMs_ = GetTickCount64();
    havePrevBall_ = true;
    DragBall(x, y);
    if (balls_.back().mass > 0) return true;
    balls_.pop_back();
    heldBall_ = -1;
    havePrevBall_ = false;
    return false;
}

void Snow::DragBall(float x, float y) {
    if (heldBall_ < 0) return;
    const uint64_t nowMs = GetTickCount64();
    if (havePrevBall_ && nowMs >= prevBallMs_ + 4) {
        const float dt = std::min((nowMs - prevBallMs_) * 0.001f, 0.08f);
        ballDragVx_ += ((x - prevBallX_) / dt - ballDragVx_) * 0.45f;
        ballDragVy_ += ((y - prevBallY_) / dt - ballDragVy_) * 0.45f;
        prevBallX_ = x;
        prevBallY_ = y;
        prevBallMs_ = nowMs;
    } else if (!havePrevBall_) {
        prevBallX_ = x;
        prevBallY_ = y;
        prevBallMs_ = nowMs;
        havePrevBall_ = true;
    }
    auto& ball = balls_[heldBall_];
    const float sc = ScaleAt(x, y);
    const float pickup = std::max(14.0f * sc, ball.radius * 1.15f);
    for (auto& s : surfaces) {
        if (x + pickup < s.left || x - pickup >= s.left + s.width ||
            y > s.top + pickup || y < s.top - s.maxH - pickup) continue;
        const int first = std::max(0, (int)std::floor((x - pickup - s.left) / kCell));
        const int end = std::min(s.cells, (int)std::ceil((x + pickup - s.left) / kCell));
        for (int i = first; i < end; ++i) {
            const float hb = (i < (int)s.hideBelow.size()) ? s.hideBelow[i] : 0.0f;
            const float vc = (i < (int)s.visCeil.size()) ? s.visCeil[i] : 1e9f;
            const float visibleTop = std::min(s.h[i], vc);
            if (visibleTop <= hb + 0.05f) continue;
            const float yTop = s.top - visibleTop;
            const float yBot = s.top - hb;
            if (y + pickup < yTop || y - pickup > yBot) continue;
            const float taken = std::min(visibleTop - hb, 2.4f * sc);
            s.h[i] -= taken;
            ball.mass += taken * kCell;
        }
    }
    ball.x = x;
    ball.y = y;
    if (ball.mass > 0) ball.radius = std::max(4 * sc, std::sqrt(ball.mass) * 0.5f);
}

void Snow::ReleaseBall() {
    if (heldBall_ >= 0 && heldBall_ < (int)balls_.size()) {
        auto& ball = balls_[heldBall_];
        const float sc = ScaleAt(ball.x, ball.y);
        const uint64_t ageMs = GetTickCount64() - prevBallMs_;
        const float speed = std::hypot(ballDragVx_, ballDragVy_);
        if (havePrevBall_ && ageMs < 100 && speed > 260.0f * sc) {
            ball.vx = Clampf(ballDragVx_, -700.0f * sc, 700.0f * sc);
            ball.vy = Clampf(ballDragVy_, -600.0f * sc, 300.0f * sc);
        }
    }
    heldBall_ = -1;
    havePrevBall_ = false;
    ballDragVx_ = ballDragVy_ = 0;
}

bool Snow::BallsFalling() const {
    for (size_t i = 0; i < balls_.size(); ++i)
        if ((int)i != heldBall_ && !balls_[i].level) return true;
    return false;
}

void Snow::ShatterBall(const Snowball& ball, Surface* hitSurf, float impactY) {
    const float sc = ScaleAt(ball.x, impactY);
    if (hitSurf && hitSurf->cells > 0) {
        const int cell = std::clamp((int)((ball.x - hitSurf->left) / kCell), 0, hitSurf->cells - 1);
        const int spread = std::clamp((int)(ball.radius * 1.4f / kCell), 2, 18);
        float wsum = 0;
        for (int d = -spread; d <= spread; ++d) wsum += (float)(spread + 1 - std::abs(d));
        const float addArea = ball.mass * 0.40f;
        for (int d = -spread; d <= spread; ++d) {
            const int c = cell + d;
            if (c < 0 || c >= hitSurf->cells) continue;
            const float dh = (addArea / kCell) * (spread + 1 - std::abs(d)) / wsum;
            const float capVal = (c < (int)hitSurf->cap.size()) ? hitSurf->cap[c] : 1.0f;
            hitSurf->h[c] = std::min(hitSurf->h[c] + dh, std::max(hitSurf->h[c], hitSurf->maxH * capVal));
        }
    }
    const int count = std::clamp((int)(ball.radius * 1.15f), 10, 48);
    const float chunkMass = std::max(ChunkMass(sc) * 0.7f, (ball.mass * 0.60f) / count);
    for (int i = 0; i < count; ++i) {
        const float sx = ball.x + RandRange(-ball.radius * 0.6f, ball.radius * 0.6f);
        const float sy = impactY - RandRange(2.0f, std::max(3.0f, ball.radius * 0.7f));
        const float svx = ball.vx * 0.35f + RandRange(-260.0f, 260.0f) * sc * (0.7f + 0.012f * ball.radius);
        const float svy = -RandRange(90.0f, 320.0f) * sc;
        SpawnChunk(sx, sy, svx, svy, chunkMass);
    }
}

bool Snow::UpdateBalls(float dt, int bottom, int virtW) {
    bool changed = false;
    for (size_t i = 0; i < balls_.size();) {
        auto& ball = balls_[i];
        if ((int)i == heldBall_ || ball.level) { ++i; continue; }
        changed = true;
        const float sc = ScaleAt(ball.x, ball.y);
        const float prev = ball.y + ball.radius;
        ball.vy += 860.0f * sc * dt;
        ball.vx *= std::max(0.0f, 1.0f - 0.6f * dt);
        ball.x += ball.vx * dt;
        ball.y += ball.vy * dt;
        if (virtW > (int)(ball.radius * 2)) {
            if (ball.x < ball.radius && ball.vx < 0) {
                ball.x = ball.radius;
                ball.vx = -ball.vx * 0.45f;
            } else if (ball.x > virtW - ball.radius && ball.vx > 0) {
                ball.x = virtW - ball.radius;
                ball.vx = -ball.vx * 0.45f;
            }
        }
        const float impactSpeed = std::hypot(ball.vx, ball.vy);
        const bool highImpact = (ball.vy >= 640.0f * sc) || (impactSpeed >= 720.0f * sc && ball.vy > 180.0f * sc);
        const float next = ball.y + ball.radius;
        float floor = next;
        int level = 0;
        float snapX = ball.x;
        Surface* hitSurf = nullptr;
        for (auto& s : surfaces) {
            if (ball.x < s.left || ball.x >= s.left + s.width || s.cells <= 0) continue;
            if (!s.ground) {
                if (!highImpact) continue;
                const int cell = std::clamp((int)((ball.x - s.left) / kCell), 0, s.cells - 1);
                const float hb = (cell < (int)s.hideBelow.size()) ? s.hideBelow[cell] : 0.0f;
                if (hb > 0.5f) continue;
            }
            if (s.top < prev - ball.radius || s.top > floor) continue;
            floor = (float)s.top;
            level = 1;
            hitSurf = &s;
        }
        for (const auto& lower : balls_) {
            if (!lower.level || lower.level >= 3 || ball.radius > lower.radius ||
                std::abs(ball.x - lower.x) > lower.radius + ball.radius * 0.35f) continue;
            const float top = lower.y - lower.radius;
            if (top < prev - ball.radius || top > floor) continue;
            floor = top;
            snapX = lower.x;
            level = lower.level + 1;
            hitSurf = nullptr;
        }
        if (level) {
            if (highImpact) {
                ShatterBall(ball, hitSurf, floor);
                balls_.erase(balls_.begin() + (ptrdiff_t)i);
                if (heldBall_ > (int)i) --heldBall_;
                continue;
            }
            ball.x = snapX;
            ball.y = floor - ball.radius;
            ball.level = level;
            ball.vx = 0;
            ball.vy = 0;
        }
        if (ball.y - ball.radius > bottom) {
            balls_.erase(balls_.begin() + (ptrdiff_t)i);
            if (heldBall_ > (int)i) --heldBall_;
            continue;
        }
        ++i;
    }
    return changed;
}
