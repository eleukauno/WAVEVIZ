#include "RecordBox.h"

using namespace juce;

namespace
{
    const Colour accent  { 0xffff4fa3 };
    const Colour recRed  { 0xffef4444 };
    const Colour tabBg   { 0xf01b1722 };
}

RecordBox::RecordBox()
{
    setOpaque (false);
    setAlwaysOnTop (true);
    setCaptureArea ({ 200, 200, 960, 540 });
    addToDesktop (ComponentPeer::windowIsTemporary);
}

RecordBox::~RecordBox() = default;

juce::Rectangle<int> RecordBox::localCapture() const
{
    return { border, tabHeight + border, getWidth() - 2 * border, getHeight() - 2 * border - tabHeight };
}

juce::Rectangle<int> RecordBox::getCaptureArea() const
{
    return localCapture() + getScreenPosition();
}

void RecordBox::setCaptureArea (juce::Rectangle<int> a)
{
    setBounds (a.getX() - border, a.getY() - border - tabHeight,
               a.getWidth() + 2 * border, a.getHeight() + 2 * border + tabHeight);
    repaint();
    if (onAreaChanged != nullptr)
        onAreaChanged();
}

void RecordBox::setAspect (int w, int h)
{
    aspect = (double) w / (double) h;
    auto a = getCaptureArea();
    const int longSide = jmax (a.getWidth(), a.getHeight());
    const int nw = aspect >= 1.0 ? longSide : roundToInt (longSide * aspect);
    const int nh = roundToInt (nw / aspect);
    setCaptureArea (Rectangle<int> (nw, nh).withCentre (a.getCentre()));
}

void RecordBox::setRecording (bool shouldRecord, const juce::String& text)
{
    recording = shouldRecord;
    tabText = text;
    repaint();
}

void RecordBox::setTabText (const juce::String& text)
{
    if (text != tabText)
    {
        tabText = text;
        repaint (0, 0, getWidth(), tabHeight + border);
    }
}

void RecordBox::paint (Graphics& g)
{
    // Ojo: el interior NO se pinta (queda transparente y deja pasar los clics)
    const auto cap = localCapture();
    const auto col = recording ? recRed : accent;

    // Banda del borde, alrededor (afuera) de la zona que se graba
    Path band;
    band.addRectangle (cap.expanded (border).toFloat());
    band.setUsingNonZeroWinding (false);
    band.addRectangle (cap.toFloat());
    g.setColour (col.withAlpha (0.9f));
    g.fillPath (band);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawRect (cap.expanded (1), 1);

    // Marcas en las esquinas para agarrar
    g.setColour (Colours::white.withAlpha (0.9f));
    const int m = 22;
    const auto o = cap.expanded (border);
    g.fillRect (o.getX(), o.getY(), m, border);                         g.fillRect (o.getX(), o.getY(), border, m);
    g.fillRect (o.getRight() - m, o.getY(), m, border);                 g.fillRect (o.getRight() - border, o.getY(), border, m);
    g.fillRect (o.getX(), o.getBottom() - border, m, border);           g.fillRect (o.getX(), o.getBottom() - m, border, m);
    g.fillRect (o.getRight() - m, o.getBottom() - border, m, border);   g.fillRect (o.getRight() - border, o.getBottom() - m, border, m);

    // Pestaña
    auto tab = Rectangle<int> (border, 0, jmin (cap.getWidth(), 420), tabHeight).toFloat();
    g.setColour (tabBg);
    g.fillRoundedRectangle (tab.withTrimmedBottom (-4.0f), 6.0f);
    g.setColour (col);
    g.fillEllipse (tab.getX() + 10.0f, tab.getCentreY() - 5.0f, 10.0f, 10.0f);
    g.setColour (Colours::white);
    g.setFont (FontOptions (13.0f, Font::bold));
    g.drawText (tabText.isNotEmpty() ? tabText : "Arrastrá acá para mover · bordes para agrandar",
                tab.withTrimmedLeft (28.0f).withTrimmedRight (8.0f), Justification::centredLeft, true);
}

