#include "PluginEditor.h"

using namespace juce;
using vr::yv;

namespace
{
    Font ui (float size, bool bold = true) { return Font (FontOptions (size, bold ? Font::bold : Font::plain)); }

    String fmt (float v) { return String (std::abs (v) < 0.05f ? 0.0f : v, 1); }

    void text (Graphics& g, const String& s, float x, float y, float w, float size, Colour c,
               Justification j = Justification::centredLeft)
    {
        g.setFont (ui (size));
        g.setColour (c);
        g.drawText (s, Rectangle<float> (x, y, w, size + 4.0f), j, false);
    }

    void darkHandle (Graphics& g, Rectangle<float> r)
    {
        DropShadow (Colours::black.withAlpha (0.45f), 6, { 0, 3 }).drawForRectangle (g, r.toNearestInt());
        ColourGradient gr (Colour (0xff5a5b60), 0, r.getY(), Colour (0xff242426), 0, r.getBottom(), false);
        gr.addColour (0.14, Colour (0xff1c1c1e));
        gr.addColour (0.48, Colour (0xff2c2c2e));
        gr.addColour (0.52, Colour (0xff08080a));
        g.setGradientFill (gr);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (Colour (0xff7c7d82));
        g.fillRect (r.getX(), r.getCentreY(), r.getWidth(), 1.0f);
        g.setColour (Colours::black);
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
    }

    void whiteHandle (Graphics& g, Rectangle<float> r)
    {
        DropShadow (Colours::black.withAlpha (0.4f), 8, { 0, 5 }).drawForRectangle (g, r.toNearestInt());
        ColourGradient gr (Colour (0xffc4c4bf), r.getX(), 0, Colour (0xffadada8), r.getRight(), 0, false);
        gr.addColour (0.18, Colour (0xfffbfbf8));
        gr.addColour (0.80, Colour (0xfff1f1ec));
        g.setGradientFill (gr);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (Colours::black.withAlpha (0.2f));
        for (float y = r.getY() + 9.0f; y < r.getBottom() - 2.0f; y += 9.0f)
            g.fillRect (r.getX() + 1.0f, y, r.getWidth() - 2.0f, 1.0f);
        g.setColour (Colour (0xffa51f27));
        g.fillRect (r.getX(), r.getY() + 34.0f, r.getWidth(), 2.0f);        // la línea roja marca el valor
        g.setColour (Colour (0xff6c6c68));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    }
}

// ───────────────────────────── VRControl ─────────────────────────────

VRControl::VRControl (RangedAudioParameter& p, Kind k, Rectangle<int> b,
                      std::function<float()> display, std::function<void()> onGrab)
    : kind (k), param (p), shownFn (std::move (display)), grabFn (std::move (onGrab)),
      attach (p, [this] (float v) { value = v; repaint(); }, nullptr)
{
    setBounds (b);
    attach.sendInitialUpdate();
}

Rectangle<float> VRControl::handle (bool top) const
{
    const float v = shown();
    switch (kind)
    {
        case Rider:  return { 142.0f, yv (jlimit (-12.0f, 12.0f, v)) - 35.0f, 56.0f, 74.0f };
        case Output: return { 253.0f, yv (v) - 13.0f, 44.0f, 27.0f };
        case Range:  { const float px = v * 0.5f * 9.25f;
                       return { 44.0f, (top ? 320.0f - px : 320.0f + px) - 13.0f, 44.0f, 27.0f }; }
        case Target: return { 77.0f + (value + 40.0f) / 34.0f * 192.0f - 16.0f, 8.0f, 32.0f, 21.0f };
        default:     return getBounds().toFloat();
    }
}

bool VRControl::hitTest (int x, int y)
{
    const Point<float> p ((float) (x + getX()), (float) (y + getY()));

    if (kind == Knob)
        return p.getDistanceFrom (getBounds().getCentre().toFloat()) <= (getWidth() - 20) * 0.5f + 6.0f;
    if (kind == Range)
        return handle (true).expanded (2.0f).contains (p) || handle (false).expanded (2.0f).contains (p);
    return handle().expanded (2.0f).contains (p);
}

