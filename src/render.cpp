#include "render.h"
#include <memory>

bool Renderer::Init(HWND hwnd, ID3D11Device* device, const RectI& viewport, float scale) {
    Shutdown();
    scale_ = scale;
    d3d_ = device;
    viewport_ = viewport;
    transform_ = D2D1::Matrix3x2F::Translation((float)-viewport.l, (float)-viewport.t);

    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIFactory2> dxgiFactory;
    if (FAILED(d3d_.As(&dxgiDevice))) return false;
    if (FAILED(CreateDXGIFactory2(0, IID_PPV_ARGS(&dxgiFactory)))) return false;

    DXGI_SWAP_CHAIN_DESC1 sd = {};
    sd.Width = viewport.w();
    sd.Height = viewport.h();
    sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sd.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    sd.Scaling = DXGI_SCALING_STRETCH;
    if (FAILED(dxgiFactory->CreateSwapChainForComposition(dxgiDevice.Get(), &sd, nullptr, &swap_))) return false;

    D2D1_FACTORY_OPTIONS fo = {};
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &fo,
                                 reinterpret_cast<void**>(factory_.GetAddressOf()))))
        return false;
    if (FAILED(factory_->CreateDevice(dxgiDevice.Get(), &d2dDevice_))) return false;
    if (FAILED(d2dDevice_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc_))) return false;
    dc_.As(&dc3_);
    if (dc3_) {
        if (FAILED(dc3_->CreateSpriteBatch(&dotBatch_))) dotBatch_.Reset();
        for (int v = 0; v < kCrystalVariants; ++v)
            if (FAILED(dc3_->CreateSpriteBatch(&crystalBatch_[v]))) crystalBatch_[v].Reset();
    }

    ComPtr<IDXGISurface2> surface;
    if (FAILED(swap_->GetBuffer(0, IID_PPV_ARGS(&surface)))) return false;
    D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (FAILED(dc_->CreateBitmapFromDxgiSurface(surface.Get(), &bp, &target_))) return false;
    dc_->SetTarget(target_.Get());

    if (FAILED(DCompositionCreateDevice(dxgiDevice.Get(), IID_PPV_ARGS(&dcomp_)))) return false;
    if (FAILED(dcomp_->CreateTargetForHwnd(hwnd, TRUE, &dcompTarget_))) return false;
    if (FAILED(dcomp_->CreateVisual(&visual_))) return false;
    visual_->SetContent(swap_.Get());
    dcompTarget_->SetRoot(visual_.Get());
    dcomp_->Commit();

    if (!CreateSprites()) { Shutdown(); return false; }
    return true;
}

void Renderer::Shutdown() {
    if (clipRgn_) { DeleteObject(clipRgn_); clipRgn_ = nullptr; }
    clipEmpty_ = false;
    clipHasWindows_ = false;
    lastFrameCleared_ = false;
    cachedWinRects_.clear();
    pileCache_.clear();
    dotBatch_.Reset();
    for (auto& b : crystalBatch_) b.Reset();
    dot_.Reset(); outline_.Reset(); fill_.Reset(); roundStroke_.Reset();
    for (auto& c : crystals_) c.Reset();
    visual_.Reset(); dcompTarget_.Reset(); dcomp_.Reset();
    if (dc_) dc_->SetTarget(nullptr);
    target_.Reset(); dc3_.Reset(); dc_.Reset(); d2dDevice_.Reset(); factory_.Reset();
    swap_.Reset(); d3d_.Reset();
}

bool Renderer::CreateSprites() {
    // Soft dot: white core with a faint dark halo so snow stays visible on white backgrounds
    const int N = 32;
    std::vector<uint32_t> px(N * N);
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            float dx = (x + 0.5f) / N * 2 - 1, dy = (y + 0.5f) / N * 2 - 1;
            float r = std::sqrt(dx * dx + dy * dy);
            float aw = std::pow(Clampf(1.0f - r * 1.55f, 0, 1), 0.7f);
            aw = Clampf(aw * 1.6f, 0, 1);
            float ring = 0.42f * std::exp(-std::pow((r - 0.62f) / 0.2f, 2.0f));
            float ad = ring * (1 - aw);
            float a = aw + ad;
            float cr = aw * 1.0f + ad * 0.30f, cg = aw * 1.0f + ad * 0.38f, cb = aw * 1.0f + ad * 0.55f;
            auto b8 = [](float v) { return (uint32_t)(Clampf(v, 0, 1) * 255.0f + 0.5f); };
            px[y * N + x] = (b8(a) << 24) | (b8(cr) << 16) | (b8(cg) << 8) | b8(cb);
        }
    D2D1_BITMAP_PROPERTIES1 sp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (FAILED(dc_->CreateBitmap(D2D1::SizeU(N, N), px.data(), N * 4, &sp, &dot_))) return false;

    // Four kinds of crystal flakes, drawn once into 64x64 textures
    const float S = 64, kPi = 3.14159265f;
    struct Style {
        int branches;
        float pos[3], len[3];
        float angle;     // branch angle to the arm, radians
        bool tipHex;     // hexagonal plates at the arm tips
        bool centerHex;  // hexagon in the center
    };
    static const Style styles[kCrystalVariants] = {
        {2, {0.45f, 0.72f}, {0.30f, 0.20f}, 0.84f, false, false},               // dendrite
        {3, {0.30f, 0.52f, 0.74f}, {0.24f, 0.20f, 0.13f}, 1.0f, false, false},  // fern
        {1, {0.55f}, {0.20f}, 0.9f, true, true},                                // star with plates
        {1, {0.80f}, {0.22f}, 0.65f, false, true},                              // simple
    };
    D2D1_BITMAP_PROPERTIES1 tp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    factory_->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                                            D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND),
                                nullptr, 0, &roundStroke_);
    ComPtr<ID2D1StrokeStyle> round = roundStroke_;
    ComPtr<ID2D1SolidColorBrush> dark, white;
    dc_->CreateSolidColorBrush(D2D1::ColorF(0.22f, 0.30f, 0.48f, 0.45f), &dark);
    dc_->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &white);

    auto hexagon = [&](float cx, float cy, float r, float rot, ID2D1Brush* brush, float w) {
        D2D1_POINT_2F p[6];
        for (int i = 0; i < 6; ++i)
            p[i] = {cx + r * std::cos(rot + i * kPi / 3), cy - r * std::sin(rot + i * kPi / 3)};
        for (int i = 0; i < 6; ++i) dc_->DrawLine(p[i], p[(i + 1) % 6], brush, w, round.Get());
    };
    for (int v = 0; v < kCrystalVariants; ++v) {
        const Style& st = styles[v];
        if (FAILED(dc_->CreateBitmap(D2D1::SizeU((UINT)S, (UINT)S), nullptr, 0, &tp, &crystals_[v]))) return false;
        dc_->SetTarget(crystals_[v].Get());
        dc_->BeginDraw();
        dc_->Clear(D2D1::ColorF(0, 0, 0, 0));
        auto paint = [&](ID2D1Brush* brush, float wMain, float wBranch) {
            const float c = S / 2, R = S * (st.tipHex ? 0.40f : 0.44f);
            for (int k = 0; k < 6; ++k) {
                float a = kPi / 2 + k * kPi / 3;
                float dx = std::cos(a), dy = -std::sin(a);
                dc_->DrawLine({c, c}, {c + dx * R, c + dy * R}, brush, wMain, round.Get());
                for (int j = 0; j < st.branches; ++j) {
                    float bx = c + dx * R * st.pos[j], by = c + dy * R * st.pos[j];
                    for (int s = -1; s <= 1; s += 2) {
                        float b = a + s * st.angle;
                        dc_->DrawLine({bx, by}, {bx + std::cos(b) * R * st.len[j], by - std::sin(b) * R * st.len[j]},
                                      brush, wBranch, round.Get());
                    }
                }
                if (st.tipHex) hexagon(c + dx * R * 1.08f, c + dy * R * 1.08f, R * 0.13f, a, brush, wBranch);
            }
            if (st.centerHex) hexagon(c, c, R * 0.22f, kPi / 6, brush, wBranch);
        };
        paint(dark.Get(), 5.2f, 4.4f);
        paint(white.Get(), 2.8f, 2.2f);
        HRESULT hr = dc_->EndDraw();
        dc_->SetTarget(target_.Get());
        if (FAILED(hr)) return false;
    }

    dc_->CreateSolidColorBrush(D2D1::ColorF(0.30f, 0.40f, 0.58f, 0.70f), &outline_);
    D2D1_GRADIENT_STOP stops[2] = {{0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.98f)},
                                   {1.0f, D2D1::ColorF(0.84f, 0.89f, 0.97f, 0.98f)}};
    ComPtr<ID2D1GradientStopCollection> coll;
    dc_->CreateGradientStopCollection(stops, 2, &coll);
    dc_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, 0}, {0, 1}), coll.Get(), &fill_);
    return outline_ && fill_;
}

