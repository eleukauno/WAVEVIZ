#include "StylePanel.h"

using namespace juce;

namespace
{
    const Colour panelCol { 0xff1b1722 };

    void setParam (AudioProcessorValueTreeState& apvts, const String& id, float value)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    }

    class ColourPickerContent : public Component, private ChangeListener
    {
    public:
        ColourPickerContent (Colour initial, std::function<void (Colour)> cb) : onChange (std::move (cb))
        {
            selector.setCurrentColour (initial, dontSendNotification);
            selector.setColour (ColourSelector::backgroundColourId, panelCol);
            selector.addChangeListener (this);
            addAndMakeVisible (selector);
            setSize (300, 330);
        }

        void resized() override { selector.setBounds (getLocalBounds()); }

    private:
        void changeListenerCallback (ChangeBroadcaster*) override
        {
            if (onChange != nullptr)
                onChange (selector.getCurrentColour());
        }

        ColourSelector selector { ColourSelector::showColourAtTop | ColourSelector::editableColour
                                  | ColourSelector::showSliders | ColourSelector::showColourspace };
        std::function<void (Colour)> onChange;
    };
}

//==============================================================================
const std::vector<ThemeState::Key>& ThemeState::keys()
{
    static const std::vector<Key> k {
        { "th_bg",     "Fondo",  &Theme::bg },
        { "th_lane",   "Cajas",  &Theme::lane },
        { "th_grid",   "Grilla", &Theme::grid },
        { "th_text",   "Texto",  &Theme::text },
        { "th_waveA",  "Onda A", &Theme::waveA },
        { "th_waveB",  "Onda B", &Theme::waveB },
        { "th_accent", "Acento", &Theme::accent },
    };
    return k;
}

int ThemeState::customIndex()
{
    return (int) Theme::presets().size();
}

Theme ThemeState::read (const ValueTree& state, int themeIndex)
{
    const auto& presets = Theme::presets();
    Theme t = presets[(size_t) jlimit (0, (int) presets.size() - 1, themeIndex)];
    if (themeIndex >= (int) presets.size())
        t.name = "Custom";

    for (auto& k : keys())
        if (state.hasProperty (k.id))
            t.*(k.member) = Colour::fromString (state.getProperty (k.id).toString());
    return t;
}

void ThemeState::writePreset (ValueTree& state, const Theme& theme)
{
    for (auto& k : keys())
        state.setProperty (k.id, (theme.*(k.member)).toString(), nullptr);
}

//==============================================================================
SwatchButton::SwatchButton (const String& label, std::function<Colour()> getter, std::function<void (Colour)> setter)
    : Button (label), get (std::move (getter)), set (std::move (setter))
{
    setTooltip ("Cambiar color: " + label);
}

void SwatchButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    auto sw = r.removeFromTop (r.getHeight() - 15.0f).reduced (2.0f, 1.0f);

    g.setColour (get());
    g.fillRoundedRectangle (sw, 5.0f);
    g.setColour (highlighted || down ? Scene::accent : Colours::white.withAlpha (0.25f));
    g.drawRoundedRectangle (sw, 5.0f, highlighted ? 2.0f : 1.0f);

    g.setColour (Scene::text.withAlpha (0.85f));
    g.setFont (FontOptions (11.0f));
    g.drawText (getName(), r, Justification::centred);
}

void SwatchButton::clicked()
{
    Component::SafePointer<SwatchButton> safe (this);
    auto content = std::make_unique<ColourPickerContent> (get(), [safe] (Colour c)
    {
        if (safe != nullptr)
        {
            safe->set (c);
            safe->repaint();
        }
    });
    CallOutBox::launchAsynchronously (std::move (content), getScreenBounds(), nullptr);
}

