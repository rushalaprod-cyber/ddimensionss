#include "GrainEngine.h"

namespace ddim
{
float GrainEngine::windowValue (Window w, float x)
{
    using juce::MathConstants;
    x = juce::jlimit (0.f, 1.f, x);
    const double t = MathConstants<double>::twoPi * x;
    switch (w)
    {
        case Window::hann:        return (float) (0.5 - 0.5 * std::cos (t));
        case Window::hamming:     return (float) (0.54 - 0.46 * std::cos (t));
        case Window::blackman:    return (float) juce::jmax (0.0, 0.42 - 0.5 * std::cos (t) + 0.08 * std::cos (2.0 * t));
        case Window::rectangular: return 1.f;
        case Window::gaussian:
        {
            // gaussienne (sigma = 0.18 de la longueur), recalee pour valoir 0 aux bords
            auto g = [] (double v) { const double d = (v - 0.5) / 0.18; return std::exp (-0.5 * d * d); };
            const double g0 = g (0.0);
            return (float) juce::jmax (0.0, (g (x) - g0) / (1.0 - g0));
        }
        case Window::count: break;
    }
    return 0.f;
}

void GrainEngine::prepare (double sampleRate, int)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    bufSize = juce::nextPowerOfTwo ((int) std::ceil (sr * bufferSeconds));
    mask = bufSize - 1;
    ring.setSize (2, bufSize, false, true, false);
    for (int w = 0; w < (int) Window::count; ++w)
        for (int i = 0; i <= windowSize; ++i)
            tables[(size_t) w][(size_t) i] = windowValue ((Window) w, (float) i / (float) windowSize);
    reset();
}

void GrainEngine::reset()
{
    ring.clear();
    writeCount = 0;
    for (auto& g : grains) g.active = false;
    samplesToNext = 0.0;
    rng.setSeed (0x0dd1);
    numActive = 0;
    // la file d'evenements n'est pas videe ici : l'interface peut la lire en meme temps
}

