#include "Views.h"

using namespace venom;

//==============================================================================
namespace
{
    float yForPitch (juce::Rectangle<float> r, float st) { return r.getCentreY() - (st / 24.f) * r.getHeight() * 0.46f; }
}

void GrainView::timerCallback()
{
    ddim::GrainEvent buf[256];
    int n, got = 0;
    while ((n = proc.engine.readEvents (buf, 256)) > 0)
        for (int i = 0; i < n; ++i, ++got)
        {
            auto& p = particles[(size_t) next];
            next = (next + 1) % (int) particles.size();
            p.e = buf[i];
            p.life = 1.f;
        }
    int count = 0;
    for (auto& p : particles)
        if (p.life > 0.f) { p.life -= 1.f / 40.f; ++count; }   // trace qui s'eteint en 2/3 s, sans mouvement invente
    if (count > 0 || alive > 0 || got > 0) repaint();
    alive = count;
}

void GrainView::paint (juce::Graphics& g)
{
    using namespace juce;
    const float s = (float) getWidth() / 770.f;
    auto r = getLocalBounds().toFloat().reduced (16.f * s, 10.f * s).withTrimmedTop (22.f * s).withTrimmedBottom (14.f * s).withTrimmedLeft (34.f * s);
    g.setFont (font (10.5f * s));
    for (int sec = 0; sec <= 4; ++sec)
    {
        const float x = r.getRight() - r.getWidth() * (float) sec / 4.f;
        g.setColour (edge.withAlpha (0.7f));
        g.drawVerticalLine (roundToInt (x), r.getY(), r.getBottom());
        g.setColour (dim.withAlpha (0.8f));
        if (sec == 0) g.drawText ("maintenant", Rectangle<float> (x - 80.f * s, r.getBottom() + 1.f, 80.f * s, 12.f * s), Justification::centredRight);
        else g.drawText ("-" + String (sec) + " s", Rectangle<float> (x - 40.f * s, r.getBottom() + 1.f, 80.f * s, 12.f * s), Justification::centred);
    }
    for (int st : { 24, 12, 0, -12, -24 })
    {
        const float y = yForPitch (r, (float) st);
        g.setColour (st == 0 ? edge.brighter (0.4f) : edge.withAlpha (0.5f));
        g.drawHorizontalLine (roundToInt (y), r.getX(), r.getRight());
        g.setColour (dim.withAlpha (0.8f));
        g.drawText ((st > 0 ? "+" : "") + String (st), Rectangle<float> (r.getX() - 34.f * s, y - 6.f * s, 30.f * s, 12.f * s), Justification::centredRight);
    }
    // tete de lecture moyenne (POSITION) : ligne fine
    const float posMs = proc.apvts.getRawParameterValue ("position")->load();
    const float px = r.getRight() - r.getWidth() * jlimit (0.f, 1.f, posMs / 4000.f);
    g.setColour (accent.withAlpha (0.25f));
    g.drawVerticalLine (roundToInt (px), r.getY(), r.getBottom());

    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (r.expanded (6.f * s).toNearestInt());
    for (const auto& p : particles)
    {
        if (p.life <= 0.f) continue;
        const float x = r.getRight() - r.getWidth() * p.e.position01;
        const float y = yForPitch (r, p.e.pitchSemis);
        const float rad = jlimit (1.5f, 13.f, (1.2f + std::sqrt (p.e.sizeMs) * 0.5f) * s);
        const float a = p.life * jlimit (0.3f, 1.f, p.e.amp * 1.4f);
        // halo decale selon le panoramique reel du grain (gauche / droite)
        g.setColour (accent.withAlpha (a * 0.16f));
        g.fillEllipse (Rectangle<float> (rad * 4.f, rad * 4.f).withCentre ({ x + p.e.pan * rad * 1.5f, y }));
        g.setColour (accent.interpolatedWith (Colours::white, 0.25f).withAlpha (a));
        g.fillEllipse (Rectangle<float> (rad * 2.f, rad * 2.f).withCentre ({ x, y }));
        if (p.e.reversed)
        {   // grain lu a l'envers : petit trait vers la droite (sens de lecture)
            g.setColour (Colours::white.withAlpha (a * 0.8f));
            g.drawLine (x - rad * 1.8f, y, x + rad * 1.8f, y, jmax (1.f, s));
        }
    }
}

//==============================================================================
void StereoView::timerCallback()
{
    corr += 0.25f * (proc.wetCorr.load() - corr);
    side += 0.25f * (proc.wetSide.load() - side);
    repaint();
}