//==============================================================================
StylePanel::StylePanel (WaveVizProcessor& p) : proc (p)
{
    auto& apvts = proc.apvts;

    title.setText ("ESTILO", dontSendNotification);
    title.setFont (FontOptions (15.0f, Font::bold));
    title.setColour (Label::textColourId, Scene::accent);
    addAndMakeVisible (title);

    themeLabel.setText ("Tema", dontSendNotification);
    colourLabel.setText ("Color", dontSendNotification);
    for (auto* l : { &themeLabel, &colourLabel })
    {
        l->setColour (Label::textColourId, Scene::text);
        addAndMakeVisible (*l);
    }

    StringArray themeNames;
    for (auto& t : Theme::presets())
        themeNames.add (t.name);
    themeNames.add ("Custom");
    themeBox.addItemList (themeNames, 1);
    colourModeBox.addItemList ({ "Color de pista", "Degradé del tema", "Arcoíris" }, 1);
    for (auto* c : { &themeBox, &colourModeBox })
    {
        c->setColour (ComboBox::backgroundColourId, panelCol.brighter (0.08f));
        c->setColour (ComboBox::outlineColourId, Scene::grid);
        addAndMakeVisible (*c);
    }
    themeAtt      = std::make_unique<ComboAtt> (apvts, "theme",      themeBox);
    colourModeAtt = std::make_unique<ComboAtt> (apvts, "colourmode", colourModeBox);

    // Colores
    for (auto& k : ThemeState::keys())
    {
        const char* id = k.id;
        auto* sw = swatches.add (new SwatchButton (k.label,
            [this, id]
            {
                const int idx = (int) proc.apvts.getRawParameterValue ("theme")->load();
                const auto t = ThemeState::read (proc.apvts.state, idx);
                for (auto& key : ThemeState::keys())
                    if (String (key.id) == id)
                        return t.*(key.member);
                return Colours::black;
            },
            [this, id] (Colour c) { setThemeColour (id, c); }));
        addAndMakeVisible (sw);
    }

    auto* trackSw = swatches.add (new SwatchButton ("Pista",
        [this] { return proc.getTrackColour(); },
        [this] (Colour c)
        {
            proc.apvts.state.setProperty ("trackColour", c.toString(), nullptr);
            setParam (proc.apvts, "color", (float) WaveVizProcessor::customColourIndex);
        }));
    trackSw->setTooltip ("Color propio de esta pista (se usa en el modo 'Color de pista')");
    addAndMakeVisible (trackSw);

    // Deslizadores
    struct S { const char* id; const char* label; };
    for (auto s : { S { "glow", "Brillo" }, S { "thickness", "Grosor" }, S { "bars", "Barras" },
                    S { "smooth", "Suavizado" }, S { "bgopacity", "Fondo img" } })
    {
        auto* l = sliderLabels.add (new Label ({}, s.label));
        l->setColour (Label::textColourId, Scene::text);
        addAndMakeVisible (l);

        auto* sl = sliders.add (new Slider (Slider::LinearHorizontal, Slider::TextBoxRight));
        sl->setTextBoxStyle (Slider::TextBoxRight, false, 44, 20);
        sl->setColour (Slider::thumbColourId, Scene::accent);
        sl->setColour (Slider::trackColourId, Scene::accent.withAlpha (0.5f));
        addAndMakeVisible (sl);
        sliderAtts.add (new SliderAtt (apvts, s.id, *sl));
    }

    for (auto s : { S { "mirror", "Espejo" }, S { "grid", "Grilla" }, S { "labels", "Nombres" }, S { "boxes", "Cajas" } })
    {
        auto* t = toggles.add (new ToggleButton (s.label));
        t->setColour (ToggleButton::textColourId, Scene::text);
        t->setColour (ToggleButton::tickColourId, Scene::accent);
        addAndMakeVisible (t);
        toggleAtts.add (new ButtonAtt (apvts, s.id, *t));
    }
    toggles[0]->setTooltip ("Simétrico: espectro desde el centro, onda reflejada");

    // Marco del video/imagen
    frameTitle.setText ("MARCO DE MEDIA", dontSendNotification);
    frameTitle.setFont (FontOptions (13.0f, Font::bold));
    frameTitle.setColour (Label::textColourId, Scene::accent);
    frameStyleLabel.setText ("Estilo", dontSendNotification);
    frameWidthLabel.setText ("Grosor", dontSendNotification);
    for (auto* l : { &frameTitle, &frameStyleLabel, &frameWidthLabel })
    {
        if (l != &frameTitle)
            l->setColour (Label::textColourId, Scene::text);
        addAndMakeVisible (*l);
    }

    frameStyleBox.addItemList ({ "Ornamental", "Líneas", "Doble línea", "Esquinas", "Neón", "Sin marco" }, 1);
    frameStyleBox.setColour (ComboBox::backgroundColourId, panelCol.brighter (0.08f));
    frameStyleBox.setColour (ComboBox::outlineColourId, Scene::grid);
    addAndMakeVisible (frameStyleBox);
    frameStyleAtt = std::make_unique<ComboAtt> (apvts, "framestyle", frameStyleBox);

    frameSwatch = std::make_unique<SwatchButton> ("Color",
        [this] { return Colour::fromString (proc.apvts.state.getProperty ("frameColour", "ffe9e6ef").toString()); },
        [this] (Colour c) { proc.apvts.state.setProperty ("frameColour", c.toString(), nullptr); });
    frameSwatch->setTooltip ("Color del marco del video/imagen");
    addAndMakeVisible (*frameSwatch);

    frameWidthSlider.setSliderStyle (Slider::LinearHorizontal);
    frameWidthSlider.setTextBoxStyle (Slider::TextBoxRight, false, 44, 20);
    frameWidthSlider.setColour (Slider::thumbColourId, Scene::accent);
    frameWidthSlider.setColour (Slider::trackColourId, Scene::accent.withAlpha (0.5f));
    frameWidthSlider.setTooltip ("Grosor de las líneas del marco (no afecta al Ornamental)");
    addAndMakeVisible (frameWidthSlider);
    frameWidthAtt = std::make_unique<SliderAtt> (apvts, "framewidth", frameWidthSlider);

    for (auto* b : { &bgButton, &bgClearButton, &saveButton, &loadButton })
    {
        b->setColour (TextButton::buttonColourId, panelCol.brighter (0.12f));
        b->setColour (TextButton::textColourOffId, Scene::text);
        addAndMakeVisible (*b);
    }
    bgButton.onClick = [this] { chooseBackground(); };
    bgClearButton.onClick = [this] { proc.apvts.state.setProperty ("bgImagePath", "", nullptr); };
    saveButton.onClick = [this] { saveStyle(); };
    loadButton.onClick = [this] { loadStyle(); };
    saveButton.setTooltip ("Guarda colores y ajustes visuales en un archivo para usarlos en otros proyectos");

    setSize (250, idealHeight);
}

