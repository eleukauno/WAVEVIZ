#include "PluginEditor.h"

namespace
{
    const juce::Colour panelCol { 0xff1b1722 };
    const juce::Colour recRed   { 0xffef4444 };

    float param (juce::AudioProcessorValueTreeState& s, const char* id)
    {
        return s.getRawParameterValue (id)->load();
    }
}

//==============================================================================
WaveVizEditor::WaveVizEditor (WaveVizProcessor& p)
    : AudioProcessorEditor (&p), proc (p), recorder (p), stylePanel (p)
{
    scratch.resize ((size_t) WaveVizProcessor::ringSize);
    scratch2.resize ((size_t) WaveVizProcessor::ringSize);

    addAndMakeVisible (view);
    addAndMakeVisible (frame);
    view.onDoubleClick = [this] { if (cleanMode) setCleanMode (false); };
    view.setTooltip ("Doble clic para salir del modo Limpio");

    styleViewport.setViewedComponent (&stylePanel, false);
    styleViewport.setScrollBarsShown (true, false);
    styleViewport.setScrollBarThickness (8);
    addChildComponent (styleViewport);

    auto styleCombo = [this] (juce::ComboBox& c, const juce::StringArray& items)
    {
        c.addItemList (items, 1);
        c.setColour (juce::ComboBox::backgroundColourId, panelCol.brighter (0.08f));
        c.setColour (juce::ComboBox::outlineColourId, Scene::grid);
        addAndMakeVisible (c);
    };
    styleCombo (modeBox,    { "Scroll", "Oscilloscope", "Spectrum bars", "Spectrum curve",
                              "Circle bars", "Circle wave", "Vectorscope", "Spectrogram" });
    styleCombo (layoutBox,  { "This track", "L / R split", "All tracks (separate)", "All tracks (overlay)" });
    styleCombo (colourBox,  { "Pink", "Cyan", "Magenta", "Lime", "Orange", "White", "Red", "Purple", "Gold", "Custom" });
    styleCombo (reactFxBox, { "Off", "Pulse", "Shake", "Pulse + Shake" });
    styleCombo (reactSourceBox, {});
    styleCombo (formatBox,  { "Vertical 9:16", "Horizontal 16:9", "Cuadrado 1:1" });
    colourBox.setTooltip ("Color de esta pista. 'Custom' usa el color elegido en Estilo > Pista");

    reactSourceBox.setTooltip ("Qué pista hace reaccionar al marco (ideal: la del kick o el 808)");
    reactSourceBox.onChange = [this]
    {
        const int idx = reactSourceBox.getSelectedItemIndex();
        proc.apvts.state.setProperty ("reactSource", idx <= 0 ? juce::String() : reactSourceNames[idx], nullptr);
    };
    refreshReactSources();

    formatBox.setSelectedItemIndex ((int) proc.apvts.state.getProperty ("exportFormat", 0), juce::dontSendNotification);
    formatBox.onChange = [this] { proc.apvts.state.setProperty ("exportFormat", formatBox.getSelectedItemIndex(), nullptr); };

    nameEditor.setText (proc.getTrackName(), false);
    nameEditor.setJustification (juce::Justification::centredLeft);
    nameEditor.setColour (juce::TextEditor::backgroundColourId, panelCol.brighter (0.08f));
    nameEditor.setColour (juce::TextEditor::outlineColourId, Scene::grid);
    nameEditor.setTooltip ("Nombre de esta pista (se ve en los modos All tracks)");
    nameEditor.onTextChange = [this] { proc.setTrackName (nameEditor.getText().trim()); };
    addAndMakeVisible (nameEditor);

    for (auto* s : { &windowSlider, &zoomSlider, &reactSlider })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 50, 20);
        s->setColour (juce::Slider::thumbColourId, Scene::accent);
        s->setColour (juce::Slider::trackColourId, Scene::accent.withAlpha (0.5f));
        addAndMakeVisible (*s);
    }
    windowLabel.setText ("Tiempo", juce::dontSendNotification);
    zoomLabel.setText ("Zoom", juce::dontSendNotification);
    reactLabel.setText ("Reacción", juce::dontSendNotification);
    for (auto* l : { &windowLabel, &zoomLabel, &reactLabel, &statusLabel })
    {
        l->setColour (juce::Label::textColourId, Scene::text);
        addAndMakeVisible (*l);
    }
    statusLabel.setFont (juce::FontOptions (12.0f));
    statusLabel.setMinimumHorizontalScale (0.6f);

    for (auto* b : { &freezeButton, &syncButton, &showFrameButton })
    {
        b->setColour (juce::ToggleButton::textColourId, Scene::text);
        b->setColour (juce::ToggleButton::tickColourId, Scene::accent);
        addAndMakeVisible (*b);
    }
    syncButton.setTooltip ("El video sigue la línea de tiempo del DAW (play/stop/posición)");

    showFrameButton.setToggleState ((bool) proc.apvts.state.getProperty ("frameVisible", true), juce::dontSendNotification);
    showFrameButton.onClick = [this]
    {
        proc.apvts.state.setProperty ("frameVisible", showFrameButton.getToggleState(), nullptr);
        frame.setVisible (showFrameButton.getToggleState());
    };
    frame.setVisible (showFrameButton.getToggleState());

    for (auto* b : { &mediaButton, &clearMediaButton, &recButton, &styleButton, &cleanButton })
    {
        b->setColour (juce::TextButton::buttonColourId, panelCol.brighter (0.12f));
        b->setColour (juce::TextButton::textColourOffId, Scene::text);
        addAndMakeVisible (*b);
    }
    recButton.setColour (juce::TextButton::textColourOffId, recRed);
    recButton.setTooltip ("Graba lo que se ve + el audio de esta pista a mp4 (poné WaveViz en el master)");
    recButton.onClick = [this] { toggleRecording(); };

    styleButton.setClickingTogglesState (true);
    styleButton.setColour (juce::TextButton::buttonOnColourId, Scene::accent);
    styleButton.setToggleState ((bool) proc.apvts.state.getProperty ("panelVisible", true), juce::dontSendNotification);
    styleButton.setTooltip ("Temas, colores, brillo, grosor, espejo, imagen de fondo...");
    styleButton.onClick = [this]
    {
        proc.apvts.state.setProperty ("panelVisible", styleButton.getToggleState(), nullptr);
        resized();
    };

    cleanButton.setTooltip ("Oculta todos los controles (para grabar pantalla). Doble clic en la visual para volver");
    cleanButton.onClick = [this] { setCleanMode (true); };

    mediaButton.onClick = [this] { chooseMedia(); };
    clearMediaButton.onClick = [this]
    {
        frame.clearMedia();
        proc.apvts.state.setProperty ("mediaPath", "", nullptr);
    };

    frame.onUserMovedOrResized = [this] { storeFrameInState(); };

    modeAtt    = std::make_unique<ComboAtt>  (proc.apvts, "mode",      modeBox);
    layoutAtt  = std::make_unique<ComboAtt>  (proc.apvts, "layout",    layoutBox);
    colourAtt  = std::make_unique<ComboAtt>  (proc.apvts, "color",     colourBox);
    reactFxAtt = std::make_unique<ComboAtt>  (proc.apvts, "reactfx",   reactFxBox);
    windowAtt  = std::make_unique<SliderAtt> (proc.apvts, "window",    windowSlider);
    zoomAtt    = std::make_unique<SliderAtt> (proc.apvts, "zoom",      zoomSlider);
    reactAtt   = std::make_unique<SliderAtt> (proc.apvts, "react",     reactSlider);
    freezeAtt  = std::make_unique<ButtonAtt> (proc.apvts, "freeze",    freezeButton);
    syncAtt    = std::make_unique<ButtonAtt> (proc.apvts, "videosync", syncButton);

    setResizable (true, true);
    setResizeLimits (1000, 440, 3200, 1800);
    setSize ((int) proc.apvts.state.getProperty ("editorW", 1220), (int) proc.apvts.state.getProperty ("editorH", 660));

    const juce::File saved (proc.apvts.state.getProperty ("mediaPath").toString());
    if (saved.existsAsFile())
        loadMedia (saved);

    updateStyle();
    startTimerHz (60);
}

