#include "ControlPanel.h"

using namespace juce;

namespace
{
    const Colour bg      { 0xff141019 };
    const Colour panel   { 0xff1e1926 };
    const Colour textCol { 0xffe6dff0 };
    const Colour dimText { 0xff9a90a8 };
    const Colour accent  { 0xffff4fa3 };
    const Colour recRed  { 0xffef4444 };
    const Colour warn    { 0xfffbbf24 };

    PropertiesFile::Options propsOptions()
    {
        PropertiesFile::Options o;
        o.applicationName = "WaveViz Recorder UI";
        o.filenameSuffix = ".settings";
        o.folderName = "WaveViz Recorder";
        o.osxLibrarySubFolder = "Application Support";
        return o;
    }
}

ControlPanel::ControlPanel() : props (propsOptions())
{
    title.setText ("WAVEVIZ RECORDER", dontSendNotification);
    title.setFont (FontOptions (20.0f, Font::bold));
    title.setColour (Label::textColourId, accent);
    addAndMakeVisible (title);

    struct L { Label* l; const char* t; };
    for (auto x : { L { &formatLabel, "Formato" }, L { &fpsLabel, "FPS" }, L { &qualityLabel, "Calidad" },
                    L { &boxLabel, "Recuadro" }, L { &audioLabel, "Audio" }, L { &syncLabel, "Ajuste sync" },
                    L { &folderLabel, "Guardar en" }, L { &encoderLabel, "" }, L { &infoLabel, "" },
                    L { &statusLabel, "" }, L { &hintLabel, "" }, L { &folderPath, "" } })
    {
        x.l->setText (x.t, dontSendNotification);
        x.l->setColour (Label::textColourId, textCol);
        addAndMakeVisible (*x.l);
    }
    for (auto* l : { &encoderLabel, &hintLabel, &folderPath })
    {
        l->setColour (Label::textColourId, dimText);
        l->setFont (FontOptions (12.5f));
    }
    infoLabel.setFont (FontOptions (13.0f));
    statusLabel.setFont (FontOptions (14.0f, Font::bold));
    statusLabel.setJustificationType (Justification::centred);
    folderPath.setMinimumHorizontalScale (0.5f);
    hintLabel.setText ("En el WaveViz del master tocá \"Audio → Recorder\". El audio sale directo de FL, sin pérdida.", dontSendNotification);
    hintLabel.setMinimumHorizontalScale (0.7f);

    auto styleCombo = [this] (ComboBox& c, const StringArray& items)
    {
        c.addItemList (items, 1);
        c.setColour (ComboBox::backgroundColourId, panel.brighter (0.08f));
        c.setColour (ComboBox::outlineColourId, panel.brighter (0.3f));
        addAndMakeVisible (c);
    };
    styleCombo (formatBox, { "Horizontal 1920 x 1080 (YouTube)", "Vertical 1080 x 1920 (Reels / TikTok / Historias)" });
    styleCombo (fpsBox, { "30", "60" });
    styleCombo (qualityBox, { "Alta", "Liviana (para compus lentas)" });

    formatBox.setSelectedItemIndex (props.getIntValue ("format", 0), dontSendNotification);
    fpsBox.setSelectedItemIndex (props.getIntValue ("fps", 0), dontSendNotification);
    qualityBox.setSelectedItemIndex (props.getIntValue ("quality", 0), dontSendNotification);
    formatBox.onChange = [this] { applyFormat(); saveSettings(); };
    fpsBox.onChange = qualityBox.onChange = [this] { saveSettings(); };

    for (auto* t : { &showBoxToggle, &audioToggle })
    {
        t->setColour (ToggleButton::textColourId, textCol);
        t->setColour (ToggleButton::tickColourId, accent);
        addAndMakeVisible (*t);
    }
    showBoxToggle.setToggleState (true, dontSendNotification);
    showBoxToggle.onClick = [this] { box.setVisible (showBoxToggle.getToggleState()); };
    audioToggle.setToggleState (props.getBoolValue ("audio", true), dontSendNotification);
    audioToggle.onClick = [this] { saveSettings(); };

    syncSlider.setSliderStyle (Slider::LinearHorizontal);
    syncSlider.setTextBoxStyle (Slider::TextBoxRight, false, 64, 20);
    syncSlider.setRange (-500.0, 500.0, 5.0);
    syncSlider.setTextValueSuffix (" ms");
    syncSlider.setValue (props.getIntValue ("sync", 0), dontSendNotification);
    syncSlider.setColour (Slider::thumbColourId, accent);
    syncSlider.setColour (Slider::trackColourId, accent.withAlpha (0.5f));
    syncSlider.setTooltip ("Si el audio se escucha antes que la imagen, subilo; si se escucha después, bajalo");
    syncSlider.onValueChange = [this] { saveSettings(); };
    addAndMakeVisible (syncSlider);

    for (auto* b : { &exactButton, &centreButton, &folderButton, &openButton, &ffmpegButton })
    {
        b->setColour (TextButton::buttonColourId, panel.brighter (0.15f));
        b->setColour (TextButton::textColourOffId, textCol);
        addAndMakeVisible (*b);
    }
    exactButton.setTooltip ("Pone el recuadro del tamaño exacto del video (o el más grande que entre en la pantalla)");
    exactButton.onClick = [this] { exactSize(); };
    centreButton.onClick = [this] { centreBox(); };
    openButton.onClick = [this]
    {
        const auto out = engine.getOutputFile();
        if (out.existsAsFile()) out.revealToUser();
        else outputFolder().startAsProcess();
    };
    folderButton.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Carpeta para los videos", outputFolder());
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                              [this] (const FileChooser& fc)
                              {
                                  if (fc.getResult().isDirectory())
                                  {
                                      props.setValue ("folder", fc.getResult().getFullPathName());
                                      props.saveIfNeeded();
                                      updateInfo();
                                  }
                              });
    };
    ffmpegButton.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Elegí ffmpeg", File(),
                                                #if JUCE_WINDOWS
                                                 "ffmpeg.exe"
                                                #else
                                                 "*"
                                                #endif
                                                 );
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                              [this] (const FileChooser& fc) { engine.setFfmpegPath (fc.getResult()); updateInfo(); });
    };

    recButton.setColour (TextButton::buttonColourId, recRed);
    recButton.setColour (TextButton::textColourOffId, Colours::white);
    recButton.onClick = [this] { toggleRecording(); };
    addAndMakeVisible (recButton);

    // Recuadro: donde quedó la última vez
    const auto saved = Rectangle<int>::fromString (props.getValue ("box"));
    if (! saved.isEmpty())
        box.setCaptureArea (saved);
    applyFormat();
    box.onAreaChanged = [this] { updateInfo(); };
    box.setVisible (true);

    setSize (520, 470);
    updateInfo();
    startTimerHz (30);
}

