#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "MediaFrame.h"
#include "Scene.h"
#include "Recorder.h"
#include "StylePanel.h"

class WaveformView : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::vector<WaveLane> lanes;
    SceneStyle style;
    std::function<void()> onDoubleClick;

    void paint (juce::Graphics& g) override
    {
        g.fillAll (style.theme.bg);
        Scene::paintAll (g, getLocalBounds().toFloat(), lanes, style);
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (onDoubleClick != nullptr)
            onDoubleClick();
    }
};

class WaveVizEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit WaveVizEditor (WaveVizProcessor&);
    ~WaveVizEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateStyle();
    void gatherLanes();
    void fillLane (WaveLane&, const WaveVizProcessor&, WaveVizProcessor::Channel, int width);
    void updateSpectrogram (WaveLane&);
    void updateReactive();
    void refreshReactSources();
    const WaveVizProcessor* findReactSource() const;
    juce::Colour accentColour() const;

    void chooseMedia();
    void loadMedia (const juce::File&);
    void placeFrameFromState();
    void storeFrameInState();
    void setCleanMode (bool);
    juce::Array<juce::Component*> controls();

    void toggleRecording();
    juce::Rectangle<float> exportFrameRect (juce::Rectangle<int> canvas, bool withReaction) const;
    juce::Rectangle<float> applyReaction (juce::Rectangle<float> base) const;
    void renderExport (juce::Graphics&, juce::Rectangle<int> canvas, int pass);

    WaveVizProcessor& proc;
    WaveformView view;
    MediaFrame frame;
    SpectrumAnalyzer analyzer;
    VideoRecorder recorder;
    StylePanel stylePanel;
    juce::Viewport styleViewport;
    std::vector<float> scratch, scratch2;
    std::map<juce::String, juce::Image> spectrograms;

    juce::Rectangle<int> baseFrameBounds;
    float reactLevel = 0.0f, pulse = 0.0f, shakeX = 0.0f, shakeY = 0.0f;
    juce::Random rng;
    juce::StringArray reactSourceNames;
    int tickCount = 0, lastTheme = -1;
    bool cleanMode = false;
    juce::String loadedBgPath;
    juce::Image bgImage;

    juce::TextEditor nameEditor;
    juce::ComboBox modeBox, layoutBox, colourBox, reactFxBox, reactSourceBox, formatBox;
    juce::Slider windowSlider, zoomSlider, reactSlider;
    juce::Label windowLabel, zoomLabel, reactLabel, statusLabel;
    juce::ToggleButton freezeButton { "Freeze" }, syncButton { "Sync video" }, showFrameButton { "Marco" };
    juce::TextButton mediaButton { "Media..." }, clearMediaButton { "Quitar" }, recButton { "REC" },
                     styleButton { "Estilo" }, cleanButton { "Limpio" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tooltips { this, 600 };

    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<ComboAtt> modeAtt, layoutAtt, colourAtt, reactFxAtt;
    std::unique_ptr<SliderAtt> windowAtt, zoomAtt, reactAtt;
    std::unique_ptr<ButtonAtt> freezeAtt, syncAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveVizEditor)
};
