// Flying Santa & reindeer sleigh, falling gifts, mini-snowmen, and stickmen snowball fight
#include "snow.h"

static bool MonitorUncovered(const MonitorInfo& m, const World& w) {
    if (m.gameOrFullscreen) return false;
    if (Cfg().mode == MODE_BEHIND) {
        for (const auto& wi : w.wins)
            if (!wi.taskbar && wi.rc.covers(m.work, 4)) return false;
    }
    return true;
}

static void AddSparkle(SantaSleigh& santa, float x, float y, float vx, float vy, float life, float size, uint8_t color) {
    if (santa.sparkleCount >= SantaSleigh::kMaxSparkles) {
        for (int i = 1; i < SantaSleigh::kMaxSparkles; ++i) santa.sparkles[i - 1] = santa.sparkles[i];
        santa.sparkleCount = SantaSleigh::kMaxSparkles - 1;
    }
    santa.sparkles[santa.sparkleCount++] = {x, y, vx, vy, life, life, size, color};
}

void Snow::TriggerSanta(const World& w) {
    if (!Cfg().santaSleigh || w.monitors.empty()) return;
    const MonitorInfo* chosen = nullptr;
    int seen = 0;
    for (const auto& m : w.monitors) {
        if (!MonitorUncovered(m, w)) continue;
        if (Rand01() * (++seen) < 1.0f) chosen = &m;
    }
    if (!chosen) {
        santa_.cooldown = 5.0f;
        return;
    }
    santa_.active = true;
    santa_.dir = Rand01() < 0.5f ? 1 : -1;
    santa_.scale = chosen->scale;
    santa_.baseY = chosen->rc.t + chosen->rc.h() * RandRange(0.12f, 0.26f);
    santa_.phase = RandRange(0.0f, 6.28f);
    santa_.y = santa_.baseY;
    santa_.vx = santa_.dir * 185.0f * santa_.scale;
    santa_.x = santa_.dir > 0 ? (float)(chosen->rc.l - 220 * santa_.scale) : (float)(chosen->rc.r + 220 * santa_.scale);
    santa_.cheerTimer = 0;
    santa_.sparkleAcc = 0;
    santa_.giftsDropped = 0;
    santa_.nextGiftX = chosen->rc.l + chosen->rc.w() * RandRange(0.24f, 0.76f);
}

bool Snow::ClickSanta(float x, float y) {
    if (!santa_.active) return false;
    const float s = santa_.scale;
    const float lx = (x - santa_.x) * santa_.dir;
    if (lx < -45.0f * s || lx > 175.0f * s || std::abs(y - santa_.y) > 32.0f * s) return false;

    santa_.cheerTimer = 1.4f;
    for (int i = 0; i < 8; ++i) {
        AddSparkle(santa_, santa_.x + RandRange(-24, 24) * s, santa_.y + RandRange(-14, 14) * s,
                   RandRange(-65, 65) * s, RandRange(-85, -15) * s, RandRange(0.55f, 1.0f),
                   RandRange(2.2f, 3.8f) * s, (uint8_t)(i % 3));
    }
    const int drops = std::min(3, 12 - (int)gifts_.size());
    for (int i = 0; i < drops; ++i) {
        GiftBox g;
        g.id = nextEntityId_++;
        g.x = santa_.x + (i - 1) * 22.0f * s;
        g.y = santa_.y + 10.0f * s;
        g.vx = santa_.vx * 0.22f + (i - 1) * 45.0f * s;
        g.vy = RandRange(12.0f, 28.0f) * s;
        g.scale = s;
        g.chutePhase = RandRange(0.0f, 6.28f);
        g.colorIdx = (uint8_t)((g.id + i) % 4);
        gifts_.push_back(g);
    }
    return true;
}