bool RecordBox::hitTest (int x, int y)
{
    if (localCapture().contains (x, y))
        return false;   // el interior es de la ventana de abajo

    const auto cap = localCapture();
    const auto tab = Rectangle<int> (border, 0, jmin (cap.getWidth(), 420), tabHeight + border);
    return tab.contains (x, y) || cap.expanded (border).contains (x, y);
}

int RecordBox::edgeAt (juce::Point<int> p) const
{
    const auto cap = localCapture();
    if (p.y < tabHeight)
        return none;

    int e = none;
    if (p.x < cap.getX())        e |= left;
    if (p.x >= cap.getRight())   e |= right;
    if (p.y < cap.getY())        e |= top;
    if (p.y >= cap.getBottom())  e |= bottom;

    // Cerca de una esquina cuenta como esquina
    if ((e & (left | right)) != 0 && (e & (top | bottom)) == 0)
    {
        if (p.y < cap.getY() + 24)          e |= top;
        if (p.y > cap.getBottom() - 24)     e |= bottom;
    }
    if ((e & (top | bottom)) != 0 && (e & (left | right)) == 0)
    {
        if (p.x < cap.getX() + 24)          e |= left;
        if (p.x > cap.getRight() - 24)      e |= right;
    }
    return e;
}

void RecordBox::mouseMove (const MouseEvent& e)
{
    if (recording)
    {
        setMouseCursor (MouseCursor::NormalCursor);
        return;
    }

    const int edge = edgeAt (e.getPosition());
    MouseCursor::StandardCursorType c = MouseCursor::DraggingHandCursor;
    if ((edge & (left | top)) == (left | top) || (edge & (right | bottom)) == (right | bottom))
        c = (edge & left) != 0 ? MouseCursor::TopLeftCornerResizeCursor : MouseCursor::BottomRightCornerResizeCursor;
    else if ((edge & (right | top)) == (right | top))
        c = MouseCursor::TopRightCornerResizeCursor;
    else if ((edge & (left | bottom)) == (left | bottom))
        c = MouseCursor::BottomLeftCornerResizeCursor;
    else if ((edge & (left | right)) != 0)
        c = MouseCursor::LeftRightResizeCursor;
    else if ((edge & (top | bottom)) != 0)
        c = MouseCursor::UpDownResizeCursor;
    setMouseCursor (c);
}

void RecordBox::mouseDown (const MouseEvent& e)
{
    if (recording)
        return;

    dragEdges = edgeAt (e.getPosition());
    moving = dragEdges == none;
    startCapture = getCaptureArea();
    startMouse = e.getScreenPosition();
}

void RecordBox::mouseDrag (const MouseEvent& e)
{
    if (recording)
        return;

    const auto p = e.getScreenPosition();

    if (moving)
    {
        setCaptureArea (startCapture + (p - startMouse));
        return;
    }

    double w = startCapture.getWidth();
    const bool horiz = (dragEdges & (left | right)) != 0;
    const bool vert  = (dragEdges & (top | bottom)) != 0;

    double wFromX = w, wFromY = w;
    if ((dragEdges & right) != 0)  wFromX = p.x - startCapture.getX();
    if ((dragEdges & left) != 0)   wFromX = startCapture.getRight() - p.x;
    if ((dragEdges & bottom) != 0) wFromY = (p.y - startCapture.getY()) * aspect;
    if ((dragEdges & top) != 0)    wFromY = (startCapture.getBottom() - p.y) * aspect;

    if (horiz && vert)  w = jmax (wFromX, wFromY);
    else if (horiz)     w = wFromX;
    else if (vert)      w = wFromY;

    const double minW = aspect >= 1.0 ? 240.0 : 135.0;
    w = jmax (minW, w);
    const int nw = roundToInt (w);
    const int nh = roundToInt (w / aspect);

    const int x = (dragEdges & left) != 0 ? startCapture.getRight() - nw : startCapture.getX();
    const int y = (dragEdges & top)  != 0 ? startCapture.getBottom() - nh : startCapture.getY();
    setCaptureArea ({ x, y, nw, nh });
}

void RecordBox::mouseUp (const MouseEvent&)
{
    moving = false;
    dragEdges = none;
}