void VRControl::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    if (grabFn)
        grabFn();                                        // p. ej. pasar a Idle antes de mover el Rider a mano

    attach.beginGesture();
    gestureOn = true;
    startNorm = param.convertTo0to1 (shown());
    topHandle = e.getEventRelativeTo (getParentComponent()).position.y < 320.0f;
}

void VRControl::mouseDrag (const MouseEvent& e)
{
    if (! gestureOn)
        return;

    const float dy = (float) e.getDistanceFromDragStartY();
    const float dx = (float) e.getDistanceFromDragStartX();
    float n = startNorm;

    switch (kind)
    {
        case Rider:
        case Output: n -= dy / 9.25f / 24.0f; break;
        case Range:  n += (topHandle ? -dy : dy) * 2.0f / 9.25f / 24.0f; break;
        case Target: n += dx / 192.0f; break;
        case Knob:   n -= dy * 1.6f / 270.0f; break;
    }

    attach.setValueAsPartOfGesture (param.convertFrom0to1 (jlimit (0.0f, 1.0f, n)));
}

void VRControl::mouseUp (const MouseEvent&)
{
    if (gestureOn)
    {
        attach.endGesture();
        gestureOn = false;
    }
}

void VRControl::mouseDoubleClick (const MouseEvent&)
{
    attach.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue()));
}

void VRControl::paint (Graphics& g)
{
    g.addTransform (AffineTransform::translation ((float) -getX(), (float) -getY()));   // dibujar en coords del editor

    switch (kind)
    {
        case Rider:  whiteHandle (g, handle()); break;
        case Output: darkHandle (g, handle()); break;
        case Range:  darkHandle (g, handle (true)); darkHandle (g, handle (false)); break;
        case Target:
        {
            auto r = handle();
            g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.5f), 0, r.getY(),
                                               Colour (0xffbec4d0).withAlpha (0.28f), 0, r.getBottom(), false));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (Colours::white.withAlpha (0.6f));
            g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
            g.setColour (Colour (0xffe0414f));
            g.fillRect (r.getCentreX() - 0.5f, r.getY(), 1.0f, r.getHeight());
            break;
        }
        case Knob: paintKnob (g); break;
    }
}

void VRControl::paintKnob (Graphics& g)
{
    const auto c = getBounds().getCentre().toFloat();
    const float R = (getWidth() - 20) * 0.5f;

    g.setColour (Colour (0xffc8cdd8));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = degreesToRadians (-135.0f + 27.0f * (float) i);
        const Point<float> d (std::sin (a), -std::cos (a));
        g.drawLine (Line<float> (c + d * (R + 3.0f), c + d * (R + 8.0f)), 1.6f);
    }

    ColourGradient body (Colour (0xff3b4152), c.x - R * 0.3f, c.y - R * 0.4f, Colour (0xff05070b), c.x + R, c.y + R, true);
    body.addColour (0.6, Colour (0xff10131b));
    g.setGradientFill (body);
    g.fillEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);
    g.setColour (Colours::black);
    g.drawEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f, 2.0f);

    const float a = degreesToRadians (-135.0f + 270.0f * param.convertTo0to1 (value));
    g.setColour (Colour (0xffeef1f8));
    g.drawLine (Line<float> (c, c + Point<float> (std::sin (a), -std::cos (a)) * (R - 5.0f)), 3.0f);
}

// ───────────────────────────── Editor ─────────────────────────────

