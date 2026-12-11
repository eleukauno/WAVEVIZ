#include "MediaFrame.h"
#include "Scene.h"

MediaFrame::MediaFrame()
{
    constrainer.setMinimumSize (120, 90);
    constrainer.setMinimumOnscreenAmounts (40, 40, 40, 40);
    addAndMakeVisible (corner);
    corner.setAlwaysOnTop (true);
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

MediaFrame::~MediaFrame() = default;

bool MediaFrame::hasMedia() const
{
    return showingVideo || image.isValid();
}

void MediaFrame::clearMedia()
{
   #if WAVEVIZ_HAS_VIDEO
    if (video != nullptr)
    {
        video->closeVideo();
        removeChildComponent (video.get());
        video.reset();
    }
   #endif
    showingVideo = false;
    image = {};
    mediaFile = juce::File();
    repaint();
}

juce::String MediaFrame::loadFile (const juce::File& file)
{
    clearMedia();

    if (! file.existsAsFile())
        return "No se encontró el archivo: " + file.getFullPathName();

    const auto ext = file.getFileExtension().toLowerCase();
    const bool looksLikeImage = juce::StringArray { ".png", ".jpg", ".jpeg", ".gif", ".bmp" }.contains (ext);

    if (looksLikeImage)
    {
        image = juce::ImageFileFormat::loadFrom (file);
        if (image.isValid())
            mediaFile = file;
        repaint();
        return image.isValid() ? juce::String() : "No se pudo abrir la imagen.";
    }

   #if WAVEVIZ_HAS_VIDEO
    video = std::make_unique<juce::VideoComponent> (false);
    addAndMakeVisible (*video);
    video->setInterceptsMouseClicks (false, false);

    const auto result = video->load (file);
    if (result.failed())
    {
        clearMedia();
        return "No se pudo abrir el video: " + result.getErrorMessage();
    }

    video->setAudioVolume (0.0f); // el sonido ya está en el DAW
    showingVideo = true;
    mediaFile = file;
    resized();
    video->play();
    corner.toFront (false);
    return {};
   #else
    return "Video no soportado en este sistema (solo Windows y macOS). Usá una imagen.";
   #endif
}

void MediaFrame::updateVideo (bool syncToHost, bool hostPlaying, double hostTimeSeconds)
{
   #if WAVEVIZ_HAS_VIDEO
    if (! showingVideo || video == nullptr || ! video->isVideoOpen())
        return;

    const double duration = video->getVideoDuration();
    if (duration <= 0.0)
        return;

    if (! syncToHost)
    {
        // Loop libre
        if (! video->isPlaying() || video->getPlayPosition() >= duration - 0.05)
        {
            video->setPlayPosition (0.0);
            video->play();
        }
        return;
    }

    // Sincronizado con la línea de tiempo del DAW (en loop si el video es más corto)
    const double target = std::fmod (juce::jmax (0.0, hostTimeSeconds), duration);
    const double drift = std::abs (video->getPlayPosition() - target);

    if (hostPlaying)
    {
        if (! video->isPlaying())
        {
            video->setPlayPosition (target);
            video->play();
        }
        else if (drift > 0.2)
        {
            video->setPlayPosition (target);
        }
    }
    else
    {
        if (video->isPlaying())
            video->stop();
        if (drift > 0.04)
            video->setPlayPosition (target);
    }
   #else
    juce::ignoreUnused (syncToHost, hostPlaying, hostTimeSeconds);
   #endif
}

void MediaFrame::resized()
{
    const auto inner = getLocalBounds().reduced (border);
   #if WAVEVIZ_HAS_VIDEO
    if (video != nullptr)
        video->setBounds (inner);
   #endif
    corner.setBounds (getWidth() - 18, getHeight() - 18, 18, 18);

    if (corner.isMouseButtonDown() && onUserMovedOrResized != nullptr)
        onUserMovedOrResized();
}

void MediaFrame::mouseDown (const juce::MouseEvent& e)
{
    dragging = true;
    dragger.startDraggingComponent (this, e);
    toFront (false);
}

void MediaFrame::mouseDrag (const juce::MouseEvent& e)
{
    dragger.dragComponent (this, e, &constrainer);
}

void MediaFrame::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
    if (onUserMovedOrResized != nullptr)
        onUserMovedOrResized();
}

void MediaFrame::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto inner = bounds.reduced ((float) border);

    // Contenido
    g.setColour (juce::Colour (0xff0d0a10));
    g.fillRect (inner);

    if (image.isValid())
    {
        g.drawImage (image, inner, juce::RectanglePlacement::fillDestination);
    }
    else if (! showingVideo)
    {
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText ("Tocá \"Media\" para cargar\nun video o una imagen",
                          inner.toNearestInt().reduced (8), juce::Justification::centred, 3);
    }

    drawFrame (g, bounds.reduced (2.0f), (float) border, glow, glowColour);
}

void MediaFrame::setGlow (float amount, juce::Colour colour)
{
    if (std::abs (amount - glow) < 0.01f && colour == glowColour)
        return;
    glow = amount;
    glowColour = colour;
    repaint();
}

double MediaFrame::getVideoPosition() const
{
   #if WAVEVIZ_HAS_VIDEO
    if (showingVideo && video != nullptr)
        return video->getPlayPosition();
   #endif
    return 0.0;
}

double MediaFrame::getVideoDuration() const
{
   #if WAVEVIZ_HAS_VIDEO
    if (showingVideo && video != nullptr)
        return video->getVideoDuration();
   #endif
    return 0.0;
}

void MediaFrame::drawFrame (juce::Graphics& g, juce::Rectangle<float> r, float b, float glowAmount, juce::Colour glowCol)
{
    Scene::drawOrnamentalFrame (g, r, b, glowAmount, glowCol);
}
