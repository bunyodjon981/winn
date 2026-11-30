#ifndef WALLPAPER_ENGINE_H
#define WALLPAPER_ENGINE_H

#include <windows.h>
#include <gdiplus.h>
#include <string>
#include <vector>

enum WallpaperCategory {
    CAT_LIVE = 0,
    CAT_STATIC = 1,
    CAT_ANIMATED = 2
};

enum ClickEffectType {
    EFF_RIPPLE = 0,
    EFF_STARBURST = 1,
    EFF_SNOW = 2,
    EFF_NEON_RING = 3,
    EFF_SAKURA = 4,
    EFF_FIREFLY = 5,
    EFF_CYBER = 6,
    EFF_CRYSTAL = 7
};

struct WallpaperEntry {
    int id;
    std::wstring title;
    std::wstring subtitle;
    WallpaperCategory category;
    int styleIndex;
    COLORREF primary;
    COLORREF secondary;
    COLORREF accent;
    bool isSnowy;
    float speed;
    unsigned int seed;
};

struct SnowFlake {
    float x;
    float y;
    float radius;
    float speedY;
    float phase;
    BYTE alpha;
};

struct BurstParticle {
    float x;
    float y;
    float vx;
    float vy;
    float size;
    float life;
    float maxLife;
    COLORREF color;
    int shapeType; // 0 circle, 1 diamond, 2 petal
    float angle;
};

struct RingWave {
    float x;
    float y;
    float radius;
    float maxRadius;
    float life;
    float maxLife;
    COLORREF color;
    bool doubleRing;
};

class WallpaperEngine {
public:
    WallpaperEngine();

    const std::vector<WallpaperEntry>& GetAll() const { return m_catalog; }
    const WallpaperEntry& FindById(int id) const;

    void SpawnClickBurst(float x, float y, ClickEffectType effect, COLORREF accent);
    void StepParticles(float dt, int width, int height, bool snowActive);

    void RenderScene(Gdiplus::Graphics& g, int width, int height, const WallpaperEntry& item,
                     float timeSec, float mouseXNorm, float mouseYNorm);
    void RenderClickBursts(Gdiplus::Graphics& g);
    void RenderSnowAndIconCaps(Gdiplus::Graphics& g, const std::vector<RECT>& iconRects);

    bool SaveStaticWallpaperBmp(const WallpaperEntry& item, int width, int height, const std::wstring& path);

private:
    std::vector<WallpaperEntry> m_catalog;
    std::vector<SnowFlake> m_flakes;
    std::vector<BurstParticle> m_particles;
    std::vector<RingWave> m_rings;
    unsigned int m_rngState;

    float NextRand01();
    static Gdiplus::Color ToGpColor(COLORREF c, BYTE alpha = 255);
};

#endif