void Snow::UpdateSanta(float dt, const World& w, POINT cur, bool cursorValid) {
    // Update existing sparkles even after Santa exits
    for (int i = 0; i < santa_.sparkleCount;) {
        Sparkle& sp = santa_.sparkles[i];
        sp.x += sp.vx * dt;
        sp.y += sp.vy * dt;
        sp.vy += 28.0f * santa_.scale * dt;
        sp.life -= dt;
        if (sp.life <= 0) {
            santa_.sparkles[i] = santa_.sparkles[--santa_.sparkleCount];
        } else {
            ++i;
        }
    }

    if (!Cfg().santaSleigh) {
        santa_.active = false;
        return;
    }

    if (!santa_.active) {
        santa_.cooldown -= dt;
        if (santa_.cooldown <= 0) TriggerSanta(w);
        return;
    }

    const float s = santa_.scale;
    const float prevX = santa_.x;
    santa_.x += santa_.vx * dt;
    santa_.phase += dt * 7.5f;
    santa_.y = santa_.baseY + std::sin(santa_.phase * 0.45f) * 14.0f * s;
    if (santa_.cheerTimer > 0) santa_.cheerTimer = std::max(0.0f, santa_.cheerTimer - dt);

    // Drop up to 2 parachuting gifts during a flight
    if (santa_.giftsDropped < 2 && gifts_.size() < 12) {
        const bool crossed = (santa_.dir > 0 && prevX < santa_.nextGiftX && santa_.x >= santa_.nextGiftX) ||
                             (santa_.dir < 0 && prevX > santa_.nextGiftX && santa_.x <= santa_.nextGiftX);
        if (crossed) {
            GiftBox g;
            g.id = nextEntityId_++;
            g.x = santa_.x - santa_.dir * 12.0f * s;
            g.y = santa_.y + 8.0f * s;
            g.vx = santa_.vx * 0.25f;
            g.vy = 18.0f * s;
            g.scale = s;
            g.chutePhase = RandRange(0.0f, 6.28f);
            g.colorIdx = (uint8_t)(Rand01() * 4);
            gifts_.push_back(g);
            ++santa_.giftsDropped;
            if (santa_.giftsDropped == 1) {
                santa_.nextGiftX = santa_.x + santa_.dir * RandRange(180.0f, 340.0f) * s;
                if (santa_.nextGiftX < 80 * s || santa_.nextGiftX > w.virt.w() - 80 * s)
                    santa_.giftsDropped = 2;  // second drop wouldn't fit on screen
            }
        }
    }

    // Cursor greeting: flying near Santa triggers festive sparkles and gentle snow puffs
    if (cursorValid && santa_.cheerTimer <= 0) {
        const float dx = cur.x - santa_.x, dy = cur.y - santa_.y;
        if (dx * dx + dy * dy <= (95.0f * s) * (95.0f * s)) {
            santa_.cheerTimer = 1.2f;
            for (int i = 0; i < 6; ++i) {
                AddSparkle(santa_, santa_.x + RandRange(-24, 24) * s, santa_.y + RandRange(-14, 14) * s,
                           RandRange(-55, 55) * s, RandRange(-75, -15) * s, RandRange(0.55f, 0.95f),
                           RandRange(2.0f, 3.6f) * s, (uint8_t)(i % 3));
            }
            for (int i = 0; i < 4; ++i) {
                SpawnChunk(santa_.x + RandRange(-18, 18) * s, santa_.y + 8 * s,
                           santa_.vx * 0.15f + RandRange(-30, 30) * s, RandRange(10, 45) * s, ChunkMass(s) * 0.7f);
            }
        }
    }

    // Sparkle trail behind sleigh runners
    santa_.sparkleAcc += dt;
    while (santa_.sparkleAcc >= 0.06f) {
        santa_.sparkleAcc -= 0.06f;
        AddSparkle(santa_, santa_.x - santa_.dir * RandRange(24, 40) * s, santa_.y + RandRange(4, 14) * s,
                   -santa_.vx * 0.12f + RandRange(-14, 14) * s, RandRange(-10, 14) * s, RandRange(0.45f, 0.85f),
                   RandRange(1.6f, 2.8f) * s, (uint8_t)(Rand01() < 0.7f ? 0 : 1));
    }

    const float pad = 260.0f * s;
    if ((santa_.dir > 0 && santa_.x > w.virt.w() + pad) || (santa_.dir < 0 && santa_.x < -pad)) {
        santa_.active = false;
        santa_.cooldown = RandRange(35.0f, 55.0f);
    }
}

bool Snow::ClickGift(float x, float y) {
    for (size_t i = 0; i < gifts_.size(); ++i) {
        const GiftBox& g = gifts_[i];
        if (std::hypot(x - g.x, y - (g.y - 6.0f * g.scale)) > 15.0f * g.scale) continue;
        const float s = g.scale;
        for (int k = 0; k < 8; ++k) {
            AddSparkle(santa_, g.x + RandRange(-8, 8) * s, g.y - 6 * s,
                       RandRange(-75, 75) * s, RandRange(-95, -20) * s, RandRange(0.5f, 0.9f),
                       RandRange(2.0f, 3.5f) * s, (uint8_t)(k % 3));
        }
        for (int k = 0; k < 4; ++k) {
            SpawnChunk(g.x, g.y - 6 * s, RandRange(-50, 50) * s, RandRange(-80, -20) * s, ChunkMass(s) * 0.5f);
        }
        if (g.carried) {
            for (auto& st : stickmen_) {
                if (st.id == g.carrierId) {
                    st.giftId = 0;
                    st.state = STICK_CHEER;
                    st.stateTimer = 0.8f;
                }
            }
        }
        gifts_[i] = gifts_.back();
        gifts_.pop_back();
        return true;
    }
    return false;
}