bool Renderer::HasVisiblePiles(const Snow& snow) const {
    for (const Surface& s : snow.surfaces) {
        if (s.cells <= 0 || s.left + s.width <= viewport_.l || s.left >= viewport_.r ||
            s.top < viewport_.t || s.top - s.maxH > viewport_.b) continue;
        for (int c = 0; c < s.cells; ++c) {
            if (s.h[c] - s.hideBelow[c] >= 0.3f && s.visCeil[c] - s.hideBelow[c] >= 0.3f) return true;
        }
    }
    return false;
}

void Renderer::DrawPiles(const Snow& snow) {
    // Back to front: snow on a nearer window covers snow on a farther one
    pileOrder_.clear();
    for (const Surface& s : snow.surfaces) {
        if (s.cells <= 0 || s.left + s.width <= viewport_.l || s.left >= viewport_.r ||
            s.top < viewport_.t || s.top - s.maxH > viewport_.b) continue;
        pileOrder_.push_back(&s);
    }
    std::stable_sort(pileOrder_.begin(), pileOrder_.end(), [](const Surface* a, const Surface* b) { return a->z > b->z; });

    for (auto& entry : pileCache_) entry.used = false;

    for (const Surface* sp : pileOrder_) {
        const Surface& s = *sp;
        const int n = s.cells;
        // Visible band: the top is the slightly blurred height, the bottom is the edge of a window in front
        pileTop_.resize(n);
        pileBot_.resize(n);
        bool anyVisible = false;
        uint64_t hash = 14695981039346656037ULL;
        auto mix = [&](uint64_t v) { hash ^= v; hash *= 1099511628211ULL; };
        mix((uint64_t)s.left);
        mix((uint64_t)s.top);
        mix((uint64_t)s.width);
        mix((uint64_t)n);
        for (int c = 0; c < n; ++c) {
            float l = c > 0 ? s.h[c - 1] : s.h[c];
            float r = c + 1 < n ? s.h[c + 1] : s.h[c];
            pileTop_[c] = std::min((l + 2 * s.h[c] + r) * 0.25f, s.visCeil[c]);
            pileBot_[c] = s.hideBelow[c];
            if (pileTop_[c] - pileBot_[c] >= 0.3f) anyVisible = true;
            mix((uint64_t)(uint32_t)(int)(pileTop_[c] * 4.0f));
            mix((uint64_t)(uint32_t)(int)(pileBot_[c] * 4.0f));
        }
        if (!anyVisible) continue;

        CachedPile* cached = nullptr;
        for (auto& entry : pileCache_) {
            if (entry.key == s.key) { cached = &entry; break; }
        }
        if (cached && cached->hash == hash && cached->fill && cached->edge) {
            cached->used = true;
            fill_->SetStartPoint({0, s.top - std::max(8.0f, s.maxH)});
            fill_->SetEndPoint({0, (float)s.top});
            dc_->DrawGeometry(cached->edge.Get(), outline_.Get(), 1.6f * scale_);
            dc_->FillGeometry(cached->fill.Get(), fill_.Get());
            continue;
        }

        auto visible = [&](int c) { return pileTop_[c] - pileBot_[c] >= 0.3f; };
        auto bottomY = [&](int c) { return pileBot_[c] > 0 ? s.top - pileBot_[c] : s.top + 1.0f; };

        ComPtr<ID2D1PathGeometry> fillGeom, edgeGeom;
        if (FAILED(factory_->CreatePathGeometry(&fillGeom)) || FAILED(factory_->CreatePathGeometry(&edgeGeom))) return;
        ComPtr<ID2D1GeometrySink> fs, es;
        fillGeom->Open(&fs);
        edgeGeom->Open(&es);
        for (int c = 0; c < n;) {
            if (!visible(c)) { ++c; continue; }
            int start = c;
            while (c < n && visible(c)) ++c;
            int end = c;
            // Control points every other cell, quadratic curves through the midpoints
            pilePts_.clear();
            for (int i = start; i < end; i += 2) pilePts_.push_back({s.left + (i + 0.5f) * kCell, s.top - pileTop_[i]});
            if ((end - 1 - start) % 2) pilePts_.push_back({s.left + (end - 0.5f) * kCell, s.top - pileTop_[end - 1]});
            pileSegs_.clear();
            for (size_t i = 1; i + 1 < pilePts_.size(); ++i)
                pileSegs_.push_back({pilePts_[i], {(pilePts_[i].x + pilePts_[i + 1].x) * 0.5f, (pilePts_[i].y + pilePts_[i + 1].y) * 0.5f}});
            const float x0 = (float)(s.left + start * kCell), x1 = (float)(s.left + end * kCell);
            auto outline = [&](ID2D1GeometrySink* k) {  // left side, top of the drift, right side
                k->AddLine({x0, pilePts_.front().y});
                k->AddLine(pilePts_.front());
                if (!pileSegs_.empty()) k->AddQuadraticBeziers(pileSegs_.data(), (UINT32)pileSegs_.size());
                k->AddLine(pilePts_.back());
                k->AddLine({x1, pilePts_.back().y});
                k->AddLine({x1, bottomY(end - 1)});
            };
            fs->BeginFigure({x0, bottomY(start)}, D2D1_FIGURE_BEGIN_FILLED);
            outline(fs.Get());
            for (int i = end - 2; i >= start; --i)  // back along the bottom edge, with steps
                if (pileBot_[i] != pileBot_[i + 1]) {
                    float xb = (float)(s.left + (i + 1) * kCell);
                    fs->AddLine({xb, bottomY(i + 1)});
                    fs->AddLine({xb, bottomY(i)});
                }
            fs->EndFigure(D2D1_FIGURE_END_CLOSED);
            es->BeginFigure({x0, bottomY(start)}, D2D1_FIGURE_BEGIN_HOLLOW);
            outline(es.Get());
            es->EndFigure(D2D1_FIGURE_END_OPEN);
        }
        fs->Close();
        es->Close();
        if (cached) {
            cached->hash = hash;
            cached->fill = fillGeom;
            cached->edge = edgeGeom;
            cached->used = true;
        } else {
            pileCache_.push_back({s.key, hash, fillGeom, edgeGeom, true});
        }
        fill_->SetStartPoint({0, s.top - std::max(8.0f, s.maxH)});
        fill_->SetEndPoint({0, (float)s.top});
        dc_->DrawGeometry(edgeGeom.Get(), outline_.Get(), 1.6f * scale_);  // outline only on top and the sides
        dc_->FillGeometry(fillGeom.Get(), fill_.Get());
    }
    pileCache_.erase(std::remove_if(pileCache_.begin(), pileCache_.end(), [](const CachedPile& p) { return !p.used; }),
                     pileCache_.end());
}