ControlPanel::~ControlPanel()
{
    engine.stop();
    saveSettings();
}

void ControlPanel::saveSettings()
{
    props.setValue ("format", formatBox.getSelectedItemIndex());
    props.setValue ("fps", fpsBox.getSelectedItemIndex());
    props.setValue ("quality", qualityBox.getSelectedItemIndex());
    props.setValue ("audio", audioToggle.getToggleState());
    props.setValue ("sync", (int) syncSlider.getValue());
    props.setValue ("box", box.getCaptureArea().toString());
    props.saveIfNeeded();
}

juce::Point<int> ControlPanel::targetSize() const
{
    return formatBox.getSelectedItemIndex() == 1 ? Point<int> (1080, 1920) : Point<int> (1920, 1080);
}

juce::File ControlPanel::outputFolder() const
{
    const auto saved = props.getValue ("folder");
    if (saved.isNotEmpty() && File::isAbsolutePath (saved))
        return File (saved);
    return File::getSpecialLocation (File::userMoviesDirectory).getChildFile ("WaveViz");
}

juce::Rectangle<int> ControlPanel::physicalArea() const
{
    auto area = Desktop::getInstance().getDisplays().logicalToPhysical (box.getCaptureArea());
   #if JUCE_MAC
    // avfoundation recorta en píxeles de la pantalla principal
    if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = (box.getCaptureArea().toDouble() * d->scale).toNearestInt();
   #endif
    return area.withSize (area.getWidth() & ~1, area.getHeight() & ~1);
}