void StereoView::paint (juce::Graphics& g)
{
    using namespace juce;
    const float s = (float) getWidth() / 196.f;
    auto r = getLocalBounds().toFloat().reduced (12.f * s, 10.f * s).withTrimmedTop (22.f * s);
    auto info = r.removeFromBottom (40.f * s);
    auto sq = r.withSizeKeepingCentre (jmin (r.getWidth(), r.getHeight()), jmin (r.getWidth(), r.getHeight()));
    const auto c = sq.getCentre();
    const float R = sq.getWidth() * 0.5f;
    g.setColour (edge.withAlpha (0.8f));
    g.drawLine (c.x, sq.getY(), c.x, sq.getBottom(), 1.f);
    g.drawLine (sq.getX(), c.y, sq.getRight(), c.y, 1.f);
    g.setColour (edge.withAlpha (0.5f));
    g.drawLine (c.x - R * 0.7f, c.y - R * 0.7f, c.x + R * 0.7f, c.y + R * 0.7f, 1.f);
    g.drawLine (c.x - R * 0.7f, c.y + R * 0.7f, c.x + R * 0.7f, c.y - R * 0.7f, 1.f);
    g.setColour (dim.withAlpha (0.7f));
    g.setFont (font (9.f * s));
    g.drawText ("l", Rectangle<float> (sq.getX(), sq.getY(), 14.f * s, 12.f * s), Justification::centred);
    g.drawText ("r", Rectangle<float> (sq.getRight() - 14.f * s, sq.getY(), 14.f * s, 12.f * s), Justification::centred);

    // goniometre : x = side, y = mid, echelle auto douce (les points restent visibles a bas niveau)
    float peak = 1.0e-4f;
    for (int i = 0; i < DdimProcessor::scopeSize; ++i)
        peak = jmax (peak, std::abs (proc.scopeL[(size_t) i].load (std::memory_order_relaxed)), std::abs (proc.scopeR[(size_t) i].load (std::memory_order_relaxed)));
    const float k = R * 0.9f / jmax (0.05f, peak * 1.2f);
    g.setColour (accent.withAlpha (0.55f));
    for (int i = 0; i < DdimProcessor::scopeSize; ++i)
    {
        const float l = proc.scopeL[(size_t) i].load (std::memory_order_relaxed), rr = proc.scopeR[(size_t) i].load (std::memory_order_relaxed);
        const float x = (rr - l) * 0.7071f * k, y = (l + rr) * 0.7071f * k;
        g.fillRect (c.x + jlimit (-R, R, x) - 0.75f * s, c.y - jlimit (-R, R, y) - 0.75f * s, 1.5f * s, 1.5f * s);
    }

    // correlation (-1 .. +1) et largeur (part de side)
    auto row = [&] (Rectangle<float> a, const String& name, float v01, const String& val, bool bipolar)
    {
        g.setColour (dim);
        g.setFont (font (9.5f * s));
        g.drawText (name, a.removeFromLeft (52.f * s), Justification::centredLeft);
        g.setColour (text);
        g.drawText (val, a.removeFromRight (34.f * s), Justification::centredRight);
        auto bar = a.reduced (4.f * s, a.getHeight() * 0.36f);
        g.setColour (track);
        g.fillRoundedRectangle (bar, 1.5f * s);
        g.setColour (accent);
        if (bipolar)
        {
            const float x0 = bar.getCentreX(), x1 = bar.getX() + bar.getWidth() * v01;
            g.fillRoundedRectangle (Rectangle<float> (jmin (x0, x1), bar.getY(), jmax (1.5f * s, std::abs (x1 - x0)), bar.getHeight()), 1.5f * s);
        }
        else g.fillRoundedRectangle (bar.withWidth (jmax (1.5f * s, bar.getWidth() * v01)), 1.5f * s);
    };
    row (info.removeFromTop (20.f * s), u8 ("corrélation"), (corr + 1.f) * 0.5f, String (corr, 2), true);
    row (info, "largeur", jlimit (0.f, 1.f, side * 2.f), String (roundToInt (side * 200.f)) + " %", false);
}

//==============================================================================
void Meters::timerCallback()
{
    auto take = [] (std::atomic<float>& a) { return a.exchange (0.f, std::memory_order_relaxed); };
    const float i = take (proc.inPeak), l = take (proc.outPeakL), r = take (proc.outPeakR);
    in = juce::jmax (i, in * 0.82f);
    outL = juce::jmax (l, outL * 0.82f);
    outR = juce::jmax (r, outR * 0.82f);
    // maintien des crêtes 1,5 s
    holdL = juce::jmax (holdL, l); holdR = juce::jmax (holdR, r);
    if (++holdCount > 45) { holdL = outL; holdR = outR; holdCount = 0; }
    repaint();
}