void Renderer::UpdateClip(const World& world) {
    scratchWinRects_.clear();
    for (const auto& wi : world.wins) {
        if (wi.rc.r <= viewport_.l || wi.rc.l >= viewport_.r ||
            wi.rc.b <= viewport_.t || wi.rc.t >= viewport_.b) continue;
        scratchWinRects_.push_back(wi.rc);
    }
    if (clipRgn_ && scratchWinRects_ == cachedWinRects_) return;
    cachedWinRects_ = scratchWinRects_;
    if (clipRgn_) { DeleteObject(clipRgn_); clipRgn_ = nullptr; }
    clipEmpty_ = false;
    clipHasWindows_ = !cachedWinRects_.empty();
    if (!clipHasWindows_) return;

    clipRgn_ = CreateRectRgn(viewport_.l, viewport_.t, viewport_.r, viewport_.b);
    if (!clipRgn_) return;
    for (const RectI& rc : cachedWinRects_) {
        HRGN wr = CreateRectRgn(rc.l, rc.t, rc.r, rc.b);
        if (wr) {
            CombineRgn(clipRgn_, clipRgn_, wr, RGN_DIFF);
            DeleteObject(wr);
        }
    }
    const DWORD bytes = GetRegionData(clipRgn_, 0, nullptr);
    if (bytes < sizeof(RGNDATAHEADER)) return;
    std::vector<uint8_t> buf(bytes);
    auto* rd = reinterpret_cast<RGNDATA*>(buf.data());
    if (GetRegionData(clipRgn_, bytes, rd) && rd->rdh.nCount == 0)
        clipEmpty_ = true;
}

