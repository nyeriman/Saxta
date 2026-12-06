#pragma once
#include "common.h"
#include "settings.h"
#include "world.h"

constexpr int kCell = 2;  // drift cell width, px

// FLAKE_SLIDE: a clump rolling down a drift toward a window corner before it falls
enum FlakeKind : uint8_t { FLAKE_DOT, FLAKE_CRYSTAL, FLAKE_CHUNK, FLAKE_SLIDE };

struct Flake {
    float x, y, vx, vy;
    float size;    // diameter, px
    float z;       // depth 0.35..1, 1 is nearest to the viewer
    float phase, freq;
    float rot, vrot;
    float alpha;
    float mass;    // snow area (px²) added to a drift on landing
    FlakeKind kind;
    uint8_t variant;  // crystal kind
    float s;          // scale of the monitor it spawned on
    int8_t dir;       // FLAKE_SLIDE: -1 rolls left, 1 rolls right
    uintptr_t surf;   // FLAKE_SLIDE: drift it rolls on
};

constexpr int kCrystalVariants = 4;

// Drift on a window's top edge, or the ground above the taskbar
struct Surface {
    uintptr_t key = 0;   // window HWND or a monitor key
    bool ground = false;
    int left = 0, top = 0, width = 0, cells = 0;
    float maxH = 0;
    float scale = 1;     // scale of the monitor the drift is on
    std::vector<float> h;        // snow height per cell
    std::vector<float> cap;      // height limit variation
    std::vector<float> dep;      // where snow piles up faster (hills)
    std::vector<float> slope;    // local angle of repose
    std::vector<float> smooth;   // local smoothing strength
    float rough = -1;            // roughness the terrain was generated with
    // Visible band per cell, from hideBelow to visCeil (pixels above the edge).
    // hideBelow > 0: a window in front covers the edge, snow shows only above its top
    std::vector<float> hideBelow;
    std::vector<float> visCeil;  // above this a window in front covers the snow
    int z = 0;                   // z-order position, drawn back to front
    float spillL = 0, spillR = 0;
    float lastSync = 0;          // time of the last sync with the window
    int anchorL = 0, anchorR = 0; // real window edges, not clipped by the screen
};

struct Snowplow {
    uintptr_t surface;
    float x, y, scale;
};

struct Snowball {
    float x, y, radius, mass, vx = 0, vy = 0;
    int level = 0;
    uint32_t id = 0;
};

struct Sparkle {
    float x = 0, y = 0, vx = 0, vy = 0, life = 0, maxLife = 1, size = 2;
    uint8_t color = 0;  // 0: gold, 1: icy white, 2: crimson
};

struct SantaSleigh {
    bool active = false;
    float x = 0, y = 0, baseY = 0, vx = 0, scale = 1.0f;
    float phase = 0;       // gallop / wave animation phase
    float cheerTimer = 0;  // >0 when cursor greets Santa
    float cooldown = 6.0f; // first flight ~6s after startup, then 35..55s
    float sparkleAcc = 0;
    int dir = 1;           // +1 left->right, -1 right->left
    int giftsDropped = 0;
    float nextGiftX = 0;
    static constexpr int kMaxSparkles = 24;
    Sparkle sparkles[kMaxSparkles]{};
    int sparkleCount = 0;
};

enum StickState : uint8_t {
    STICK_WALK, STICK_SCOOP, STICK_THROW, STICK_HIT, STICK_CHEER,
    STICK_BUILD, STICK_FETCH_GIFT, STICK_CARRY_OFF,
    STICK_HELD, STICK_FALLING, STICK_ON_BALL
};

struct GiftBox {
    uint32_t id = 0;
    float x = 0, y = 0, vx = 0, vy = 0, scale = 1.0f;
    float chutePhase = 0;
    uint8_t colorIdx = 0;  // 0..3 festive wrap colors
    bool landed = false;
    bool carried = false;
    uint32_t carrierId = 0;
};

struct MiniSnowman {
    uint32_t id = 0;
    uintptr_t surface = 0;
    uint32_t ballId = 0;
    float x = 0, y = 0, vy = 0, scale = 1.0f;
    float progress = 0.0f; // 0..3 (1=base, 2=torso, 3=head+hat+carrot)
    bool held = false;
    bool falling = false;
};

struct Stickman {
    uint32_t id = 0;
    uintptr_t surface = 0;
    float x = 0, y = 0, vx = 0, vy = 0, scale = 1.0f;
    float stateTimer = 0, stayTimer = 0, anim = 0, chutePhase = 0;
    int8_t dir = 1;
    uint8_t colorIdx = 0;  // beanie/scarf accent (0..3)
    StickState state = STICK_WALK;
    float targetX = 0, targetY = 0;
    bool targetCursor = false;
    bool builder = false;
    bool hasParachute = false;
    uint32_t giftId = 0;
    uint32_t buildId = 0;
    uint32_t ballId = 0;
};

