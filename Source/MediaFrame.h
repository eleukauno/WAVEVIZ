#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_video/juce_video.h>
#include "Scene.h"

#ifndef WAVEVIZ_HAS_VIDEO
 #if JUCE_MAC || JUCE_WINDOWS
  #define WAVEVIZ_HAS_VIDEO 1
 #else
  #define WAVEVIZ_HAS_VIDEO 0
 #endif
#endif

// Marco ornamentado flotante que muestra un video o una imagen.
// Se arrastra desde el borde y se agranda/achica desde la esquina inferior derecha.
class MediaFrame : public juce::Component
{
public:
    MediaFrame();
    ~MediaFrame() override;

    // Devuelve un mensaje de error vacío si cargó bien.
    juce::String loadFile (const juce::File& file);
    void clearMedia();
    bool hasMedia() const;
    bool isVideo() const { return showingVideo; }

    // Lo llama el editor ~30 veces por segundo.
    void updateVideo (bool syncToHost, bool hostPlaying, double hostTimeSeconds);

    std::function<void()> onUserMovedOrResized;

    // Estilo del marco (incluye el brillo del modo reactivo)
    void setLook (const Scene::FrameLook&);
    const Scene::FrameLook& getLook() const { return look; }
    int getBorder() const { return juce::roundToInt (Scene::frameBorder (look, 1.0f)); }
    bool isUserInteracting() const { return dragging || corner.isMouseButtonDown(); }

    const juce::Image& getImage() const     { return image; }
    juce::File getMediaFile() const         { return mediaFile; }
    double getVideoPosition() const;
    double getVideoDuration() const;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Image image;
    juce::File mediaFile;
    Scene::FrameLook look;
    bool showingVideo = false;
   #if WAVEVIZ_HAS_VIDEO
    std::unique_ptr<juce::VideoComponent> video;
   #endif

    juce::ComponentDragger dragger;
    juce::ComponentBoundsConstrainer constrainer;
    juce::ResizableCornerComponent corner { this, &constrainer };
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MediaFrame)
};
