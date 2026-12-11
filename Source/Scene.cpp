#include "Scene.h"

using namespace juce;

const std::vector<Theme>& Theme::presets()
{
    //                     nombre          fondo        caja         grilla       texto        acento       onda A       onda B
    static const std::vector<Theme> list {
        { "Neon Pink",    Colour (0xff0b0a10), Colour (0xff17121d), Colour (0xff2a2433), Colour (0xffe6dff0), Colour (0xffff4fa3), Colour (0xffff4fa3), Colour (0xff8b5cf6) },
        { "Cyber Cyan",   Colour (0xff050b10), Colour (0xff0c1820), Colour (0xff17303b), Colour (0xffd9f6ff), Colour (0xff22d3ee), Colour (0xff22d3ee), Colour (0xff3b82f6) },
        { "Vaporwave",    Colour (0xff140a24), Colour (0xff1f1236), Colour (0xff3a2560), Colour (0xfffde7ff), Colour (0xffff71ce), Colour (0xffff71ce), Colour (0xff01cdfe) },
        { "Fire",         Colour (0xff0d0604), Colour (0xff1a0c07), Colour (0xff35180c), Colour (0xffffeedd), Colour (0xffff5a1f), Colour (0xffffd000), Colour (0xffff2a00) },
        { "Matrix",       Colour (0xff020804), Colour (0xff06140a), Colour (0xff0e2a16), Colour (0xffc8ffd8), Colour (0xff22ff66), Colour (0xff22ff66), Colour (0xff0a8f3a) },
        { "Gold",         Colour (0xff0c0a06), Colour (0xff17130b), Colour (0xff2e2614), Colour (0xfffff4d6), Colour (0xfffacc15), Colour (0xfffde68a), Colour (0xffb7791f) },
        { "Ice",          Colour (0xff070a10), Colour (0xff0f1520), Colour (0xff1e2a3d), Colour (0xffeef6ff), Colour (0xffa5f3fc), Colour (0xffffffff), Colour (0xff60a5fa) },
        { "Blood",        Colour (0xff0a0405), Colour (0xff160809), Colour (0xff301215), Colour (0xffffe4e6), Colour (0xffef4444), Colour (0xffff3b3b), Colour (0xff7f1d1d) },
        { "Toxic",        Colour (0xff080a04), Colour (0xff121708), Colour (0xff253010), Colour (0xfff4ffd6), Colour (0xffa3e635), Colour (0xffd9ff3a), Colour (0xff16a34a) },
        { "Sunset",       Colour (0xff120910), Colour (0xff1e1018), Colour (0xff3a1d2c), Colour (0xffffeef2), Colour (0xfffb923c), Colour (0xfffbbf24), Colour (0xffdb2777) },
        { "Mono",         Colour (0xff0a0a0a), Colour (0xff141414), Colour (0xff262626), Colour (0xfff5f5f5), Colour (0xffffffff), Colour (0xffffffff), Colour (0xff737373) },
        { "Paper",        Colour (0xffd8cfc4), Colour (0xffcbc0b3), Colour (0xffb5a99b), Colour (0xff2b2622), Colour (0xffe0457b), Colour (0xffe0457b), Colour (0xff6b4fbb) },
    };
    return list;
}

Rectangle<float> Scene::laneArea (Rectangle<float> area, int index, int count, bool overlay, float gap)
{
    if (overlay || count <= 1)
        return area;

    const float h = (area.getHeight() - gap * (float) (count - 1)) / (float) count;
    return { area.getX(), area.getY() + (float) index * (h + gap), area.getWidth(), h };
}

Colour Scene::colourAt (const WaveLane& lane, const SceneStyle& st, float t)
{
    switch (st.colourMode)
    {
        case 1:  return st.theme.waveA.interpolatedWith (st.theme.waveB, jlimit (0.0f, 1.0f, t));
        case 2:  return Colour::fromHSV ((float) std::fmod (t * 0.85 + st.timeSeconds * 0.08, 1.0), 0.78f, 1.0f, 1.0f);
        default: return lane.colour;
    }
}

Colour Scene::heatColour (float v, Colour laneColour, const SceneStyle& st)
{
    v = jlimit (0.0f, 1.0f, v);
    const Colour lo = st.theme.bg;
    const Colour mid = st.colourMode == 0 ? laneColour.darker (0.6f) : st.theme.waveB;
    const Colour hi  = st.colourMode == 0 ? laneColour : st.theme.waveA;

    if (st.colourMode == 2)
        return v < 0.12f ? lo : lo.interpolatedWith (Colour::fromHSV (0.75f - 0.75f * v, 0.85f, 1.0f, 1.0f), jmin (1.0f, v * 1.6f));
    if (v < 0.4f)  return lo.interpolatedWith (mid, v / 0.4f);
    if (v < 0.85f) return mid.interpolatedWith (hi, (v - 0.4f) / 0.45f);
    return hi.interpolatedWith (Colours::white, (v - 0.85f) / 0.15f);
}

