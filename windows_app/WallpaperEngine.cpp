#include "WallpaperEngine.h"
#include <cmath>
#include <cstdio>

using namespace Gdiplus;

static const wchar_t* kStyleNames[20] = {
    L"Qorli Shimoliy Yog'du", L"Qishki O'rmon Qori", L"Aero Kiber To'r", L"Tinch Okean To'lqini",
    L"Kosmik Tumanlik", L"Matrix Raqamli Oqim", L"Qishki Sakura", L"Yaltiroq Tungi O'rmon",
    L"Win7 Aero Shisha", L"Suyuq Neon Plazma", L"Yulduzli Parvoz", L"Tog'li Quyosh Botishi",
    L"Muz Kristallari", L"Yomg'irli Oyna", L"Quyosh Chaqnashi", L"Zumrad Vodiy",
    L"Qorli Tungi Shahar", L"Arktika Muzligi", L"Oltin Qum Barxanlari", L"Prizma Nurlari"
};

static const COLORREF kPrimary[20] = {
    RGB(6, 18, 36), RGB(10, 25, 47), RGB(9, 8, 28), RGB(4, 28, 50),
    RGB(11, 6, 31), RGB(2, 12, 6), RGB(31, 18, 43), RGB(5, 25, 20),
    RGB(7, 27, 52), RGB(23, 11, 43), RGB(3, 7, 18), RGB(31, 13, 30),
    RGB(8, 47, 73), RGB(11, 19, 32), RGB(28, 9, 5), RGB(4, 32, 23),
    RGB(9, 13, 22), RGB(7, 30, 46), RGB(30, 20, 10), RGB(15, 23, 42)
};

static const COLORREF kSecondary[20] = {
    RGB(14, 42, 71), RGB(30, 58, 95), RGB(30, 27, 75), RGB(6, 70, 99),
    RGB(59, 7, 100), RGB(5, 46, 22), RGB(76, 29, 149), RGB(6, 78, 59),
    RGB(2, 132, 199), RGB(112, 26, 117), RGB(17, 24, 39), RGB(124, 45, 18),
    RGB(3, 105, 161), RGB(30, 41, 59), RGB(127, 29, 29), RGB(6, 95, 70),
    RGB(30, 41, 59), RGB(14, 116, 144), RGB(120, 53, 15), RGB(49, 46, 129)
};

static const COLORREF kAccent[20] = {
    RGB(45, 212, 191), RGB(224, 242, 254), RGB(34, 211, 238), RGB(56, 189, 248),
    RGB(244, 114, 182), RGB(74, 222, 128), RGB(249, 168, 212), RGB(253, 224, 71),
    RGB(186, 230, 253), RGB(56, 189, 248), RGB(147, 197, 253), RGB(251, 191, 36),
    RGB(224, 242, 254), RGB(96, 165, 250), RGB(245, 158, 11), RGB(52, 211, 153),
    RGB(56, 189, 248), RGB(240, 249, 255), RGB(252, 211, 77), RGB(251, 113, 133)
};

static const bool kSnowy[20] = {
    true, true, false, false, false, false, true, false, false, false,
    false, true, true, false, false, false, true, true, false, false
};

static const wchar_t* kPrefixes[5] = {
    L"Klassik", L"Ultra", L"Muzli", L"Yorqin", L"Sokin"
};

