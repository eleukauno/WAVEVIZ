#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <memory>

// Efecto "pasa-todo": el audio sale exactamente igual que entra.
// Guarda las últimas ~10 s de audio (L y R) en un buffer circular que cualquier
// ventana de WaveViz puede leer. Así una sola instancia puede mostrar las
// formas de onda de todas las pistas por separado.
class WaveVizProcessor : public juce::AudioProcessor,
                         private juce::Timer
{
public:
    enum Channel { mix = 0, left = 1, right = 2 };

    WaveVizProcessor();
    ~WaveVizProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // Lectura para la interfaz (cualquier hilo de UI, varios lectores a la vez).

    // Min/max por columna de los últimos numSamples, alineado para que el scroll no tiemble.
    void computeColumns (Channel ch, int numSamples, int numCols, float* mins, float* maxs) const;
    // Copia las últimas num muestras (rellena con ceros si todavía no hay tantas).
    void copyLatest (Channel ch, float* dest, int num) const;

    double getCurrentSampleRate() const { return currentSampleRate.load(); }
    bool   isHostPlaying() const        { return hostPlaying.load(); }
    double getHostTimeSeconds() const   { return hostTimeSeconds.load(); }

    // 0..1, sube con cada golpe de graves (kick/808). Para el modo reactivo.
    float getKickLevel() const;

    // Graba la salida de esta pista a WAV (para el exportador de video).
    bool startAudioRecording (const juce::File& wavFile);
    void stopAudioRecording();
    juce::int64 getRecordedSamples() const { return recordedSamples.load(); }

    juce::String getTrackName() const;
    void setTrackName (const juce::String&);
    juce::Colour getTrackColour() const;

    static constexpr int ringSize = 1 << 19; // ~11.8 s a 44.1 kHz
    static juce::Colour colourForIndex (int i);
    static constexpr int customColourIndex = 9;

    juce::AudioProcessorValueTreeState apvts;
    const int instanceNumber;

private:
    float sampleAt (Channel ch, juce::uint64 absoluteIndex) const;

    std::unique_ptr<float[]> ringL, ringR;

    // Picos pre-calculados cada 32 muestras (mix, L, R) para dibujar ventanas largas sin costo.
    static constexpr int peakBlock = 32;
    static constexpr int peakRingSize = ringSize / peakBlock;
    std::unique_ptr<float[]> peakMin[3], peakMax[3];
    float accMin[3] {}, accMax[3] {};
    std::atomic<juce::uint64> written { 0 };

    juce::IIRFilter kickFilter;
    float env = 0.0f, envPeak = 1.0e-3f, envAttack = 0.01f, envRelease = 0.999f, peakDecay = 0.9999f;
    std::atomic<float> kickLevel { 0.0f };

    juce::TimeSliceThread writerThread { "WaveViz audio writer" };
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> threadedWriter;
    juce::CriticalSection writerLock;
    juce::AudioFormatWriter::ThreadedWriter* activeWriter = nullptr;
    std::atomic<juce::int64> recordedSamples { 0 };

    // Enlace con WaveViz Recorder (graba el audio cuando la app lo pide)
    void timerCallback() override;
    juce::String linkId;
    bool linkRecording = false;
    std::atomic<double> currentSampleRate { 44100.0 };
    std::atomic<bool> hostPlaying { false };
    std::atomic<double> hostTimeSeconds { 0.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveVizProcessor)
};

//==============================================================================
// Lista de todas las instancias cargadas en el mismo proceso del DAW.
struct WaveVizRegistry
{
    static WaveVizRegistry& get()
    {
        static WaveVizRegistry r;
        return r;
    }

    juce::CriticalSection lock;
    juce::Array<WaveVizProcessor*> instances;
    std::atomic<int> nextNumber { 1 };
};