void Renderer::DrawFlakes(const Snow& snow, bool behind) {
    const bool falling = Cfg().showFalling;
    const bool checkRgn = behind && clipHasWindows_ && clipRgn_;
    const bool useBatch = dc3_ && dotBatch_;
    if (useBatch) {
        dotRects_.clear();
        dotColors_.clear();
        for (int v = 0; v < kCrystalVariants; ++v) {
            crystRects_[v].clear();
            crystColors_[v].clear();
            crystXforms_[v].clear();
        }
    }
    for (const Flake& f : snow.flakes) {
        if (f.x + f.size < viewport_.l || f.x - f.size > viewport_.r ||
            f.y + f.size < viewport_.t || f.y - f.size > viewport_.b) continue;
        if (!falling && (f.kind == FLAKE_DOT || f.kind == FLAKE_CRYSTAL)) continue;  // only drifts are shown
        const float r = f.kind == FLAKE_CRYSTAL ? f.size * 0.5f : f.size * 0.8f;
        if (checkRgn) {
            RECT fr = {(LONG)std::floor(f.x - r), (LONG)std::floor(f.y - r),
                       (LONG)std::ceil(f.x + r), (LONG)std::ceil(f.y + r)};
            if (!RectInRegion(clipRgn_, &fr)) continue;
        }
        if (useBatch) {
            const D2D1_RECT_F dst = D2D1::RectF(f.x - r, f.y - r, f.x + r, f.y + r);
            const D2D1_COLOR_F col = {f.alpha, f.alpha, f.alpha, f.alpha};
            if (f.kind == FLAKE_CRYSTAL) {
                const int v = f.variant % kCrystalVariants;
                const float tumble = 0.55f + 0.45f * std::fabs(std::cos(f.rot * 0.7f + f.phase));
                crystRects_[v].push_back(dst);
                crystColors_[v].push_back(col);
                crystXforms_[v].push_back(D2D1::Matrix3x2F::Scale(tumble, 1, {f.x, f.y}) *
                                          D2D1::Matrix3x2F::Rotation(f.rot * 57.29578f, {f.x, f.y}));
            } else {
                dotRects_.push_back(dst);
                dotColors_.push_back(col);
            }
        } else if (f.kind == FLAKE_CRYSTAL) {
            // Spin plus a squeeze along one axis, as if the flake turns in 3D
            float tumble = 0.55f + 0.45f * std::fabs(std::cos(f.rot * 0.7f + f.phase));
            dc_->SetTransform(D2D1::Matrix3x2F::Scale(tumble, 1, {f.x, f.y}) *
                              D2D1::Matrix3x2F::Rotation(f.rot * 57.29578f, {f.x, f.y}) * transform_);
            dc_->DrawBitmap(crystals_[f.variant % kCrystalVariants].Get(),
                            D2D1::RectF(f.x - r, f.y - r, f.x + r, f.y + r), f.alpha, D2D1_INTERPOLATION_MODE_LINEAR);
            dc_->SetTransform(transform_);
        } else {
            dc_->DrawBitmap(dot_.Get(), D2D1::RectF(f.x - r, f.y - r, f.x + r, f.y + r), f.alpha,
                            D2D1_INTERPOLATION_MODE_LINEAR);
        }
    }
    if (useBatch) {
        dc_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
        if (!dotRects_.empty()) {
            dotBatch_->Clear();
            dotBatch_->AddSprites((UINT32)dotRects_.size(), dotRects_.data(), nullptr, dotColors_.data());
            dc3_->DrawSpriteBatch(dotBatch_.Get(), dot_.Get(), D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,
                                  D2D1_SPRITE_OPTIONS_NONE);
        }
        for (int v = 0; v < kCrystalVariants; ++v) {
            if (crystRects_[v].empty() || !crystalBatch_[v]) continue;
            crystalBatch_[v]->Clear();
            crystalBatch_[v]->AddSprites((UINT32)crystRects_[v].size(), crystRects_[v].data(), nullptr,
                                         crystColors_[v].data(), crystXforms_[v].data());
            dc3_->DrawSpriteBatch(crystalBatch_[v].Get(), crystals_[v].Get(), D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,
                                  D2D1_SPRITE_OPTIONS_NONE);
        }
        dc_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    }
}