VocalRiderPanel::VocalRiderPanel (VocalRiderAudioProcessor& p)
    : proc (p)
{
    setSize (vr::W, vr::H);

    auto& a = proc.apvts;
    auto knobBounds = [] (int cx, int cy, int size) { const int h = size / 2 + 10; return Rectangle<int> (cx - h, cy - h, h * 2, h * 2); };

    rider  = std::make_unique<VRControl> (*a.getParameter ("rider"), VRControl::Rider, Rectangle<int> (130, 170, 80, 304),
                                          [this] { return proc.riderDb.load(); },
                                          [this] { setParam ("rider", proc.riderDb.load()); setParam ("ride", 0.0f); });
    output = std::make_unique<VRControl> (*a.getParameter ("output"), VRControl::Output, Rectangle<int> (240, 190, 70, 260));
    range  = std::make_unique<VRControl> (*a.getParameter ("range"),  VRControl::Range,  Rectangle<int> (40, 190, 56, 260));
    target = std::make_unique<VRControl> (*a.getParameter ("target"), VRControl::Target, Rectangle<int> (60, 6, 226, 26));
    spill  = std::make_unique<VRControl> (*a.getParameter ("spill"),  VRControl::Knob, knobBounds (93, 100, 40));
    vocal  = std::make_unique<VRControl> (*a.getParameter ("vocal"),  VRControl::Knob, knobBounds (170, 88, 58));
    music  = std::make_unique<VRControl> (*a.getParameter ("music"),  VRControl::Knob, knobBounds (274, 88, 58));

    for (auto* c : { rider.get(), output.get(), range.get(), target.get(), spill.get(), vocal.get(), music.get() })
        addAndMakeVisible (c);

    startTimerHz (30);
}

void VocalRiderPanel::setParam (const String& id, float plain)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

float VocalRiderPanel::getParam (const String& id) const { return proc.apvts.getRawParameterValue (id)->load(); }

void VocalRiderPanel::mouseDown (const MouseEvent& e)
{
    const auto p = e.position;

    if (Rectangle<float> (14, 36, 60, 22).contains (p))  { setParam ("ride", 1.0f); return; }
    if (Rectangle<float> (14, 54, 60, 22).contains (p))  { setParam ("ride", 0.0f); return; }
    if (Rectangle<float> (14, 104, 60, 36).contains (p)) { setParam ("slow", getParam ("slow") > 0.5f ? 0.0f : 1.0f); return; }

    for (int i = 0; i < 3; ++i)
        if (Rectangle<float> (104.0f + 45.0f * (float) i, 520, 43, 18).contains (p))
            setParam ("auto", (float) i);
}

