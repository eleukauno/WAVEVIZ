#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "RecordBox.h"
#include "CaptureEngine.h"

class ControlPanel : public juce::Component, private juce::Timer
{
public:
    ControlPanel();
    ~ControlPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void applyFormat();
    void exactSize();
    void centreBox();
    void keepBoxOnScreen();
    void toggleRecording();
    void updateInfo();
    juce::Rectangle<int> physicalArea() const;
    juce::Point<int> targetSize() const;
    juce::File outputFolder() const;
    void saveSettings();

    juce::PropertiesFile props;
    RecordBox box;
    CaptureEngine engine;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Label title, formatLabel, fpsLabel, qualityLabel, boxLabel, audioLabel, syncLabel,
                folderLabel, folderPath, encoderLabel, infoLabel, statusLabel, hintLabel;
    juce::ComboBox formatBox, fpsBox, qualityBox;
    juce::ToggleButton showBoxToggle { "Mostrar recuadro" }, audioToggle { "Grabar el audio de WaveViz" };
    juce::TextButton exactButton { "Tamaño exacto" }, centreButton { "Centrar" }, folderButton { "Cambiar..." },
                     openButton { "Abrir carpeta" }, ffmpegButton { "Buscar ffmpeg..." }, recButton { "REC" };
    juce::Slider syncSlider;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ControlPanel)
};