WaveVizEditor::~WaveVizEditor()
{
    stopTimer();
    recorder.stop();
}

//==============================================================================
juce::Array<juce::Component*> WaveVizEditor::controls()
{
    return { &nameEditor, &modeBox, &layoutBox, &colourBox, &reactFxBox, &reactSourceBox, &formatBox,
             &windowSlider, &zoomSlider, &reactSlider, &windowLabel, &zoomLabel, &reactLabel, &statusLabel,
             &freezeButton, &syncButton, &showFrameButton, &mediaButton, &clearMediaButton, &recButton,
             &styleButton, &cleanButton };
}

void WaveVizEditor::setCleanMode (bool shouldBeClean)
{
    cleanMode = shouldBeClean;
    for (auto* c : controls())
        c->setVisible (! cleanMode);
    resized();
    repaint();
}

juce::Colour WaveVizEditor::accentColour() const
{
    return view.style.colourMode == 0 ? proc.getTrackColour() : view.style.theme.accent;
}

void WaveVizEditor::chooseMedia()
{
    chooser = std::make_unique<juce::FileChooser> ("Elegí un video o una imagen", juce::File(),
                                                   "*.mp4;*.mov;*.m4v;*.avi;*.wmv;*.png;*.jpg;*.jpeg;*.gif;*.bmp");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (file.existsAsFile())
                                  loadMedia (file);
                          });
}