// Parte estática de la interfaz, dibujada una sola vez en una imagen
void VocalRiderPanel::paintStatic (Graphics& g)
{
    // Panel superior
    { ColourGradient gr (Colour (0xff2d3547), 0, 0, Colour (0xff0c0f16), 0, 145, false);
      gr.addColour (0.42, Colour (0xff171c28));
      g.setGradientFill (gr); g.fillRect (0, 0, 340, 145); }

    // Panel metálico cepillado
    { ColourGradient gr (Colour (0xffbdbebf), 0, 145, Colour (0xffbcbcbb), 0, 549, false);
      gr.addColour (0.16, Colour (0xffe4e4e3));
      gr.addColour (0.60, Colour (0xffd3d3d2));
      g.setGradientFill (gr); g.fillRect (0, 145, 340, 404);
      Random r (7);
      for (int y = 145; y < 549; ++y) { g.setColour (Colours::black.withAlpha (r.nextFloat() * 0.05f)); g.fillRect (0, y, 340, 1); }
      g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.5f), 0, 145, Colours::transparentBlack, 0, 157, false));
      g.fillRect (0, 145, 340, 12); }

    // Pie
    { g.setGradientFill (ColourGradient (Colour (0xff050505), 0, 549, Colour (0xff101010), 0, 599, false));
      g.fillRect (0, 549, 340, 50);
      g.setColour (Colour (0xff7d7d7d)); g.fillRect (0, 549, 340, 2); }

    // Rótulos del panel superior
    const Colour lab (0xffaeb4c2);
    text (g, "Target", 21, 11, 60, 14, lab);
    text (g, "Ride", 36, 40, 40, 14, lab);
    text (g, "Idle", 36, 58, 40, 14, lab);
    text (g, "Fast", 36, 107, 40, 14, lab);
    text (g, "Slow", 36, 124, 40, 14, lab);
    text (g, "Sensitivity", 184, 42, 70, 13, lab);
    text (g, "Spill", 73, 123, 40, 14, lab, Justification::centred);
    text (g, "Vocal", 150, 123, 40, 14, lab, Justification::centred);
    text (g, "Music", 252, 123, 44, 14, lab, Justification::centred);
    g.setColour (Colour (0xff6b7283));
    g.fillRect (70, 50, 87, 1); g.fillRect (250, 50, 16, 1); g.fillRect (282, 50, 14, 1);

    struct K { int cx, cy, r; } knobs[] = { { 93, 100, 20 }, { 170, 88, 29 }, { 274, 88, 29 } };
    for (auto k : knobs)
    {
        text (g, juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")), (float) (k.cx - k.r - 9), (float) (k.cy + k.r - 9), 10, 12, lab);
        text (g, "+", (float) (k.cx + k.r + 2), (float) (k.cy + k.r - 9), 10, 12, lab);
    }

    // Botón de rejilla
    { Rectangle<float> r (305, 41, 22, 22);
      g.setGradientFill (ColourGradient (Colour (0xffd5d9df), 310, 46, Colour (0xff7d838e), 327, 63, true));
      g.fillEllipse (r);
      g.setColour (Colours::black.withAlpha (0.3f));
      for (float o = 4; o < 22; o += 4) { g.drawLine (305 + o, 43, 305 + o, 61, 1.0f); g.drawLine (307, 41 + o, 325, 41 + o, 1.0f); }
      g.setColour (Colour (0xff2a3040)); g.drawEllipse (r.expanded (1), 2.0f); }

    // Títulos de los faders, canales y pistas
    const Colour dark (0xff37373a);
    text (g, "Range",  26, 166, 80, 15, dark, Justification::centred);
    text (g, "Rider",  130, 166, 80, 15, dark, Justification::centred);
    text (g, "Output", 235, 166, 80, 15, dark, Justification::centred);

    for (float cx : { 66.0f, 170.0f, 275.0f })
    {
        g.setColour (Colour::fromRGBA (60, 60, 64, 36));
        g.fillRoundedRectangle (cx - 15, 195, 30, 253, 3.0f);
        g.setColour (Colour (0xff111113));
        g.fillRoundedRectangle (cx - 2.5f, 195, 5, 253, 2.5f);
        g.setColour (Colour (0xff3a3a3d));
        g.fillRect (cx - 1.0f, 196.0f, 1.0f, 251.0f);
    }
    for (auto pos : { Point<float> (164, 152), Point<float> (298, 168), Point<float> (164, 492) })
    {
        g.setGradientFill (ColourGradient (Colour (0xff6c6c6e), pos.x + 4, pos.y + 4, Colour (0xff111111), pos.x + 13, pos.y + 13, true));
        g.fillEllipse (pos.x, pos.y, 13, 13);
    }

    // Escalas en dB
    for (int d = -12; d <= 12; ++d)
    {
        const float y = yv ((float) d);
        const bool major = d % 6 == 0;
        const float w = major ? 20.0f : (d % 3 == 0 ? 14.0f : 8.0f), h = major ? 2.0f : 1.0f;
        g.setColour (Colour (0xff2b2b2d));
        g.fillRect (158 - w, y - h * 0.5f, w, h);
        g.fillRect (182.0f, y - h * 0.5f, w, h);
        g.fillRect (286.0f, y - h * 0.5f, w, h);
        if (major)
        {
            const String s = d > 0 ? "+" + String (d) : String (d);
            text (g, s, 108, y - 8, 28, 13, Colour (0xff3a3a3c), Justification::centredRight);
            text (g, s, 206, y - 8, 30, 13, Colour (0xff3a3a3c));
            if (d % 12 == 0 || d == 0)
                text (g, s, 306, y - 8, 30, 13, Colour (0xff3a3a3c));
        }
    }

    // Automation
    text (g, "Automation", 137, 503, 66, 14, dark, Justification::centred);
    g.setColour (Colour (0xff444444));
    g.fillRect (104, 514, 33, 1); g.fillRect (203, 514, 33, 1); g.fillRect (104, 514, 1, 5); g.fillRect (235, 514, 1, 5);

    // Logo y LIVE
    g.setFont (Font (FontOptions ("Georgia", 27.0f, Font::bold)));
    g.setColour (Colours::black);       g.drawText ("Vocal Rider", Rectangle<float> (176, 559, 120, 32), Justification::centredLeft, false);
    g.setColour (Colour (0xffd8d8da));  g.drawText ("Vocal Rider", Rectangle<float> (175, 558, 120, 32), Justification::centredLeft, false);
    g.setColour (Colour (0xff0a0a0a));  g.fillRect (293, 566, 36, 17);
    g.setColour (Colour (0xffe8d82a));  g.drawRect (293, 566, 36, 17, 2);
    text (g, "LIVE", 293, 566, 36, 12, Colour (0xfff5e63a), Justification::centred);
}

