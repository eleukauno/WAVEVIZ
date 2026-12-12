#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Scene.h"
#include "RecorderLink.h"

static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode",
                                                        StringArray { "Scroll", "Oscilloscope", "Spectrum bars", "Spectrum curve",
                                                                      "Circle bars", "Circle wave", "Vectorscope", "Spectrogram" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "layout", 1 }, "Layout",
                                                        StringArray { "This track", "L / R split",
                                                                      "All tracks (separate)", "All tracks (overlay)" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "window", 1 }, "Time Window",
                                                       NormalisableRange<float> (0.25f, 10.0f, 0.01f, 0.5f), 2.0f,
                                                       AudioParameterFloatAttributes().withLabel ("s")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "zoom", 1 }, "Vertical Zoom",
                                                       NormalisableRange<float> (0.5f, 8.0f, 0.01f, 0.5f), 1.0f,
                                                       AudioParameterFloatAttributes().withLabel ("x")));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "color", 1 }, "Color",
                                                        StringArray { "Pink", "Cyan", "Magenta", "Lime", "Orange", "White",
                                                                      "Red", "Purple", "Gold", "Custom" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "freeze", 1 }, "Freeze", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "videosync", 1 }, "Video Sync", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "reactfx", 1 }, "React FX",
                                                        StringArray { "Off", "Pulse", "Shake", "Pulse + Shake" }, 1));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "react", 1 }, "React Amount",
                                                       NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));

    // Estilo
    StringArray themes;
    for (auto& t : Theme::presets())
        themes.add (t.name);
    themes.add ("Custom");
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "theme", 1 }, "Theme", themes, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "colourmode", 1 }, "Colour Mode",
                                                        StringArray { "Track colour", "Theme gradient", "Rainbow" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "glow", 1 }, "Glow",
                                                       NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "thickness", 1 }, "Line Thickness",
                                                       NormalisableRange<float> (0.5f, 4.0f, 0.01f, 0.6f), 1.0f));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "bars", 1 }, "Bars", 16, 160, 64));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "smooth", 1 }, "Smoothing",
                                                       NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "mirror", 1 }, "Mirror", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "grid", 1 }, "Grid", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "labels", 1 }, "Labels", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "boxes", 1 }, "Lane Boxes", true));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "bgopacity", 1 }, "Background Opacity",
                                                       NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.6f));

    // Vista y marco del video/imagen
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "view", 1 }, "View",
                                                        StringArray { "Visual + Media", "Visual only", "Media only" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "framestyle", 1 }, "Frame Style",
                                                        StringArray { "Ornamental", "Lines", "Double line", "Corners", "Neon", "None" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "framewidth", 1 }, "Frame Width",
                                                       NormalisableRange<float> (1.0f, 24.0f, 0.5f, 0.6f), 3.0f,
                                                       AudioParameterFloatAttributes().withLabel ("px")));
    return layout;
}

juce::Colour WaveVizProcessor::colourForIndex (int i)
{
    switch (i)
    {
        case 1:  return juce::Colour (0xff22d3ee);
        case 2:  return juce::Colour (0xffc026d3);
        case 3:  return juce::Colour (0xffa3e635);
        case 4:  return juce::Colour (0xfffb923c);
        case 5:  return juce::Colour (0xfff1f5f9);
        case 6:  return juce::Colour (0xffef4444);
        case 7:  return juce::Colour (0xff8b5cf6);
        case 8:  return juce::Colour (0xfffacc15);
        default: return juce::Colour (0xffff4fa3);
    }
}

WaveVizProcessor::WaveVizProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout()),
      instanceNumber (WaveVizRegistry::get().nextNumber.fetch_add (1)),
      ringL (new float[(size_t) ringSize]()),
      ringR (new float[(size_t) ringSize]())
{
    for (int c = 0; c < 3; ++c)
    {
        peakMin[c].reset (new float[(size_t) peakRingSize]());
        peakMax[c].reset (new float[(size_t) peakRingSize]());
    }

    auto& reg = WaveVizRegistry::get();
    {
        const juce::ScopedLock sl (reg.lock);
        reg.instances.add (this);
    }
    startTimer (100);
}

WaveVizProcessor::~WaveVizProcessor()
{
    stopTimer();
    if (linkRecording)
        RecorderLink::write (RecorderLink::ackFile(), "stopped\n" + linkId);
    stopAudioRecording();
    writerThread.stopThread (2000);

    auto& reg = WaveVizRegistry::get();
    const juce::ScopedLock sl (reg.lock);
    reg.instances.removeAllInstancesOf (this);
}

void WaveVizProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate.store (sampleRate);
    kickFilter.setCoefficients (juce::IIRCoefficients::makeLowPass (sampleRate, 150.0, 0.8));
    kickFilter.reset();
    envAttack  = (float) (1.0 - std::exp (-1.0 / (0.002 * sampleRate)));
    envRelease = (float) std::exp (-1.0 / (0.15 * sampleRate));
    peakDecay  = (float) std::exp (-1.0 / (3.0 * sampleRate));
}

bool WaveVizProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void WaveVizProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            hostPlaying.store (pos->getIsPlaying());
            if (auto t = pos->getTimeInSeconds())
                hostTimeSeconds.store (*t);
        }
    }

    const int n = buffer.getNumSamples();
    if (n <= 0 || numIn <= 0)
        return;

    const float* l = buffer.getReadPointer (0);
    const float* r = numIn > 1 ? buffer.getReadPointer (1) : l;

    // Sin locks ni allocations: escribimos y avanzamos el contador.
    auto w = written.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        const auto abs = w + (juce::uint64) i;
        const auto idx = (size_t) (abs & (juce::uint64) (ringSize - 1));
        ringL[idx] = l[i];
        ringR[idx] = r[i];

        const float v[3] = { 0.5f * (l[i] + r[i]), l[i], r[i] };
        const bool first = (abs % peakBlock) == 0;
        for (int c = 0; c < 3; ++c)
        {
            accMin[c] = first ? v[c] : juce::jmin (accMin[c], v[c]);
            accMax[c] = first ? v[c] : juce::jmax (accMax[c], v[c]);
        }

        if ((abs + 1) % peakBlock == 0)
        {
            const auto p = (size_t) ((abs / peakBlock) & (juce::uint64) (peakRingSize - 1));
            for (int c = 0; c < 3; ++c)
            {
                peakMin[c][p] = accMin[c];
                peakMax[c][p] = accMax[c];
            }
        }
    }
    written.store (w + (juce::uint64) n, std::memory_order_release);

    // Detector de golpes (kick): graves filtrados -> envolvente -> normalizado por el pico reciente
    for (int i = 0; i < n; ++i)
    {
        const float x = std::abs (kickFilter.processSingleSampleRaw (0.5f * (l[i] + r[i])));
        env = x > env ? env + (x - env) * envAttack : env * envRelease;
        envPeak = juce::jmax (env, envPeak * peakDecay, 1.0e-3f);
    }
    const float norm = env / envPeak;
    kickLevel.store (juce::jlimit (0.0f, 1.0f, (norm - 0.3f) / 0.7f), std::memory_order_relaxed);

    // Grabación de audio (el hilo de escritura hace el trabajo pesado)
    const juce::ScopedLock sl (writerLock);
    if (activeWriter != nullptr)
    {
        const float* chans[2] = { l, r };
        activeWriter->write (chans, n);
        recordedSamples.fetch_add (n);
    }
}

bool WaveVizProcessor::startAudioRecording (const juce::File& wavFile)
{
    stopAudioRecording();
    wavFile.deleteFile();

    std::unique_ptr<juce::OutputStream> stream (wavFile.createOutputStream().release());
    if (stream == nullptr)
        return false;

    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions{}
                                                  .withSampleRate (getCurrentSampleRate())
                                                  .withNumChannels (2)
                                                  .withBitsPerSample (24));
    if (writer == nullptr)
        return false;

    writerThread.startThread();
    threadedWriter = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (writer.release(), writerThread, 32768);

    recordedSamples.store (0);
    const juce::ScopedLock sl (writerLock);
    activeWriter = threadedWriter.get();
    return true;
}

void WaveVizProcessor::stopAudioRecording()
{
    {
        const juce::ScopedLock sl (writerLock);
        activeWriter = nullptr;
    }
    threadedWriter.reset(); // escribe lo pendiente y cierra el archivo
}

void WaveVizProcessor::timerCallback()
{
    const bool enabled = (bool) apvts.state.getProperty ("recAudio", false);
    if (! enabled && ! linkRecording)
        return;

    const auto cmd = RecorderLink::readLines (RecorderLink::controlFile());
    if (cmd.size() < 2)
        return;

    if (cmd[0] == "start" && cmd.size() >= 4 && enabled && ! linkRecording && cmd[1] != linkId)
    {
        linkId = cmd[1];

        // Ignorar pedidos viejos (por ejemplo, si el Recorder se cerró de golpe)
        if (std::abs (juce::Time::currentTimeMillis() - cmd[3].getLargeIntValue()) > 10000)
            return;

        // Si otra instancia ya lo tomó, no grabamos dos veces
        const auto ack = RecorderLink::readLines (RecorderLink::ackFile());
        if (ack.size() >= 2 && ack[0] == "started" && ack[1] == linkId)
            return;

        if (startAudioRecording (juce::File (cmd[2])))
        {
            linkRecording = true;
            RecorderLink::write (RecorderLink::ackFile(),
                                 "started\n" + linkId + "\n" + juce::String (juce::Time::currentTimeMillis()));
        }
    }
    else if (cmd[0] == "stop" && linkRecording && cmd[1] == linkId)
    {
        stopAudioRecording();
        linkRecording = false;
        RecorderLink::write (RecorderLink::ackFile(), "stopped\n" + linkId);
    }
}