struct StickBall {
    float x = 0, y = 0, vx = 0, vy = 0, scale = 1.0f;
    uint32_t ownerId = 0;
    bool towardCursor = false;
};

class Snow {
public:
    std::vector<Flake> flakes;
    std::vector<Surface> surfaces;

    void Sync(const World& w);
    void Update(float dt, const World& w, POINT cursor, bool cursorValid);
    void ShakeAll();
    void ClearAll();
    void StartPlows();
    void UpdatePlows(float dt);
    const std::vector<Snowplow>& Plows() const { return plows_; }
    const std::vector<Snowball>& Balls() const { return balls_; }
    const SantaSleigh& Santa() const { return santa_; }
    const std::vector<Stickman>& Stickmen() const { return stickmen_; }
    const std::vector<StickBall>& StickBalls() const { return stickBalls_; }
    const std::vector<GiftBox>& Gifts() const { return gifts_; }
    const std::vector<MiniSnowman>& MiniSnowmen() const { return miniSnowmen_; }
    enum HeldKind : uint8_t { HELD_NONE, HELD_BALL, HELD_STICKMAN, HELD_MINI };
    void TriggerSanta(const World& w);
    bool HoldingBall() const { return heldBall_ >= 0; }
    bool HoldingAny() const { return heldBall_ >= 0 || heldKind_ != HELD_NONE; }
    bool IsInteractiveAt(float x, float y) const;
    bool ClickGift(float x, float y);
    bool ClickSanta(float x, float y);
    bool GrabInteractive(float x, float y);
    void DragInteractive(float x, float y);
    void ReleaseInteractive();
    bool GrabBall(float x, float y);
    void DragBall(float x, float y);
    void ReleaseBall();
    bool UpdateBalls(float dt, int bottom, int virtW = 0);
    bool BallsFalling() const;
    bool Idle() const;
    bool VisibleMotion() const;  // something on screen is moving
    void SetScale(float s) { scale_ = s; }

private:
    void Spawn(float dt, const World& w);
    void SpawnFlake(const World& w, bool anywhere);
    void SpawnChunk(float x, float y, float vx, float vy, float mass);
    void SpawnSlide(const Surface& s, int dir, float mass);
    bool MoveSlide(Flake& f, float dt);  // false: the drift is gone
    void Land(const Flake& f, Surface& s, int cell);
    bool TryLand(const Flake& f, float previousX, float previousY, bool behind);
    void Relax(Surface& s, float dt);
    void Knock(float dt, POINT cur);
    void ShakeOff(const Surface& s, int maxChunks);
    void ShakePart(Surface& s, float frac, float vx, float vy);
    void Follow(Surface& s, Surface& old, int left, int top, int width, int anchorL, int anchorR);
    void InitSurface(Surface& s, uintptr_t key, bool ground, int left, int top, int width);
    void Shape(Surface& s);
    void ComputeOcclusion(Surface& s, const World& w, int zLimit);
    static float ChunkMass(float sc) { return 6.0f * sc * sc; }
    float ScaleAt(float x, float y) const;  // scale of the monitor at this point
    void UpdateSanta(float dt, const World& w, POINT cur, bool cursorValid);
    void UpdateGifts(float dt, const World& w);
    void UpdateStickmen(float dt, const World& w, POINT cur, bool cursorValid);
    void ShatterBall(const Snowball& ball, Surface* hitSurf, float impactY);

    float scale_ = 1.0f;  // primary monitor scale, used when no monitor matches
    std::vector<MonitorInfo> mons_;
    std::vector<Snowplow> plows_;
    std::vector<Snowball> balls_;
    SantaSleigh santa_;
    std::vector<Stickman> stickmen_;
    std::vector<StickBall> stickBalls_;
    std::vector<GiftBox> gifts_;
    std::vector<MiniSnowman> miniSnowmen_;
    uint32_t nextEntityId_ = 1;
    HeldKind heldKind_ = HELD_NONE;
    uint32_t heldEntityId_ = 0;
    int heldBall_ = -1;
    float ballDragVx_ = 0, ballDragVy_ = 0, prevBallX_ = 0, prevBallY_ = 0;
    uint64_t prevBallMs_ = 0;
    bool havePrevBall_ = false;
    float time_ = 0;
    float angleDeg_ = 0;     // current wind angle (setting plus cursor)
    float cursorAngle_ = 0;  // cursor part of the angle, eased toward its target
    float spawnAcc_ = 0;
    float accumK_ = 1;
    float curVx_ = 0, curVy_ = 0;
    POINT prevCursor_ = {0, 0};
    bool havePrevCursor_ = false;
    bool prefilled_ = false;
    bool relaxDir_ = false;
};
