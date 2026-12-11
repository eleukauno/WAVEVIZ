#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

// Graba lo que se ve en WaveViz a un mp4.
// Mientras graba: el audio va a un WAV (desde el procesador) y cada cuadro se dibuja
// a 30 fps sincronizado con el audio y se guarda como JPG en segundo plano.
// Al parar: ffmpeg une todo (y superpone el video cargado en el marco, si hay uno).
class VideoRecorder
{
public:
    enum class State { idle, recording, finishing, encoding, done, failed };
    enum class Format { vertical = 0, horizontal, square };

    struct VideoOverlay
    {
        juce::File file;                      // video del marco (vacío si no hay)
        juce::Rectangle<int> innerRect;       // dónde va dentro del lienzo
        double startOffsetSeconds = 0.0;
    };

    // pass 0 = cuadro completo; pass 1 = solo el marco, fondo transparente
    using RenderFn = std::function<void (juce::Graphics&, juce::Rectangle<int> canvas, int pass)>;

    explicit VideoRecorder (WaveVizProcessor&);
    ~VideoRecorder();

    static juce::Rectangle<int> canvasFor (Format);

    juce::String start (Format, RenderFn, VideoOverlay);
    void stop();
    void tick(); // llamarlo desde el timer del editor

    State getState() const { return state; }
    bool isBusy() const    { return state == State::recording || state == State::finishing || state == State::encoding; }
    juce::String getStatusText() const;
    juce::File getOutputFile() const { return outputFile; }

    // Pide al usuario dónde está ffmpeg si no se encuentra solo.
    void askForFfmpegAndEncode();

private:
    juce::File findFfmpeg();
    juce::StringArray buildArgs (const juce::String& ffmpeg, bool forScript) const;
    void writeScripts() const;
    void launchEncode (const juce::File& ffmpeg);
    void fail (const juce::String& why);

    WaveVizProcessor& proc;
    State state = State::idle;
    Format format = Format::vertical;
    RenderFn render;
    VideoOverlay overlay;

    juce::File sessionDir, framesDir, wavFile, borderFile, outputFile;
    juce::int64 framesSubmitted = 0;
    int droppedWarnings = 0;
    juce::String message;

    juce::ThreadPool pool { 3 };
    std::unique_ptr<juce::ChildProcess> ffmpegProcess;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::PropertiesFile settings;

    static constexpr int fps = 30;
};