void Renderer::DrawSanta(const Snow& snow) {
    const SantaSleigh& santa = snow.Santa();
    // Draw sparkle trail first
    static constexpr uint32_t sparkleColors[] = {0xFFE07D, 0xFFFFFF, 0xFF6B6B};
    for (int i = 0; i < santa.sparkleCount; ++i) {
        const Sparkle& sp = santa.sparkles[i];
        if (sp.x + sp.size < viewport_.l || sp.x - sp.size > viewport_.r ||
            sp.y + sp.size < viewport_.t || sp.y - sp.size > viewport_.b) continue;
        const float a = Clampf(sp.life / sp.maxLife, 0.0f, 1.0f);
        outline_->SetColor(D2D1::ColorF(sparkleColors[sp.color % 3], a));
        dc_->FillEllipse(D2D1::Ellipse({sp.x, sp.y}, sp.size, sp.size), outline_.Get());
    }
    if (!santa.active) {
        outline_->SetColor(D2D1::ColorF(0.30f, 0.40f, 0.58f, 0.70f));
        return;
    }

    const float x = santa.x, y = santa.y, s = santa.scale;
    if (x + 220 * s < viewport_.l || x - 220 * s > viewport_.r ||
        y + 50 * s < viewport_.t || y - 50 * s > viewport_.b) {
        outline_->SetColor(D2D1::ColorF(0.30f, 0.40f, 0.58f, 0.70f));
        return;
    }

    if (santa.dir < 0)
        dc_->SetTransform(D2D1::Matrix3x2F::Scale(-1.0f, 1.0f, {x, y}) * transform_);

    // Golden runners
    outline_->SetColor(D2D1::ColorF(0xF5C249));
    dc_->DrawLine({x - 36 * s, y + 14 * s}, {x + 26 * s, y + 14 * s}, outline_.Get(), 2.4f * s, roundStroke_.Get());
    dc_->DrawLine({x + 26 * s, y + 14 * s}, {x + 33 * s, y + 7 * s}, outline_.Get(), 2.2f * s, roundStroke_.Get());
    dc_->DrawLine({x - 24 * s, y + 14 * s}, {x - 21 * s, y + 7 * s}, outline_.Get(), 2.0f * s, roundStroke_.Get());
    dc_->DrawLine({x + 12 * s, y + 14 * s}, {x + 14 * s, y + 7 * s}, outline_.Get(), 2.0f * s, roundStroke_.Get());

    // Brown gift sack & colorful gift peeks
    outline_->SetColor(D2D1::ColorF(0x7C4A2D));
    dc_->FillEllipse(D2D1::Ellipse({x - 16 * s, y - 4 * s}, 11 * s, 9 * s), outline_.Get());
    outline_->SetColor(D2D1::ColorF(0x47B881));
    dc_->FillRectangle(D2D1::RectF(x - 22 * s, y - 15 * s, x - 14 * s, y - 8 * s), outline_.Get());
    outline_->SetColor(D2D1::ColorF(0x5CA8FF));
    dc_->FillRectangle(D2D1::RectF(x - 13 * s, y - 16 * s, x - 6 * s, y - 9 * s), outline_.Get());

    // Crimson sleigh body
    outline_->SetColor(D2D1::ColorF(0xC92A2A));
    dc_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x - 28 * s, y - 4 * s, x + 22 * s, y + 9 * s), 5 * s, 5 * s),
                              outline_.Get());
    outline_->SetColor(D2D1::ColorF(0xF5C249));
    dc_->DrawLine({x - 26 * s, y - 3 * s}, {x + 21 * s, y - 3 * s}, outline_.Get(), 1.6f * s, roundStroke_.Get());

    // Santa torso, beard, face, hat, waving arm
    outline_->SetColor(D2D1::ColorF(0xD93636));
    dc_->FillEllipse(D2D1::Ellipse({x + 4 * s, y - 8 * s}, 8 * s, 7 * s), outline_.Get());
    outline_->SetColor(D2D1::ColorF(0xFFD9C0));
    dc_->FillEllipse(D2D1::Ellipse({x + 6 * s, y - 17 * s}, 4.5f * s, 4.5f * s), outline_.Get());
    outline_->SetColor(D2D1::ColorF(0xFFFFFF));
    dc_->FillEllipse(D2D1::Ellipse({x + 7 * s, y - 13 * s}, 4.5f * s, 3.5f * s), outline_.Get());
    outline_->SetColor(D2D1::ColorF(0xD93636));
    dc_->FillEllipse(D2D1::Ellipse({x + 5 * s, y - 22 * s}, 4.5f * s, 3.0f * s), outline_.Get());
    dc_->DrawLine({x + 3 * s, y - 23 * s}, {x - 3 * s, y - 21 * s}, outline_.Get(), 2.8f * s, roundStroke_.Get());
    outline_->SetColor(D2D1::ColorF(0xFFFFFF));
    dc_->FillEllipse(D2D1::Ellipse({x - 4 * s, y - 21 * s}, 2.0f * s, 2.0f * s), outline_.Get());
    const float wave = santa.cheerTimer > 0 ? std::sin(santa.phase * 2.5f) * 6.0f * s : std::sin(santa.phase * 0.8f) * 2.0f * s;
    outline_->SetColor(D2D1::ColorF(0xD93636));
    dc_->DrawLine({x + 7 * s, y - 10 * s}, {x + 15 * s, y - 16 * s + wave}, outline_.Get(), 2.8f * s, roundStroke_.Get());

    // Golden reins to 3 galloping reindeer
    outline_->SetColor(D2D1::ColorF(0xF5C249, 0.85f));
    const float leadX = x + 150 * s, leadY = y - 2 * s + std::sin(santa.phase + 2.2f) * 4 * s;
    dc_->DrawLine({x + 14 * s, y - 5 * s}, {leadX, leadY}, outline_.Get(), 1.2f * s, roundStroke_.Get());

    for (int idx = 0; idx < 3; ++idx) {
        const float rx = x + (64 + idx * 42) * s;
        const float bob = std::sin(santa.phase + idx * 1.1f) * 4.0f * s;
        const float ry = y + bob;
        const float stride = std::sin(santa.phase * 1.4f + idx * 1.1f) * 5.0f * s;

        // Legs
        outline_->SetColor(D2D1::ColorF(0x7A4B2B));
        dc_->DrawLine({rx - 6 * s, ry + 3 * s}, {rx - 9 * s - stride, ry + 12 * s}, outline_.Get(), 2.0f * s, roundStroke_.Get());
        dc_->DrawLine({rx + 6 * s, ry + 3 * s}, {rx + 9 * s + stride, ry + 12 * s}, outline_.Get(), 2.0f * s, roundStroke_.Get());

        // Body, neck, head
        outline_->SetColor(D2D1::ColorF(0x9C633B));
        dc_->FillEllipse(D2D1::Ellipse({rx, ry}, 9.5f * s, 5.2f * s), outline_.Get());
        dc_->DrawLine({rx + 6 * s, ry - 2 * s}, {rx + 10 * s, ry - 9 * s}, outline_.Get(), 3.8f * s, roundStroke_.Get());
        dc_->FillEllipse(D2D1::Ellipse({rx + 12 * s, ry - 10 * s}, 4.5f * s, 3.2f * s), outline_.Get());

        // Antlers
        outline_->SetColor(D2D1::ColorF(0xD6B48C));
        dc_->DrawLine({rx + 10 * s, ry - 12 * s}, {rx + 7 * s, ry - 19 * s}, outline_.Get(), 1.4f * s, roundStroke_.Get());
        dc_->DrawLine({rx + 8 * s, ry - 16 * s}, {rx + 12 * s, ry - 18 * s}, outline_.Get(), 1.2f * s, roundStroke_.Get());

        // Lead reindeer (Rudolph) glowing red nose
        if (idx == 2) {
            const float glowA = santa.cheerTimer > 0 ? 0.45f : 0.25f;
            outline_->SetColor(D2D1::ColorF(0xFF3B3B, glowA));
            dc_->FillEllipse(D2D1::Ellipse({rx + 17 * s, ry - 10 * s}, 4.5f * s, 4.5f * s), outline_.Get());
            outline_->SetColor(D2D1::ColorF(0xFF4D4D));
            dc_->FillEllipse(D2D1::Ellipse({rx + 17 * s, ry - 10 * s}, 2.1f * s, 2.1f * s), outline_.Get());
        }
    }

    dc_->SetTransform(transform_);
    outline_->SetColor(D2D1::ColorF(0.30f, 0.40f, 0.58f, 0.70f));
}