void Meters::paint (juce::Graphics& g)
{
    using namespace juce;
    const float s = (float) getWidth() / 228.f;
    auto r = getLocalBounds().toFloat().reduced (14.f * s, 10.f * s).withTrimmedTop (24.f * s);
    auto foot = r.removeFromBottom (54.f * s);
    auto toY = [&] (float lin, Rectangle<float> b)
    {
        const float db = Decibels::gainToDecibels (lin, -60.f);
        return b.getBottom() - b.getHeight() * jlimit (0.f, 1.f, (db + 60.f) / 66.f);   // -60 .. +6 dBFS
    };
    const float bw = 18.f * s, gap = 10.f * s;
    auto cols = r.withSizeKeepingCentre (bw * 3.f + gap * 2.f + 40.f * s, r.getHeight());
    auto scaleArea = cols.removeFromLeft (40.f * s);
    g.setFont (font (9.f * s));
    for (int db : { 6, 0, -6, -12, -24, -36, -48, -60 })
    {
        const float y = toY (Decibels::decibelsToGain ((float) db, -100.f), r);
        g.setColour (db == 0 ? text.withAlpha (0.6f) : dim.withAlpha (0.7f));
        g.drawText ((db > 0 ? "+" : "") + String (db), Rectangle<float> (scaleArea.getX(), y - 6.f * s, 32.f * s, 12.f * s), Justification::centredRight);
    }
    auto bar = [&] (Rectangle<float> b, float v, float hold, const String& name)
    {
        g.setColour (track);
        g.fillRoundedRectangle (b, 3.f * s);
        const float y = toY (v, b);
        const bool over = v > 1.f;
        g.setColour (over ? Colour (0xffd8333c) : accent);
        g.fillRoundedRectangle (b.withTop (y), 3.f * s);
        if (hold > 1.0e-4f)
        {
            g.setColour (hold > 1.f ? Colour (0xffd8333c) : text);
            g.fillRect (b.getX(), toY (hold, b) - 1.f, b.getWidth(), 2.f * s);
        }
        g.setColour (dim);
        g.drawText (name, Rectangle<float> (b.getX() - 6.f * s, b.getBottom() + 2.f * s, b.getWidth() + 12.f * s, 12.f * s), Justification::centred);
    };
    auto barsArea = cols.withTrimmedBottom (14.f * s);
    bar (barsArea.removeFromLeft (bw), in, 0.f, "in");
    barsArea.removeFromLeft (gap);
    bar (barsArea.removeFromLeft (bw), outL, holdL, "l");
    barsArea.removeFromLeft (gap);
    bar (barsArea.removeFromLeft (bw), outR, holdR, "r");

    const float pk = jmax (holdL, holdR);
    g.setColour (pk > 1.f ? Colour (0xffd8333c) : text);
    g.setFont (font (13.f * s));
    g.drawText ("out " + (pk > 1.0e-5f ? String (Decibels::gainToDecibels (pk), 1) + " dB" : String ("-inf")), foot.removeFromTop (22.f * s), Justification::centred);
    g.setColour (dim);
    g.setFont (font (11.f * s));
    const int n = proc.engine.activeGrains();
    g.drawText (String (n) + (n == 1 ? " grain actif" : " grains actifs") + (proc.engine.isFrozen() ? "  ·  freeze" : ""), foot, Justification::centred);
}

//==============================================================================
PitchRuler::PitchRuler (DdimProcessor& p)
    : proc (p), att (*p.apvts.getParameter ("pitch"), [this] (float) { repaint(); }, &p.undo)
{
    setTooltip (u8 ("clique ou glisse pour choisir la transposition (calée sur les paliers du mode). double-clic = 0."));
    getProperties().set ("title", "pitch");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    startTimerHz (20);
}

void PitchRuler::timerCallback()
{
    const float v = proc.effectivePitch();
    const int m = (int) proc.apvts.getRawParameterValue ("pitchMode")->load();
    const float st = proc.apvts.getRawParameterValue ("pitchStep")->load();
    if (v != shown || m != shownMode || st != shownStep) { shown = v; shownMode = m; shownStep = st; repaint(); }
}

juce::Rectangle<float> PitchRuler::scale() const { return getLocalBounds().toFloat().reduced (18.f, 0.f).withTrimmedTop ((float) getHeight() * 0.3f).withTrimmedBottom ((float) getHeight() * 0.25f); }

