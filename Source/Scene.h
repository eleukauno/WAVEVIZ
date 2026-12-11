#pragma once

#include <juce_graphics/juce_graphics.h>
#include <juce_dsp/juce_dsp.h>
#include <map>

// Una franja: una pista, o un canal (L/R).
struct WaveLane
{
    juce::String key;              // identifica la franja (suavizado del espectro, espectrograma)
    juce::String name;
    juce::Colour colour;
    std::vector<float> mins, maxs; // scroll: una columna por píxel
    std::vector<float> scope;      // osciloscopio / onda circular: un ciclo estable
    std::vector<float> spectrum;   // espectro: 0..1 por banda
    std::vector<float> peaks;      // espectro: picos que caen despacio
    std::vector<float> xs, ys;     // vectorscopio: muestras L y R
    juce::Image spectrogram;       // espectrograma: imagen que corre
};

enum class VizMode
{
    scroll = 0, oscilloscope, spectrumBars, spectrumCurve,
    circleBars, circleWave, vectorscope, spectrogram
};

// Paleta completa. Se elige un preset o se edita color por color.
struct Theme
{
    juce::String name;
    juce::Colour bg, lane, grid, text, accent, waveA, waveB;

    static const std::vector<Theme>& presets();
};

struct SceneStyle
{
    VizMode mode = VizMode::scroll;
    Theme theme = Theme::presets().front();
    int colourMode = 0;          // 0 color de pista, 1 degradé del tema, 2 arcoíris
    float glow = 0.5f;           // 0..1
    float thickness = 1.0f;      // multiplicador de grosor de línea
    bool mirror = false;
    bool grid = true;
    bool labels = true;
    bool boxes = true;           // fondo de cada franja
    bool overlay = false;
    bool frozen = false;
    float zoom = 1.0f;
    float flash = 0.0f;          // 0..1, destello con cada golpe
    float uiScale = 1.0f;        // tamaño (más grande al exportar video)
    double timeSeconds = 0.0;    // anima el arcoíris
    juce::Image background;
    float backgroundOpacity = 0.6f;
};

namespace Scene
{
    // Colores de la interfaz (los controles; la visual usa el Theme)
    const juce::Colour bg     { 0xff0b0a10 };
    const juce::Colour lane   { 0xff15121c };
    const juce::Colour grid   { 0xff2a2433 };
    const juce::Colour text   { 0xffe6dff0 };
    const juce::Colour accent { 0xffff4fa3 };

    juce::Rectangle<float> laneArea (juce::Rectangle<float> area, int index, int count, bool overlay, float gap);
    void paintAll (juce::Graphics&, juce::Rectangle<float> area, const std::vector<WaveLane>&, const SceneStyle&);

    // Color en la posición t (0..1) según el modo de color
    juce::Colour colourAt (const WaveLane&, const SceneStyle&, float t);
    // Mapa de calor del espectrograma, v 0..1
    juce::Colour heatColour (float v, juce::Colour laneColour, const SceneStyle&);

    // Marco plateado con ornamentos (original), en cualquier tamaño y color
    void drawOrnamentalFrame (juce::Graphics&, juce::Rectangle<float> outer, float borderPx,
                              float glow, juce::Colour glowColour, juce::Colour base = juce::Colour (0xffe9e6ef));

    // Marco del video/imagen: estilo, color y grosor
    struct FrameLook
    {
        enum Style { ornamental = 0, lines, doubleLine, corners, neon, none };
        int style = ornamental;
        juce::Colour colour { 0xffe9e6ef };
        float width = 3.0f;           // grosor de línea en px (a escala 1)
        float glow = 0.0f;            // 0..1, reacción al ritmo
        juce::Colour glowColour { 0xffff4fa3 };

        bool operator== (const FrameLook& o) const
        {
            return style == o.style && colour == o.colour && width == o.width
                && std::abs (glow - o.glow) < 0.01f && glowColour == o.glowColour;
        }
        bool operator!= (const FrameLook& o) const { return ! operator== (o); }
    };

    // Cuánto ocupa el borde hacia adentro (donde empieza la imagen), en px
    float frameBorder (const FrameLook&, float scale);
    // Dibuja el marco alrededor de 'outer' (la imagen va en outer.reduced (frameBorder))
    void drawMediaFrame (juce::Graphics&, juce::Rectangle<float> outer, const FrameLook&, float scale);
}

// FFT de 4096 puntos con bandas logarítmicas, suavizado y picos.
class SpectrumAnalyzer
{
public:
    static constexpr int order = 12;
    static constexpr int size = 1 << order;

    SpectrumAnalyzer();

    // samples debe tener 'size' muestras (las más recientes). smoothing 0..1
    void analyse (WaveLane& lane, const float* samples, double sampleRate, int numBands, float smoothing = 0.5f);

private:
    struct State { std::vector<float> smooth, peaks; };

    juce::dsp::FFT fft { order };
    std::vector<float> window, work;
    std::map<juce::String, State> states;
};