void Renderer::DrawStickmen(const Snow& snow) {
    static constexpr uint32_t hatColors[] = {0xE85D5D, 0x5CA8FF, 0x5AD28B, 0xF4B942};
    for (const Stickman& st : snow.Stickmen()) {
        const float x = st.x, y = st.y, s = st.scale;
        if (x + 24 * s < viewport_.l || x - 24 * s > viewport_.r ||
            y + 10 * s < viewport_.t || y - 54 * s > viewport_.b) continue;

        const uint32_t col = hatColors[st.colorIdx % 4];
        const float lean = st.state == STICK_HIT ? -st.dir * 3.5f * s :
                           ((st.state == STICK_SCOOP || st.state == STICK_BUILD) ? st.dir * 3.0f * s : 0.0f);
        const float stride = (st.state == STICK_WALK || st.state == STICK_FETCH_GIFT ||
                              st.state == STICK_CARRY_OFF || st.state == STICK_HELD ||
                              (st.state == STICK_FALLING && !st.hasParachute))
                             ? std::sin(st.anim) * 4.5f * s : 2.5f * s;
        const float hipY = y - 8.5f * s;
        const float shoulderX = x + lean * 0.7f, shoulderY = y - 16.5f * s;
        const float headX = x + lean, headY = y - 21.5f * s;

        if (st.state == STICK_FALLING && st.hasParachute) {
            const float canopyY = headY - 21.0f * s;
            outline_->SetColor(D2D1::ColorF(0xDCE7F5, 0.90f));
            dc_->DrawLine({x - 10 * s, canopyY + 2 * s}, {shoulderX - 5.5f * s, shoulderY - 6.0f * s},
                          outline_.Get(), 1.0f * s);
            dc_->DrawLine({x + 10 * s, canopyY + 2 * s}, {shoulderX + 5.5f * s, shoulderY - 6.0f * s},
                          outline_.Get(), 1.0f * s);
            outline_->SetColor(D2D1::ColorF(col, 0.95f));
            dc_->FillEllipse(D2D1::Ellipse({x, canopyY}, 12 * s, 6.0f * s), outline_.Get());
            outline_->SetColor(D2D1::ColorF(0xFFFFFF, 0.95f));
            dc_->FillEllipse(D2D1::Ellipse({x, canopyY}, 4.8f * s, 6.0f * s), outline_.Get());
        }

        // Dark outer outline pass for visibility on bright backgrounds, then bright snowy stick pass
        auto drawBody = [&](uint32_t bodyCol, float w) {
            outline_->SetColor(D2D1::ColorF(bodyCol));
            dc_->DrawLine({x, hipY}, {x - stride, y}, outline_.Get(), w, roundStroke_.Get());
            dc_->DrawLine({x, hipY}, {x + stride, y}, outline_.Get(), w, roundStroke_.Get());
            dc_->DrawLine({x, hipY}, {shoulderX, shoulderY}, outline_.Get(), w, roundStroke_.Get());

            D2D1_POINT_2F lArm = {shoulderX - 5.5f * s, shoulderY + 5.0f * s};
            D2D1_POINT_2F rArm = {shoulderX + 5.5f * s, shoulderY + 5.0f * s};
            if (st.state == STICK_WALK || st.state == STICK_FETCH_GIFT) {
                const float swing = std::sin(st.anim) * 3.5f * s;
                lArm.y -= swing * 0.5f;
                rArm.y += swing * 0.5f;
            } else if (st.state == STICK_SCOOP) {
                lArm = {x + st.dir * 4.5f * s, y - 2.0f * s};
                rArm = {x + st.dir * 6.5f * s, y - 1.5f * s};
            } else if (st.state == STICK_BUILD) {
                const float pack = std::sin(st.anim) * 2.5f * s;
                lArm = {shoulderX + st.dir * (6.0f * s + pack), shoulderY - 1.0f * s};
                rArm = {shoulderX + st.dir * (7.5f * s - pack), shoulderY + 2.5f * s};
            } else if (st.state == STICK_CARRY_OFF) {
                lArm = {shoulderX + st.dir * 4.5f * s, shoulderY - 3.5f * s};
                rArm = {shoulderX + st.dir * 6.0f * s, shoulderY - 2.0f * s};
            } else if (st.state == STICK_THROW) {
                lArm = {shoulderX - st.dir * 5.0f * s, shoulderY + 3.0f * s};
                rArm = {shoulderX + st.dir * 8.0f * s, shoulderY - 4.5f * s};
            } else if (st.state == STICK_CHEER || st.state == STICK_HELD ||
                       (st.state == STICK_FALLING && st.hasParachute)) {
                lArm = {shoulderX - 5.5f * s, shoulderY - 6.5f * s};
                rArm = {shoulderX + 5.5f * s, shoulderY - 6.5f * s};
            } else if (st.state == STICK_ON_BALL) {
                const float bal = std::sin(st.anim) * 3.5f * s;
                lArm = {shoulderX - 6.5f * s, shoulderY - 1.5f * s - bal};
                rArm = {shoulderX + 6.5f * s, shoulderY - 1.5f * s + bal};
            } else if (st.state == STICK_HIT || st.state == STICK_FALLING) {
                lArm = {shoulderX - 6.0f * s, shoulderY - 2.0f * s};
                rArm = {shoulderX + 6.0f * s, shoulderY - 2.0f * s};
            }
            dc_->DrawLine({shoulderX, shoulderY}, lArm, outline_.Get(), w, roundStroke_.Get());
            dc_->DrawLine({shoulderX, shoulderY}, rArm, outline_.Get(), w, roundStroke_.Get());
            dc_->FillEllipse(D2D1::Ellipse({headX, headY}, 3.6f * s + (w - 1.8f * s) * 0.5f, 3.6f * s + (w - 1.8f * s) * 0.5f),
                             outline_.Get());
        };
        drawBody(0x22364A, 3.4f * s);
        drawBody(0xF5F8FD, 1.8f * s);

        // Festive beanie + pom-pom + scarf
        outline_->SetColor(D2D1::ColorF(col));
        dc_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(headX - 4.0f * s, headY - 6.0f * s, headX + 4.0f * s, headY - 1.8f * s),
                                                    2.0f * s, 2.0f * s),
                                  outline_.Get());
        dc_->DrawLine({shoulderX - 3.0f * s, shoulderY + 0.5f * s}, {shoulderX + 3.0f * s, shoulderY + 0.5f * s},
                      outline_.Get(), 2.2f * s, roundStroke_.Get());
        dc_->DrawLine({shoulderX - st.dir * 2.5f * s, shoulderY + 0.5f * s},
                      {shoulderX - st.dir * 5.5f * s, shoulderY + 4.5f * s}, outline_.Get(), 1.8f * s, roundStroke_.Get());
        outline_->SetColor(D2D1::ColorF(0xFFFFFF));
        dc_->FillEllipse(D2D1::Ellipse({headX, headY - 6.8f * s}, 1.5f * s, 1.5f * s), outline_.Get());
    }

    // Thrown stickman snowballs
    for (const StickBall& b : snow.StickBalls()) {
        const float r = 3.2f * b.scale;
        if (b.x + r < viewport_.l || b.x - r > viewport_.r ||
            b.y + r < viewport_.t || b.y - r > viewport_.b) continue;
        const auto body = D2D1::Ellipse({b.x, b.y}, r, r);
        fill_->SetStartPoint({b.x, b.y - r});
        fill_->SetEndPoint({b.x, b.y + r});
        dc_->FillEllipse(body, fill_.Get());
        outline_->SetColor(D2D1::ColorF(0.30f, 0.40f, 0.58f, 0.70f));
        dc_->DrawEllipse(body, outline_.Get(), 1.0f);
    }
    outline_->SetColor(D2D1::ColorF(0.30f, 0.40f, 0.58f, 0.70f));
}