void StylePanel::setThemeColour (const char* id, Colour c)
{
    auto& state = proc.apvts.state;
    // Pasamos a "Custom" conservando el resto de los colores actuales
    const int idx = (int) proc.apvts.getRawParameterValue ("theme")->load();
    if (idx != ThemeState::customIndex())
        ThemeState::writePreset (state, ThemeState::read (state, idx));

    state.setProperty (id, c.toString(), nullptr);
    setParam (proc.apvts, "theme", (float) ThemeState::customIndex());
    repaint();
}

void StylePanel::chooseBackground()
{
    chooser = std::make_unique<FileChooser> ("Imagen de fondo", File(), "*.png;*.jpg;*.jpeg;*.gif;*.bmp");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f.existsAsFile())
                                  proc.apvts.state.setProperty ("bgImagePath", f.getFullPathName(), nullptr);
                          });
}

const StringArray& StylePanel::styleParamIds()
{
    static const StringArray ids { "mode", "theme", "colourmode", "glow", "thickness", "bars", "smooth",
                                   "mirror", "grid", "labels", "boxes", "bgopacity", "zoom", "window",
                                   "reactfx", "react", "color", "framestyle", "framewidth" };
    return ids;
}

void StylePanel::saveStyle()
{
    chooser = std::make_unique<FileChooser> ("Guardar estilo",
                                             File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Mi estilo.wvstyle"),
                                             "*.wvstyle");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting,
                          [this] (const FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f == File())
                                  return;
                              f = f.withFileExtension ("wvstyle");

                              XmlElement xml ("WaveVizStyle");
                              for (auto& id : styleParamIds())
                                  if (auto* v = proc.apvts.getRawParameterValue (id))
                                  {
                                      auto* e = xml.createNewChildElement ("PARAM");
                                      e->setAttribute ("id", id);
                                      e->setAttribute ("value", (double) v->load());
                                  }

                              StringArray props { "trackColour", "bgImagePath", "frameColour" };
                              for (auto& k : ThemeState::keys())
                                  props.add (k.id);
                              for (auto& pr : props)
                                  if (proc.apvts.state.hasProperty (pr))
                                  {
                                      auto* e = xml.createNewChildElement ("PROP");
                                      e->setAttribute ("name", pr);
                                      e->setAttribute ("value", proc.apvts.state.getProperty (pr).toString());
                                  }

                              if (! xml.writeTo (f))
                                  AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "WaveViz", "No pude guardar el estilo.");
                          });
}