float WaveVizProcessor::getKickLevel() const
{
    return kickLevel.load (std::memory_order_relaxed);
}

float WaveVizProcessor::sampleAt (Channel ch, juce::uint64 absoluteIndex) const
{
    const auto idx = (size_t) (absoluteIndex & (juce::uint64) (ringSize - 1));
    switch (ch)
    {
        case left:  return ringL[idx];
        case right: return ringR[idx];
        default:    return 0.5f * (ringL[idx] + ringR[idx]);
    }
}

void WaveVizProcessor::computeColumns (Channel ch, int numSamples, int numCols, float* mins, float* maxs) const
{
    if (numCols <= 0)
        return;

    numSamples = juce::jlimit (numCols, ringSize - 8192, numSamples);
    const double spc = (double) numSamples / numCols;
    const auto w = written.load (std::memory_order_acquire);

    // Alinear el final a múltiplos de "muestras por columna" => scroll estable
    const auto step = (juce::uint64) juce::jmax (1.0, std::floor (spc));
    const auto end = (w / step) * step;
    const double startD = (double) end - spc * numCols;

    if (spc >= 2.0 * peakBlock)
    {
        // Ventanas largas: usamos los picos de a 32 muestras
        const auto completeBlocks = w / peakBlock;
        const auto c0 = (int) ch;
        for (int c = 0; c < numCols; ++c)
        {
            const double a = (startD + spc * c) / peakBlock;
            const double b = a + spc / peakBlock;
            float lo = 0.0f, hi = 0.0f;
            bool any = false;

            for (auto blk = (juce::int64) std::floor (a); blk < (juce::int64) std::floor (b); ++blk)
            {
                if (blk < 0 || (juce::uint64) blk >= completeBlocks
                    || (juce::uint64) blk + (juce::uint64) peakRingSize - 2 < completeBlocks)
                    continue;

                const auto p = (size_t) ((juce::uint64) blk & (juce::uint64) (peakRingSize - 1));
                if (! any) { lo = peakMin[c0][p]; hi = peakMax[c0][p]; any = true; }
                else       { lo = juce::jmin (lo, peakMin[c0][p]); hi = juce::jmax (hi, peakMax[c0][p]); }
            }
            mins[c] = lo;
            maxs[c] = hi;
        }
        return;
    }

    for (int c = 0; c < numCols; ++c)
    {
        const double a = startD + spc * c;
        const double b = a + spc;
        float lo = 0.0f, hi = 0.0f;
        bool any = false;

        for (auto s = (juce::int64) std::ceil (a); s < (juce::int64) std::ceil (b); ++s)
        {
            if (s < 0 || (juce::uint64) s + (juce::uint64) ringSize < w)
                continue; // todavía no hay audio, o ya se sobrescribió

            const float v = sampleAt (ch, (juce::uint64) s);
            if (! any) { lo = hi = v; any = true; }
            else       { lo = juce::jmin (lo, v); hi = juce::jmax (hi, v); }
        }
        mins[c] = lo;
        maxs[c] = hi;
    }
}

void WaveVizProcessor::copyLatest (Channel ch, float* dest, int num) const
{
    num = juce::jmin (num, ringSize - 8192);
    const auto w = written.load (std::memory_order_acquire);
    for (int i = 0; i < num; ++i)
    {
        const auto back = (juce::uint64) (num - i);
        dest[i] = back <= w ? sampleAt (ch, w - back) : 0.0f;
    }
}

juce::String WaveVizProcessor::getTrackName() const
{
    auto name = apvts.state.getProperty ("trackName").toString();
    return name.isNotEmpty() ? name : "Track " + juce::String (instanceNumber);
}

void WaveVizProcessor::setTrackName (const juce::String& name)
{
    apvts.state.setProperty ("trackName", name, nullptr);
}

juce::Colour WaveVizProcessor::getTrackColour() const
{
    const int idx = (int) apvts.getRawParameterValue ("color")->load();
    if (idx == customColourIndex)
        return juce::Colour::fromString (apvts.state.getProperty ("trackColour", "ffff4fa3").toString());
    return colourForIndex (idx);
}

juce::AudioProcessorEditor* WaveVizProcessor::createEditor()
{
    return new WaveVizEditor (*this);
}

void WaveVizProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void WaveVizProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WaveVizProcessor();
}