void Renderer::DrawGifts(const Snow& snow) {
    static constexpr uint32_t wrapColors[] = {0xE04F5F, 0x4A90E2, 0x45B87B, 0x9B6BFF};
    for (const GiftBox& g : snow.Gifts()) {
        const float x = g.x, y = g.y, s = g.scale;
        if (x + 20 * s < viewport_.l || x - 20 * s > viewport_.r ||
            y + 8 * s < viewport_.t || y - 34 * s > viewport_.b) continue;

        if (!g.landed && !g.carried) {
            // Parachute canopy + strings
            outline_->SetColor(D2D1::ColorF(0xDCE7F5, 0.90f));
            dc_->DrawLine({x - 9 * s, y - 20 * s}, {x - 4 * s, y - 10 * s}, outline_.Get(), 1.0f * s);
            dc_->DrawLine({x + 9 * s, y - 20 * s}, {x + 4 * s, y - 10 * s}, outline_.Get(), 1.0f * s);
            outline_->SetColor(D2D1::ColorF(0xFFFFFF, 0.95f));
            dc_->FillEllipse(D2D1::Ellipse({x, y - 22 * s}, 11 * s, 5.5f * s), outline_.Get());
            outline_->SetColor(D2D1::ColorF(0xE04F5F, 0.90f));
            dc_->FillEllipse(D2D1::Ellipse({x, y - 22 * s}, 4.5f * s, 5.5f * s), outline_.Get());
        }

        const D2D1_RECT_F box = D2D1::RectF(x - 5.5f * s, y - 10 * s, x + 5.5f * s, y);
        outline_->SetColor(D2D1::ColorF(wrapColors[g.colorIdx % 4]));
        dc_->FillRoundedRectangle(D2D1::RoundedRect(box, 1.5f * s, 1.5f * s), outline_.Get());
        outline_->SetColor(D2D1::ColorF(0xFFD55A));
        dc_->FillRectangle(D2D1::RectF(x - 1.1f * s, y - 10 * s, x + 1.1f * s, y), outline_.Get());
        dc_->FillRectangle(D2D1::RectF(x - 5.5f * s, y - 6.0f * s, x + 5.5f * s, y - 4.0f * s), outline_.Get());
        dc_->FillEllipse(D2D1::Ellipse({x - 2.0f * s, y - 11.0f * s}, 2.0f * s, 1.3f * s), outline_.Get());
        dc_->FillEllipse(D2D1::Ellipse({x + 2.0f * s, y - 11.0f * s}, 2.0f * s, 1.3f * s), outline_.Get());
    }
    outline_->SetColor(D2D1::ColorF(0.30f, 0.40f, 0.58f, 0.70f));
}

void Renderer::DrawMiniSnowmen(const Snow& snow) {
    for (const MiniSnowman& m : snow.MiniSnowmen()) {
        const float x = m.x, y = m.y, s = m.scale, p = m.progress;
        if (p <= 0.05f || x + 16 * s < viewport_.l || x - 16 * s > viewport_.r ||
            y + 8 * s < viewport_.t || y - 42 * s > viewport_.b) continue;

        const float r1 = 7.5f * s * std::min(1.0f, p);
        const float y1 = y - r1;
        auto drawSnowSphere = [&](float cx, float cy, float r) {
            const auto e = D2D1::Ellipse({cx, cy}, r, r);
            fill_->SetStartPoint({cx, cy - r});
            fill_->SetEndPoint({cx, cy + r});
            dc_->FillEllipse(e, fill_.Get());
        };
        drawSnowSphere(x, y1, r1);

        if (p > 1.0f) {
            const float t2 = std::min(1.0f, p - 1.0f);
            const float r2 = 5.5f * s * t2;
            const float y2 = y1 - r1 - r2 + 1.5f * s;
            drawSnowSphere(x, y2, r2);
            if (t2 > 0.6f) {
                outline_->SetColor(D2D1::ColorF(0x22364A));
                dc_->FillEllipse(D2D1::Ellipse({x, y2 - 1.5f * s}, 1.0f * s, 1.0f * s), outline_.Get());
                dc_->FillEllipse(D2D1::Ellipse({x, y2 + 1.5f * s}, 1.0f * s, 1.0f * s), outline_.Get());
            }

            if (p > 2.0f) {
                const float t3 = std::min(1.0f, p - 2.0f);
                const float r3 = 4.0f * s * t3;
                const float y3 = y2 - r2 - r3 + 1.2f * s;
                drawSnowSphere(x, y3, r3);
                if (t3 > 0.7f) {
                    outline_->SetColor(D2D1::ColorF(0x22364A));
                    dc_->FillEllipse(D2D1::Ellipse({x - 1.4f * s, y3 - 0.8f * s}, 0.75f * s, 0.75f * s), outline_.Get());
                    dc_->FillEllipse(D2D1::Ellipse({x + 1.4f * s, y3 - 0.8f * s}, 0.75f * s, 0.75f * s), outline_.Get());
                    // Little dark top hat
                    dc_->FillRectangle(D2D1::RectF(x - 4.2f * s, y3 - r3 - 0.8f * s, x + 4.2f * s, y3 - r3 + 0.7f * s),
                                       outline_.Get());
                    dc_->FillRectangle(D2D1::RectF(x - 2.8f * s, y3 - r3 - 4.2f * s, x + 2.8f * s, y3 - r3 - 0.4f * s),
                                       outline_.Get());
                    // Carrot nose
                    outline_->SetColor(D2D1::ColorF(0xF08335));
                    dc_->DrawLine({x, y3 + 0.4f * s}, {x + 3.0f * s, y3 + 1.0f * s}, outline_.Get(), 1.3f * s,
                                  roundStroke_.Get());
                }
            }
        }
    }
    outline_->SetColor(D2D1::ColorF(0.30f, 0.40f, 0.58f, 0.70f));
}

void Renderer::DrawWindowLights(const World& world) {
    static constexpr uint32_t colors[] = {0xFF765F, 0xFFD579, 0x84E6B6, 0x79BAFF};
    const auto monitor = std::find_if(world.monitors.begin(), world.monitors.end(), [&](const MonitorInfo& m) {
        return m.rc == viewport_;
    });
    for (size_t z = 0; z < world.wins.size(); ++z) {
        const auto& window = world.wins[z];
        const auto& r = window.rc;
        if (window.taskbar || window.transient || r.r <= viewport_.l || r.l >= viewport_.r ||
            r.t < viewport_.t || r.t >= viewport_.b) continue;
        if (monitor != world.monitors.end() && r.t <= monitor->work.t + 2) continue;
        const float radius = 3.5f * scale_;
        const float glow = radius * 1.7f;
        const float y = r.t - radius - 3.0f * scale_;
        const float step = 20.0f * scale_;
        const float start = r.l + step * 0.5f;
        const int first = std::max(0, (int)std::ceil((viewport_.l - radius - start) / step));
        for (int i = first; ; ++i) {
            const float x = start + i * step;
            if (x >= r.r - step * 0.5f || x >= viewport_.r + radius) break;
            const auto front = world.wins.begin() + z;
            if (std::any_of(world.wins.begin(), front, [&](const WinInfo& other) {
                const auto& o = other.rc;
                return x + glow > o.l && x - glow < o.r && y + glow > o.t && y - glow < o.b;
            })) continue;
            outline_->SetColor(D2D1::ColorF(colors[i % 4], 0.25f));
            dc_->FillEllipse(D2D1::Ellipse({x, y}, glow, glow), outline_.Get());
            outline_->SetColor(D2D1::ColorF(colors[i % 4]));
            dc_->FillEllipse(D2D1::Ellipse({x, y}, radius * 0.8f, radius), outline_.Get());
        }
    }
    outline_->SetColor(D2D1::ColorF(0.30f, 0.40f, 0.58f, 0.70f));
}