void WaveVizEditor::loadMedia (const juce::File& file)
{
    const auto error = frame.loadFile (file);
    if (error.isNotEmpty())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "WaveViz", error);
        return;
    }

    proc.apvts.state.setProperty ("mediaPath", file.getFullPathName(), nullptr);
    showFrameButton.setToggleState (true, juce::sendNotification);
}

void WaveVizEditor::placeFrameFromState()
{
    const auto& s = proc.apvts.state;
    const auto area = view.getBounds().toFloat();
    const float fx = (float) s.getProperty ("frameX", 0.55);
    const float fy = (float) s.getProperty ("frameY", 0.12);
    const float fw = (float) s.getProperty ("frameW", 0.38);
    const float fh = (float) s.getProperty ("frameH", 0.76);

    baseFrameBounds = juce::Rectangle<float> (area.getX() + fx * area.getWidth(),
                                              area.getY() + fy * area.getHeight(),
                                              fw * area.getWidth(),
                                              fh * area.getHeight()).toNearestInt();
    frame.setBounds (baseFrameBounds);
}

void WaveVizEditor::storeFrameInState()
{
    const auto area = view.getBounds().toFloat();
    if (area.isEmpty())
        return;

    baseFrameBounds = frame.getBounds();
    const auto f = baseFrameBounds.toFloat();
    auto& s = proc.apvts.state;
    s.setProperty ("frameX", (f.getX() - area.getX()) / area.getWidth(),  nullptr);
    s.setProperty ("frameY", (f.getY() - area.getY()) / area.getHeight(), nullptr);
    s.setProperty ("frameW", f.getWidth()  / area.getWidth(),  nullptr);
    s.setProperty ("frameH", f.getHeight() / area.getHeight(), nullptr);
}

//==============================================================================
void WaveVizEditor::updateStyle()
{
    auto& s = proc.apvts;
    auto& st = view.style;

    // Tema: al elegir un preset copiamos sus colores (así se pueden retocar desde ahí)
    const int themeIdx = (int) param (s, "theme");
    if (themeIdx != lastTheme)
    {
        if (themeIdx < ThemeState::customIndex())
            ThemeState::writePreset (s.state, Theme::presets()[(size_t) themeIdx]);
        lastTheme = themeIdx;
        stylePanel.repaint();
        repaint();
    }

    st.mode        = (VizMode) (int) param (s, "mode");
    st.overlay     = (int) param (s, "layout") == 3;
    st.zoom        = param (s, "zoom");
    st.frozen      = param (s, "freeze") > 0.5f;
    st.theme       = ThemeState::read (s.state, themeIdx);
    st.colourMode  = (int) param (s, "colourmode");
    st.glow        = param (s, "glow");
    st.thickness   = param (s, "thickness");
    st.mirror      = param (s, "mirror") > 0.5f;
    st.grid        = param (s, "grid") > 0.5f;
    st.labels      = param (s, "labels") > 0.5f;
    st.boxes       = param (s, "boxes") > 0.5f;
    st.backgroundOpacity = param (s, "bgopacity");
    st.timeSeconds = juce::Time::getMillisecondCounterHiRes() * 0.001;

    const auto bgPath = s.state.getProperty ("bgImagePath").toString();
    if (bgPath != loadedBgPath)
    {
        loadedBgPath = bgPath;
        bgImage = bgPath.isNotEmpty() ? juce::ImageFileFormat::loadFrom (juce::File (bgPath)) : juce::Image();
    }
    st.background = bgImage;
}