void StylePanel::loadStyle()
{
    chooser = std::make_unique<FileChooser> ("Cargar estilo", File::getSpecialLocation (File::userDocumentsDirectory), "*.wvstyle");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              auto xml = parseXML (f);
                              if (xml == nullptr || ! xml->hasTagName ("WaveVizStyle"))
                              {
                                  if (f.existsAsFile())
                                      AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "WaveViz", "Ese archivo no es un estilo de WaveViz.");
                                  return;
                              }

                              // Primero los colores, después el tema (así "Custom" usa estos colores)
                              for (auto* e : xml->getChildWithTagNameIterator ("PROP"))
                                  proc.apvts.state.setProperty (e->getStringAttribute ("name"), e->getStringAttribute ("value"), nullptr);
                              for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
                                  if (styleParamIds().contains (e->getStringAttribute ("id")))
                                      setParam (proc.apvts, e->getStringAttribute ("id"), (float) e->getDoubleAttribute ("value"));
                              repaint();
                          });
}

void StylePanel::paint (Graphics& g)
{
    g.setColour (panelCol.brighter (0.04f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
}

void StylePanel::resized()
{
    auto area = getLocalBounds().reduced (10);
    const int rowH = 28;

    title.setBounds (area.removeFromTop (24));
    area.removeFromTop (4);

    auto row = area.removeFromTop (rowH);
    themeLabel.setBounds (row.removeFromLeft (54));
    themeBox.setBounds (row.reduced (0, 2));
    row = area.removeFromTop (rowH);
    colourLabel.setBounds (row.removeFromLeft (54));
    colourModeBox.setBounds (row.reduced (0, 2));
    area.removeFromTop (6);

    // 8 colores en 2 filas de 4
    const int swW = area.getWidth() / 4;
    for (int i = 0; i < swatches.size(); ++i)
    {
        if (i % 4 == 0)
            row = area.removeFromTop (46);
        swatches[i]->setBounds (row.removeFromLeft (swW));
    }
    area.removeFromTop (8);

    for (int i = 0; i < sliders.size(); ++i)
    {
        row = area.removeFromTop (rowH);
        sliderLabels[i]->setBounds (row.removeFromLeft (70));
        sliders[i]->setBounds (row);
    }
    area.removeFromTop (6);

    for (int i = 0; i < toggles.size(); i += 2)
    {
        row = area.removeFromTop (rowH);
        toggles[i]->setBounds (row.removeFromLeft (row.getWidth() / 2));
        if (i + 1 < toggles.size())
            toggles[i + 1]->setBounds (row);
    }
    area.removeFromTop (8);

    frameTitle.setBounds (area.removeFromTop (22));
    row = area.removeFromTop (rowH);
    frameStyleLabel.setBounds (row.removeFromLeft (54));
    frameStyleBox.setBounds (row.reduced (0, 2));
    row = area.removeFromTop (46);
    frameSwatch->setBounds (row.removeFromLeft (swW));
    row = row.withSizeKeepingCentre (row.getWidth(), rowH);
    frameWidthLabel.setBounds (row.removeFromLeft (54).withTrimmedLeft (6));
    frameWidthSlider.setBounds (row);
    area.removeFromTop (8);

    row = area.removeFromTop (rowH);
    bgClearButton.setBounds (row.removeFromRight (66).reduced (2));
    bgButton.setBounds (row.reduced (2));
    row = area.removeFromTop (rowH);
    saveButton.setBounds (row.removeFromLeft (row.getWidth() / 2).reduced (2));
    loadButton.setBounds (row.reduced (2));

}