void Renderer::DrawPlows(const Snow& snow) {
    for (const auto& plow : snow.Plows()) {
        const float x = plow.x, y = plow.y, s = plow.scale;
        if (x < viewport_.l || x - 34 * s > viewport_.r || y <= viewport_.t || y - 26 * s > viewport_.b) continue;
        auto body = D2D1::RectF(x - 33 * s, y - 17 * s, x - 6 * s, y - 5 * s);
        outline_->SetColor(D2D1::ColorF(0x21344A));
        dc_->FillEllipse(D2D1::Ellipse({x - 26 * s, y - 5 * s}, 5 * s, 5 * s), outline_.Get());
        dc_->FillEllipse(D2D1::Ellipse({x - 12 * s, y - 5 * s}, 5 * s, 5 * s), outline_.Get());
        outline_->SetColor(D2D1::ColorF(0xF4A621));
        dc_->FillRoundedRectangle(D2D1::RoundedRect(body, 3 * s, 3 * s), outline_.Get());
        dc_->FillRectangle(D2D1::RectF(x - 22 * s, y - 26 * s, x - 10 * s, y - 14 * s), outline_.Get());
        outline_->SetColor(D2D1::ColorF(0xB7D7EF));
        dc_->FillRectangle(D2D1::RectF(x - 19 * s, y - 24 * s, x - 12 * s, y - 18 * s), outline_.Get());
        dc_->DrawLine({x - 7 * s, y - 13 * s}, {x, y - 2 * s}, outline_.Get(), 4 * s);
    }
    outline_->SetColor(D2D1::ColorF(0.30f, 0.40f, 0.58f, 0.70f));
}

void Renderer::DrawBalls(const Snow& snow) {
    for (const auto& ball : snow.Balls()) {
        const float x = ball.x, y = ball.y, r = ball.radius;
        if (r <= 0 || x + r < viewport_.l || x - r > viewport_.r ||
            y + r < viewport_.t || y - 1.5f * r > viewport_.b) continue;
        const auto body = D2D1::Ellipse({x, y}, r, r);
        fill_->SetStartPoint({x, y - r});
        fill_->SetEndPoint({x, y + r});
        dc_->FillEllipse(body, fill_.Get());
        if (ball.level != 3) continue;

        outline_->SetColor(D2D1::ColorF(0x22364A));
        const float eye = std::max(1.0f, r * 0.10f);
        dc_->FillEllipse(D2D1::Ellipse({x - r * 0.28f, y - r * 0.18f}, eye, eye), outline_.Get());
        dc_->FillEllipse(D2D1::Ellipse({x + r * 0.28f, y - r * 0.18f}, eye, eye), outline_.Get());
        dc_->FillRectangle(D2D1::RectF(x - r * 0.60f, y - r * 1.42f, x + r * 0.60f, y - r * 0.77f), outline_.Get());
        dc_->FillRectangle(D2D1::RectF(x - r * 0.92f, y - r * 0.86f, x + r * 0.92f, y - r * 0.65f), outline_.Get());
        outline_->SetColor(D2D1::ColorF(0xF08335));
        dc_->DrawLine({x, y + r * 0.10f}, {x + r * 0.46f, y + r * 0.22f}, outline_.Get(), eye * 1.4f);
        outline_->SetColor(D2D1::ColorF(0.30f, 0.40f, 0.58f, 0.70f));
    }
}

void Renderer::DrawScene(const Snow& snow, const World& world) {
    const bool behind = Cfg().mode == MODE_BEHIND;
    dc_->BeginDraw();
    dc_->SetTransform(transform_);
    dc_->Clear(D2D1::ColorF(0, 0, 0, 0));
    if (behind) UpdateClip(world);
    DrawPiles(snow);
    if (Cfg().windowLights) DrawWindowLights(world);
    if (!behind || !clipEmpty_) {
        DrawFlakes(snow, behind);
        DrawSanta(snow);
        DrawBalls(snow);
        DrawMiniSnowmen(snow);
        DrawStickmen(snow);
        DrawGifts(snow);
        DrawPlows(snow);
        if (behind && clipHasWindows_) {
            dc_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
            dc_->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
            outline_->SetColor(D2D1::ColorF(0, 0, 0, 0));
            for (const RectI& rc : cachedWinRects_)
                dc_->FillRectangle(D2D1::RectF((float)rc.l, (float)rc.t, (float)rc.r, (float)rc.b), outline_.Get());
            dc_->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
            dc_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            outline_->SetColor(D2D1::ColorF(0.30f, 0.40f, 0.58f, 0.70f));
        }
    }
}

bool Renderer::Draw(const Snow& snow, const World& world) {
    if (!dc_) return false;
    const bool behind = Cfg().mode == MODE_BEHIND;
    if (behind) {
        UpdateClip(world);
        if (clipEmpty_ && !HasVisiblePiles(snow) && !Cfg().windowLights) {
            if (lastFrameCleared_) return true;
            dc_->BeginDraw();
            dc_->Clear(D2D1::ColorF(0, 0, 0, 0));
            HRESULT hr = dc_->EndDraw();
            lastFrameCleared_ = SUCCEEDED(hr) && SUCCEEDED(swap_->Present(1, 0));
            return lastFrameCleared_;
        }
    }
    DrawScene(snow, world);
    HRESULT hr = dc_->EndDraw();
    lastFrameCleared_ = false;
    return SUCCEEDED(hr) && SUCCEEDED(swap_->Present(1, 0));
}