float PitchRuler::pitchAt (float x) const
{
    auto r = scale();
    const float raw = juce::jmap (juce::jlimit (r.getX(), r.getRight(), x), r.getX(), r.getRight(), ddim::pitchMin, ddim::pitchMax);
    return ddim::quantizePitch (raw, (int) proc.apvts.getRawParameterValue ("pitchMode")->load(), proc.apvts.getRawParameterValue ("pitchStep")->load());
}

void PitchRuler::mouseDown (const juce::MouseEvent& e) { att.beginGesture(); att.setValueAsPartOfGesture (pitchAt (e.position.x)); }
void PitchRuler::mouseDrag (const juce::MouseEvent& e) { att.setValueAsPartOfGesture (pitchAt (e.position.x)); }
void PitchRuler::mouseUp (const juce::MouseEvent&) { att.endGesture(); }
void PitchRuler::mouseDoubleClick (const juce::MouseEvent&) { att.setValueAsCompleteGesture (0.f); }

void PitchRuler::paint (juce::Graphics& g)
{
    using namespace juce;
    auto r = scale();
    const float h = (float) getHeight();
    const int mode = (int) proc.apvts.getRawParameterValue ("pitchMode")->load();
    const float step = proc.apvts.getRawParameterValue ("pitchStep")->load();
    auto xOf = [&] (float st) { return jmap (st, ddim::pitchMin, ddim::pitchMax, r.getX(), r.getRight()); };

    g.setColour (track);
    g.fillRoundedRectangle (r.withHeight (3.f).withY (r.getCentreY() - 1.5f), 1.5f);
    // demi-tons (traits fins), octaves (traits longs + libelle)
    for (int st = -24; st <= 24; ++st)
    {
        const bool oct = st % 12 == 0;
        g.setColour (dim.withAlpha (oct ? 0.8f : 0.3f));
        const float x = xOf ((float) st), len = oct ? r.getHeight() * 0.5f : r.getHeight() * 0.22f;
        g.drawLine (x, r.getCentreY() - len, x, r.getCentreY() + len, 1.f);
        if (oct)
        {
            g.setFont (font (h * 0.17f));
            g.drawText ((st > 0 ? "+" : "") + String (st), Rectangle<float> (x - 20.f, r.getBottom() + 2.f, 40.f, h * 0.2f), Justification::centred);
        }
    }
    // paliers du mode actif (points d'accent)
    if (mode != ddim::pitchContinuous)
    {
        const float st = mode == ddim::pitchSemitone ? 1.f : (mode == ddim::pitchOctave ? 12.f : jlimit (0.1f, 24.f, step));
        if (st >= 0.4f)
            for (float v = 0.f; v <= ddim::pitchMax + 1.0e-3f; v += st)
                for (float sgn : { 1.f, -1.f })
                {
                    if (v == 0.f && sgn < 0.f) continue;
                    g.setColour (accent.withAlpha (0.55f));
                    g.fillEllipse (Rectangle<float> (4.f, 4.f).withCentre ({ xOf (sgn * v), r.getCentreY() }));
                }
    }
    // valeur jouee
    const float v = proc.effectivePitch();
    const float x = xOf (v);
    g.setColour (accent);
    g.fillRoundedRectangle (Rectangle<float> (4.f, r.getHeight() * 1.2f).withCentre ({ x, r.getCentreY() }), 2.f);
    const auto name = ddim::intervalName (v);
    g.setColour (text);
    g.setFont (font (h * 0.16f));
    g.drawText (ddim::pitchText (v) + (name.isNotEmpty() ? "  " + lower (name) : String()),
                Rectangle<float> (x - 110.f, 0.f, 220.f, h * 0.28f).constrainedWithin (getLocalBounds().toFloat()), Justification::centred);
}

//==============================================================================
void WindowView::paint (juce::Graphics& g)
{
    using namespace juce;
    auto r = getLocalBounds().toFloat().reduced (6.f);
    g.setColour (track);
    g.drawHorizontalLine (roundToInt (r.getBottom()), r.getX(), r.getRight());
    const auto w = (ddim::Window) jlimit (0, (int) ddim::Window::count - 1, shown < 0 ? 0 : shown);
    Path p;
    for (int i = 0; i <= 128; ++i)
    {
        const float ph = (float) i / 128.f;
        const float y = r.getBottom() - r.getHeight() * ddim::GrainEngine::windowValue (w, ph);
        const float x = r.getX() + r.getWidth() * ph;
        if (i == 0) p.startNewSubPath (x, r.getBottom());
        p.lineTo (x, y);
    }
    p.lineTo (r.getRight(), r.getBottom());
    g.setColour (accent.withAlpha (0.12f));
    g.fillPath (p);
    g.setColour (accent);
    g.strokePath (p, PathStrokeType (1.5f));
}