void WaveVizEditor::updateSpectrogram (WaveLane& lane)
{
    constexpr int columns = 512;
    const int bands = (int) lane.spectrum.size();
    if (bands < 2)
        return;

    auto& img = spectrograms[lane.key];
    if (! img.isValid() || img.getHeight() != bands)
    {
        img = juce::Image (juce::Image::RGB, columns, bands, false);
        juce::Graphics g (img);
        g.fillAll (view.style.theme.bg);
    }

    img.moveImageSection (0, 0, 1, 0, columns - 1, bands);
    for (int b = 0; b < bands; ++b)
        img.setPixelAt (columns - 1, bands - 1 - b, Scene::heatColour (lane.spectrum[(size_t) b], lane.colour, view.style));

    lane.spectrogram = img;
}

void WaveVizEditor::fillLane (WaveLane& lane, const WaveVizProcessor& src, WaveVizProcessor::Channel ch, int width)
{
    const double sr = src.getCurrentSampleRate();
    const float window = param (proc.apvts, "window");
    const int bars = (int) param (proc.apvts, "bars");
    const float smooth = param (proc.apvts, "smooth");
    lane.key = juce::String (src.instanceNumber) + "/" + juce::String ((int) ch);

    auto stableCycle = [&]
    {
        // "Tiempo" 0.25..10 s se mapea a 2.5..100 ms visibles
        const int viewLen = juce::jlimit (64, (int) (sr * 0.1), (int) (sr * window / 100.0));
        const int searchLen = viewLen * 3;
        src.copyLatest (ch, scratch.data(), searchLen);

        // Último cruce por cero ascendente que deje viewLen muestras por delante
        int trig = searchLen - viewLen;
        for (int i = searchLen - viewLen - 1; i > 0; --i)
        {
            if (scratch[(size_t) i - 1] <= 0.0f && scratch[(size_t) i] > 0.0f)
            {
                trig = i;
                break;
            }
        }
        lane.scope.assign (scratch.begin() + trig, scratch.begin() + trig + viewLen);
    };

    auto spectrum = [&] (int bands)
    {
        src.copyLatest (ch, scratch.data(), SpectrumAnalyzer::size);
        analyzer.analyse (lane, scratch.data(), sr, bands, smooth);
    };

    switch (view.style.mode)
    {
        case VizMode::scroll:
            lane.mins.resize ((size_t) width);
            lane.maxs.resize ((size_t) width);
            src.computeColumns (ch, (int) (window * sr), width, lane.mins.data(), lane.maxs.data());
            break;

        case VizMode::oscilloscope:
        case VizMode::circleWave:
            stableCycle();
            break;

        case VizMode::spectrumBars:
        case VizMode::circleBars:
            spectrum (bars);
            break;

        case VizMode::spectrumCurve:
            spectrum (juce::jlimit (48, 220, bars * 2));
            break;

        case VizMode::vectorscope:
        {
            const int n = juce::jlimit (256, 8192, (int) (sr * window * 0.02));
            const auto chL = ch == WaveVizProcessor::right ? WaveVizProcessor::right : WaveVizProcessor::left;
            const auto chR = ch == WaveVizProcessor::left  ? WaveVizProcessor::left  : WaveVizProcessor::right;
            src.copyLatest (chL, scratch.data(), n);
            src.copyLatest (chR, scratch2.data(), n);
            lane.xs.assign (scratch.begin(), scratch.begin() + n);
            lane.ys.assign (scratch2.begin(), scratch2.begin() + n);
            break;
        }

        case VizMode::spectrogram:
            spectrum (128);
            updateSpectrogram (lane);
            break;
    }
}