void ControlPanel::applyFormat()
{
    const auto t = targetSize();
    box.setAspect (t.x, t.y);
    keepBoxOnScreen();
    updateInfo();
}

void ControlPanel::keepBoxOnScreen()
{
    auto a = box.getCaptureArea();
    if (auto* d = Desktop::getInstance().getDisplays().getDisplayForRect (a))
    {
        const auto user = d->userBounds.toNearestInt().reduced (RecordBox::border).withTrimmedTop (RecordBox::tabHeight);
        if (a.getWidth() > user.getWidth() || a.getHeight() > user.getHeight())
        {
            const double k = jmin ((double) user.getWidth() / a.getWidth(), (double) user.getHeight() / a.getHeight());
            a = a.withSizeKeepingCentre (roundToInt (a.getWidth() * k), roundToInt (a.getHeight() * k));
        }
        box.setCaptureArea (a.constrainedWithin (user));
    }
}

void ControlPanel::exactSize()
{
    const auto t = targetSize();
    const auto a = box.getCaptureArea();
    double scale = 1.0;
    if (auto* d = Desktop::getInstance().getDisplays().getDisplayForRect (a))
        scale = d->scale;
    box.setCaptureArea (Rectangle<int> (roundToInt (t.x / scale), roundToInt (t.y / scale)).withCentre (a.getCentre()));
    keepBoxOnScreen();
}

void ControlPanel::centreBox()
{
    const auto a = box.getCaptureArea();
    if (auto* d = Desktop::getInstance().getDisplays().getDisplayForRect (a))
        box.setCaptureArea (a.withCentre (d->userBounds.toNearestInt().getCentre()));
    keepBoxOnScreen();
}

void ControlPanel::updateInfo()
{
    const auto p = physicalArea();
    const auto t = targetSize();
    const double k = (double) t.x / jmax (1, p.getWidth());

    String info;
    info << "Zona real: " << p.getWidth() << " x " << p.getHeight() << " px  ->  video " << t.x << " x " << t.y;
    if (k > 1.05)
    {
        info << "  (se agranda x" << String (k, 1) << ": agrandá el recuadro para más nitidez)";
        infoLabel.setColour (Label::textColourId, warn);
    }
    else
    {
        info << "  (máxima calidad)";
        infoLabel.setColour (Label::textColourId, Colour (0xff86efac));
    }
    infoLabel.setText (info, dontSendNotification);
    infoLabel.setMinimumHorizontalScale (0.6f);

    folderPath.setText (outputFolder().getFullPathName(), dontSendNotification);

    if (! engine.hasFfmpeg())
        encoderLabel.setText ("Falta ffmpeg: tocá \"Buscar ffmpeg...\" (o instalalo: winget install ffmpeg / brew install ffmpeg)", dontSendNotification);
    else
        encoderLabel.setText ("Codificador: " + engine.getEncoderDescription(), dontSendNotification);
    ffmpegButton.setVisible (! engine.hasFfmpeg());
}

void ControlPanel::toggleRecording()
{
    if (engine.getState() == CaptureEngine::State::recording)
    {
        engine.stop();
        return;
    }
    if (engine.isBusy())
        return;

    keepBoxOnScreen();

    CaptureEngine::Settings s;
    s.physicalArea = physicalArea();
    const auto t = targetSize();
    s.targetW = t.x;
    s.targetH = t.y;
    s.fps = fpsBox.getSelectedItemIndex() == 1 ? 60 : 30;
    s.highQuality = qualityBox.getSelectedItemIndex() == 0;
    s.withAudio = audioToggle.getToggleState();
    s.syncMs = (int) syncSlider.getValue();
    s.outputFolder = outputFolder();

    const auto error = engine.start (s);
    if (error.isNotEmpty())
        AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "WaveViz Recorder", error);
    saveSettings();
}