inline float GrainEngine::readHermite (int ch, double pos) const noexcept
{
    // interpolation Hermite 4 points (Catmull-Rom) : peu d'aliasing, cout faible
    const auto ip = (juce::int64) std::floor (pos);
    const float f = (float) (pos - (double) ip);
    const float* d = ring.getReadPointer (ch);
    const float xm1 = d[(ip - 1) & mask], x0 = d[ip & mask], x1 = d[(ip + 1) & mask], x2 = d[(ip + 2) & mask];
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

void GrainEngine::pushEvent (const GrainEvent& e) noexcept
{
    const auto scope = fifo.write (1);
    if (scope.blockSize1 > 0) events[(size_t) scope.startIndex1] = e;
    else if (scope.blockSize2 > 0) events[(size_t) scope.startIndex2] = e;
    // file pleine (interface fermee) : on perd l'evenement, jamais le son
}

int GrainEngine::readEvents (GrainEvent* dest, int maxCount)
{
    const auto scope = fifo.read (juce::jmin (maxCount, fifo.getNumReady()));
    int n = 0;
    for (int i = 0; i < scope.blockSize1; ++i) dest[n++] = events[(size_t) (scope.startIndex1 + i)];
    for (int i = 0; i < scope.blockSize2; ++i) dest[n++] = events[(size_t) (scope.startIndex2 + i)];
    return n;
}

void GrainEngine::spawn (const GrainParams& p)
{
    Grain* g = nullptr;
    for (auto& c : grains)
        if (! c.active) { g = &c; break; }
    if (g == nullptr) return;   // 128 grains deja actifs : on saute cette naissance (pas de coupure)

    const double rate = std::pow (2.0, (double) juce::jlimit (-24.f, 24.f, p.pitchSemis) / 12.0);
    const int length = juce::jlimit (16, bufSize / 4, (int) std::lround (juce::jlimit (1.f, 2000.f, p.sizeMs) * 0.001 * sr));

    // distance derriere la tete d'ecriture, bornee pour que le grain ne rattrape jamais
    // la tete d'ecriture (transposition vers le haut) ni ne sorte du buffer (vers le bas)
    double dist = (double) juce::jlimit (0.f, maxPositionMs, p.positionMs) * 0.001 * sr;
    dist += (double) juce::jlimit (0.f, 1000.f, p.sprayMs) * 0.001 * sr * (rng.nextDouble() * 2.0 - 1.0);
    const double minDist = 4.0 + juce::jmax (0.0, (double) length * (rate - 1.0));
    const double maxDist = (double) bufSize - 8.0 - juce::jmax (0.0, (double) length * (1.0 - rate));
    dist = juce::jlimit (minDist, juce::jmax (minDist, maxDist), dist);

    g->active = true;
    g->readPos = (double) (writeCount - 1) - dist;
    g->rate = rate;
    g->length = length;
    g->age = 0;
    // 1 ms de fondu aux bords pour toutes les fenetres (Hamming et rectangulaire ne valent pas 0 aux bords)
    g->fade = juce::jmax (1, juce::jmin (length / 2, (int) std::lround (0.001 * sr)));
    g->gain = normGain;
    g->window = tables[(size_t) p.window].data();

    GrainEvent e;
    e.position01 = (float) juce::jlimit (0.0, 1.0, dist / ((double) maxPositionMs * 0.001 * sr + 1.0));
    e.pitchSemis = p.pitchSemis;
    e.sizeMs = (float) length * 1000.f / (float) sr;
    e.amp = normGain;
    pushEvent (e);
}

void GrainEngine::process (const float* const* in, int numIn, float* outL, float* outR, int n, const GrainParams& p)
{
    const float density = juce::jlimit (0.1f, 500.f, p.density);
    const float jitter = juce::jlimit (0.f, 1.f, p.jitter);
    // compensation de niveau : nombre moyen de grains superposes
    const float overlap = density * juce::jlimit (1.f, 2000.f, p.sizeMs) * 0.001f;
    normGain = 1.f / std::sqrt (juce::jmax (1.f, overlap * 0.5f));
    const double step = (double) density / sr;
    const float* inL = in[0];
    const float* inR = numIn > 1 ? in[1] : in[0];
    float* wl = ring.getWritePointer (0);
    float* wr = ring.getWritePointer (1);

    for (int i = 0; i < n; ++i)
    {
        const int wi = (int) (writeCount & mask);
        wl[wi] = inL[i];
        wr[wi] = inR[i];
        ++writeCount;

        // ordonnanceur : phase qui avance de density/sr ; seuil aleatoire avec le jitter
        samplesToNext -= step;
        while (samplesToNext <= 0.0)
        {
            spawn (p);
            samplesToNext += 1.0 + (double) jitter * 0.9 * (rng.nextDouble() * 2.0 - 1.0);
        }

        float l = 0.f, r = 0.f;
        for (auto& g : grains)
        {
            if (! g.active) continue;
            const float ph = (float) g.age * (float) windowSize / (float) g.length;
            const int wi0 = (int) ph;
            const float wf = ph - (float) wi0;
            float w = g.window[wi0] + wf * (g.window[juce::jmin (wi0 + 1, windowSize)] - g.window[wi0]);
            const int edge = juce::jmin (g.age, g.length - 1 - g.age);
            if (edge < g.fade) w *= (float) juce::jmax (0, edge) / (float) g.fade;
            w *= g.gain;
            l += w * readHermite (0, g.readPos);
            r += w * readHermite (1, g.readPos);
            g.readPos += g.rate;
            if (++g.age >= g.length) g.active = false;
        }
        outL[i] = l;
        outR[i] = r;
    }

    int count = 0;
    for (auto& g : grains) count += g.active ? 1 : 0;
    numActive.store (count, std::memory_order_relaxed);
}
}