void WaveVizEditor::gatherLanes()
{
    const int layout = (int) param (proc.apvts, "layout");
    const int width = juce::jmax (1, view.getWidth());

    std::vector<WaveLane> lanes;

    if (layout == 1)
    {
        lanes.resize (2);
        lanes[0].name = proc.getTrackName() + "  L";
        lanes[1].name = proc.getTrackName() + "  R";
        lanes[0].colour = proc.getTrackColour();
        lanes[1].colour = proc.getTrackColour().withRotatedHue (0.12f);
        fillLane (lanes[0], proc, WaveVizProcessor::left, width);
        fillLane (lanes[1], proc, WaveVizProcessor::right, width);
    }
    else if (layout >= 2)
    {
        auto& reg = WaveVizRegistry::get();
        const juce::ScopedLock sl (reg.lock);

        auto sorted = reg.instances;
        std::sort (sorted.begin(), sorted.end(),
                   [] (auto* a, auto* b) { return a->instanceNumber < b->instanceNumber; });

        for (auto* inst : sorted)
        {
            WaveLane lane;
            lane.name = inst->getTrackName();
            lane.colour = inst->getTrackColour();
            fillLane (lane, *inst, WaveVizProcessor::mix, width);
            lanes.push_back (std::move (lane));
        }
    }
    else
    {
        WaveLane lane;
        lane.name = proc.getTrackName();
        lane.colour = proc.getTrackColour();
        fillLane (lane, proc, WaveVizProcessor::mix, width);
        lanes.push_back (std::move (lane));
    }

    view.lanes = std::move (lanes);
}

//==============================================================================
void WaveVizEditor::refreshReactSources()
{
    juce::StringArray names { "Reacciona a: esta pista" };
    {
        auto& reg = WaveVizRegistry::get();
        const juce::ScopedLock sl (reg.lock);
        for (auto* inst : reg.instances)
            if (inst != &proc)
                names.addIfNotAlreadyThere (inst->getTrackName());
    }

    if (names == reactSourceNames || reactSourceBox.isPopupActive())
        return;

    reactSourceNames = names;
    reactSourceBox.clear (juce::dontSendNotification);
    reactSourceBox.addItemList (names, 1);

    const auto wanted = proc.apvts.state.getProperty ("reactSource").toString();
    const int idx = wanted.isEmpty() ? 0 : names.indexOf (wanted);
    reactSourceBox.setSelectedItemIndex (juce::jmax (0, idx), juce::dontSendNotification);
}

const WaveVizProcessor* WaveVizEditor::findReactSource() const
{
    const auto wanted = proc.apvts.state.getProperty ("reactSource").toString();
    if (wanted.isNotEmpty())
    {
        auto& reg = WaveVizRegistry::get();
        const juce::ScopedLock sl (reg.lock);
        for (auto* inst : reg.instances)
            if (inst->getTrackName() == wanted)
                return inst;
    }
    return &proc;
}

void WaveVizEditor::updateReactive()
{
    const int fx = (int) param (proc.apvts, "reactfx");
    const float amount = param (proc.apvts, "react");

    float level = 0.0f;
    {
        auto& reg = WaveVizRegistry::get();
        const juce::ScopedLock sl (reg.lock);
        if (auto* src = findReactSource())
            level = src->getKickLevel();
    }

    // Sube al instante, baja suave
    reactLevel = juce::jmax (level, reactLevel * 0.86f);
    const float r = fx == 0 ? 0.0f : reactLevel * amount;

    pulse = (fx == 1 || fx == 3) ? r : 0.0f;
    if (fx == 2 || fx == 3)
    {
        shakeX = r * (rng.nextFloat() * 2.0f - 1.0f);
        shakeY = r * (rng.nextFloat() * 2.0f - 1.0f);
    }
    else
    {
        shakeX = shakeY = 0.0f;
    }

    view.style.flash = r * 0.7f;
    frame.setGlow (r, accentColour());

    if (frame.isVisible() && ! frame.isUserInteracting() && ! baseFrameBounds.isEmpty())
        frame.setBounds (applyReaction (baseFrameBounds.toFloat()).toNearestInt());
}