namespace
{
    // Degradé para rellenos y trazos, según el modo de color
    ColourGradient waveGradient (const WaveLane& lane, Rectangle<float> r, const SceneStyle& st, float alpha)
    {
        if (st.colourMode == 1)
            return ColourGradient (st.theme.waveA.withMultipliedAlpha (alpha), r.getX(), r.getY(),
                                   st.theme.waveB.withMultipliedAlpha (alpha), r.getRight(), r.getY(), false);

        if (st.colourMode == 2)
        {
            ColourGradient g;
            g.point1 = { r.getX(), r.getY() };
            g.point2 = { r.getRight(), r.getY() };
            g.isRadial = false;
            for (int k = 0; k <= 8; ++k)
                g.addColour (k / 8.0, Scene::colourAt (lane, st, (float) k / 8.0f).withMultipliedAlpha (alpha));
            return g;
        }

        return ColourGradient (lane.colour.brighter (0.4f).withMultipliedAlpha (alpha), r.getX(), r.getY(),
                               lane.colour.withMultipliedAlpha (alpha), r.getX(), r.getBottom(), false);
    }

    // Trazo con halo de brillo
    void strokeGlowing (Graphics& g, const Path& p, const WaveLane& lane, Rectangle<float> r, const SceneStyle& st)
    {
        const float s = st.uiScale;
        const float lineW = 1.7f * s * st.thickness;

        if (st.glow > 0.01f)
        {
            for (int k = 3; k >= 1; --k)
            {
                g.setGradientFill (waveGradient (lane, r, st, 0.10f * st.glow));
                g.strokePath (p, PathStrokeType (lineW + (float) k * 3.5f * s * st.glow, PathStrokeType::curved, PathStrokeType::rounded));
            }
        }
        g.setGradientFill (waveGradient (lane, r, st, 1.0f));
        g.strokePath (p, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));
    }

    void paintBackgroundBox (Graphics& g, const WaveLane& lane, Rectangle<float> r, const SceneStyle& st, bool waveform)
    {
        const float s = st.uiScale;

        if (st.boxes)
        {
            const float alpha = st.background.isValid() ? 0.55f : 1.0f;
            g.setColour (st.theme.lane.interpolatedWith (lane.colour, st.flash * 0.22f).withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (r, 6.0f * s);
        }
        else if (st.flash > 0.01f)
        {
            g.setColour (lane.colour.withAlpha (st.flash * 0.12f));
            g.fillRect (r);
        }

        if (st.grid)
        {
            g.setColour (st.theme.grid);
            for (int i = 1; i < 8; ++i)
            {
                const float x = r.getX() + r.getWidth() * (float) i / 8.0f;
                g.drawLine (x, r.getY(), x, r.getBottom(), s);
            }
            if (waveform)
            {
                g.setColour (st.theme.grid.brighter (0.25f));
                g.drawLine (r.getX(), r.getCentreY(), r.getRight(), r.getCentreY(), s);
            }
        }
    }

    //==========================================================================
    void paintScroll (Graphics& g, const WaveLane& lane, Rectangle<float> r, const SceneStyle& st)
    {
        const int w = (int) lane.mins.size();
        if (w < 2) return;

        const float s = st.uiScale;
        const float midY = r.getCentreY();
        const float halfH = jmax (2.0f, r.getHeight() * 0.5f - 3.0f * s);
        auto toY = [&] (float v) { return midY - jlimit (-1.0f, 1.0f, v * st.zoom) * halfH; };
        const float dx = r.getWidth() / (float) (w - 1);

        auto hiAt = [&] (int x) { return st.mirror ? jmax (std::abs (lane.mins[(size_t) x]), std::abs (lane.maxs[(size_t) x])) : lane.maxs[(size_t) x]; };
        auto loAt = [&] (int x) { return st.mirror ? -hiAt (x) : jmin (lane.mins[(size_t) x], lane.maxs[(size_t) x] - 0.004f); };

        Path p;
        p.startNewSubPath (r.getX(), toY (hiAt (0)));
        for (int x = 1; x < w; ++x)
            p.lineTo (r.getX() + (float) x * dx, toY (hiAt (x)));
        for (int x = w - 1; x >= 0; --x)
            p.lineTo (r.getX() + (float) x * dx, toY (loAt (x)));
        p.closeSubPath();

        if (st.glow > 0.01f)
            for (int k = 3; k >= 1; --k)
            {
                g.setGradientFill (waveGradient (lane, r, st, 0.07f * st.glow));
                g.strokePath (p, PathStrokeType ((float) k * 4.0f * s * st.glow));
            }

        g.setGradientFill (waveGradient (lane, r, st, st.overlay ? 0.45f : 0.85f));
        g.fillPath (p);
        g.setGradientFill (waveGradient (lane, r, st, 1.0f));
        g.strokePath (p, PathStrokeType (0.8f * s * st.thickness));
    }

    void paintOscilloscope (Graphics& g, const WaveLane& lane, Rectangle<float> r, const SceneStyle& st)
    {
        const int len = (int) lane.scope.size();
        if (len < 2) return;

        const float s = st.uiScale;
        const float midY = r.getCentreY();
        const float halfH = jmax (2.0f, r.getHeight() * 0.5f - 3.0f * s);

        auto makePath = [&] (float sign)
        {
            Path p;
            const int steps = jmax (2, (int) (r.getWidth() / s));
            for (int x = 0; x < steps; ++x)
            {
                const float pos = (float) x / (float) (steps - 1) * (float) (len - 1);
                const int i0 = (int) pos;
                const int i1 = jmin (len - 1, i0 + 1);
                const float v = sign * jmap (pos - (float) i0, lane.scope[(size_t) i0], lane.scope[(size_t) i1]);
                const float px = r.getX() + (float) x * r.getWidth() / (float) (steps - 1);
                const float py = midY - jlimit (-1.0f, 1.0f, v * st.zoom) * halfH;
                if (x == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
            }
            return p;
        };

        if (st.mirror)
        {
            Graphics::ScopedSaveState save (g);
            g.setOpacity (0.45f);
            strokeGlowing (g, makePath (-1.0f), lane, r, st);
        }
        strokeGlowing (g, makePath (1.0f), lane, r, st);
    }

    void paintSpectrumBars (Graphics& g, const WaveLane& lane, Rectangle<float> r, const SceneStyle& st)
    {
        const int n = (int) lane.spectrum.size();
        if (n < 2) return;

        const float s = st.uiScale;
        const float base = st.mirror ? r.getCentreY() : r.getBottom() - 3.0f * s;
        const float height = st.mirror ? r.getHeight() * 0.5f - 4.0f * s : r.getHeight() - 8.0f * s;
        const float bw = r.getWidth() / (float) n;
        const float gap = jmax (1.0f, bw * 0.22f);
        const float corner = jmin (3.0f * s, (bw - gap) * 0.4f);

        auto barRect = [&] (int i, float v)
        {
            const float h = jlimit (0.0f, 1.0f, v * st.zoom) * height;
            const float x = r.getX() + (float) i * bw + gap * 0.5f;
            return st.mirror ? Rectangle<float> (x, base - h, bw - gap, h * 2.0f)
                             : Rectangle<float> (x, base - h, bw - gap, h);
        };

        auto fillFor = [&] (float alpha)
        {
            if (st.colourMode == 0)
                g.setGradientFill (ColourGradient (lane.colour.brighter (0.5f).withMultipliedAlpha (alpha), 0.0f, base - height,
                                                   lane.colour.withMultipliedAlpha (0.6f * alpha), 0.0f, base, false));
            else
                g.setGradientFill (waveGradient (lane, r, st, alpha));
        };

        if (st.glow > 0.01f)
        {
            fillFor (0.18f * st.glow);
            for (int i = 0; i < n; ++i)
            {
                auto b = barRect (i, lane.spectrum[(size_t) i]);
                if (b.getHeight() > 0.5f)
                    g.fillRoundedRectangle (b.expanded (3.0f * s * st.glow), corner * 2.0f);
            }
        }

        fillFor (1.0f);
        for (int i = 0; i < n; ++i)
        {
            auto b = barRect (i, lane.spectrum[(size_t) i]);
            if (b.getHeight() > 0.5f)
                g.fillRoundedRectangle (b, corner);
        }

        g.setColour (st.theme.text.withAlpha (0.85f));
        for (int i = 0; i < n && i < (int) lane.peaks.size(); ++i)
        {
            const float h = jlimit (0.0f, 1.0f, lane.peaks[(size_t) i] * st.zoom) * height;
            if (h < 2.0f) continue;
            const float x = r.getX() + (float) i * bw + gap * 0.5f;
            g.fillRect (x, base - h - 1.5f * s, bw - gap, 1.5f * s);
            if (st.mirror)
                g.fillRect (x, base + h, bw - gap, 1.5f * s);
        }
    }

    void paintSpectrumCurve (Graphics& g, const WaveLane& lane, Rectangle<float> r, const SceneStyle& st)
    {
        const int n = (int) lane.spectrum.size();
        if (n < 2) return;

        const float s = st.uiScale;
        const float base = st.mirror ? r.getCentreY() : r.getBottom() - 3.0f * s;
        const float height = st.mirror ? r.getHeight() * 0.5f - 4.0f * s : r.getHeight() - 8.0f * s;
        auto pt = [&] (int i, float sign)
        {
            const float x = r.getX() + r.getWidth() * (float) i / (float) (n - 1);
            return Point<float> (x, base - sign * jlimit (0.0f, 1.0f, lane.spectrum[(size_t) i] * st.zoom) * height);
        };

        Path top, bottom, fill;
        for (int i = 0; i < n; ++i)
        {
            if (i == 0) top.startNewSubPath (pt (i, 1.0f)); else top.lineTo (pt (i, 1.0f));
            if (st.mirror) { if (i == 0) bottom.startNewSubPath (pt (i, -1.0f)); else bottom.lineTo (pt (i, -1.0f)); }
        }

        fill = top;
        if (st.mirror)
            for (int i = n - 1; i >= 0; --i)
                fill.lineTo (pt (i, -1.0f));
        else
        {
            fill.lineTo (r.getRight(), base);
            fill.lineTo (r.getX(), base);
        }
        fill.closeSubPath();

        if (st.colourMode == 0)
            g.setGradientFill (ColourGradient (lane.colour.withAlpha (st.overlay ? 0.35f : 0.55f), 0.0f, base - height,
                                               lane.colour.withAlpha (st.mirror ? 0.35f : 0.05f), 0.0f, base, false));
        else
            g.setGradientFill (waveGradient (lane, r, st, st.overlay ? 0.3f : 0.45f));
        g.fillPath (fill);

        strokeGlowing (g, top, lane, r, st);
        if (st.mirror)
            strokeGlowing (g, bottom, lane, r, st);
    }

    void paintCircleCore (Graphics& g, Point<float> c, float radius, const WaveLane& lane, const SceneStyle& st)
    {
        const float s = st.uiScale;
        g.setColour (st.theme.bg.withAlpha (0.85f));
        g.fillEllipse (Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c));
        g.setColour (st.theme.accent.withAlpha (0.25f + 0.6f * st.flash));
        g.drawEllipse (Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c), (2.0f + 4.0f * st.flash) * s);
        ignoreUnused (lane);
    }

    void paintCircleBars (Graphics& g, const WaveLane& lane, Rectangle<float> r, const SceneStyle& st)
    {
        const int n = (int) lane.spectrum.size();
        if (n < 2) return;

        const float s = st.uiScale;
        const float size = jmin (r.getWidth(), r.getHeight());
        const auto c = r.getCentre();
        const float r0 = size * 0.22f * (1.0f + 0.08f * st.flash);
        const float maxLen = size * 0.26f;
        const float thick = jmax (1.0f * s, MathConstants<float>::twoPi * r0 / (float) (2 * n) * 0.62f) * st.thickness;

        for (int pass = 0; pass < 2; ++pass)
        {
            if (pass == 0 && st.glow < 0.01f) continue;

            for (int i = 0; i < n; ++i)
            {
                const float v = jlimit (0.0f, 1.0f, lane.spectrum[(size_t) i] * st.zoom);
                const float len = jmax (1.5f * s, v * maxLen);
                const float inner = st.mirror ? r0 - len * 0.35f : r0;
                const Colour col = Scene::colourAt (lane, st, (float) i / (float) (n - 1));

                for (float side : { -1.0f, 1.0f })
                {
                    const float a = side * ((float) i + 0.5f) / (float) n * MathConstants<float>::pi;
                    const Point<float> dir (std::sin (a), -std::cos (a));
                    Path bar;
                    bar.startNewSubPath (c + dir * inner);
                    bar.lineTo (c + dir * (r0 + len));
                    if (pass == 0)
                    {
                        g.setColour (col.withAlpha (0.22f * st.glow));
                        g.strokePath (bar, PathStrokeType (thick + 6.0f * s * st.glow, PathStrokeType::curved, PathStrokeType::rounded));
                    }
                    else
                    {
                        g.setColour (col);
                        g.strokePath (bar, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));
                    }
                }
            }
        }

        paintCircleCore (g, c, r0 - (st.mirror ? maxLen * 0.36f : 3.0f * s), lane, st);
    }

    void paintCircleWave (Graphics& g, const WaveLane& lane, Rectangle<float> r, const SceneStyle& st)
    {
        const int len = (int) lane.scope.size();
        if (len < 8) return;

        const float size = jmin (r.getWidth(), r.getHeight());
        const auto c = r.getCentre();
        const float r0 = size * 0.28f * (1.0f + 0.08f * st.flash);
        const float amp = size * 0.17f;
        const int points = 360;
        const int fade = len / 8;

        auto sampleAt = [&] (float pos)
        {
            const int i0 = jlimit (0, len - 1, (int) pos);
            const int i1 = jmin (len - 1, i0 + 1);
            float v = jmap (pos - (float) i0, lane.scope[(size_t) i0], lane.scope[(size_t) i1]);
            // Fundimos el final con el principio para que el círculo cierre sin salto
            if (i0 >= len - fade)
            {
                const float t = (float) (i0 - (len - fade)) / (float) fade;
                v = jmap (t, v, lane.scope[(size_t) (i0 - (len - fade))]);
            }
            return jlimit (-1.0f, 1.0f, v * st.zoom);
        };

        auto ring = [&] (float sign)
        {
            Path p;
            for (int k = 0; k <= points; ++k)
            {
                const float a = (float) k / (float) points * MathConstants<float>::twoPi;
                const float v = sampleAt ((float) (k % points) / (float) points * (float) (len - 1));
                const float rad = r0 + sign * v * amp;
                const Point<float> pnt (c.x + std::sin (a) * rad, c.y - std::cos (a) * rad);
                if (k == 0) p.startNewSubPath (pnt); else p.lineTo (pnt);
            }
            p.closeSubPath();
            return p;
        };

        const auto main = ring (1.0f);
        g.setGradientFill (waveGradient (lane, r, st, 0.14f));
        g.fillPath (main);
        if (st.mirror)
        {
            Graphics::ScopedSaveState save (g);
            g.setOpacity (0.5f);
            strokeGlowing (g, ring (-1.0f), lane, r, st);
        }
        strokeGlowing (g, main, lane, r, st);
        paintCircleCore (g, c, r0 * 0.55f, lane, st);
    }

    void paintVectorscope (Graphics& g, const WaveLane& lane, Rectangle<float> r, const SceneStyle& st)
    {
        const int n = (int) jmin (lane.xs.size(), lane.ys.size());
        const float s = st.uiScale;
        const auto c = r.getCentre();
        const float rad = jmin (r.getWidth(), r.getHeight()) * 0.45f;

        if (st.grid)
        {
            g.setColour (st.theme.grid);
            g.drawEllipse (Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre (c), s);
            g.drawEllipse (Rectangle<float> (rad, rad).withCentre (c), s);
            const float d = rad * 0.7071f;
            g.drawLine (c.x - d, c.y - d, c.x + d, c.y + d, s);
            g.drawLine (c.x + d, c.y - d, c.x - d, c.y + d, s);
            g.drawLine (c.x, c.y - rad, c.x, c.y + rad, s);
            g.setColour (st.theme.text.withAlpha (0.6f));
            g.setFont (FontOptions (11.0f * s, Font::bold));
            g.drawText ("L", Rectangle<float> (16.0f * s, 14.0f * s).withCentre ({ c.x - d - 8.0f * s, c.y - d - 8.0f * s }), Justification::centred);
            g.drawText ("R", Rectangle<float> (16.0f * s, 14.0f * s).withCentre ({ c.x + d + 8.0f * s, c.y - d - 8.0f * s }), Justification::centred);
        }

        if (n < 2) return;

        Path p;
        for (int i = 0; i < n; ++i)
        {
            const float l = lane.xs[(size_t) i] * st.zoom, rr = lane.ys[(size_t) i] * st.zoom;
            const float x = jlimit (-1.0f, 1.0f, (rr - l) * 0.7071f);
            const float y = jlimit (-1.0f, 1.0f, (l + rr) * 0.7071f);
            const Point<float> pnt (c.x + x * rad, c.y - y * rad);
            if (i == 0) p.startNewSubPath (pnt); else p.lineTo (pnt);
        }

        Graphics::ScopedSaveState save (g);
        g.setOpacity (0.85f);
        strokeGlowing (g, p, lane, r, st);
    }

    void paintSpectrogram (Graphics& g, const WaveLane& lane, Rectangle<float> r, const SceneStyle& st)
    {
        if (! lane.spectrogram.isValid()) return;
        Graphics::ScopedSaveState save (g);
        g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
        g.drawImage (lane.spectrogram, r, RectanglePlacement::stretchToFit);
        ignoreUnused (st);
    }

    void paintLabel (Graphics& g, const WaveLane& lane, Rectangle<float> r, const SceneStyle& st)
    {
        const float s = st.uiScale;
        g.setFont (FontOptions (12.0f * s, Font::bold));
        const float tw = (float) GlyphArrangement::getStringWidthInt (g.getCurrentFont(), lane.name) + 26.0f * s;
        auto tag = Rectangle<float> (r.getX() + 6.0f * s, r.getY() + 5.0f * s, tw, 18.0f * s);
        g.setColour (st.theme.bg.withAlpha (0.75f));
        g.fillRoundedRectangle (tag, 4.0f * s);
        g.setColour (Scene::colourAt (lane, st, 0.0f));
        g.fillEllipse (tag.getX() + 6.0f * s, tag.getCentreY() - 4.0f * s, 8.0f * s, 8.0f * s);
        g.setColour (st.theme.text);
        g.drawText (lane.name, tag.withTrimmedLeft (20.0f * s), Justification::centredLeft);
    }

    void paintLane (Graphics& g, const WaveLane& lane, Rectangle<float> r, const SceneStyle& st, bool drawBackground, bool drawLabel)
    {
        const bool waveform = st.mode == VizMode::scroll || st.mode == VizMode::oscilloscope;
        if (drawBackground)
            paintBackgroundBox (g, lane, r, st, waveform);

        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (r.toNearestInt());

        switch (st.mode)
        {
            case VizMode::scroll:        paintScroll (g, lane, r, st); break;
            case VizMode::oscilloscope:  paintOscilloscope (g, lane, r, st); break;
            case VizMode::spectrumBars:  paintSpectrumBars (g, lane, r, st); break;
            case VizMode::spectrumCurve: paintSpectrumCurve (g, lane, r, st); break;
            case VizMode::circleBars:    paintCircleBars (g, lane, r, st); break;
            case VizMode::circleWave:    paintCircleWave (g, lane, r, st); break;
            case VizMode::vectorscope:   paintVectorscope (g, lane, r, st); break;
            case VizMode::spectrogram:   paintSpectrogram (g, lane, r, st); break;
        }

        if (drawLabel && st.labels)
            paintLabel (g, lane, r, st);
    }
}

