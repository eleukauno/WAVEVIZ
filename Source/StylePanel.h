#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "Scene.h"

// Colores del tema guardados en el estado del plugin (se guardan con el proyecto).
namespace ThemeState
{
    struct Key { const char* id; const char* label; juce::Colour Theme::* member; };
    const std::vector<Key>& keys();

    Theme read (const juce::ValueTree& state, int themeIndex);
    void writePreset (juce::ValueTree& state, const Theme& theme);
    int customIndex(); // índice de "Custom" en el parámetro theme
}

// Botón que muestra un color; al tocarlo abre un selector de color.
class SwatchButton : public juce::Button
{
public:
    SwatchButton (const juce::String& label, std::function<juce::Colour()> getter, std::function<void (juce::Colour)> setter);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    void clicked() override;

private:
    std::function<juce::Colour()> get;
    std::function<void (juce::Colour)> set;
};

class StylePanel : public juce::Component
{
public:
    explicit StylePanel (WaveVizProcessor&);

    int getIdealHeight() const { return idealHeight; }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void setThemeColour (const char* id, juce::Colour);
    void chooseBackground();
    void saveStyle();
    void loadStyle();
    static const juce::StringArray& styleParamIds();

    WaveVizProcessor& proc;
    int idealHeight = 640;

    juce::Label title, themeLabel, colourLabel, frameTitle, frameStyleLabel, frameWidthLabel;
    juce::ComboBox themeBox, colourModeBox, frameStyleBox;
    std::unique_ptr<SwatchButton> frameSwatch;
    juce::Slider frameWidthSlider;
    juce::OwnedArray<SwatchButton> swatches;
    juce::OwnedArray<juce::Label> sliderLabels;
    juce::OwnedArray<juce::Slider> sliders;
    juce::OwnedArray<juce::ToggleButton> toggles;
    juce::TextButton bgButton { "Imagen de fondo..." }, bgClearButton { "Quitar" },
                     saveButton { "Guardar estilo..." }, loadButton { "Cargar estilo..." };
    std::unique_ptr<juce::FileChooser> chooser;

    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<ComboAtt> themeAtt, colourModeAtt, frameStyleAtt;
    std::unique_ptr<SliderAtt> frameWidthAtt;
    juce::OwnedArray<SliderAtt> sliderAtts;
    juce::OwnedArray<ButtonAtt> toggleAtts;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StylePanel)
};