static int ClampInt(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static COLORREF ShiftBase(COLORREF c, int offset) {
    int r = ClampInt((int)GetRValue(c) + (offset % 24) - 8, 4, 140);
    int g = ClampInt((int)GetGValue(c) + ((offset * 3) % 28) - 10, 6, 150);
    int b = ClampInt((int)GetBValue(c) + ((offset * 5) % 34) - 12, 12, 185);
    return RGB(r, g, b);
}

static COLORREF ShiftAccent(COLORREF c, int offset) {
    int r = ClampInt((int)GetRValue(c) + ((offset * 7) % 40) - 20, 60, 255);
    int g = ClampInt((int)GetGValue(c) + ((offset * 5) % 40) - 20, 80, 255);
    int b = ClampInt((int)GetBValue(c) + ((offset * 3) % 40) - 20, 90, 255);
    return RGB(r, g, b);
}

static float QuickRand(unsigned int& state) {
    state = state * 1664525u + 1013904223u;
    return (float)((state >> 8) & 0xFFFF) / 65535.0f;
}

WallpaperEngine::WallpaperEngine() : m_rngState(20261130u) {
    m_catalog.reserve(300);

    // 1..100: Jonli Fon
    for (int i = 0; i < 100; ++i) {
        int s = i % 20;
        int w = i / 20;
        wchar_t buf[160];
        swprintf(buf, 160, L"%ls %ls #%d", kPrefixes[w], kStyleNames[s], i + 1);
        WallpaperEntry e;
        e.id = i + 1;
        e.title = buf;
        e.subtitle = L"Jonli Fon (Sichqoncha bilan interaktiv)";
        e.category = CAT_LIVE;
        e.styleIndex = s;
        e.primary = ShiftBase(kPrimary[s], w * 11 + i);
        e.secondary = ShiftBase(kSecondary[s], w * 19 + i * 3);
        e.accent = ShiftAccent(kAccent[s], w * 17 + i * 5);
        e.isSnowy = kSnowy[s] || (i % 4 == 0);
        e.speed = 0.85f + (i % 5) * 0.15f;
        e.seed = (unsigned int)(1000 + i * 37);
        m_catalog.push_back(e);
    }

    // 101..200: Statik Fon Rasm
    for (int i = 0; i < 100; ++i) {
        int s = (i + 7) % 20;
        int w = i / 20;
        wchar_t buf[160];
        swprintf(buf, 160, L"%ls %ls HD #%d", kPrefixes[(w + 2) % 5], kStyleNames[s], i + 1);
        WallpaperEntry e;
        e.id = 101 + i;
        e.title = buf;
        e.subtitle = L"Statik Fon Rasm (Windows 7 HD)";
        e.category = CAT_STATIC;
        e.styleIndex = s;
        e.primary = ShiftBase(kPrimary[s], w * 13 + i * 2);
        e.secondary = ShiftBase(kSecondary[s], w * 23 + i * 4);
        e.accent = ShiftAccent(kAccent[s], w * 29 + i * 7);
        e.isSnowy = kSnowy[s] || (i % 4 == 1);
        e.speed = 0.0f;
        e.seed = (unsigned int)(5000 + i * 53);
        m_catalog.push_back(e);
    }

    // 201..300: Animatsiyali Fon
    for (int i = 0; i < 100; ++i) {
        int s = (i + 13) % 20;
        int w = i / 20;
        wchar_t buf[160];
        swprintf(buf, 160, L"%ls %ls Motion #%d", kPrefixes[(w + 4) % 5], kStyleNames[s], i + 1);
        WallpaperEntry e;
        e.id = 201 + i;
        e.title = buf;
        e.subtitle = L"Animatsiyali Fon (Uzluksiz harakat)";
        e.category = CAT_ANIMATED;
        e.styleIndex = s;
        e.primary = ShiftBase(kPrimary[s], w * 17 + i * 3);
        e.secondary = ShiftBase(kSecondary[s], w * 31 + i * 5);
        e.accent = ShiftAccent(kAccent[s], w * 13 + i * 9);
        e.isSnowy = kSnowy[s] || (i % 4 == 2);
        e.speed = 1.0f + (i % 6) * 0.14f;
        e.seed = (unsigned int)(9000 + i * 71);
        m_catalog.push_back(e);
    }

    m_flakes.resize(110);
    int scrW = GetSystemMetrics(SM_CXSCREEN);
    int scrH = GetSystemMetrics(SM_CYSCREEN);
    if (scrW < 640) scrW = 1024;
    if (scrH < 480) scrH = 768;
    for (size_t i = 0; i < m_flakes.size(); ++i) {
        m_flakes[i].x = NextRand01() * scrW;
        m_flakes[i].y = NextRand01() * scrH;
        m_flakes[i].radius = 1.8f + NextRand01() * 3.6f;
        m_flakes[i].speedY = 40.0f + NextRand01() * 78.0f;
        m_flakes[i].phase = NextRand01() * 6.28318f;
        m_flakes[i].alpha = (BYTE)(145 + (int)(NextRand01() * 105.0f));
    }
}

float WallpaperEngine::NextRand01() {
    return QuickRand(m_rngState);
}

Color WallpaperEngine::ToGpColor(COLORREF c, BYTE alpha) {
    return Color(alpha, GetRValue(c), GetGValue(c), GetBValue(c));
}

const WallpaperEntry& WallpaperEngine::FindById(int id) const {
    for (size_t i = 0; i < m_catalog.size(); ++i) {
        if (m_catalog[i].id == id) return m_catalog[i];
    }
    return m_catalog[0];
}

void WallpaperEngine::SpawnClickBurst(float x, float y, ClickEffectType effect, COLORREF accent) {
    RingWave rw;
    rw.x = x;
    rw.y = y;
    rw.radius = 6.0f;
    rw.maxRadius = (effect == EFF_NEON_RING || effect == EFF_CYBER) ? 140.0f : 105.0f;
    rw.life = 0.0f;
    rw.maxLife = 0.72f;
    rw.color = accent;
    rw.doubleRing = (effect == EFF_NEON_RING || effect == EFF_CYBER);
    if (effect == EFF_SNOW) rw.color = RGB(224, 242, 254);
    m_rings.push_back(rw);

    int count = 20;
    COLORREF baseCol = accent;
    int shape = 0;
    if (effect == EFF_RIPPLE) count = 6;
    else if (effect == EFF_SNOW) { baseCol = RGB(255, 255, 255); count = 24; }
    else if (effect == EFF_SAKURA) { baseCol = RGB(249, 168, 212); shape = 2; count = 18; }
    else if (effect == EFF_FIREFLY) { baseCol = RGB(253, 224, 71); count = 16; }
    else if (effect == EFF_CYBER || effect == EFF_CRYSTAL) { shape = 1; count = 20; }

    for (int i = 0; i < count; ++i) {
        float ang = (6.28318f * i / count) + (NextRand01() - 0.5f) * 0.45f;
        float spd = 85.0f + NextRand01() * 190.0f;
        BurstParticle bp;
        bp.x = x;
        bp.y = y;
        bp.vx = cosf(ang) * spd;
        bp.vy = sinf(ang) * spd;
        bp.size = 3.5f + NextRand01() * 4.5f;
        bp.life = 0.0f;
        bp.maxLife = 0.55f + NextRand01() * 0.45f;
        bp.color = (i % 3 == 0) ? RGB(255, 255, 255) : baseCol;
        bp.shapeType = shape;
        bp.angle = NextRand01() * 360.0f;
        m_particles.push_back(bp);
    }

    if (m_particles.size() > 240) {
        m_particles.erase(m_particles.begin(), m_particles.begin() + (m_particles.size() - 240));
    }
    if (m_rings.size() > 24) {
        m_rings.erase(m_rings.begin(), m_rings.begin() + (m_rings.size() - 24));
    }
}

void WallpaperEngine::StepParticles(float dt, int width, int height, bool snowActive) {
    if (dt < 0.001f) dt = 0.001f;
    if (dt > 0.05f) dt = 0.05f;

    if (snowActive && width > 0 && height > 0) {
        for (size_t i = 0; i < m_flakes.size(); ++i) {
            SnowFlake& f = m_flakes[i];
            f.y += f.speedY * dt;
            f.phase += dt * 1.8f;
            f.x += sinf(f.phase) * 20.0f * dt;
            if (f.y > height + 8.0f) {
                f.y = -8.0f;
                f.x = NextRand01() * width;
            }
            if (f.x < -8.0f) f.x = (float)width + 8.0f;
            if (f.x > width + 8.0f) f.x = -8.0f;
        }
    }

    for (size_t i = 0; i < m_rings.size(); ) {
        RingWave& r = m_rings[i];
        r.life += dt;
        if (r.life >= r.maxLife) {
            m_rings.erase(m_rings.begin() + i);
            continue;
        }
        float p = r.life / r.maxLife;
        r.radius = r.maxRadius * (1.0f - (1.0f - p) * (1.0f - p));
        ++i;
    }

    for (size_t i = 0; i < m_particles.size(); ) {
        BurstParticle& p = m_particles[i];
        p.life += dt;
        if (p.life >= p.maxLife) {
            m_particles.erase(m_particles.begin() + i);
            continue;
        }
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.vx *= 0.96f;
        p.vy *= 0.96f;
        p.angle += 120.0f * dt;
        ++i;
    }
}

void WallpaperEngine::RenderScene(Graphics& g, int width, int height, const WallpaperEntry& item,
                                  float timeSec, float mouseXNorm, float mouseYNorm) {
    if (width <= 1 || height <= 1) return;
    g.SetSmoothingMode(SmoothingModeAntiAlias);

    LinearGradientBrush bg(
        PointF(0.0f, 0.0f),
        PointF(width * 0.4f, (REAL)height),
        ToGpColor(item.primary),
        ToGpColor(item.secondary)
    );
    g.FillRectangle(&bg, 0, 0, width, height);

    float t = timeSec * item.speed;
    if (item.category == CAT_LIVE) {
        float gx = mouseXNorm * width;
        float gy = mouseYNorm * height;
        float gr = (float)(width < height ? width : height) * 0.42f;
        GraphicsPath gp;
        gp.AddEllipse(gx - gr, gy - gr, gr * 2.0f, gr * 2.0f);
        PathGradientBrush pgb(&gp);
        pgb.SetCenterColor(ToGpColor(item.accent, 85));
        Color surround[1] = { Color(0, 0, 0, 0) };
        INT cnt = 1;
        pgb.SetSurroundColors(surround, &cnt);
        g.FillEllipse(&pgb, gx - gr, gy - gr, gr * 2.0f, gr * 2.0f);
    }

    unsigned int rng = item.seed;
    for (int i = 0; i < 45; ++i) {
        float sx = QuickRand(rng) * width;
        float sy = QuickRand(rng) * height * 0.7f;
        float r = 1.0f + QuickRand(rng) * 2.0f;
        int alpha = ClampInt((int)(110.0f + 110.0f * sinf(t * 2.0f + i)), 30, 230);
        SolidBrush sb(Color((BYTE)alpha, 240, 248, 255));
        g.FillEllipse(&sb, sx, sy, r * 2.0f, r * 2.0f);
    }

    int mode = item.styleIndex % 5;
    if (mode == 0 || mode == 1) {
        for (int band = 0; band < 3; ++band) {
            PointF pts[22];
            float yBase = height * (0.24f + band * 0.11f);
            pts[0] = PointF(0.0f, (REAL)height);
            for (int s = 0; s <= 18; ++s) {
                float x = width * s / 18.0f;
                float y = yBase + sinf(s * 0.5f + t * (0.8f + band * 0.2f) + band) * height * 0.055f;
                pts[s + 1] = PointF(x, y);
            }
            pts[20] = PointF((REAL)width, (REAL)height);
            SolidBrush wb(ToGpColor(item.accent, (BYTE)(55 + band * 25)));
            g.FillPolygon(&wb, pts, 21);
        }
    } else if (mode == 2) {
        float horizon = height * 0.50f;
        Pen p(ToGpColor(item.accent, 145), 1.6f);
        float vpX = width * (0.35f + mouseXNorm * 0.3f);
        for (int i = -8; i <= 8; ++i) {
            g.DrawLine(&p, vpX, horizon, width * 0.5f + i * width * 0.15f, (REAL)height);
        }
        float scroll = fmodf(t * 0.6f, 1.0f);
        for (int j = 0; j <= 10; ++j) {
            float f = (j + scroll) / 11.0f;
            float y = horizon + (height - horizon) * (f * f);
            g.DrawLine(&p, 0.0f, y, (REAL)width, y);
        }
    } else if (mode == 3) {
        for (int i = 0; i < 8; ++i) {
            float cx = width * (0.15f + QuickRand(rng) * 0.7f) + sinf(t * 0.6f + i) * width * 0.04f;
            float cy = height * (0.15f + QuickRand(rng) * 0.7f) + cosf(t * 0.5f + i) * height * 0.04f;
            float rad = (float)(width < height ? width : height) * (0.07f + QuickRand(rng) * 0.09f);
            SolidBrush ob(ToGpColor(item.accent, 75));
            g.FillEllipse(&ob, cx - rad, cy - rad, rad * 2.0f, rad * 2.0f);
            Pen op(Color(120, 255, 255, 255), 1.3f);
            g.DrawEllipse(&op, cx - rad, cy - rad, rad * 2.0f, rad * 2.0f);
        }
    } else {
        PointF pts[10];
        pts[0] = PointF(0.0f, (REAL)height);
        pts[1] = PointF(0.0f, height * 0.68f);
        for (int p = 1; p <= 7; ++p) {
            float px = width * p / 7.0f;
            float py = height * (0.68f - ((p % 2 == 1) ? 0.14f : 0.05f) - QuickRand(rng) * 0.06f);
            pts[p + 1] = PointF(px, py);
        }
        pts[9] = PointF((REAL)width, (REAL)height);
        SolidBrush mb(Color(205, 8, 16, 32));
        g.FillPolygon(&mb, pts, 10);
        Pen mp(ToGpColor(item.accent, 130), 2.0f);
        g.DrawLines(&mp, &pts[1], 8);
    }
}

void WallpaperEngine::RenderClickBursts(Graphics& g) {
    for (size_t i = 0; i < m_rings.size(); ++i) {
        const RingWave& r = m_rings[i];
        int alpha = ClampInt((int)((1.0f - r.life / r.maxLife) * 230.0f), 0, 255);
        Pen p(ToGpColor(r.color, (BYTE)alpha), 2.5f);
        g.DrawEllipse(&p, r.x - r.radius, r.y - r.radius, r.radius * 2.0f, r.radius * 2.0f);
        if (r.doubleRing) {
            Pen p2(ToGpColor(r.color, (BYTE)(alpha / 2)), 2.0f);
            float r2 = r.radius * 0.65f;
            g.DrawEllipse(&p2, r.x - r2, r.y - r2, r2 * 2.0f, r2 * 2.0f);
        }
    }

    for (size_t i = 0; i < m_particles.size(); ++i) {
        const BurstParticle& pt = m_particles[i];
        int alpha = ClampInt((int)((1.0f - pt.life / pt.maxLife) * 255.0f), 0, 255);
        SolidBrush sb(ToGpColor(pt.color, (BYTE)alpha));
        if (pt.shapeType == 1) {
            PointF d[4] = {
                PointF(pt.x, pt.y - pt.size * 1.3f),
                PointF(pt.x + pt.size * 0.9f, pt.y),
                PointF(pt.x, pt.y + pt.size * 1.3f),
                PointF(pt.x - pt.size * 0.9f, pt.y)
            };
            g.FillPolygon(&sb, d, 4);
        } else {
            g.FillEllipse(&sb, pt.x - pt.size, pt.y - pt.size, pt.size * 2.0f, pt.size * 2.0f);
        }
    }
}

void WallpaperEngine::RenderSnowAndIconCaps(Graphics& g, const std::vector<RECT>& iconRects) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);

    // Snow caps resting on top of Windows 7 desktop icons
    SolidBrush capBrush(Color(235, 245, 252, 255));
    for (size_t i = 0; i < iconRects.size(); ++i) {
        const RECT& r = iconRects[i];
        int w = r.right - r.left;
        int capW = (w > 28) ? (w - 6) : 28;
        float capX = (float)(r.left + (w - capW) / 2);
        float capY = (float)(r.top > 3 ? r.top - 3 : 0);

        GraphicsPath path;
        path.AddBezier(capX, capY + 8.0f, capX + capW * 0.25f, capY - 4.0f, capX + capW * 0.75f, capY - 4.0f, capX + capW, capY + 8.0f);
        path.AddBezier(capX + capW, capY + 8.0f, capX + capW * 0.72f, capY + 14.0f, capX + capW * 0.35f, capY + 10.0f, capX, capY + 8.0f);
        path.CloseFigure();
        g.FillPath(&capBrush, &path);
    }

    // Falling snowflakes across screen
    for (size_t i = 0; i < m_flakes.size(); ++i) {
        const SnowFlake& f = m_flakes[i];
        SolidBrush sb(Color(f.alpha, 255, 255, 255));
        g.FillEllipse(&sb, f.x - f.radius, f.y - f.radius, f.radius * 2.0f, f.radius * 2.0f);
    }
}

