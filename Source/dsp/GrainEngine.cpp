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
    dcR = (float) std::exp (-juce::MathConstants<double>::twoPi * 20.0 / sr);   // anti-DC a 20 Hz dans la boucle
    gainSmooth = 1.f - (float) std::exp (-1.0 / (0.01 * sr));                    // niveaux lisses en ~10 ms
    reset();
}

void GrainEngine::reset()
{
    ring.clear();
    writeCount = 0;
    for (auto& g : grains) g.active = false;
    numAct = 0;
    numFree = maxGrains;
    for (int i = 0; i < maxGrains; ++i) freeList[(size_t) i] = maxGrains - 1 - i;
    ptPhase.fill (0.0); ptThreshold.fill (1.0); ptWasOn.fill (false);
    srcGain.fill (0.f); srcNorm.fill (1.f);
    phase = 0.0;
    threshold = 1.0;
    rng.setSeed (0x0dd1);
    numActive = 0;
    for (int ch = 0; ch < 2; ++ch)
    {
        lowCut[ch].reset(); highCut[ch].reset();
        fbPrev[ch] = dcX[ch] = dcY[ch] = 0.f;
    }
    lcHz = 20.f; hcHz = 20000.f;
    fbGain = 0.f;
    inFade = 1.f; inFadeStep = 0.f;
    widthNow = 1.f;
    wasFrozen = false;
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

void GrainEngine::spawn (const GrainParams& p, int src)
{
    if (numFree == 0) return;   // reserve pleine : on saute cette naissance (pas de coupure)

    // reglages de la source : le nuage (potards globaux) ou un point
    const bool cloud = src >= maxPoints;
    const PointParams* pt = cloud ? nullptr : &p.points[(size_t) src];
    const float posMs = cloud ? p.positionMs : pt->positionMs;
    const float sizeMs = cloud ? p.sizeMs : pt->sizeMs;
    const float pitch = cloud ? p.pitchSemis : pt->pitchSemis;
    const float revProb = cloud ? p.reverse : pt->reverse;
    const float panCentre = cloud ? 0.f : juce::jlimit (-1.f, 1.f, pt->pan);

    const int gi = freeList[(size_t) --numFree];
    Grain* g = &grains[(size_t) gi];
    activeList[(size_t) numAct++] = gi;

    const float rnd = juce::jlimit (0.f, 24.f, p.pitchRandom);
    const float semis = juce::jlimit (-36.f, 36.f, pitch + (rnd > 0.f ? rnd * (rng.nextFloat() * 2.f - 1.f) : 0.f));
    const bool reversed = revProb > 0.f && rng.nextFloat() < revProb;
    const double speed = std::pow (2.0, (double) semis / 12.0);
    const double rate = reversed ? -speed : speed;
    const int length = juce::jlimit (16, bufSize / 4, (int) std::lround (juce::jlimit (1.f, 2000.f, sizeMs) * 0.001 * sr));

    // distance derriere la tete d'ecriture, bornee pour que le grain ne croise jamais la tete
    // d'ecriture et ne sorte jamais du buffer pendant toute sa vie
    double dist = (double) juce::jlimit (0.f, maxPositionMs, posMs) * 0.001 * sr;
    dist += (double) juce::jlimit (0.f, 1000.f, p.sprayMs) * 0.001 * sr * (rng.nextDouble() * 2.0 - 1.0);
    const double head = p.freeze ? 0.0 : 1.0;                  // vitesse de la tete d'ecriture
    const double drift = (double) length * (head - rate);      // variation de la distance pendant le grain
    const double minDist = 4.0 - juce::jmin (0.0, drift);
    const double maxDist = (double) bufSize - 8.0 - juce::jmax (0.0, drift);
    dist = juce::jlimit (minDist, juce::jmax (minDist, maxDist), dist);

    // panoramique a puissance constante (centre = gain 1)
    const float pan = juce::jlimit (-1.f, 1.f, panCentre + juce::jlimit (0.f, 1.f, p.spread) * (rng.nextFloat() * 2.f - 1.f));
    const float ang = (pan + 1.f) * juce::MathConstants<float>::pi * 0.25f;

    g->active = true;
    g->readPos = (double) (writeCount - 1) - dist;
    g->rate = rate;
    g->length = length;
    g->age = 0;
    // 1 ms de fondu aux bords pour toutes les fenetres (Hamming et rectangulaire ne valent pas 0 aux bords)
    g->fade = juce::jmax (1, juce::jmin (length / 2, (int) std::lround (0.001 * sr)));
    const float norm = srcNorm[(size_t) juce::jmin (src, maxPoints)];
    g->gainL = norm * std::cos (ang) * juce::MathConstants<float>::sqrt2;
    g->gainR = norm * std::sin (ang) * juce::MathConstants<float>::sqrt2;
    g->src = juce::jmin (src, maxPoints);
    g->window = tables[(size_t) p.window].data();

    GrainEvent e;
    e.position01 = (float) juce::jlimit (0.0, 1.0, dist / ((double) maxPositionMs * 0.001 * sr + 1.0));
    e.pitchSemis = semis;
    e.sizeMs = (float) length * 1000.f / (float) sr;
    e.amp = norm * (cloud ? p.cloud : pt->gain);
    e.source = cloud ? -1 : src;
    e.pan = pan;
    e.reversed = reversed;
    pushEvent (e);
}

static inline float softClip (float x) noexcept
{
    // saturation douce (approximation rationnelle de tanh), gain 1 pour les petits signaux
    if (x > 3.f) return 1.f;
    if (x < -3.f) return -1.f;
    const float x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}

void GrainEngine::process (const float* const* in, int numIn, float* outL, float* outR, int n, const GrainParams& p)
{
    const float density = juce::jlimit (0.1f, 500.f, p.density);
    const float jitter = juce::jlimit (0.f, 1.f, p.jitter);
    // compensation de niveau : nombre moyen de grains superposes
    const float overlap = density * juce::jlimit (1.f, 2000.f, p.sizeMs) * 0.001f;
    normGain = 1.f / std::sqrt (juce::jmax (1.f, overlap * 0.5f));
    srcNorm[(size_t) maxPoints] = normGain;

    // niveaux cibles : solo d'un point = on n'entend que les points en solo (le nuage se tait)
    bool anySolo = false;
    for (const auto& pt : p.points) anySolo = anySolo || (pt.on && pt.solo);
    std::array<float, maxPoints + 1> target {};
    std::array<double, maxPoints> ptStep {};
    for (int k = 0; k < maxPoints; ++k)
    {
        const auto& pt = p.points[(size_t) k];
        const bool audible = pt.on && ! pt.mute && (! anySolo || pt.solo);
        target[(size_t) k] = audible ? juce::jlimit (0.f, 2.f, pt.gain) : 0.f;
        const float d = juce::jlimit (0.5f, 100.f, pt.density);
        ptStep[(size_t) k] = pt.on ? (double) d / sr : 0.0;
        const float ov = d * juce::jlimit (1.f, 2000.f, pt.sizeMs) * 0.001f;
        srcNorm[(size_t) k] = 1.f / std::sqrt (juce::jmax (1.f, ov * 0.5f));
        if (pt.on && ! ptWasOn[(size_t) k]) ptPhase[(size_t) k] = ptThreshold[(size_t) k];   // nouveau point : premier grain tout de suite
        ptWasOn[(size_t) k] = pt.on;
    }
    target[(size_t) maxPoints] = anySolo ? 0.f : juce::jlimit (0.f, 1.f, p.cloud);
    const double step = (double) density / sr;
    const float* inL = in[0];
    const float* inR = numIn > 1 ? in[1] : in[0];
    float* wl = ring.getWritePointer (0);
    float* wr = ring.getWritePointer (1);

    const bool frozen = p.freeze;
    if (wasFrozen && ! frozen) { inFade = 0.f; inFadeStep = (float) (1.0 / (0.005 * sr)); }   // reprise : 5 ms de fondu
    wasFrozen = frozen;
    frozenFlag.store (frozen, std::memory_order_relaxed);

    const float fbTarget = juce::jlimit (0.f, maxFeedback, p.feedback);
    const float lcTarget = juce::jlimit (20.f, 2000.f, p.lowCutHz);
    const float hcTarget = juce::jlimit (200.f, (float) (0.45 * sr), p.highCutHz);
    const float widthTarget = juce::jlimit (0.f, 2.f, p.width);
    const float smooth = 1.f - std::exp (-32.f / (0.02f * (float) sr));   // ~20 ms, applique toutes les 32 frames
    constexpr float k = 1.41421356f;   // Butterworth
    float gLc = 0.f, gHc = 0.f;

    for (int i = 0; i < n; ++i)
    {
        if ((i & 31) == 0)
        {
            // frequences lissees en echelle log, coefficients recalcules toutes les 32 frames
            lcHz *= std::pow (lcTarget / lcHz, smooth);
            hcHz *= std::pow (hcTarget / hcHz, smooth);
            gLc = (float) std::tan (juce::MathConstants<double>::pi * lcHz / sr);
            gHc = (float) std::tan (juce::MathConstants<double>::pi * hcHz / sr);
        }
        fbGain += (fbTarget - fbGain) * 0.0015f;
        widthNow += (widthTarget - widthNow) * 0.0015f;

        if (! frozen)
        {
            // retour : wet filtre de l'echantillon precedent, sans continu, sature en douceur
            float fb[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = fbPrev[ch];
                dcY[ch] = x - dcX[ch] + dcR * dcY[ch];
                dcX[ch] = x;
                fb[ch] = fbGain * softClip (dcY[ch]);
            }
            const int wi = (int) (writeCount & mask);
            wl[wi] = inL[i] * inFade + fb[0];
            wr[wi] = inR[i] * inFade + fb[1];
            ++writeCount;
            if (inFade < 1.f) inFade = juce::jmin (1.f, inFade + inFadeStep);
        }

        // ordonnanceur : phase qui avance de density/sr ; seuil aleatoire avec le jitter
        phase += step;
        while (phase >= threshold)
        {
            phase -= threshold;
            if (target[(size_t) maxPoints] > 0.f) spawn (p, maxPoints);   // nuage coupe : pas de grains inutiles
            threshold = 1.0 + (double) jitter * 0.9 * (rng.nextDouble() * 2.0 - 1.0);
        }
        // horloges des points (meme jitter que le nuage)
        for (int k = 0; k < maxPoints; ++k)
        {
            if (ptStep[(size_t) k] <= 0.0) continue;
            auto& ph = ptPhase[(size_t) k];
            ph += ptStep[(size_t) k];
            while (ph >= ptThreshold[(size_t) k])
            {
                ph -= ptThreshold[(size_t) k];
                if (target[(size_t) k] > 0.f) spawn (p, k);
                ptThreshold[(size_t) k] = 1.0 + (double) jitter * 0.9 * (rng.nextDouble() * 2.0 - 1.0);
            }
        }
        for (int k = 0; k <= maxPoints; ++k)
            srcGain[(size_t) k] += (target[(size_t) k] - srcGain[(size_t) k]) * gainSmooth;

        float l = 0.f, r = 0.f;
        for (int a = 0; a < numAct;)
        {
            auto& g = grains[(size_t) activeList[(size_t) a]];
            const float ph = (float) g.age * (float) windowSize / (float) g.length;
            const int wi0 = (int) ph;
            const float wf = ph - (float) wi0;
            float w = g.window[wi0] + wf * (g.window[juce::jmin (wi0 + 1, windowSize)] - g.window[wi0]);
            const int edge = juce::jmin (g.age, g.length - 1 - g.age);
            if (edge < g.fade) w *= (float) juce::jmax (0, edge) / (float) g.fade;
            w *= srcGain[(size_t) g.src];
            l += w * g.gainL * readHermite (0, g.readPos);
            r += w * g.gainR * readHermite (1, g.readPos);
            g.readPos += g.rate;
            if (++g.age >= g.length)
            {   // fin du grain : retour dans la reserve (echange avec le dernier actif)
                g.active = false;
                freeList[(size_t) numFree++] = activeList[(size_t) a];
                activeList[(size_t) a] = activeList[(size_t) --numAct];
                continue;
            }
            ++a;
        }

        // filtres du wet (dans la boucle de feedback : les repetitions s'assombrissent / s'amincissent)
        float y[2] = { l, r };
        for (int ch = 0; ch < 2; ++ch)
        {
            float lp, hp, lp2, hp2;
            lowCut[ch].tick (y[ch], gLc, k, lp, hp);
            highCut[ch].tick (hp, gHc, k, lp2, hp2);
            y[ch] = lp2;
            fbPrev[ch] = lp2;
        }

        // largeur mid / side
        const float m = 0.5f * (y[0] + y[1]), s = 0.5f * (y[0] - y[1]) * widthNow;
        outL[i] = m + s;
        outR[i] = m - s;
    }

    numActive.store (numAct, std::memory_order_relaxed);
}
}