void Snow::UpdateGifts(float dt, const World& w) {
    for (size_t i = 0; i < gifts_.size();) {
        GiftBox& g = gifts_[i];
        const float sc = g.scale;
        if (g.carried) {
            const Stickman* carrier = nullptr;
            for (const auto& st : stickmen_)
                if (st.id == g.carrierId) { carrier = &st; break; }
            if (!carrier || carrier->state != STICK_CARRY_OFF || carrier->giftId != g.id) {
                g.carried = false;
                g.carrierId = 0;
                g.landed = false;
                g.vy = 0;
            } else {
                g.x = carrier->x + carrier->dir * 5.0f * sc;
                g.y = carrier->y - 16.0f * sc;
                ++i;
                continue;
            }
        }

        if (!g.landed) {
            g.chutePhase += dt * 4.5f;
            g.vx *= std::max(0.0f, 1.0f - 1.5f * dt);
            g.vy = std::min(g.vy + 90.0f * sc * dt, 78.0f * sc);
            g.x += (g.vx + std::sin(g.chutePhase) * 22.0f * sc) * dt;
            g.y += g.vy * dt;

            for (const auto& s : surfaces) {
                if (!s.ground || s.cells <= 0 || g.x < s.left || g.x >= s.left + s.width) continue;
                const int cell = std::clamp((int)((g.x - s.left) / kCell), 0, s.cells - 1);
                const float groundY = s.top - s.h[cell];
                if (g.y >= groundY) {
                    g.y = groundY;
                    g.vx = 0;
                    g.vy = 0;
                    g.landed = true;
                    break;
                }
            }
        } else {
            for (const auto& s : surfaces) {
                if (!s.ground || s.cells <= 0 || g.x < s.left || g.x >= s.left + s.width) continue;
                const int cell = std::clamp((int)((g.x - s.left) / kCell), 0, s.cells - 1);
                g.y = s.top - s.h[cell];
                break;
            }
        }

        if (g.y > w.virt.h() + 40 || g.x < -120 || g.x > w.virt.w() + 120) {
            gifts_[i] = gifts_.back();
            gifts_.pop_back();
        } else {
            ++i;
        }
    }
}