bool WallpaperEngine::SaveStaticWallpaperBmp(const WallpaperEntry& item, int width, int height, const std::wstring& path) {
    if (width < 640) width = 1280;
    if (height < 480) height = 720;

    HDC screenDc = GetDC(NULL);
    HDC memDc = CreateCompatibleDC(screenDc);
    BITMAPINFO bmi;
    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 24;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pBits = NULL;
    HBITMAP hBmp = CreateDIBSection(memDc, &bmi, DIB_RGB_COLORS, &pBits, NULL, 0);
    if (!hBmp || !pBits) {
        DeleteDC(memDc);
        ReleaseDC(NULL, screenDc);
        return false;
    }

    HGDIOBJ old = SelectObject(memDc, hBmp);
    {
        Graphics g(memDc);
        RenderScene(g, width, height, item, 1.5f, 0.5f, 0.45f);
        if (item.isSnowy) {
            std::vector<RECT> emptyRects;
            RenderSnowAndIconCaps(g, emptyRects);
        }
    }
    SelectObject(memDc, old);

    int rowBytes = ((width * 3 + 3) / 4) * 4;
    DWORD dataSize = (DWORD)(rowBytes * height);

    BITMAPFILEHEADER bfh;
    ZeroMemory(&bfh, sizeof(bfh));
    bfh.bfType = 0x4D42; // "BM"
    bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    bfh.bfSize = bfh.bfOffBits + dataSize;

    HANDLE hf = CreateFileW(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    bool ok = false;
    if (hf != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(hf, &bfh, sizeof(bfh), &written, NULL);
        WriteFile(hf, &bmi.bmiHeader, sizeof(BITMAPINFOHEADER), &written, NULL);
        WriteFile(hf, pBits, dataSize, &written, NULL);
        CloseHandle(hf);
        ok = true;
    }

    DeleteObject(hBmp);
    DeleteDC(memDc);
    ReleaseDC(NULL, screenDc);
    return ok;
}