void Scene::paintAll (Graphics& g, Rectangle<float> area, const std::vector<WaveLane>& lanes, const SceneStyle& st)
{
    const float s = st.uiScale;

    if (st.background.isValid())
    {
        Graphics::ScopedSaveState save (g);
        g.setOpacity (jlimit (0.0f, 1.0f, st.backgroundOpacity));
        g.drawImage (st.background, area, RectanglePlacement::fillDestination);
    }

    if (lanes.empty())
        return;

    const int n = (int) lanes.size();

    // En el espectrograma no tiene sentido encimar: siempre separado
    if (st.overlay && st.mode != VizMode::spectrogram)
    {
        paintLane (g, lanes.front(), area, st, true, false);
        for (size_t i = 1; i < lanes.size(); ++i)
            paintLane (g, lanes[i], area, st, false, false);

        if (st.labels)
        {
            g.setFont (FontOptions (12.0f * s, Font::bold));
            float y = area.getY() + 8.0f * s;
            for (auto& l : lanes)
            {
                g.setColour (colourAt (l, st, 0.0f));
                g.fillEllipse (area.getX() + 10.0f * s, y + 3.0f * s, 8.0f * s, 8.0f * s);
                g.setColour (st.theme.text);
                g.drawText (l.name, Rectangle<float> (area.getX() + 24.0f * s, y, 300.0f * s, 14.0f * s), Justification::centredLeft);
                y += 16.0f * s;
            }
        }
    }
    else
    {
        for (int i = 0; i < n; ++i)
            paintLane (g, lanes[(size_t) i], laneArea (area, i, n, false, 6.0f * s), st, true, true);
    }

    if (st.frozen)
    {
        g.setColour (st.theme.accent);
        g.setFont (FontOptions (13.0f * s, Font::bold));
        g.drawText ("FROZEN", area.reduced (10.0f * s), Justification::topRight);
    }
}