juce::Rectangle<float> WaveVizEditor::applyReaction (juce::Rectangle<float> base) const
{
    const float scale = 1.0f + 0.12f * pulse;
    const float shake = 0.035f * juce::jmin (base.getWidth(), base.getHeight());
    return base.withSizeKeepingCentre (base.getWidth() * scale, base.getHeight() * scale)
               .translated (shakeX * shake, shakeY * shake);
}

//==============================================================================
void WaveVizEditor::toggleRecording()
{
    if (recorder.getState() == VideoRecorder::State::recording)
    {
        recorder.stop();
        return;
    }
    if (recorder.isBusy())
        return;

    VideoRecorder::VideoOverlay ov;
    const auto fmt = (VideoRecorder::Format) juce::jmax (0, formatBox.getSelectedItemIndex());
    const auto canvas = VideoRecorder::canvasFor (fmt);

    if (frame.isVisible() && frame.isVideo())
    {
        const float s = (float) juce::jmin (canvas.getWidth(), canvas.getHeight()) / 700.0f;
        ov.file = frame.getMediaFile();
        ov.innerRect = exportFrameRect (canvas, false).reduced ((float) MediaFrame::border * s).toNearestInt();

        const double dur = frame.getVideoDuration();
        ov.startOffsetSeconds = param (proc.apvts, "videosync") > 0.5f && dur > 0.0
                                    ? std::fmod (juce::jmax (0.0, proc.getHostTimeSeconds()), dur)
                                    : frame.getVideoPosition();
    }

    const auto error = recorder.start (fmt, [this] (juce::Graphics& g, juce::Rectangle<int> c, int pass)
                                            { renderExport (g, c, pass); }, ov);
    if (error.isNotEmpty())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "WaveViz", error);
}

juce::Rectangle<float> WaveVizEditor::exportFrameRect (juce::Rectangle<int> canvasInt, bool withReaction) const
{
    const auto canvas = canvasInt.toFloat();
    const auto& s = proc.apvts.state;
    const float fx = (float) s.getProperty ("frameX", 0.55);
    const float fy = (float) s.getProperty ("frameY", 0.12);
    const float fw = (float) s.getProperty ("frameW", 0.38);
    const float fh = (float) s.getProperty ("frameH", 0.76);

    // Misma posición relativa que en pantalla, conservando la forma del marco
    const float aspect = baseFrameBounds.getWidth() > 0 ? (float) baseFrameBounds.getHeight() / (float) baseFrameBounds.getWidth() : 1.0f;
    float w = fw * canvas.getWidth();
    float h = w * aspect;
    const float fit = juce::jmin (1.0f, canvas.getWidth() * 0.94f / w, canvas.getHeight() * 0.94f / h);
    w *= fit;
    h *= fit;

    auto r = juce::Rectangle<float> (w, h).withCentre ({ (fx + fw * 0.5f) * canvas.getWidth(),
                                                          (fy + fh * 0.5f) * canvas.getHeight() });
    r = r.constrainedWithin (canvas);
    return withReaction ? applyReaction (r) : r;
}

void WaveVizEditor::renderExport (juce::Graphics& g, juce::Rectangle<int> canvas, int pass)
{
    const float s = (float) juce::jmin (canvas.getWidth(), canvas.getHeight()) / 700.0f;
    const float border = (float) MediaFrame::border * s;
    const bool showFrame = frame.isVisible() && frame.hasMedia();

    if (pass == 1)
    {
        if (showFrame)
            Scene::drawOrnamentalFrame (g, exportFrameRect (canvas, false), border, 0.0f, {});
        return;
    }

    auto style = view.style;
    style.uiScale = s;
    style.frozen = false;
    g.fillAll (style.theme.bg);
    Scene::paintAll (g, canvas.toFloat().reduced (24.0f * s), view.lanes, style);

    if (showFrame)
    {
        // El video lo superpone ffmpeg en un lugar fijo; la imagen sí se mueve con el ritmo
        const auto outer = exportFrameRect (canvas, ! frame.isVideo());
        const auto inner = outer.reduced (border);
        g.setColour (juce::Colours::black);
        g.fillRect (inner);
        if (frame.getImage().isValid())
            g.drawImage (frame.getImage(), inner, juce::RectanglePlacement::fillDestination);
        Scene::drawOrnamentalFrame (g, outer, border, view.style.flash / 0.7f, accentColour());
    }
}

