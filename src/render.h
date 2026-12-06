#pragma once
#include "common.h"
#include "snow.h"
#include <d2d1_3.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_2.h>

// Draws snow into a transparent window with Direct2D + DirectComposition (on the GPU)
class Renderer {
public:
    bool Init(HWND hwnd, ID3D11Device* device, const RectI& viewport, float scale);
    void Shutdown();
    bool Ready() const { return dc_ != nullptr; }
    // false: device lost, call Init again
    bool Draw(const Snow& snow, const World& world);

private:
    friend struct RenderProbe;
    bool CreateSprites();
    void UpdateClip(const World& world);
    bool HasVisiblePiles(const Snow& snow) const;
    void DrawScene(const Snow& snow, const World& world);
    void DrawPiles(const Snow& snow);
    void DrawWindowLights(const World& world);
    void DrawPlows(const Snow& snow);
    void DrawBalls(const Snow& snow);
    void DrawFlakes(const Snow& snow, bool behind);
    void DrawSanta(const Snow& snow);
    void DrawGifts(const Snow& snow);
    void DrawMiniSnowmen(const Snow& snow);
    void DrawStickmen(const Snow& snow);

    struct CachedPile {
        uintptr_t key = 0;
        uint64_t hash = 0;
        ComPtr<ID2D1PathGeometry> fill, edge;
        bool used = false;
    };

    ComPtr<ID3D11Device> d3d_;
    ComPtr<IDXGISwapChain1> swap_;
    ComPtr<ID2D1Factory1> factory_;
    ComPtr<ID2D1Device> d2dDevice_;
    ComPtr<ID2D1DeviceContext> dc_;
    ComPtr<ID2D1DeviceContext3> dc3_;
    ComPtr<ID2D1Bitmap1> target_;
    ComPtr<IDCompositionDevice> dcomp_;
    ComPtr<IDCompositionTarget> dcompTarget_;
    ComPtr<IDCompositionVisual> visual_;

    ComPtr<ID2D1Bitmap1> dot_, crystals_[kCrystalVariants];
    ComPtr<ID2D1SpriteBatch> dotBatch_, crystalBatch_[kCrystalVariants];
    ComPtr<ID2D1SolidColorBrush> outline_;
    ComPtr<ID2D1LinearGradientBrush> fill_;
    ComPtr<ID2D1StrokeStyle> roundStroke_;
    float scale_ = 1.0f;
    RectI viewport_;
    D2D1_MATRIX_3X2_F transform_ = D2D1::Matrix3x2F::Identity();

    // Cached per-frame desktop clip & scratch buffers
    HRGN clipRgn_ = nullptr;
    bool clipEmpty_ = false;
    bool clipHasWindows_ = false;
    bool lastFrameCleared_ = false;
    std::vector<RectI> cachedWinRects_, scratchWinRects_;
    std::vector<float> pileTop_, pileBot_;
    std::vector<D2D1_POINT_2F> pilePts_;
    std::vector<D2D1_QUADRATIC_BEZIER_SEGMENT> pileSegs_;
    std::vector<const Surface*> pileOrder_;
    std::vector<CachedPile> pileCache_;
    std::vector<D2D1_RECT_F> dotRects_, crystRects_[kCrystalVariants];
    std::vector<D2D1_COLOR_F> dotColors_, crystColors_[kCrystalVariants];
    std::vector<D2D1_MATRIX_3X2_F> crystXforms_[kCrystalVariants];
};