//==============================================================================
SpectrumAnalyzer::SpectrumAnalyzer()
{
    window.resize ((size_t) size);
    juce::dsp::WindowingFunction<float>::fillWindowingTables (window.data(), (size_t) size,
                                                              juce::dsp::WindowingFunction<float>::hann, false);
    work.resize ((size_t) size * 2);
}

void SpectrumAnalyzer::analyse (WaveLane& lane, const float* samples, double sampleRate, int numBands, float smoothing)
{
    using namespace juce;

    for (int i = 0; i < size; ++i)
        work[(size_t) i] = samples[i] * window[(size_t) i];
    std::fill (work.begin() + size, work.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform (work.data(), true);

    auto& st = states[lane.key + "#" + String (numBands)];
    if ((int) st.smooth.size() != numBands)
    {
        st.smooth.assign ((size_t) numBands, 0.0f);
        st.peaks.assign ((size_t) numBands, 0.0f);
    }

    const double fMin = 30.0, fMax = jmin (18000.0, sampleRate * 0.5);
    const double binHz = sampleRate / size;
    const float ref = (float) size * 0.25f; // seno de amplitud 1 con ventana Hann

    auto magAt = [&] (double bin)
    {
        const int i0 = jlimit (0, size / 2 - 1, (int) bin);
        const int i1 = jmin (size / 2 - 1, i0 + 1);
        return jmap ((float) (bin - i0), work[(size_t) i0], work[(size_t) i1]);
    };

    for (int b = 0; b < numBands; ++b)
    {
        const double f0 = fMin * std::pow (fMax / fMin, (double) b / numBands);
        const double f1 = fMin * std::pow (fMax / fMin, (double) (b + 1) / numBands);
        const double k0 = f0 / binHz, k1 = f1 / binHz;

        float mag = 0.0f;
        if (k1 - k0 < 1.0)
            mag = magAt (0.5 * (k0 + k1));
        else
            for (int k = (int) std::ceil (k0); k <= (int) std::floor (k1) && k < size / 2; ++k)
                mag = jmax (mag, work[(size_t) k]);

        const double fc = std::sqrt (f0 * f1);
        float db = Decibels::gainToDecibels (mag / ref, -100.0f);
        db += 3.0f * (float) std::log2 (fc / 1000.0); // inclinación +3 dB/oct, se ve más pareja
        const float v = jlimit (0.0f, 1.0f, jmap (db, -72.0f, 0.0f, 0.0f, 1.0f));

        auto& sm = st.smooth[(size_t) b];
        sm += (v - sm) * (v > sm ? jmap (smoothing, 0.9f, 0.45f) : jmap (smoothing, 0.5f, 0.04f));
        auto& pk = st.peaks[(size_t) b];
        pk = jmax (sm, pk - 0.007f);
    }

    lane.spectrum = st.smooth;
    lane.peaks = st.peaks;
}

//==============================================================================
void Scene::drawOrnamentalFrame (juce::Graphics& g, juce::Rectangle<float> r, float b, float glowAmount, juce::Colour glowCol, juce::Colour base)
{
    using namespace juce;

    const Colour light = base, mid = base.darker (0.45f), dark = base.darker (2.0f);
    const float lw = jmax (1.0f, b / 16.0f);

    // Banda metálica del marco
    Path band;
    band.addRoundedRectangle (r, 4.0f);
    band.setUsingNonZeroWinding (false);
    band.addRectangle (r.reduced (b - 2.0f));

    g.setGradientFill (ColourGradient (light, r.getX(), r.getY(), dark, r.getRight(), r.getBottom(), false));
    g.fillPath (band);

    // Filetes interior y exterior
    g.setColour (dark);
    g.drawRoundedRectangle (r, 4.0f, lw * 1.5f);
    g.drawRect (r.reduced (b - 2.0f), lw * 1.5f);
    g.setColour (light.withAlpha (0.7f));
    g.drawRect (r.reduced (b * 0.5f), lw);

    if (glowAmount > 0.01f)
    {
        g.setColour (glowCol.withAlpha (jlimit (0.0f, 0.75f, glowAmount)));
        g.fillPath (band);
    }

    // Ornamento: estrella de 4 puntas con anillo
    auto ornament = [&] (Point<float> c, float size)
    {
        Path star;
        star.addStar (c, 4, size * 0.22f, size, MathConstants<float>::pi * 0.25f);
        Path star2;
        star2.addStar (c, 4, size * 0.18f, size * 0.7f, 0.0f);

        g.setGradientFill (ColourGradient (light, c.x - size, c.y - size, dark, c.x + size, c.y + size, false));
        g.fillPath (star);
        g.fillPath (star2);
        g.setColour (dark);
        g.strokePath (star, PathStrokeType (lw));
        g.strokePath (star2, PathStrokeType (lw * 0.8f));

        g.setColour (mid);
        g.fillEllipse (c.x - size * 0.28f, c.y - size * 0.28f, size * 0.56f, size * 0.56f);
        g.setColour (light);
        g.drawEllipse (c.x - size * 0.28f, c.y - size * 0.28f, size * 0.56f, size * 0.56f, lw * 1.2f);
        g.setColour (dark);
        g.fillEllipse (c.x - size * 0.1f, c.y - size * 0.1f, size * 0.2f, size * 0.2f);
    };

    const float big = jmin (b * 1.6f, jmin (r.getWidth(), r.getHeight()) * 0.18f);
    const float small = big * 0.55f;
    const float off = b * 0.5f;

    ornament ({ r.getX() + off,     r.getY() + off },      big);
    ornament ({ r.getRight() - off, r.getY() + off },      big);
    ornament ({ r.getX() + off,     r.getBottom() - off }, big);
    ornament ({ r.getRight() - off, r.getBottom() - off }, big);

    if (r.getWidth() > 220)
    {
        ornament ({ r.getCentreX(), r.getY() + off },      small);
        ornament ({ r.getCentreX(), r.getBottom() - off }, small);
    }
    if (r.getHeight() > 180)
    {
        ornament ({ r.getX() + off,     r.getCentreY() }, small);
        ornament ({ r.getRight() - off, r.getCentreY() }, small);
    }
}

//==============================================================================
float Scene::frameBorder (const FrameLook& f, float scale)
{
    const float w = jmax (1.0f, f.width) * scale;
    switch (f.style)
    {
        case FrameLook::ornamental: return 16.0f * scale;
        case FrameLook::lines:      return w;
        case FrameLook::doubleLine: return w * 3.0f;
        case FrameLook::corners:    return 0.0f;
        case FrameLook::neon:       return 8.0f * scale + w;
        default:                    return 0.0f;
    }
}

void Scene::drawMediaFrame (Graphics& g, Rectangle<float> outer, const FrameLook& f, float scale)
{
    const float w = jmax (1.0f, f.width) * scale;
    const Colour col = f.colour.interpolatedWith (f.glowColour, jlimit (0.0f, 1.0f, f.glow) * 0.8f);

    switch (f.style)
    {
        case FrameLook::ornamental:
            drawOrnamentalFrame (g, outer.reduced (2.0f * scale), 16.0f * scale, f.glow, f.glowColour, f.colour);
            break;

        case FrameLook::lines:
            g.setColour (col);
            g.drawRect (outer, w);
            break;

        case FrameLook::doubleLine:
            g.setColour (col);
            g.drawRect (outer, w);
            g.drawRect (outer.reduced (w * 2.0f), jmax (1.0f, w * 0.6f));
            break;

        case FrameLook::corners:
        {
            const float len = jmin (outer.getWidth(), outer.getHeight()) * 0.2f;
            g.setColour (col);
            const auto r = outer;
            // Cuatro esquinas en L
            g.fillRect (r.getX(), r.getY(), len, w);                         g.fillRect (r.getX(), r.getY(), w, len);
            g.fillRect (r.getRight() - len, r.getY(), len, w);               g.fillRect (r.getRight() - w, r.getY(), w, len);
            g.fillRect (r.getX(), r.getBottom() - w, len, w);                g.fillRect (r.getX(), r.getBottom() - len, w, len);
            g.fillRect (r.getRight() - len, r.getBottom() - w, len, w);      g.fillRect (r.getRight() - w, r.getBottom() - len, w, len);
            break;
        }

        case FrameLook::neon:
        {
            const float pad = 8.0f * scale;
            const auto line = outer.reduced (pad + w * 0.5f);
            Path p;
            p.addRoundedRectangle (line, 2.0f * scale);
            for (int k = 3; k >= 1; --k)
            {
                g.setColour (col.withAlpha (0.12f + 0.1f * f.glow));
                g.strokePath (p, PathStrokeType (w + (float) k * 4.0f * scale));
            }
            g.setColour (col);
            g.strokePath (p, PathStrokeType (w));
            g.setColour (Colours::white.withAlpha (0.5f));
            g.strokePath (p, PathStrokeType (jmax (1.0f, w * 0.35f)));
            break;
        }

        default:
            break;
    }
}