//==============================================================================
void WaveVizEditor::timerCallback()
{
    updateStyle();

    if (! view.style.frozen)
        gatherLanes();

    updateReactive();
    view.repaint();

    frame.updateVideo (param (proc.apvts, "videosync") > 0.5f, proc.isHostPlaying(), proc.getHostTimeSeconds());

    recorder.tick();
    const bool recording = recorder.getState() == VideoRecorder::State::recording;
    recButton.setButtonText (recording ? "STOP" : "REC");
    recButton.setColour (juce::TextButton::buttonColourId, recording ? recRed : panelCol.brighter (0.12f));
    recButton.setColour (juce::TextButton::textColourOffId, recording ? juce::Colours::white : recRed);
    statusLabel.setText (recorder.getStatusText(), juce::dontSendNotification);

    if (++tickCount % 60 == 0)
        refreshReactSources();
}

void WaveVizEditor::paint (juce::Graphics& g)
{
    g.fillAll (cleanMode ? view.style.theme.bg : panelCol);
    if (cleanMode)
        return;

    g.setColour (Scene::accent);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("WAVEVIZ", 12, 10, 110, 24, juce::Justification::centredLeft);
}

void WaveVizEditor::resized()
{
    auto& state = proc.apvts.state;
    state.setProperty ("editorW", getWidth(), nullptr);
    state.setProperty ("editorH", getHeight(), nullptr);

    if (cleanMode)
    {
        styleViewport.setVisible (false);
        view.setBounds (getLocalBounds());
        placeFrameFromState();
        return;
    }

    auto area = getLocalBounds().reduced (10);

    auto row1 = area.removeFromTop (28);
    row1.removeFromLeft (110);
    nameEditor.setBounds (row1.removeFromLeft (140).reduced (2));
    modeBox.setBounds (row1.removeFromLeft (150).reduced (2));
    layoutBox.setBounds (row1.removeFromLeft (180).reduced (2));
    colourBox.setBounds (row1.removeFromLeft (100).reduced (2));
    styleButton.setBounds (row1.removeFromRight (76).reduced (2));
    cleanButton.setBounds (row1.removeFromRight (70).reduced (2));
    freezeButton.setBounds (row1.removeFromRight (80));

    area.removeFromTop (4);
    auto row2 = area.removeFromTop (28);
    syncButton.setBounds (row2.removeFromRight (100));
    showFrameButton.setBounds (row2.removeFromRight (74));
    clearMediaButton.setBounds (row2.removeFromRight (70).reduced (2));
    mediaButton.setBounds (row2.removeFromRight (84).reduced (2));
    row2.removeFromRight (8);
    auto w = row2.removeFromLeft (row2.getWidth() / 2);
    windowLabel.setBounds (w.removeFromLeft (56));
    windowSlider.setBounds (w);
    zoomLabel.setBounds (row2.removeFromLeft (44));
    zoomSlider.setBounds (row2);

    area.removeFromTop (4);
    auto row3 = area.removeFromTop (28);
    reactLabel.setBounds (row3.removeFromLeft (66));
    reactFxBox.setBounds (row3.removeFromLeft (130).reduced (2));
    reactSlider.setBounds (row3.removeFromLeft (150));
    reactSourceBox.setBounds (row3.removeFromLeft (190).reduced (2));
    row3.removeFromLeft (10);
    formatBox.setBounds (row3.removeFromLeft (140).reduced (2));
    recButton.setBounds (row3.removeFromLeft (64).reduced (2));
    statusLabel.setBounds (row3);

    area.removeFromTop (8);

    const bool panel = styleButton.getToggleState();
    styleViewport.setVisible (panel);
    if (panel)
    {
        styleViewport.setBounds (area.removeFromRight (262));
        stylePanel.setSize (styleViewport.getWidth() - (stylePanel.getIdealHeight() > styleViewport.getHeight() ? 10 : 0),
                            stylePanel.getIdealHeight());
        area.removeFromRight (8);
    }

    view.setBounds (area);
    placeFrameFromState();
}