void Snow::UpdateStickmen(float dt, const World& w, POINT cur, bool cursorValid) {
    if (!Cfg().stickmen || !Cfg().onTaskbar) {
        stickmen_.clear();
        stickBalls_.clear();
        miniSnowmen_.clear();
        if (heldKind_ == HELD_STICKMAN || heldKind_ == HELD_MINI) {
            heldKind_ = HELD_NONE;
            heldEntityId_ = 0;
        }
        return;
    }

    auto findSurface = [&](uintptr_t key) -> Surface* {
        if (!key) return nullptr;
        for (auto& s : surfaces)
            if (s.key == key) return &s;
        return nullptr;
    };
    auto findGift = [&](uint32_t id) -> GiftBox* {
        if (!id) return nullptr;
        for (auto& g : gifts_)
            if (g.id == id) return &g;
        return nullptr;
    };
    auto findMini = [&](uint32_t id) -> MiniSnowman* {
        if (!id) return nullptr;
        for (auto& m : miniSnowmen_)
            if (m.id == id) return &m;
        return nullptr;
    };
    auto findBallById = [&](uint32_t id, size_t& outIdx) -> Snowball* {
        if (!id) return nullptr;
        for (size_t i = 0; i < balls_.size(); ++i)
            if (balls_[i].id == id) { outIdx = i; return &balls_[i]; }
        return nullptr;
    };
    auto groundYAt = [&](float x, float fallback) -> float {
        for (const auto& s : surfaces)
            if (s.ground && x >= s.left && x < s.left + s.width) return (float)s.top;
        for (const auto& m : w.monitors)
            if (x >= m.rc.l && x < m.rc.r) return (float)m.groundY;
        return fallback;
    };

    // Update MiniSnowman gravity, landing on any uncovered surface (ground or window top), and plow bursts
    for (size_t i = 0; i < miniSnowmen_.size();) {
        MiniSnowman& m = miniSnowmen_[i];
        if (m.held) { ++i; continue; }

        bool burst = false;
        for (const auto& p : plows_) {
            if (p.surface == m.surface && std::fabs(p.x - m.x) < 16.0f * m.scale) {
                for (int k = 0; k < 6; ++k)
                    SpawnChunk(m.x, m.y - 8 * m.scale, RandRange(-65, 65) * m.scale, RandRange(-130, -35) * m.scale,
                               ChunkMass(m.scale) * 0.7f);
                burst = true;
                break;
            }
        }
        if (burst) {
            for (auto& st : stickmen_) {
                if (st.buildId == m.id) {
                    st.buildId = 0;
                    st.state = STICK_WALK;
                    st.stateTimer = 1.5f;
                }
            }
            miniSnowmen_[i] = miniSnowmen_.back();
            miniSnowmen_.pop_back();
            continue;
        }

        if (m.falling) {
            const float prevY = m.y;
            m.vy = std::min(m.vy + 680.0f * m.scale * dt, 520.0f * m.scale);
            m.y += m.vy * dt;
            bool landedOnBall = false;
            for (size_t bi = 0; bi < balls_.size(); ++bi) {
                if ((int)bi == heldBall_) continue;
                const Snowball& b = balls_[bi];
                if (b.radius <= 0 || std::abs(m.x - b.x) > b.radius * 0.90f) continue;
                const float topY = b.y - b.radius;
                if (prevY <= topY + 8.0f * m.scale && m.y >= topY) {
                    m.ballId = b.id;
                    m.surface = 0;
                    m.x = b.x;
                    m.y = topY;
                    m.falling = false;
                    m.vy = 0;
                    landedOnBall = true;
                    break;
                }
            }
            if (landedOnBall) { ++i; continue; }

            Surface* landedSurf = nullptr;
            float bestY = m.y + 1.0f;
            for (auto& s : surfaces) {
                if (s.cells <= 0 || m.x < s.left || m.x >= s.left + s.width) continue;
                const int cell = std::clamp((int)((m.x - s.left) / kCell), 0, s.cells - 1);
                if (cell < (int)s.hideBelow.size() && s.hideBelow[cell] > 0.5f) continue;
                const float surfY = s.top - s.h[cell];
                if (prevY <= surfY + 6.0f * m.scale && m.y >= surfY && surfY < bestY) {
                    bestY = surfY;
                    landedSurf = &s;
                }
            }
            if (landedSurf) {
                m.surface = landedSurf->key;
                m.ballId = 0;
                m.y = bestY;
                m.falling = false;
                m.vy = 0;
            } else if (m.y > w.virt.h() + 60) {
                miniSnowmen_[i] = miniSnowmen_.back();
                miniSnowmen_.pop_back();
                continue;
            }
        } else if (m.ballId != 0) {
            size_t bi = 0;
            Snowball* b = findBallById(m.ballId, bi);
            if (!b || (int)bi == heldBall_ || std::abs(b->vx) > 20.0f) {
                m.ballId = 0;
                m.falling = true;
                m.vy = 0;
            } else {
                m.x = b->x;
                m.y = b->y - b->radius;
            }
        } else {
            Surface* s = findSurface(m.surface);
            const int cell = (s && s->cells > 0) ? std::clamp((int)((m.x - s->left) / kCell), 0, s->cells - 1) : 0;
            const bool hidden = s && cell < (int)s->hideBelow.size() && s->hideBelow[cell] > 0.5f;
            if (!s || s->cells <= 0 || m.x < s->left - 4.0f * m.scale || m.x > s->left + s->width + 4.0f * m.scale || hidden) {
                m.falling = true;
                m.surface = 0;
                m.vy = 0;
            } else {
                m.y = s->top - s->h[cell];
            }
        }
        ++i;
    }

    // Spawn up to 8 stickmen per uncovered ground surface (max 14 globally):
    // half enter from left/right edges, half parachute gently onto left/center/right areas.
    for (const auto& s : surfaces) {
        if (!s.ground || s.cells < 20 || stickmen_.size() >= 14) continue;
        int onGroundOrMonitor = 0;
        for (const auto& st : stickmen_)
            if (st.surface == s.key || (st.x >= s.left && st.x < s.left + s.width)) ++onGroundOrMonitor;
        if (onGroundOrMonitor >= 8) continue;

        int freeCells = 0;
        for (int c = 8; c < s.cells - 8; ++c)
            if (s.hideBelow[c] <= 0.5f) ++freeCells;
        if (freeCells < 16) continue;

        while (onGroundOrMonitor < 8 && stickmen_.size() < 14) {
            const bool dropIn = (onGroundOrMonitor % 2 == 1);
            Stickman st;
            st.id = nextEntityId_++;
            st.scale = s.scale;
            st.colorIdx = (uint8_t)(st.id % 4);
            st.builder = (onGroundOrMonitor % 3 == 0);
            st.anim = RandRange(0.0f, 6.28f);
            st.stateTimer = RandRange(1.8f, 4.2f);
            st.stayTimer = RandRange(5.0f, 11.0f);
            if (dropIn) {
                st.surface = 0;
                st.x = s.left + s.width * RandRange(0.10f, 0.90f);
                st.y = -12.0f * s.scale;
                st.dir = Rand01() < 0.5f ? 1 : -1;
                st.vx = st.dir * RandRange(28, 48) * s.scale;
                st.vy = 45.0f * s.scale;
                st.state = STICK_FALLING;
                st.hasParachute = true;
                st.chutePhase = RandRange(0.0f, 6.28f);
            } else {
                const bool fromLeft = Rand01() < 0.5f;
                const int edgeCell = fromLeft ? 0 : s.cells - 1;
                st.surface = s.key;
                st.dir = fromLeft ? 1 : -1;
                st.x = fromLeft ? (float)(s.left - 8.0f * s.scale) : (float)(s.left + s.width + 8.0f * s.scale);
                st.y = s.top - s.h[edgeCell];
                st.vx = st.dir * RandRange(30, 52) * s.scale;
                st.state = STICK_WALK;
            }
            stickmen_.push_back(st);
            ++onGroundOrMonitor;
        }
    }

    // Assign nearest walking stickman to any landed, uncarried, untargeted gift
    for (const auto& g : gifts_) {
        if (!g.landed || g.carried) continue;
        bool alreadyClaimed = false;
        for (const auto& st : stickmen_)
            if (st.giftId == g.id) { alreadyClaimed = true; break; }
        if (alreadyClaimed) continue;

        int bestIdx = -1;
        float bestDist = 1e9f;
        for (size_t i = 0; i < stickmen_.size(); ++i) {
            const Stickman& st = stickmen_[i];
            if (st.state != STICK_WALK || st.giftId != 0) continue;
            Surface* s = findSurface(st.surface);
            if (!s || !s->ground || g.x < s->left || g.x >= s->left + s->width) continue;
            const float d = std::fabs(g.x - st.x);
            if (d < bestDist) { bestDist = d; bestIdx = (int)i; }
        }
        if (bestIdx >= 0) {
            Stickman& st = stickmen_[bestIdx];
            st.state = STICK_FETCH_GIFT;
            st.giftId = g.id;
            st.dir = g.x >= st.x ? 1 : -1;
            st.vx = st.dir * 72.0f * st.scale;
        }
    }

    const float curSpeed2 = curVx_ * curVx_ + curVy_ * curVy_;
    const bool behind = Cfg().mode == MODE_BEHIND;

    for (size_t idx = 0; idx < stickmen_.size();) {
        Stickman& st = stickmen_[idx];
        const float sc = st.scale;

        if (st.state == STICK_HELD) { ++idx; continue; }

        if (st.state == STICK_FALLING) {
            const float prevY = st.y;
            st.stateTimer = std::max(0.0f, st.stateTimer - dt);
            const float gy = groundYAt(st.x, (float)w.virt.h());
            if (!st.hasParachute && (gy - st.y >= 110.0f * sc) && st.vy > 85.0f * sc) {
                st.hasParachute = true;
                st.chutePhase = RandRange(0.0f, 6.28f);
            }
            if (st.hasParachute) {
                st.chutePhase += dt * 4.5f;
                st.x += (st.vx + std::sin(st.chutePhase) * 26.0f * sc) * dt;
                st.vx *= std::max(0.0f, 1.0f - 2.2f * dt);
                st.vy = std::min(st.vy + 110.0f * sc * dt, 72.0f * sc);
            } else {
                st.x += st.vx * dt;
                st.vx *= std::max(0.0f, 1.0f - 0.8f * dt);
                st.vy = std::min(st.vy + 720.0f * sc * dt, 520.0f * sc);
                st.anim += dt * 7.5f;
            }
            st.x = std::clamp(st.x, 12.0f * sc, std::max(24.0f * sc, (float)w.virt.w() - 12.0f * sc));
            st.y += st.vy * dt;

            // Land on a user-made Snowball (only while descending after jump grace timer)
            bool landedOnBall = false;
            if (st.stateTimer <= 0.0f && st.vy > 0.0f) {
                for (size_t bi = 0; bi < balls_.size(); ++bi) {
                    if ((int)bi == heldBall_) continue;
                    const Snowball& b = balls_[bi];
                    if (b.radius <= 0 || std::abs(st.x - b.x) > b.radius * 0.9f) continue;
                    const float topY = b.y - b.radius;
                    if (prevY <= topY + 8.0f * sc && st.y >= topY) {
                        st.state = STICK_ON_BALL;
                        st.ballId = b.id;
                        st.surface = 0;
                        st.x = b.x;
                        st.y = topY;
                        st.vx = 0;
                        st.vy = 0;
                        st.hasParachute = false;
                        st.stayTimer = RandRange(1.8f, 3.6f);
                        st.stateTimer = RandRange(0.9f, 2.0f);
                        landedOnBall = true;
                        break;
                    }
                }
            }
            if (landedOnBall) { ++idx; continue; }

            // Land on any uncovered surface (ground or window top bar)
            Surface* landedSurf = nullptr;
            float bestY = st.y + 1.0f;
            for (auto& s : surfaces) {
                if (s.cells <= 0 || st.x < s.left || st.x >= s.left + s.width) continue;
                const int cell = std::clamp((int)((st.x - s.left) / kCell), 0, s.cells - 1);
                if (cell < (int)s.hideBelow.size() && s.hideBelow[cell] > 0.5f) continue;
                const float surfY = s.top - s.h[cell];
                if (prevY <= surfY + 6.0f * sc && st.y >= surfY && surfY < bestY) {
                    bestY = surfY;
                    landedSurf = &s;
                }
            }
            if (landedSurf) {
                st.surface = landedSurf->key;
                st.y = bestY;
                st.vy = 0;
                st.hasParachute = false;
                st.state = STICK_WALK;
                st.vx = st.dir * RandRange(28, 52) * sc;
                st.stayTimer = RandRange(5.0f, 12.0f);
                st.stateTimer = RandRange(1.8f, 4.0f);
                ++idx;
                continue;
            }
            if (st.y > w.virt.h() + 60) {
                stickmen_[idx] = stickmen_.back();
                stickmen_.pop_back();
                continue;
            }
            ++idx;
            continue;
        }

        if (st.state == STICK_ON_BALL) {
            size_t bi = 0;
            Snowball* b = findBallById(st.ballId, bi);
            if (!b || (int)bi == heldBall_ || std::abs(b->vx) > 20.0f) {
                st.state = STICK_FALLING;
                st.ballId = 0;
                st.vx = 0;
                st.vy = 0;
                st.stateTimer = 0;
                st.hasParachute = false;
                ++idx;
                continue;
            }
            st.x = b->x;
            st.y = b->y - b->radius;
            st.anim += dt * 5.5f;
            st.stayTimer -= dt;
            st.stateTimer -= dt;
            if (cursorValid && curSpeed2 > 25000.0f) {
                const float dx = cur.x - st.x, dy = cur.y - (st.y - 10 * sc);
                if (dx * dx + dy * dy <= (85.0f * sc) * (85.0f * sc)) st.stayTimer = 0.0f;
            }
            if (st.stateTimer <= 0 && stickBalls_.size() < 14) {
                // Throw a snowball from the perch
                int targetIdx = -1;
                float bestDist = 540.0f * sc;
                for (size_t j = 0; j < stickmen_.size(); ++j) {
                    if (j == idx || stickmen_[j].state == STICK_HELD) continue;
                    const float d = std::fabs(stickmen_[j].x - st.x);
                    if (d > 40.0f * sc && d < bestDist) { bestDist = d; targetIdx = (int)j; }
                }
                if (targetIdx >= 0) {
                    st.dir = stickmen_[targetIdx].x >= st.x ? 1 : -1;
                    const float sx = st.x + st.dir * 5.0f * sc;
                    const float sy = st.y - 14.0f * sc;
                    const float dx = stickmen_[targetIdx].x - sx;
                    const float dy = (stickmen_[targetIdx].y - 10.0f * sc) - sy;
                    const float g = 420.0f * sc;
                    const float flight = std::clamp(std::fabs(dx) / (230.0f * sc), 0.35f, 1.05f);
                    stickBalls_.push_back({sx, sy, dx / flight, dy / flight - 0.5f * g * flight, sc, st.id, false});
                }
                st.stateTimer = RandRange(2.0f, 3.8f);
            }
            if (st.stayTimer <= 0) {
                if (b->x < 120.0f * sc) st.dir = 1;
                else if (b->x > w.virt.w() - 120.0f * sc) st.dir = -1;
                st.state = STICK_FALLING;
                st.ballId = 0;
                st.vx = st.dir * RandRange(75.0f, 115.0f) * sc;
                st.vy = -155.0f * sc;
                st.hasParachute = false;
                st.stateTimer = 0.55f;
                st.chutePhase = RandRange(0.0f, 6.28f);
            }
            ++idx;
            continue;
        }

        Surface* s = findSurface(st.surface);
        if (!s || s->cells <= 0 || (!s->ground && (st.x < s->left - 6.0f * sc || st.x > s->left + s->width + 6.0f * sc))) {
            st.surface = 0;
            st.giftId = 0;
            st.buildId = 0;
            st.state = STICK_FALLING;
            st.vx = 0;
            st.vy = 0;
            st.stateTimer = 0;
            st.hasParachute = false;
            ++idx;
            continue;
        }

        const float margin = 14.0f * sc;
        const float minX = s->left + margin, maxX = s->left + s->width - margin;

        // Carry gift off the screen edge
        if (st.state == STICK_CARRY_OFF) {
            GiftBox* g = findGift(st.giftId);
            if (!g) {
                st.giftId = 0;
                st.state = STICK_WALK;
                st.stateTimer = 1.5f;
            } else {
                st.anim += dt * (std::fabs(st.vx) / std::max(1.0f, 10.0f * sc));
                st.x += st.vx * dt;
                const int cell = std::clamp((int)((st.x - s->left) / kCell), 0, s->cells - 1);
                st.y = s->top - s->h[cell];
                if (st.x < s->left - 24.0f * sc || st.x > s->left + s->width + 24.0f * sc) {
                    const uint32_t removeGiftId = g->id;
                    gifts_.erase(std::remove_if(gifts_.begin(), gifts_.end(), [&](const GiftBox& gb) {
                        return gb.id == removeGiftId;
                    }), gifts_.end());
                    stickmen_[idx] = stickmen_.back();
                    stickmen_.pop_back();
                    continue;
                }
                ++idx;
                continue;
            }
        }

        // Fetch landed gift
        if (st.state == STICK_FETCH_GIFT) {
            GiftBox* g = findGift(st.giftId);
            if (!g || g->carried) {
                st.giftId = 0;
                st.state = STICK_WALK;
                st.stateTimer = 1.5f;
            } else {
                st.dir = g->x >= st.x ? 1 : -1;
                st.vx = st.dir * 72.0f * sc;
                st.anim += dt * (std::fabs(st.vx) / std::max(1.0f, 10.0f * sc));
                st.x += st.vx * dt;
                const int cell = std::clamp((int)((st.x - s->left) / kCell), 0, s->cells - 1);
                st.y = s->top - s->h[cell];
                if (std::fabs(g->x - st.x) <= 12.0f * sc) {
                    g->carried = true;
                    g->carrierId = st.id;
                    st.state = STICK_CARRY_OFF;
                    st.dir = (st.x - s->left < s->width * 0.5f) ? -1 : 1;
                    st.vx = st.dir * 54.0f * sc;
                }
                ++idx;
                continue;
            }
        }

        // Avoid incoming snowplow
        bool dodgingPlow = false;
        for (const auto& p : plows_) {
            if (p.surface == st.surface && std::fabs(p.x - st.x) < 60.0f * sc) {
                st.buildId = 0;
                st.dir = st.x >= p.x ? 1 : -1;
                st.vx = st.dir * 88.0f * sc;
                st.state = STICK_WALK;
                st.stateTimer = 0.6f;
                dodgingPlow = true;
                break;
            }
        }

        // Mouse interaction: dodge fast cursor, or playfully toss a snowball toward calm cursor
        if (!dodgingPlow && cursorValid && st.state != STICK_BUILD) {
            const float dx = cur.x - st.x, dy = cur.y - (st.y - 10 * sc);
            const float r = 85.0f * sc;
            if (dx * dx + dy * dy <= r * r) {
                if (curSpeed2 > 25000.0f) {
                    st.dir = st.x >= cur.x ? 1 : -1;
                    st.vx = st.dir * 78.0f * sc;
                    st.state = STICK_WALK;
                    st.stateTimer = 0.8f;
                } else if (st.state == STICK_WALK && st.stateTimer <= 1.0f) {
                    st.state = STICK_SCOOP;
                    st.stateTimer = 0.45f;
                    st.dir = cur.x >= st.x ? 1 : -1;
                    st.targetX = (float)cur.x;
                    st.targetY = (float)cur.y;
                    st.targetCursor = true;
                }
            }
        }

        st.stateTimer -= dt;
        if (!s->ground) st.stayTimer -= dt;

        if (st.state == STICK_WALK) {
            st.anim += dt * (std::fabs(st.vx) / std::max(1.0f, 10.0f * sc));
            const float nextX = st.x + st.vx * dt;
            const int nextCell = std::clamp((int)((nextX - s->left) / kCell), 0, s->cells - 1);
            const bool inside = nextX >= minX && nextX <= maxX;
            const bool hittingEdge = (nextX < minX && st.dir < 0) || (nextX > maxX && st.dir > 0);
            if (hittingEdge || (inside && s->hideBelow[nextCell] > 0.5f)) {
                // On a window top bar: after staying awhile, jump off with a parachute if high enough
                if (!s->ground && hittingEdge && st.stayTimer <= 0 &&
                    (groundYAt(nextX, (float)w.virt.h()) - st.y) >= 110.0f * sc) {
                    st.state = STICK_FALLING;
                    st.surface = 0;
                    st.x = nextX + st.dir * 12.0f * sc;
                    st.vx = st.dir * 85.0f * sc;
                    st.vy = -125.0f * sc;
                    st.hasParachute = false;
                    st.stateTimer = 0.35f;
                    st.chutePhase = RandRange(0.0f, 6.28f);
                    ++idx;
                    continue;
                }
                st.dir = -st.dir;
                st.vx = st.dir * RandRange(28, 56) * sc;
            } else {
                st.x = nextX;
            }

            if (st.stateTimer <= 0 && st.x >= minX && st.x <= maxX) {
                const int cell = std::clamp((int)((st.x - s->left) / kCell), 0, s->cells - 1);
                bool startedBuild = false;
                if (st.builder && s->h[cell] >= 2.0f * sc && s->hideBelow[cell] <= 0.5f && miniSnowmen_.size() < 5) {
                    int onSurface = 0;
                    bool tooClose = false;
                    for (const auto& m : miniSnowmen_) {
                        if (m.surface == st.surface) {
                            ++onSurface;
                            if (std::fabs(m.x - st.x) < 70.0f * sc) tooClose = true;
                        }
                    }
                    if (onSurface < 4 && !tooClose) {
                        MiniSnowman m;
                        m.id = nextEntityId_++;
                        m.surface = st.surface;
                        m.x = std::clamp(st.x + st.dir * 12.0f * sc, minX, maxX);
                        m.y = s->top - s->h[cell];
                        m.scale = sc;
                        m.progress = 0.25f;
                        miniSnowmen_.push_back(m);
                        st.state = STICK_BUILD;
                        st.buildId = m.id;
                        st.stateTimer = 4.2f;
                        startedBuild = true;
                    }
                }

                if (!startedBuild) {
                    int targetIdx = -1;
                    float bestDist = 520.0f * sc;
                    for (size_t j = 0; j < stickmen_.size(); ++j) {
                        if (j == idx || stickmen_[j].state == STICK_HELD) continue;
                        float d = std::fabs(stickmen_[j].x - st.x);
                        if (d > 48.0f * sc && d < bestDist) {
                            bestDist = d;
                            targetIdx = (int)j;
                        }
                    }
                    if (targetIdx >= 0) {
                        st.state = STICK_SCOOP;
                        st.stateTimer = 0.45f;
                        st.dir = stickmen_[targetIdx].x >= st.x ? 1 : -1;
                        st.targetX = stickmen_[targetIdx].x;
                        st.targetY = stickmen_[targetIdx].y - 10.0f * sc;
                        st.targetCursor = false;
                    } else {
                        if (Rand01() < 0.35f) st.dir = -st.dir;
                        st.vx = st.dir * RandRange(28, 56) * sc;
                        st.stateTimer = RandRange(1.8f, 3.8f);
                    }
                }
            }
        } else if (st.state == STICK_BUILD) {
            MiniSnowman* m = findMini(st.buildId);
            if (!m || m->held || m->falling) {
                st.buildId = 0;
                st.state = STICK_WALK;
                st.stateTimer = 1.5f;
            } else {
                st.anim += dt * 5.0f;
                m->progress = std::min(3.0f, m->progress + dt * 0.72f);
                const int cell = std::clamp((int)((st.x - s->left) / kCell), 0, s->cells - 1);
                if (s->h[cell] > 0.3f * sc) s->h[cell] = std::max(0.0f, s->h[cell] - 0.35f * sc * dt);
                if (m->progress >= 3.0f || st.stateTimer <= 0) {
                    m->progress = 3.0f;
                    st.buildId = 0;
                    st.state = STICK_CHEER;
                    st.stateTimer = 0.9f;
                }
            }
        } else if (st.state == STICK_SCOOP) {
            if (st.stateTimer <= 0) {
                const int cell = std::clamp((int)((st.x - s->left) / kCell), 0, s->cells - 1);
                if (s->h[cell] > 0.4f * sc) s->h[cell] -= 0.4f * sc;
                st.state = STICK_THROW;
                st.stateTimer = 0.25f;
                if (stickBalls_.size() < 14) {
                    const float sx = st.x + st.dir * 5.0f * sc;
                    const float sy = st.y - 14.0f * sc;
                    const float dx = st.targetX - sx, dy = st.targetY - sy;
                    const float g = 420.0f * sc;
                    const float flight = std::clamp(std::fabs(dx) / (230.0f * sc), 0.35f, 1.05f);
                    const float vx = dx / flight;
                    const float vy = dy / flight - 0.5f * g * flight;
                    stickBalls_.push_back({sx, sy, vx, vy, sc, st.id, st.targetCursor});
                }
            }
        } else if (st.state == STICK_THROW || st.state == STICK_HIT || st.state == STICK_CHEER) {
            if (st.stateTimer <= 0) {
                st.state = STICK_WALK;
                st.vx = st.dir * RandRange(28, 56) * sc;
                st.stateTimer = RandRange(2.2f, 4.4f);
            }
        }

        const int cell = std::clamp((int)((st.x - s->left) / kCell), 0, s->cells - 1);
        st.y = s->top - s->h[cell];
        ++idx;
    }

    // Update thrown stickman snowballs
    for (size_t i = 0; i < stickBalls_.size();) {
        StickBall& b = stickBalls_[i];
        const float sc = b.scale;
        b.vy += 420.0f * sc * dt;
        b.x += b.vx * dt;
        b.y += b.vy * dt;

        bool hit = b.y > w.virt.h() + 20 || b.x < -40 || b.x > w.virt.w() + 40;
        if (!hit && behind) {
            for (const auto& wi : w.wins)
                if (!wi.taskbar && wi.rc.contains(b.x, b.y)) { hit = true; break; }
        }
        if (!hit) {
            for (auto& target : stickmen_) {
                if (target.id == b.ownerId || target.state == STICK_HELD) continue;
                const float dx = b.x - target.x, dy = b.y - (target.y - 10.0f * target.scale);
                const float hitR = 14.0f * target.scale;
                if (dx * dx + dy * dy <= hitR * hitR) {
                    if (target.state != STICK_CARRY_OFF && target.state != STICK_FALLING &&
                        target.state != STICK_ON_BALL) {
                        target.buildId = 0;
                        target.giftId = 0;
                        target.state = STICK_HIT;
                        target.stateTimer = 0.65f;
                    } else if (target.state == STICK_ON_BALL) {
                        target.stayTimer = 0.0f;
                    }
                    for (auto& owner : stickmen_) {
                        if (owner.id == b.ownerId && owner.state == STICK_WALK) {
                            owner.state = STICK_CHEER;
                            owner.stateTimer = 0.7f;
                            break;
                        }
                    }
                    for (int k = 0; k < 3; ++k)
                        SpawnChunk(b.x, b.y, RandRange(-45, 45) * sc, RandRange(-70, -15) * sc, ChunkMass(sc) * 0.45f);
                    hit = true;
                    break;
                }
            }
        }
        if (!hit) {
            for (const auto& s : surfaces) {
                if (!s.ground || s.cells <= 0 || b.x < s.left || b.x >= s.left + s.width) continue;
                const int cell = std::clamp((int)((b.x - s.left) / kCell), 0, s.cells - 1);
                if (b.y >= s.top - s.h[cell]) {
                    for (int k = 0; k < 2; ++k)
                        SpawnChunk(b.x, b.y - 2 * sc, RandRange(-30, 30) * sc, RandRange(-55, -10) * sc, ChunkMass(sc) * 0.4f);
                    hit = true;
                    break;
                }
            }
        }

        if (hit) {
            stickBalls_[i] = stickBalls_.back();
            stickBalls_.pop_back();
        } else {
            ++i;
        }
    }
}