void ControlPanel::timerCallback()
{
    engine.tick();

    const auto st = engine.getState();
    const bool recording = st == CaptureEngine::State::recording;

    for (auto* c : std::initializer_list<Component*> { &formatBox, &fpsBox, &qualityBox, &audioToggle,
                                                       &exactButton, &centreButton, &folderButton })
        c->setEnabled (! engine.isBusy());

    recButton.setEnabled (st != CaptureEngine::State::stopping && st != CaptureEngine::State::muxing);
    recButton.setButtonText (recording ? "STOP" : "REC");

    String tab;
    if (recording)
    {
        const int secs = (int) engine.getElapsedSeconds();
        tab = String::formatted ("REC  %02d:%02d", secs / 60, secs % 60);
        statusLabel.setText (tab + (engine.gotAudio() || ! audioToggle.getToggleState() ? String() : "  ·  esperando audio de WaveViz"),
                             dontSendNotification);
        if (engine.getMessage().contains ("SIN audio"))
            statusLabel.setText (tab + "  ·  " + engine.getMessage(), dontSendNotification);
    }
    else
    {
        const auto t = targetSize();
        tab = String (t.x) + " x " + String (t.y) + "  ·  arrastrá para mover, bordes para agrandar";
        statusLabel.setText (engine.getMessage(), dontSendNotification);
    }
    statusLabel.setColour (Label::textColourId, st == CaptureEngine::State::failed ? warn : (recording ? recRed : textCol));
    box.setRecording (recording, tab);

    openButton.setVisible (st == CaptureEngine::State::done || st == CaptureEngine::State::failed);

    static int slow = 0;
    if (++slow % 15 == 0)
        updateInfo();
}

void ControlPanel::paint (Graphics& g)
{
    g.fillAll (bg);
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().reduced (10).withTrimmedTop (44).toFloat(), 8.0f);
}

void ControlPanel::resized()
{
    auto area = getLocalBounds().reduced (12);
    title.setBounds (area.removeFromTop (34));
    area.removeFromTop (8);
    area = area.reduced (10, 6);

    const int rowH = 30, labelW = 92;
    auto row = [&] (Label& l) { auto r = area.removeFromTop (rowH); l.setBounds (r.removeFromLeft (labelW)); return r; };

    formatBox.setBounds (row (formatLabel).reduced (0, 3));
    auto r = row (fpsLabel);
    fpsBox.setBounds (r.removeFromLeft (80).reduced (0, 3));
    r.removeFromLeft (16);
    qualityLabel.setBounds (r.removeFromLeft (64));
    qualityBox.setBounds (r.reduced (0, 3));

    r = row (boxLabel);
    showBoxToggle.setBounds (r.removeFromLeft (150));
    exactButton.setBounds (r.removeFromLeft (120).reduced (2, 3));
    centreButton.setBounds (r.removeFromLeft (80).reduced (2, 3));
    infoLabel.setBounds (area.removeFromTop (22));
    area.removeFromTop (6);

    audioToggle.setBounds (row (audioLabel));
    hintLabel.setBounds (area.removeFromTop (20).withTrimmedLeft (labelW));
    syncSlider.setBounds (row (syncLabel));
    area.removeFromTop (4);

    r = row (folderLabel);
    folderButton.setBounds (r.removeFromRight (96).reduced (2, 3));
    folderPath.setBounds (r);
    r = area.removeFromTop (24);
    ffmpegButton.setBounds (r.removeFromRight (130).reduced (2, 1));
    encoderLabel.setBounds (r);

    area.removeFromTop (8);
    auto bottom = area.removeFromBottom (54);
    openButton.setBounds (bottom.removeFromRight (120).reduced (4, 10));
    recButton.setBounds (bottom.removeFromLeft (120).reduced (4, 4));
    statusLabel.setBounds (bottom);
}
