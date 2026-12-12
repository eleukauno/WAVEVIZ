#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

// Graba una zona de la pantalla con ffmpeg (en otro proceso, así no carga al DAW)
// y al terminar le suma el audio que grabó WaveViz desde el master.
class CaptureEngine : private juce::Thread
{
public:
    enum class State { idle, recording, stopping, muxing, done, failed };

    struct Settings
    {
        juce::Rectangle<int> physicalArea;   // píxeles reales de pantalla
        int targetW = 1920, targetH = 1080;
        int fps = 30;
        bool highQuality = true;
        bool withAudio = true;
        int syncMs = 0;
        juce::File outputFolder;
    };

    CaptureEngine();
    ~CaptureEngine() override;

    // ffmpeg
    juce::String getFfmpeg() const               { return ffmpeg; }
    void setFfmpegPath (const juce::File&);
    bool hasFfmpeg() const                       { return ffmpeg.isNotEmpty(); }
    juce::String getEncoderDescription() const;
    bool isDetectingEncoder() const              { return isThreadRunning(); }

    juce::String start (const Settings&);
    void stop();
    void tick();   // llamar seguido (timer de la interfaz)

    State getState() const              { return state; }
    bool isBusy() const                 { return state == State::recording || state == State::stopping || state == State::muxing; }
    double getElapsedSeconds() const;
    juce::String getMessage() const     { return message; }
    juce::File getOutputFile() const    { return outputFile; }
    bool gotAudio() const               { return audioStartMs > 0; }

private:
    void run() override;   // detecta el codificador por GPU en segundo plano
    juce::String locateFfmpeg();
    juce::StringArray encoderArgs (bool high) const;
    void launchMux();
    void fail (const juce::String&);

    juce::String ffmpeg;
    juce::String encoder { "libx264" };
    juce::PropertiesFile props;

    State state = State::idle;
    Settings settings;
    juce::String linkId, message;
    juce::File partsDir, videoFile, wavFile, outputFile;
    std::unique_ptr<juce::ChildProcess> capture, mux;
    juce::int64 launchMs = 0, videoStartMs = 0, audioStartMs = 0, stopMs = 0;
    bool audioStopped = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CaptureEngine)
};
