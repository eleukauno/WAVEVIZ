#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

// Recuadro transparente que flota encima de todo. Lo de adentro es lo que se graba.
// El interior es 100% transparente, así los clics pasan a la ventana de abajo (FL, Ableton...).
// Se mueve arrastrando la pestaña de arriba y se agranda desde cualquier borde (proporción fija).
class RecordBox : public juce::Component
{
public:
    RecordBox();
    ~RecordBox() override;

    void setAspect (int w, int h);
    void setRecording (bool shouldRecord, const juce::String& tabText = {});
    void setTabText (const juce::String&);

    // Zona que se graba, en coordenadas de pantalla (lógicas)
    juce::Rectangle<int> getCaptureArea() const;
    void setCaptureArea (juce::Rectangle<int> screenArea);

    std::function<void()> onAreaChanged;

    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    static constexpr int border = 8;
    static constexpr int tabHeight = 28;

private:
    enum Edge { none = 0, left = 1, right = 2, top = 4, bottom = 8 };
    int edgeAt (juce::Point<int> local) const;
    juce::Rectangle<int> localCapture() const;

    double aspect = 16.0 / 9.0;
    bool recording = false;
    juce::String tabText;

    int dragEdges = none;
    bool moving = false;
    juce::Rectangle<int> startCapture;
    juce::Point<int> startMouse;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RecordBox)
};