void VocalRiderPanel::paint (Graphics& g)
{
    // Fondo estático en caché, regenerado a la resolución real de pantalla (nítido en 4K y al escalar)
    const float ps = jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (background.isNull() || std::abs (ps - bgScale) > 0.01f)
    {
        bgScale = ps;
        background = Image (Image::ARGB, roundToInt ((float) vr::W * ps), roundToInt ((float) vr::H * ps), true);
        Graphics ig (background);
        ig.addTransform (AffineTransform::scale (ps));
        paintStatic (ig);
    }
    g.drawImage (background, 0, 0, vr::W, vr::H, 0, 0, background.getWidth(), background.getHeight());

    const float tgt = getParam ("target");
    const float rid = proc.riderDb.load();
    const bool rideParam = getParam ("ride") > 0.5f;
    const bool active = proc.ridingActive.load();

    // Medidor de Target: barra de -40 a -6 dBFS con el nivel de salida
    { Rectangle<float> m (77, 14, 192, 11);
      ColourGradient gr (Colour (0xff3a404c), m.getX(), 0, Colour (0xff3a3f4a), m.getRight(), 0, false);
      gr.addColour (0.45, Colour (0xff8d9199)); gr.addColour (0.62, Colour (0xffc1c3c7));
      g.setGradientFill (gr); g.fillRect (m);
      const float n = jlimit (0.0f, 1.0f, (proc.outputLevelDb.load() + 40.0f) / 34.0f);
      g.setGradientFill (ColourGradient (Colour (0xfff6ee4a), 0, m.getY(), Colour (0xffc9c117), 0, m.getBottom(), false));
      g.fillRect (m.getX(), m.getY(), n * m.getWidth(), m.getHeight());
      g.setColour (Colour (0xff05070b)); g.drawRect (m, 1.0f); }

    // LEDs Ride / Idle
    auto led = [&g] (float x, float y, bool on, Colour hi, Colour mid, Colour lo)
    {
        if (on) { g.setColour (mid.withAlpha (0.35f)); g.fillEllipse (x - 4, y - 4, 22, 22);
                  g.setGradientFill (ColourGradient (hi, x + 5, y + 4, lo, x + 14, y + 14, true)); }
        else      g.setGradientFill (ColourGradient (Colour (0xff2f343c), x + 5, y + 4, Colour (0xff0a0c10), x + 14, y + 14, true));
        g.fillEllipse (x, y, 14, 14);
        g.setColour (Colours::black); g.drawEllipse (x, y, 14, 14, 1.0f);
    };
    const bool rideLit = rideParam && active;
    led (18, 40, rideLit,  Colour (0xffc4ffc9), Colour (0xff2fe040), Colour (0xff0b6a14));
    led (18, 58, ! rideLit, Colour (0xffffe9b0), Colour (0xfff0a21a), Colour (0xff7a4a05));

    // Interruptor Fast / Slow
    g.setColour (Colour (0xff05070b)); g.fillRect (17, 108, 13, 28);
    g.setColour (Colour (0xff4a5160)); g.drawRect (17, 108, 13, 28, 1);
    g.setGradientFill (ColourGradient (Colour (0xffb9bdc6), 0, 0, Colour (0xff6c717c), 0, 12, false));
    g.fillRect (Rectangle<float> (19, getParam ("slow") > 0.5f ? 123.0f : 110.0f, 9, 12));

    // Valores de los knobs Vocal / Music
    auto knobTxt = [&] (float v, float cx)
    {
        const int n = roundToInt (v);
        text (g, n > 0 ? "+" + String (n) : String (n), cx - 15, 41, 30, 14, Colour (0xffaeb4c2), Justification::centred);
    };
    knobTxt (getParam ("vocal"), 170);
    knobTxt (getParam ("music"), 274);

    // Marcador de nivel de la voz respecto al Target
    { const float y = yv (jlimit (-12.0f, 12.0f, proc.inputLevelDb.load() - tgt));
      g.setColour (Colour::fromRGBA (214, 52, 88, 190)); g.fillRect (68.0f, y, 82.0f, 1.0f);
      Path t; t.addTriangle (34, y - 5, 34, y + 5, 41, y);
      g.setColour (Colour (0xff2c3f9b)); g.fillPath (t); }

    // Cajas de valor
    auto box = [&] (float cx, float v)
    {
        g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (cx - 20, 469, 40, 17, 2.0f);
        g.setColour (Colour (0xff5a5a5c)); g.drawRoundedRectangle (cx - 19.5f, 469.5f, 39, 16, 2.0f, 1.0f);
        text (g, fmt (v), cx - 20, 471, 40, 12, Colours::white, Justification::centred);
    };
    box (66, getParam ("range"));
    box (170, rid);
    box (275, getParam ("output"));

    // Botones de Automation
    const int mode = (int) getParam ("auto");
    const char* names[] = { "OFF", "WRITE", "READ" };
    const Colour bright[] = { Colour (0xffe2db5a), Colour (0xffc42a33), Colour (0xff33a936) };
    const Colour dim[]    = { Colour (0xff6d6a35), Colour (0xff4a1316), Colour (0xff17401a) };
    for (int i = 0; i < 3; ++i)
    {
        Rectangle<float> r (104.0f + 45.0f * (float) i, 520, 43, 18);
        const bool on = i == mode;
        if (on && i > 0) { g.setColour (bright[i].withAlpha (0.4f)); g.fillRoundedRectangle (r.expanded (3), 4.0f); }
        g.setColour (on ? bright[i] : dim[i]); g.fillRoundedRectangle (r, 2.0f);
        g.setColour (Colours::white.withAlpha (0.3f)); g.fillRect (r.getX() + 1, r.getY() + 1, r.getWidth() - 2, 1.0f);
        g.setColour (Colours::black); g.drawRoundedRectangle (r, 2.0f, 1.0f);
        text (g, names[i], r.getX(), r.getY() + 2, r.getWidth(), 12, i == 0 && on ? Colours::black : Colours::white, Justification::centred);
    }
}

// ───────────────────────────── Ventana del plugin ─────────────────────────────

VocalRiderEditor::VocalRiderEditor (VocalRiderAudioProcessor& p)
    : AudioProcessorEditor (&p), panel (p)
{
    addAndMakeVisible (panel);

    setResizeLimits (vr::W, vr::H, vr::W * 3, vr::H * 3);
    getConstrainer()->setFixedAspectRatio ((double) vr::W / (double) vr::H);
    setResizable (true, true);
    setSize (vr::W, vr::H);
}

void VocalRiderEditor::resized()
{
    panel.setBounds (0, 0, vr::W, vr::H);
    panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) vr::W));
}
