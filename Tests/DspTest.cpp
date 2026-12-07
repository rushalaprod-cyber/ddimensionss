// Tests hors DAW de ddimensionss. Retour 0 = tout passe, 1 = au moins un echec.
// Usage : ddimensionssTest [capture.png [page]]
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>
#include <chrono>
#include <set>

namespace
{
int failures = 0;

void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  ok    " : "  ECHEC ") << what << std::endl;
    if (! ok) ++failures;
}

void setParam (DdimProcessor& p, const char* id, float value)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

using Gen = std::function<float (long t, double sr)>;

Gen sine (double f, float a = 0.5f)
{
    return [f, a] (long t, double sr) { return a * (float) std::sin (juce::MathConstants<double>::twoPi * f * (double) t / sr); };
}

// fait tourner le processeur 'seconds' secondes ; garde la sortie du canal 0
struct Run
{
    std::vector<float> out;      // canal 0
    float peak = 0.f, maxStep = 0.f, maxErr = 0.f;
    bool finite = true;
    double seconds = 0.0;        // temps de calcul
};

Run run (DdimProcessor& p, double sr, int inCh, int outCh, int block, double seconds, const Gen& gen,
         float expectedGain = -1.f, double skipSeconds = 0.1)
{
    p.setPlayConfigDetails (inCh, outCh, sr, block);
    p.prepareToPlay (sr, block);
    juce::AudioBuffer<float> buf (juce::jmax (inCh, outCh), block), ref;
    juce::MidiBuffer midi;
    Run r;
    long t = 0;
    float prev = 0.f;
    const long skip = (long) (skipSeconds * sr);
    const int blocks = (int) std::ceil (seconds * sr / block);
    double cpu = 0.0;
    for (int b = 0; b < blocks; ++b)
    {
        buf.clear();
        for (int i = 0; i < block; ++i)
        {
            const float x = gen (t + i, sr);
            for (int ch = 0; ch < inCh; ++ch) buf.setSample (ch, i, x);
        }
        ref.makeCopyOf (buf);
        const auto t0 = std::chrono::steady_clock::now();
        p.processBlock (buf, midi);
        cpu += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        for (int i = 0; i < block; ++i, ++t)
        {
            for (int ch = 0; ch < outCh; ++ch)
            {
                const float y = buf.getSample (ch, i);
                if (! std::isfinite (y)) r.finite = false;
                if (t >= skip)
                {
                    r.peak = juce::jmax (r.peak, std::abs (y));
                    if (expectedGain >= 0.f)
                        r.maxErr = juce::jmax (r.maxErr, std::abs (y - ref.getSample (0, i) * expectedGain));
                }
            }
            const float y0 = buf.getSample (0, i);
            if (t >= skip) r.maxStep = juce::jmax (r.maxStep, std::abs (y0 - prev));
            prev = y0;
            r.out.push_back (y0);
        }
    }
    r.seconds = cpu;
    p.releaseResources();
    return r;
}

// frequence du pic principal (FFT 2^15, fenetre de Hann, interpolation parabolique)
double peakFrequency (const std::vector<float>& x, double sr, size_t from)
{
    constexpr int order = 15, N = 1 << order;
    if (x.size() < from + (size_t) N) return 0.0;
    std::vector<float> d ((size_t) N * 2, 0.f);
    for (int i = 0; i < N; ++i)
        d[(size_t) i] = x[from + (size_t) i] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N));
    juce::dsp::FFT fft (order);
    fft.performFrequencyOnlyForwardTransform (d.data());
    int best = 1;
    for (int i = 2; i < N / 2 - 1; ++i)
        if (d[(size_t) i] > d[(size_t) best]) best = i;
    const double a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1];
    const double off = 0.5 * (a - c) / (a - 2.0 * b + c + 1e-20);
    return ((double) best + off) * sr / (double) N;
}

float rms (const std::vector<float>& x, size_t from)
{
    double s = 0.0;
    for (size_t i = from; i < x.size(); ++i) s += (double) x[i] * x[i];
    return (float) std::sqrt (s / (double) juce::jmax ((size_t) 1, x.size() - from));
}
}

int main (int argc, char** argv)
{
    std::cout.setf (std::ios::unitbuf);   // sortie immediate (journal CI complet meme en cas d'arret brutal)
    std::cout << "demarrage" << std::endl;
    juce::ScopedJuceInitialiser_GUI juceInit;
    std::cout << "ddimensionss " << JucePlugin_VersionString << " : tests" << std::endl;

    // 1. mix 0 : le signal passe sans modification, a toutes les frequences d'echantillonnage
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int block : { 32, 512, 2048 })
        {
            DdimProcessor p;
            setParam (p, "mix", 0.f);
            const auto r = run (p, sr, 2, 2, block, 1.0, sine (1000.0), 1.f);
            check (r.finite && r.maxErr < 1.0e-5f, "mix 0 transparent, " + juce::String (sr) + " Hz, bloc " + juce::String (block));
        }
    {
        DdimProcessor p;
        setParam (p, "mix", 0.f);
        setParam (p, "input", 6.f);
        setParam (p, "output", -6.f);
        check (run (p, 48000.0, 2, 2, 512, 1.0, sine (1000.0), 1.f).maxErr < 1.0e-4f, "input +6 dB puis output -6 dB = gain unite");
    }

    // 2. silence en entree -> silence en sortie
    {
        DdimProcessor p;
        setParam (p, "mix", 100.f);
        setParam (p, "density", 400.f);
        const auto r = run (p, 48000.0, 2, 2, 512, 2.0, [] (long, double) { return 0.f; });
        check (r.finite && r.peak == 0.f, "silence -> silence");
    }

    // 3. transposition mesuree (wet seul, sinus 440 Hz).
    // Grains reguliers (jitter 0) : le spectre devient un peigne aux multiples de la densite (effet
    // granulaire classique) quand l'entree est un multiple de la densite ; le pic exact n'est garanti
    // que si la cible tombe aussi sur une dent.
    // On verifie donc (a) le pic exact quand la cible est un multiple de la densite, (b) qu'avec des
    // grains asynchrones (jitter 100 %) l'energie est concentree a +/- 1 demi-ton de la cible.
    for (float st : { 0.f, 12.f, -12.f, 7.f, 24.f, -7.f })
    {
        const double expected = 440.0 * std::pow (2.0, st / 12.0);
        {
            DdimProcessor p;
            setParam (p, "mix", 100.f);
            setParam (p, "pitch", st);
            setParam (p, "size", 80.f);
            setParam (p, "density", 20.f);   // 440 Hz = 22 x 20 : les grains successifs restent en phase
            setParam (p, "jitter", 0.f);     // grains reguliers, sans eparpillement
            setParam (p, "spray", 0.f);
            setParam (p, "spread", 0.f);
            const float dens = p.apvts.getRawParameterValue ("density")->load();
            const bool onComb = std::abs (std::fmod (expected, (double) dens)) < 1.0e-3 || std::abs (std::fmod (expected, (double) dens) - dens) < 1.0e-3;
            if (onComb)
            {
                const auto r = run (p, 48000.0, 2, 2, 512, 3.0, sine (440.0));
                const double f = peakFrequency (r.out, 48000.0, (size_t) (48000 * 1.5));
                check (r.finite && std::abs (f - expected) / expected < 0.003,
                       "pitch " + juce::String (st, 0) + " st, grains reguliers : pic " + juce::String (f, 1) + " Hz (attendu " + juce::String (expected, 1) + ")");
            }
        }
        {
            DdimProcessor p;
            setParam (p, "mix", 100.f);
            setParam (p, "pitch", st);
            setParam (p, "size", 80.f);
            setParam (p, "density", 40.f);
            setParam (p, "jitter", 100.f);
            const auto r = run (p, 48000.0, 2, 2, 512, 4.0, sine (440.0));
            constexpr int order = 16, N = 1 << order;
            std::vector<float> d ((size_t) N * 2, 0.f);
            for (int i = 0; i < N; ++i)
                d[(size_t) i] = r.out[(size_t) (48000 + i)] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N));
            juce::dsp::FFT fft (order);
            fft.performFrequencyOnlyForwardTransform (d.data());
            double in = 0.0, all = 0.0;
            for (int i = 1; i < N / 2; ++i)
            {
                const double f = (double) i * 48000.0 / N, e = (double) d[(size_t) i] * d[(size_t) i];
                all += e;
                if (f > expected / 1.0595 && f < expected * 1.0595) in += e;
            }
            const double share = 100.0 * in / juce::jmax (1.0e-20, all);
            check (r.finite && share > 60.0, "pitch " + juce::String (st, 0) + " st, grains asynchrones : "
                                                + juce::String (share, 1) + " % de l'energie a +/- 1 demi-ton de " + juce::String (expected, 1) + " Hz");
        }
    }

    // 4. pas de clic : sur un sinus pur, l'ecart max entre deux echantillons reste celui d'un signal continu
    for (int w = 0; w < (int) ddim::Window::count; ++w)
    {
        DdimProcessor p;
        setParam (p, "mix", 100.f);
        setParam (p, "window", (float) w);
        setParam (p, "size", 30.f);
        setParam (p, "density", 60.f);
        const auto r = run (p, 48000.0, 2, 2, 256, 2.0, sine (220.0));
        // pente max d'un sinus 220 Hz d'amplitude 0.5 : 0.5 * 2pi * 220 / 48000 = 0.0144 ; on tolere x4 (sommes de grains)
        const char* names[] = { "hann", "gaussian", "hamming", "blackman", "rectangular" };
        check (r.finite && r.maxStep < 0.06f, juce::String ("pas de clic, fenetre ") + names[w] + " (saut max " + juce::String (r.maxStep, 4) + ")");
    }

    // 5. fenetres : nulles aux bords (sauf hamming / rectangulaire, corrigees par le fondu de 1 ms), 1 au centre
    {
        using ddim::Window;
        bool ok = true;
        for (auto w : { Window::hann, Window::gaussian, Window::blackman })
            ok = ok && ddim::GrainEngine::windowValue (w, 0.f) < 1.0e-6f && ddim::GrainEngine::windowValue (w, 1.f) < 1.0e-6f;
        for (int w = 0; w < (int) Window::count; ++w)
            ok = ok && std::abs (ddim::GrainEngine::windowValue ((Window) w, 0.5f) - 1.f) < 1.0e-3f;
        check (ok, "formes des 5 fenetres");
    }

    // 6. niveau : le wet reste dans le meme ordre de grandeur que l'entree, quelle que soit la densite
    for (float dens : { 2.f, 20.f, 400.f })
    {
        DdimProcessor p;
        setParam (p, "mix", 100.f);
        setParam (p, "density", dens);
        setParam (p, "size", 200.f);
        setParam (p, "spray", 200.f);
        // bruit blanc (graine fixe) : niveau RMS 0.29
        juce::Random rnd (42);
        const auto r = run (p, 48000.0, 2, 2, 512, 3.0, [&rnd] (long, double) { return rnd.nextFloat() - 0.5f; });
        const float lvl = rms (r.out, 48000);
        check (r.finite && lvl > 0.05f && lvl < 0.6f && r.peak < 2.f,
               "niveau wet, density " + juce::String (dens, 0) + " : rms " + juce::String (lvl, 3) + ", crete " + juce::String (r.peak, 2));
    }

    // 7. reglages extremes : pas de NaN, crete bornee (grains de 1 ms et de 2 s, pitch +/-24, spray max)
    {
        struct S { float size, dens, pos, spray, jit, pitch; };
        for (auto s : { S { 1.f, 400.f, 0.f, 1000.f, 100.f, 24.f }, S { 2000.f, 400.f, 4000.f, 1000.f, 100.f, -24.f },
                        S { 2000.f, 0.5f, 0.f, 0.f, 0.f, 24.f }, S { 1.f, 0.5f, 4000.f, 0.f, 0.f, -24.f } })
        {
            DdimProcessor p;
            setParam (p, "mix", 100.f);
            setParam (p, "size", s.size); setParam (p, "density", s.dens); setParam (p, "position", s.pos);
            setParam (p, "spray", s.spray); setParam (p, "jitter", s.jit); setParam (p, "pitch", s.pitch);
            for (double sr : { 44100.0, 192000.0 })
            {
                const auto r = run (p, sr, 2, 2, 512, 6.0, sine (330.0, 0.9f));   // position 4 s : le son arrive apres 4 s
                check (r.finite && r.peak > 0.01f && r.peak < 3.f, "extreme size " + juce::String (s.size, 0) + " / density " + juce::String (s.dens, 1)
                                                     + " / pitch " + juce::String (s.pitch, 0) + " @ " + juce::String (sr, 0) + " Hz, crete " + juce::String (r.peak, 2));
            }
        }
    }

    // 8. mono et mono -> stereo avec le moteur actif
    {
        DdimProcessor p;
        setParam (p, "mix", 100.f);
        const auto r = run (p, 48000.0, 1, 1, 256, 2.0, sine (440.0));
        check (r.finite && rms (r.out, 48000) > 0.05f, "mono -> mono : le moteur produit du son");
        DdimProcessor q;
        setParam (q, "mix", 100.f);
        const auto r2 = run (q, 48000.0, 1, 2, 256, 2.0, sine (440.0));
        check (r2.finite && rms (r2.out, 48000) > 0.05f, "mono -> stereo : le moteur produit du son");
    }

    // 9. bloc plus grand que celui annonce par l'hote (decoupage interne)
    {
        DdimProcessor p;
        setParam (p, "mix", 100.f);
        p.setPlayConfigDetails (2, 2, 48000.0, 128);
        p.prepareToPlay (48000.0, 128);
        juce::AudioBuffer<float> buf (2, 4096);
        for (int i = 0; i < 4096; ++i) buf.setSample (0, i, 0.5f), buf.setSample (1, i, 0.5f);
        juce::MidiBuffer midi;
        p.processBlock (buf, midi);
        bool finite = true;
        for (int i = 0; i < 4096; ++i) finite = finite && std::isfinite (buf.getSample (0, i));
        check (finite, "bloc de 4096 apres un prepare de 128");
    }

    // 10. charge processeur : pire cas (400 grains/s de 2 s, le pool de 128 est plein)
    {
        DdimProcessor p;
        setParam (p, "mix", 100.f);
        setParam (p, "density", 400.f);
        setParam (p, "size", 2000.f);
        const auto r = run (p, 48000.0, 2, 2, 512, 10.0, sine (440.0));
        const double load = 100.0 * r.seconds / 10.0;
        std::cout << "  info  charge pire cas : " << juce::String (load, 2) << " % d'un coeur (128 grains actifs)" << std::endl;
        check (load < 50.0, "charge pire cas sous 50 % d'un coeur");
        DdimProcessor q;
        setParam (q, "mix", 100.f);
        const auto r2 = run (q, 48000.0, 2, 2, 512, 10.0, sine (440.0));
        std::cout << "  info  charge reglage par defaut : " << juce::String (100.0 * r2.seconds / 10.0, 2) << " %" << std::endl;
    }

    // 11. sauvegarde / rechargement de l'etat
    {
        DdimProcessor a, b;
        setParam (a, "mix", 73.f);
        setParam (a, "size", 333.f);
        setParam (a, "window", 3.f);
        a.uiPage = 2;
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        check (std::abs (b.apvts.getRawParameterValue ("mix")->load() - 73.f) < 0.05f
                   && std::abs (b.apvts.getRawParameterValue ("size")->load() - 333.f) < 0.5f
                   && (int) b.apvts.getRawParameterValue ("window")->load() == 3 && b.uiPage == 2,
               "etat sauve et recharge (mix, size, window, page)");
    }

    // 12. dispositions de bus
    {
        DdimProcessor p;
        using CS = juce::AudioChannelSet;
        auto layout = [] (CS i, CS o) { juce::AudioProcessor::BusesLayout l; l.inputBuses.add (i); l.outputBuses.add (o); return l; };
        check (p.checkBusesLayoutSupported (layout (CS::stereo(), CS::stereo())), "bus stereo accepte");
        check (p.checkBusesLayoutSupported (layout (CS::mono(), CS::mono())), "bus mono accepte");
        check (p.checkBusesLayoutSupported (layout (CS::mono(), CS::stereo())), "bus mono -> stereo accepte");
        check (! p.checkBusesLayoutSupported (layout (CS::create5point1(), CS::create5point1())), "5.1 refuse");
    }

    // 14. paliers du pitch appliques au son : le resultat doit etre identique, echantillon par echantillon,
    // a celui de la valeur du palier reglee directement (meme graine aleatoire dans les deux moteurs)
    {
        struct C { int mode; float step, raw, expected; };
        for (auto c : { C { 1, 0.5f, 5.35f, 5.f }, C { 1, 0.5f, -6.6f, -7.f }, C { 2, 0.5f, 7.f, 12.f }, C { 2, 0.5f, -5.f, 0.f },
                        C { 3, 0.5f, 3.3f, 3.5f }, C { 3, 3.f, 4.4f, 3.f }, C { 0, 0.5f, 5.35f, 5.35f } })
        {
            DdimProcessor a, b;
            for (auto* p : { &a, &b }) { setParam (*p, "mix", 100.f); setParam (*p, "jitter", 70.f); }
            setParam (a, "pitchMode", (float) c.mode); setParam (a, "pitchStep", c.step); setParam (a, "pitch", c.raw);
            setParam (b, "pitchMode", 0.f); setParam (b, "pitch", c.expected);
            const auto ra = run (a, 48000.0, 2, 2, 512, 1.5, sine (330.0));
            const auto rb = run (b, 48000.0, 2, 2, 512, 1.5, sine (330.0));
            float diff = 0.f;
            for (size_t i = 0; i < ra.out.size(); ++i) diff = juce::jmax (diff, std::abs (ra.out[i] - rb.out[i]));
            const char* modes[] = { "continu", "demi-ton", "octave", "pas libre" };
            check (std::abs (a.effectivePitch() - c.expected) < 1.0e-4f && diff < 1.0e-6f && rms (ra.out, 24000) > 0.02f,
                   juce::String ("paliers ") + modes[c.mode] + " : " + juce::String (c.raw, 2) + " joue " + ddim::pitchText (a.effectivePitch())
                       + " (attendu " + ddim::pitchText (c.expected) + "), ecart au son de reference " + juce::String (diff, 7));
            const auto txt = a.apvts.getParameter ("pitch")->getCurrentValueAsText();
            check (txt == ddim::pitchText (c.expected), "texte du parametre pitch : " + txt);
        }
        check (ddim::intervalName (7.f) == "quinte" && ddim::intervalName (12.f) == "octave" && ddim::intervalName (-5.f) == "quarte"
                   && ddim::intervalName (19.f) == "octave + quinte" && ddim::intervalName (24.f) == "2 octaves" && ddim::intervalName (0.5f).isEmpty(),
               "noms des intervalles (quinte, octave, quarte, octave + quinte, 2 octaves)");
        check (ddim::quantizePitch (23.9f, 3, 5.f) == 20.f && ddim::quantizePitch (-24.f, 2, 0.f) == -24.f, "paliers bornes a +/- 24 demi-tons");
    }

    // 15. freeze : la matiere figee continue de jouer sans entree ; au relachement, le son s'eteint
    {
        DdimProcessor p;
        setParam (p, "mix", 100.f);
        setParam (p, "position", 300.f);
        p.setPlayConfigDetails (2, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        long t = 0;
        auto block = [&] (bool sound) -> float
        {
            float e = 0.f;
            for (int i = 0; i < 512; ++i, ++t)
            {
                const float x = sound ? 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (double) t / 48000.0) : 0.f;
                buf.setSample (0, i, x); buf.setSample (1, i, x);
            }
            p.processBlock (buf, midi);
            for (int i = 0; i < 512; ++i) e += buf.getSample (0, i) * buf.getSample (0, i);
            return std::sqrt (e / 512.f);
        };
        for (int b = 0; b < 94; ++b) block (true);                  // 1 s de son
        setParam (p, "freeze", 1.f);
        float frozen = 0.f, minFrozen = 1.f;
        for (int b = 0; b < 470; ++b) { const float e = block (false); if (b > 94) { frozen += e; minFrozen = juce::jmin (minFrozen, e); } }   // 5 s de silence
        setParam (p, "freeze", 0.f);
        float after = 0.f;
        for (int b = 0; b < 470; ++b) { const float e = block (false); if (b > 400) after = juce::jmax (after, e); }
        check (minFrozen > 0.02f && after < 1.0e-4f, "freeze : le son tient 5 s sans entree (rms min " + juce::String (minFrozen, 3)
                                                      + "), puis s'eteint au relachement (" + juce::String (after, 6) + ")");
    }

    // 16. feedback au maximum : reste fini, borne, et ne s'emballe pas (la queue ne grossit pas)
    for (float pitch : { 0.f, 12.f, -12.f })
    {
        DdimProcessor p;
        setParam (p, "mix", 100.f); setParam (p, "feedback", 95.f); setParam (p, "pitch", pitch);
        setParam (p, "density", 100.f); setParam (p, "size", 300.f); setParam (p, "input", 12.f);
        const auto r = run (p, 48000.0, 2, 2, 512, 12.0, [] (long t, double sr) { return t < (long) (3 * sr) ? 0.9f * (float) std::sin (0.05 * (double) t) : 0.f; });
        float early = 0.f, late = 0.f;
        for (size_t i = 0; i < r.out.size(); ++i)
        {
            if (i < (size_t) (6 * 48000)) early = juce::jmax (early, std::abs (r.out[i]));
            else if (i >= (size_t) (9 * 48000)) late = juce::jmax (late, std::abs (r.out[i]));
        }
        const float inPeak = 0.9f * 3.98f;   // +12 dB
        check (r.finite && r.peak < 2.5f * inPeak && late <= early,
               "feedback 95 %, pitch " + juce::String (pitch, 0) + ", entree +12 dB : crete " + juce::String (r.peak, 2) + " pour une entree de "
                   + juce::String (inPeak, 2) + ", queue " + juce::String (late, 2) + " <= debut " + juce::String (early, 2) + " (pas d'emballement)");
    }

    // 17. reverse et largeur
    {
        DdimProcessor a, b;
        for (auto* p : { &a, &b }) setParam (*p, "mix", 100.f);
        setParam (b, "reverse", 100.f);
        const auto ra = run (a, 48000.0, 2, 2, 512, 1.5, sine (330.0));
        const auto rb = run (b, 48000.0, 2, 2, 512, 1.5, sine (330.0));
        float diff = 0.f;
        for (size_t i = 0; i < ra.out.size(); ++i) diff = juce::jmax (diff, std::abs (ra.out[i] - rb.out[i]));
        ddim::GrainEvent ev[64];
        int rev = 0, n = b.engine.readEvents (ev, 64);
        for (int i = 0; i < n; ++i) rev += ev[i].reversed ? 1 : 0;
        check (diff > 0.05f && n > 0 && rev == n, "reverse 100 % : tous les grains lus a l'envers (" + juce::String (rev) + "/" + juce::String (n) + "), son different");
    }
    for (float width : { 0.f, 100.f, 200.f })
    {
        DdimProcessor p;
        setParam (p, "mix", 100.f); setParam (p, "spread", 100.f); setParam (p, "width", width);
        p.setPlayConfigDetails (2, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        juce::Random rnd (3);
        double m = 0, sd = 0;
        for (int b = 0; b < 200; ++b)
        {
            for (int i = 0; i < 512; ++i) { const float x = rnd.nextFloat() - 0.5f; buf.setSample (0, i, x); buf.setSample (1, i, x); }
            p.processBlock (buf, midi);
            if (b > 40)
                for (int i = 0; i < 512; ++i)
                {
                    const double l = buf.getSample (0, i), r = buf.getSample (1, i);
                    m += (l + r) * (l + r); sd += (l - r) * (l - r);
                }
        }
        const double ratio = std::sqrt (sd / juce::jmax (1.0e-20, m));
        static double r100 = 0.0;
        if (width == 100.f) r100 = ratio;
        check (width == 0.f ? ratio < 1.0e-6 : (width == 200.f ? ratio > r100 * 1.9 : ratio > 0.05),
               "width " + juce::String (width, 0) + " % : side / mid = " + juce::String (ratio, 4) + (width == 0.f ? " (mono exact)" : ""));
    }

    // 18. bypass : fondu de 20 ms vers l'original, puis l'original exact
    {
        DdimProcessor p;
        setParam (p, "mix", 100.f); setParam (p, "pitch", 12.f);
        p.setPlayConfigDetails (2, 2, 48000.0, 256);
        p.prepareToPlay (48000.0, 256);
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer midi;
        long t = 0;
        float maxStep = 0.f, prev = 0.f, err = 0.f;
        for (int b = 0; b < 400; ++b)
        {
            if (b == 200) setParam (p, "bypass", 1.f);
            for (int i = 0; i < 256; ++i, ++t) { const float x = 0.4f * (float) std::sin (0.03 * (double) t); buf.setSample (0, i, x); buf.setSample (1, i, x); }
            juce::AudioBuffer<float> ref; ref.makeCopyOf (buf);
            p.processBlock (buf, midi);
            for (int i = 0; i < 256; ++i)
            {
                const float y = buf.getSample (0, i);
                if (b > 150) maxStep = juce::jmax (maxStep, std::abs (y - prev));
                prev = y;
                if (b > 210) err = juce::jmax (err, std::abs (y - ref.getSample (0, i)));
            }
        }
        check (err < 1.0e-6f && maxStep < 0.1f, "bypass : original exact apres le fondu (ecart " + juce::String (err, 7) + "), saut max " + juce::String (maxStep, 3));
    }

    // 19. automation pendant la lecture : tous les reglages bougent a chaque bloc, aucun NaN, pas d'explosion
    {
        DdimProcessor p;
        p.setPlayConfigDetails (2, 2, 48000.0, 128);
        p.prepareToPlay (48000.0, 128);
        juce::AudioBuffer<float> buf (2, 128);
        juce::MidiBuffer midi;
        juce::Random rnd (11);
        bool finite = true;
        float peak = 0.f;
        long t = 0;
        const char* ids[] = { "size", "density", "position", "spray", "jitter", "window", "reverse", "pitch", "pitchMode", "pitchStep",
                              "pitchRandom", "spread", "width", "feedback", "lowCut", "highCut", "mix", "freeze" };
        for (int b = 0; b < 3000; ++b)
        {
            for (auto* id : ids)
                if (rnd.nextFloat() < 0.3f) p.apvts.getParameter (id)->setValueNotifyingHost (rnd.nextFloat());
            for (int i = 0; i < 128; ++i, ++t) { const float x = 0.5f * (float) std::sin (0.02 * (double) t); buf.setSample (0, i, x); buf.setSample (1, i, x); }
            p.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 128; ++i) { const float y = buf.getSample (ch, i); finite = finite && std::isfinite (y); peak = juce::jmax (peak, std::abs (y)); }
        }
        check (finite && peak < 6.f, "automation de tous les reglages pendant 8 s : fini, crete " + juce::String (peak, 2));
    }

    // 20. presets d'usine : nombre, categories, valeurs valides, audibles, sans exces et distincts deux a deux
    {
        DdimProcessor p;
        auto& pm = p.presets;
        const auto& fac = pm.getFactory();
        check (fac.size() >= 80, juce::String ((int) fac.size()) + " presets d'usine (80 minimum)");
        bool catsOk = true;
        for (auto& c : ddim::PresetManager::categoryOrder())
        {
            const int n = pm.getFactoryNamesIn (c).size();
            catsOk = catsOk && (c == "INIT" ? n >= 1 : n >= 5);
            std::cout << "  info  " << c << " : " << n << " presets" << std::endl;
        }
        check (catsOk, "16 categories remplies (INIT + au moins 5 par categorie)");
        bool idsOk = true, unique = true;
        juce::StringArray names;
        for (auto& f : fac)
        {
            unique = unique && ! names.contains (f.name);
            names.add (f.name);
            for (auto& [id, v] : f.values)
            {
                auto* prm = p.apvts.getParameter (id);
                if (prm == nullptr) { idsOk = false; std::cout << "  ?? parametre inconnu " << id << " dans " << f.name << std::endl; continue; }
                const auto& r = prm->getNormalisableRange();
                if (v < r.start - 1.0e-3f || v > r.end + 1.0e-3f) { idsOk = false; std::cout << "  ?? hors plage " << id << "=" << v << " dans " << f.name << std::endl; }
            }
        }
        check (idsOk && unique, "presets : parametres connus, valeurs dans les plages, noms uniques");

        // empreinte sonore : niveaux de 6 bandes, enveloppe temporelle, largeur
        // signal de test : notes de piano synthetiques (attaque, decroissance) + bruit court
        auto testSignal = [] (long t, double sr)
        {
            const double sec = (double) t / sr;
            const int note = (int) (sec / 0.5);
            const double ph = sec - note * 0.5;
            const double f = 220.0 * std::pow (2.0, (double) ((note * 5) % 12) / 12.0);
            float x = (float) (0.5 * std::exp (-ph * 6.0) * (std::sin (juce::MathConstants<double>::twoPi * f * sec) + 0.3 * std::sin (juce::MathConstants<double>::twoPi * 3 * f * sec)));
            if (ph < 0.01) x += 0.3f * (float) std::sin (t * 1.7);
            return sec < 2.0 ? x : 0.f;
        };
        std::vector<std::vector<float>> prints;
        bool audible = true, bounded = true;
        for (auto& f : fac)
        {
            DdimProcessor q;
            q.presets.load (f.name);
            q.setPlayConfigDetails (2, 2, 48000.0, 512);
            q.prepareToPlay (48000.0, 512);
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            std::vector<float> L, R;
            long t = 0;
            for (int b = 0; b < 375; ++b)   // 4 s
            {
                for (int i = 0; i < 512; ++i, ++t) { const float x = testSignal (t, 48000.0); buf.setSample (0, i, x); buf.setSample (1, i, x); }
                q.processBlock (buf, midi);
                for (int i = 0; i < 512; ++i) { L.push_back (buf.getSample (0, i)); R.push_back (buf.getSample (1, i)); }
            }
            // part traitee audible : on compare au mix 0 (signal original)
            float diff = 0.f, peak = 0.f;
            for (size_t i = 0; i < L.size(); ++i)
            {
                const float dry = testSignal ((long) i, 48000.0);
                diff += (L[i] - dry) * (L[i] - dry);
                peak = juce::jmax (peak, std::abs (L[i]), std::abs (R[i]));
            }
            const float diffRms = std::sqrt (diff / (float) L.size());
            if (diffRms < 0.01f) { audible = false; std::cout << "  ?? peu audible : " << f.name << " (" << diffRms << ")" << std::endl; }
            if (! std::isfinite (peak) || peak > 2.5f) { bounded = false; std::cout << "  ?? crete " << peak << " : " << f.name << std::endl; }

            std::vector<float> fp;
            constexpr int order = 14, N = 1 << order;
            juce::dsp::FFT fft (order);
            const float edges[] = { 20, 150, 400, 1000, 2500, 6000, 20000 };
            std::vector<double> bands (6, 0.0);
            for (size_t start = 0; start + N <= L.size(); start += N)
            {
                std::vector<float> d ((size_t) N * 2, 0.f);
                for (int i = 0; i < N; ++i) d[(size_t) i] = 0.5f * (L[start + (size_t) i] + R[start + (size_t) i]);
                fft.performFrequencyOnlyForwardTransform (d.data());
                for (int i = 1; i < N / 2; ++i)
                {
                    const double fr = (double) i * 48000.0 / N;
                    for (int k = 0; k < 6; ++k) if (fr >= edges[k] && fr < edges[k + 1]) bands[(size_t) k] += (double) d[(size_t) i] * d[(size_t) i];
                }
            }
            double tot = 1.0e-20; for (auto v : bands) tot += v;
            for (auto v : bands) fp.push_back ((float) std::sqrt (v / tot));                  // forme du spectre
            for (int w = 0; w < 16; ++w)                                                       // enveloppe (250 ms)
            {
                double e = 0; for (int i = 0; i < 12000; ++i) { const size_t k = (size_t) (w * 12000 + i); e += 0.5 * (L[k] * L[k] + R[k] * R[k]); }
                fp.push_back ((float) std::sqrt (e / 12000.0) * 2.f);
            }
            double m = 1.0e-20, sd = 0;
            for (size_t i = 0; i < L.size(); ++i) { m += (L[i] + R[i]) * (L[i] + R[i]); sd += (L[i] - R[i]) * (L[i] - R[i]); }
            fp.push_back ((float) std::sqrt (sd / m));                                         // largeur
            prints.push_back (fp);
        }
        check (audible, "chaque preset modifie audiblement le son");
        check (bounded, "aucun preset ne depasse +8 dBFS de crete sur le signal de test");
        float minD = 1.0e9f; juce::String pair;
        for (size_t i = 0; i < prints.size(); ++i)
            for (size_t j = i + 1; j < prints.size(); ++j)
            {
                float d = 0.f;
                for (size_t k = 0; k < prints[i].size(); ++k) d += std::abs (prints[i][k] - prints[j][k]);
                if (d < minD) { minD = d; pair = fac[i].name + " / " + fac[j].name; }
            }
        std::cout << "  info  presets les plus proches a l'oreille : " << pair << " (distance " << minD << ")" << std::endl;
        check (minD > 0.08f, "presets distincts deux a deux (empreinte sonore)");
    }

    // 21. preset utilisateur : sauvegarde, rechargement, favori, renommage, suppression (dossier temporaire non : dossier reel, nom unique)
    {
        DdimProcessor p;
        auto& pm = p.presets;
        const juce::String name = "zz test " + juce::String (juce::Random::getSystemRandom().nextInt (1000000));
        setParam (p, "size", 777.f);
        setParam (p, "bypass", 1.f);
        const bool saved = pm.save (name);
        setParam (p, "size", 120.f);
        const bool loaded = pm.load (name);
        const bool sizeOk = std::abs (p.apvts.getRawParameterValue ("size")->load() - 777.f) < 0.5f;
        const bool bypassKept = p.apvts.getRawParameterValue ("bypass")->load() > 0.5f;
        pm.toggleFavourite (name);
        const bool fav = pm.isFavourite (name);
        const bool renamed = pm.rename (name, name + " b") && pm.isFavourite (name + " b") && pm.getCurrent() == name + " b";
        const bool removed = pm.remove (name + " b") && ! pm.getUserNames().contains (name + " b") && ! pm.isFavourite (name + " b");
        std::cout << "  info  sauve " << saved << " charge " << loaded << " size " << sizeOk << " bypass " << bypassKept << " favori " << fav
                  << " renomme " << renamed << " supprime " << removed << std::endl;
        check (saved && loaded && sizeOk && bypassKept && fav && renamed && removed,
               "preset utilisateur : sauve, recharge (bypass non touche), favori, renomme, supprime");
        setParam (p, "size", 100.f);
        pm.load ("init");
        const bool clean = ! pm.isModified();
        setParam (p, "size", 300.f);
        check (clean && pm.isModified(), "indicateur * : preset modifie detecte");
        p.selectSlot (1); setParam (p, "size", 50.f); p.selectSlot (0);
        check (std::abs (p.apvts.getRawParameterValue ("size")->load() - 300.f) < 0.5f, "slots A / B : chaque slot garde ses reglages");
        p.selectSlot (1);
        check (std::abs (p.apvts.getRawParameterValue ("size")->load() - 50.f) < 0.5f, "slots A / B : retour au slot B");
        juce::MemoryBlock mb;
        pm.load ("ciel");
        p.getStateInformation (mb);
        DdimProcessor q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        check (q.presets.getCurrent() == "ciel" && ! q.presets.isModified() && q.apvts.getRawParameterValue ("pitch")->load() == 12.f,
               "session : le nom du preset et ses valeurs reviennent a la reouverture");
    }

    // ======================= points de grains (0.3.0) =======================
    auto setPt = [] (DdimProcessor& p, int k, ddim::PtField f, float v) { ddim::writeField (p.apvts, k, f, v); };
    auto onePoint = [&] (DdimProcessor& p, int k, float pos, float pitch, float mix = 0.f)
    {
        auto d = ddim::defaultPoint(); d.on = true; d.pos = pos; d.pitch = pitch; d.mix = mix; d.size = 100.f; d.dens = 20.f;
        ddim::writePoint (p.apvts, k, d);
    };
    auto dry = [&] (DdimProcessor& p)
    {   // reglages deterministes : pas d'aleatoire de position, de pan ni de pitch
        setParam (p, "mix", 100.f); setParam (p, "jitter", 0.f); setParam (p, "spray", 0.f);
        setParam (p, "spread", 0.f); setParam (p, "pitchRandom", 0.f);
    };
    auto goertzel = [] (const std::vector<float>& x, size_t from, double f, double sr)
    {
        const double w = juce::MathConstants<double>::twoPi * f / sr, c = 2.0 * std::cos (w);
        double s1 = 0, s2 = 0;
        for (size_t i = from; i < x.size(); ++i) { const double s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
        return std::sqrt (s1 * s1 + s2 * s2 - c * s1 * s2) / (double) (x.size() - from);
    };

    // 22. identifiants : 16 points x 10 reglages + cloud, uniques (y compris les numeros VST3 / AU derives des ids)
    {
        DdimProcessor p;
        juce::StringArray ids, names;
        std::set<int> hashes;
        bool autom = true;
        for (auto* prm : p.getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            {
                ids.add (rp->getParameterID());
                names.add (rp->getName (64));
                hashes.insert (rp->getParameterID().hashCode() & 0x7fffffff);
                if (rp->getParameterID().startsWith ("p") && rp->getParameterID().contains ("_")) autom = autom && rp->isAutomatable();
            }
        juce::StringArray u = ids; u.removeDuplicates (false);
        juce::StringArray un = names; un.removeDuplicates (false);
        std::cout << "  info  " << ids.size() << " parametres (" << ddim::maxPoints * ddim::numPtFields << " pour les points)" << std::endl;
        check (ids.size() == 22 + ddim::maxPoints * ddim::numPtFields, "nombre de parametres : 22 + 16 x 10");
        check (u.size() == ids.size() && un.size() == names.size() && (int) hashes.size() == ids.size(), "identifiants, noms et numeros hote (hash) tous uniques");
        check (ids.contains ("p16_solo") && names.contains ("Point 16 Solo") && autom, "points automatisables, noms lisibles (Point 16 Solo)");
        check (ids.indexOf ("highCut") < ids.indexOf ("cloud") && ids.indexOf ("input") == 0, "ordre des anciens parametres conserve (points ajoutes a la fin)");
    }

    // 23. session 0.2.0 (sans points ni cloud) : ouverte dans une instance ou des points jouaient -> meme son qu'avant
    {
        DdimProcessor ref; dry (ref);
        juce::MemoryBlock mbRef; ref.getStateInformation (mbRef);
        auto xml = juce::AudioProcessor::getXmlFromBinary (mbRef.getData(), (int) mbRef.getSize());
        for (int i = xml->getNumChildElements(); --i >= 0;)
        {
            const auto id = xml->getChildElement (i)->getStringAttribute ("id");
            if (id == "cloud" || (id.startsWith ("p") && id.contains ("_"))) xml->removeChildElement (xml->getChildElement (i), true);
        }
        xml->setAttribute ("stateVersion", 2); xml->removeAttribute ("pointSet");
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
        DdimProcessor q;
        onePoint (q, 0, 500.f, 7.f); onePoint (q, 5, 900.f, -12.f); setParam (q, "cloud", 0.f);
        q.setStateInformation (old.getData(), (int) old.getSize());
        const bool off = ddim::countActive (q.apvts) == 0 && std::abs (q.apvts.getRawParameterValue ("cloud")->load() - 100.f) < 0.01f;
        const auto a = run (ref, 48000.0, 2, 2, 512, 1.0, sine (220.0));
        const auto b = run (q, 48000.0, 2, 2, 512, 1.0, sine (220.0));
        float diff = 0.f; for (size_t i = 0; i < a.out.size(); ++i) diff = juce::jmax (diff, std::abs (a.out[i] - b.out[i]));
        check (off, "session 0.2.0 : points eteints et cloud a 100 % meme si l'instance avait des points");
        check (diff == 0.f, "session 0.2.0 : son identique echantillon par echantillon (ecart " + juce::String (diff) + ")");
    }

    // 24. un point joue a son pitch ; son mix est exact ; mute et solo
    {
        DdimProcessor p; dry (p); setParam (p, "cloud", 0.f);
        onePoint (p, 3, 300.f, 7.f);
        const auto r = run (p, 48000.0, 2, 2, 512, 1.5, sine (440.0));
        const double tgt = goertzel (r.out, 24000, 440.0 * std::pow (2.0, 7.0 / 12.0), 48000.0), src = goertzel (r.out, 24000, 440.0, 48000.0);
        std::cout << "  info  point +7 st : energie a 659 Hz / 440 Hz = " << tgt / juce::jmax (1.0e-12, src) << std::endl;
        check (r.finite && tgt > 10.0 * src, "un point a +7 st sort a 659 Hz (cloud a 0 : rien d'autre)");

        DdimProcessor a; dry (a); setParam (a, "cloud", 0.f); onePoint (a, 0, 300.f, 0.f, 0.f);
        DdimProcessor b; dry (b); setParam (b, "cloud", 0.f); onePoint (b, 0, 300.f, 0.f, -12.f);
        const auto ra = run (a, 48000.0, 2, 2, 512, 1.0, sine (300.0)), rb = run (b, 48000.0, 2, 2, 512, 1.0, sine (300.0));
        const float ratio = rms (rb.out, 12000) / juce::jmax (1.0e-9f, rms (ra.out, 12000));
        check (std::abs (ratio - juce::Decibels::decibelsToGain (-12.f)) < 0.01f, "mix d'un point : -12 dB mesures (rapport " + juce::String (ratio, 4) + ")");

        setPt (a, 0, ddim::PtField::mute, 1.f);
        const auto rm = run (a, 48000.0, 2, 2, 512, 0.5, sine (300.0), -1.f, 0.05);
        float late = 0.f; for (size_t i = 4800; i < rm.out.size(); ++i) late = juce::jmax (late, std::abs (rm.out[i]));
        check (late < 1.0e-4f, "mute : le point se tait");

        DdimProcessor s; dry (s); setParam (s, "cloud", 100.f);
        onePoint (s, 1, 300.f, 12.f); onePoint (s, 2, 300.f, -12.f);
        setPt (s, 1, ddim::PtField::solo, 1.f);
        const auto rs = run (s, 48000.0, 2, 2, 512, 1.5, sine (440.0));
        const double e880 = goertzel (rs.out, 24000, 880.0, 48000.0), e440 = goertzel (rs.out, 24000, 440.0, 48000.0), e220 = goertzel (rs.out, 24000, 220.0, 48000.0);
        check (e880 > 10.0 * e440 && e880 > 10.0 * e220, "solo : seul le point en solo s'entend (ni nuage ni autre point)");

        // le pitch d'un point suit les paliers globaux
        setParam (p, "pitchMode", 2.f);   // octave
        setPt (p, 3, ddim::PtField::pitch, 7.f);
        check (p.effectivePointPitch (3) == 12.f, "paliers : un point a +7 en mode octave joue +12");
    }

    // 25. 16 points + nuage a fond : reserve, stabilite et charge processeur
    {
        DdimProcessor p; setParam (p, "mix", 100.f); setParam (p, "density", 400.f); setParam (p, "size", 2000.f);
        for (int k = 0; k < ddim::maxPoints; ++k)
        {
            auto d = ddim::defaultPoint(); d.on = true; d.pos = 100.f + 240.f * (float) k; d.pitch = (float) (k - 8) * 3.f;
            d.dens = 100.f; d.size = 2000.f; d.mix = 0.f; d.rev = k % 3 == 0 ? 100.f : 0.f;
            ddim::writePoint (p.apvts, k, d);
        }
        const auto r = run (p, 48000.0, 2, 2, 256, 10.0, sine (220.0));
        const int active = p.engine.activeGrains();
        const double rt = r.seconds / 10.0 * 100.0;
        std::cout << "  info  pire cas (16 points + nuage, reserve pleine) : " << active << " grains, calcul = " << rt << " % du temps reel, crete " << r.peak << std::endl;
        check (r.finite && active <= ddim::GrainEngine::maxGrains, "pire cas : sortie finie, reserve de 512 grains jamais depassee");
        check (rt < 60.0, "pire cas : calcul plus rapide que le temps reel (" + juce::String (rt, 1) + " %)");

    }

    // 26. jeux de points d'usine : chargent, sonnent, restent sous controle
    {
        DdimProcessor p; PointsController c (p);
        setParam (p, "mix", 100.f); setParam (p, "cloud", 0.f);
        const auto names = p.pointPresets.getFactoryNames();
        bool ok = names.size() >= 12, audible = true;
        float worst = 0.f;
        for (auto& n : names)
        {
            std::vector<ddim::PointData> v;
            ok = ok && c.loadSet (n) && p.pointPresets.get (n, v) && ddim::countActive (p.apvts) == (int) v.size();
            const auto r = run (p, 48000.0, 2, 2, 512, 2.0, sine (330.0, 0.5f), -1.f, 0.5);
            ok = ok && r.finite;
            worst = juce::jmax (worst, r.peak);
            if (! v.empty()) audible = audible && rms (r.out, 48000) > 0.005f;
        }
        std::cout << "  info  " << names.size() << " jeux de points, crete max " << worst << std::endl;
        check (ok && audible && worst < 2.5f, "jeux de points d'usine : charges, audibles, crete < 2,5");
        check (names.contains ("gamme pentatonique") && [&] { c.loadSet ("gamme pentatonique"); return ddim::countActive (p.apvts) == 16; }(),
               "un jeu d'usine utilise les 16 points");
    }

    // 27. copier / coller : format, entre instances, places insuffisantes, undo
    {
        DdimProcessor a, b; PointsController ca (a), cb (b);
        onePoint (a, 2, 200.f, 4.f, -3.f); onePoint (a, 7, 800.f, -5.f, -9.f); onePoint (a, 11, 1600.f, 12.f, -6.f);
        setPt (a, 7, ddim::PtField::pan, -40.f); setPt (a, 7, ddim::PtField::rev, 100.f); setPt (a, 11, ddim::PtField::mute, 1.f);
        ca.setSelection ({ 2, 7, 11 });
        const bool copied = ca.copySelection();
        std::vector<ddim::PointData> clip; juce::String err;
        const bool read = PointsController::readClipboard (clip, err) && clip.size() == 3;
        // autre instance : coller la selection -> memes points
        onePoint (b, 0, 3000.f, 0.f);
        const bool pasted = cb.pasteSelection();
        bool same = pasted && ddim::countActive (b.apvts) == 4;
        const int slots[] = { 1, 2, 3 };   // places libres suivantes dans b (0 est pris)
        const int src[] = { 2, 7, 11 };
        for (int i = 0; i < 3 && same; ++i) same = ddim::readPoint (b.apvts, slots[i]) == ddim::readPoint (a.apvts, src[i]);
        check (copied && read && same, "copier la selection -> coller dans une autre instance : 3 points identiques (positions, pitches, reglages)");
        check (ddim::readPoint (b.apvts, 0).pos == 3000.f, "coller ne modifie pas les points existants");

        // undo : une operation = une etape
        b.undo.undo();
        check (ddim::countActive (b.apvts) == 1, "annuler le collage : retour a l'etat precedent");
        b.undo.redo();
        check (ddim::countActive (b.apvts) == 4, "retablir le collage");

        // places insuffisantes : rien n'est colle, message explicite
        for (int k = 0; k < ddim::maxPoints; ++k) if (! cb.isOn (k)) onePoint (b, k, 50.f + (float) k * 100.f, 0.f);
        setPt (b, 15, ddim::PtField::on, 0.f); setPt (b, 14, ddim::PtField::on, 0.f);   // 2 places pour 3 points
        const auto before = ddim::readPoint (b.apvts, 0);
        const bool refused = ! cb.pasteSelection();
        check (refused && ddim::countActive (b.apvts) == 14 && ! cb.lastOk && cb.lastMessage.contains ("rien") && ddim::readPoint (b.apvts, 0) == before,
               "pas assez de places : rien n'est colle ni supprime, message : " + cb.lastMessage);

        // coller un point sur le point selectionne
        a.undo.clearUndoHistory();
        ca.selectOnly (2); ca.copyPoint();
        ca.selectOnly (11);
        ca.pastePoint();
        check (ddim::readPoint (a.apvts, 11) == ddim::readPoint (a.apvts, 2) && ddim::readPoint (a.apvts, 7).pitch == -5.f,
               "paste point : le point selectionne recoit tous les reglages, les autres ne bougent pas");
        a.undo.undo();
        check (ddim::readPoint (a.apvts, 11).pitch == 12.f, "annuler paste point");

        // dupliquer, reset, supprimer
        ca.selectOnly (7);
        ca.duplicate();
        const int dup = ca.getPrimary();
        auto d1 = ddim::readPoint (a.apvts, 7), d2 = ddim::readPoint (a.apvts, dup);
        check (dup >= 0 && dup != 7 && d2.pitch == d1.pitch && d2.mix == d1.mix && d2.pan == d1.pan && std::abs (d2.pos - d1.pos - 80.f) < 0.01f,
               "dupliquer : meme point, decale de 80 ms");
        ca.resetSelected();
        auto r1 = ddim::readPoint (a.apvts, dup);
        check (r1.on && r1.pos == d2.pos && r1.pitch == d2.pitch && r1.mix == 0.f && r1.pan == 0.f && r1.rev == 0.f, "reset : reglages par defaut, position et pitch gardes");
        ca.deleteSelected();
        check (! ca.isOn (dup) && ca.getSelection().isEmpty(), "supprimer le point");
        a.undo.undo();
        check (ca.isOn (dup), "annuler la suppression");

        // validation des donnees importees
        std::vector<ddim::PointData> v;
        check (! ddim::pointsFromText ("bonjour", v, err), "texte quelconque refuse : " + err);
        check (! ddim::pointsFromText ("<DDIM_POINTS format=\"ddimensionss-points\" version=\"99\"><POINT pos=\"1\"/></DDIM_POINTS>", v, err), "version future refusee : " + err);
        const bool clamped = ddim::pointsFromText ("<DDIM_POINTS format=\"ddimensionss-points\" version=\"1\"><POINT pos=\"99999\" pitch=\"nan\" mix=\"40\" dens=\"-3\"/></DDIM_POINTS>", v, err)
                             && v.size() == 1 && v[0].pos == 4000.f && v[0].pitch == 0.f && v[0].mix == 6.f && v[0].dens == 0.5f && v[0].on;
        check (clamped, "valeurs hors limites ramenees dans les plages, valeur invalide -> defaut");
        juce::String many = "<DDIM_POINTS format=\"ddimensionss-points\" version=\"1\">";
        for (int i = 0; i < 17; ++i) many += "<POINT/>";
        check (! ddim::pointsFromText (many + "</DDIM_POINTS>", v, err), "plus de 16 points refuse");
    }

    // 28. points dans les presets .ddim, la session et les slots A / B ; jeux de points utilisateur
    {
        DdimProcessor p; PointsController c (p);
        const juce::String name = "zz pts " + juce::String (juce::Random::getSystemRandom().nextInt (1000000));
        onePoint (p, 4, 640.f, 7.f, -4.f); setParam (p, "cloud", 35.f);
        const auto ref = ddim::readPoint (p.apvts, 4);
        p.presets.save (name);
        p.presets.load ("init");
        const bool cleared = ddim::countActive (p.apvts) == 0 && p.apvts.getRawParameterValue ("cloud")->load() == 100.f;
        p.presets.load (name);
        check (cleared && ddim::readPoint (p.apvts, 4) == ref && p.apvts.getRawParameterValue ("cloud")->load() == 35.f, "preset .ddim : points et cloud sauves et recharges");
        p.presets.remove (name);
        juce::MemoryBlock mb; p.getStateInformation (mb);
        DdimProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
        check (ddim::readPoint (q.apvts, 4) == ref, "session : les points reviennent a la reouverture");
        p.selectSlot (1); c.deleteAll(); p.selectSlot (0);
        check (ddim::readPoint (p.apvts, 4) == ref, "slots A / B : chaque slot garde ses points");
        p.selectSlot (1);
        check (ddim::countActive (p.apvts) == 0, "slot B : sans points");
        p.selectSlot (0);
        const bool saved = c.saveSet (name);
        c.deleteAll();
        const bool loaded = c.loadSet (name) && ddim::readPoint (p.apvts, 0) == ref;   // un jeu se recharge a partir du point 1
        check (saved && loaded && p.pointPresets.getUserNames().contains (name), "jeu de points utilisateur : enregistre et recharge");
        check (p.pointPresets.remove (name) && ! p.pointPresets.getUserNames().contains (name), "jeu de points utilisateur : supprime");
    }

    // 29. hasard : jeux de points et point seul, musicaux et sous controle
    {
        DdimProcessor p; PointsController c (p);
        setParam (p, "mix", 100.f);
        bool ok = true; float worst = 0.f;
        for (int i = 0; i < 20 && ok; ++i)
        {
            c.randomizePoints();
            const int n = ddim::countActive (p.apvts);
            ok = n >= 3 && n <= 6;
            c.selectAll(); c.randomizeSelected();
            for (int k = 0; k < ddim::maxPoints; ++k)
                if (c.isOn (k)) { const auto d = ddim::readPoint (p.apvts, k); ok = ok && std::abs (d.pitch - std::round (d.pitch)) < 1.0e-4f && d.mix <= -2.f; }
            const auto r = run (p, 48000.0, 2, 2, 512, 2.0, sine (330.0, 0.5f), -1.f, 0.5);
            ok = ok && r.finite && rms (r.out, 48000) > 0.005f;
            worst = juce::jmax (worst, r.peak);
        }
        check (ok && worst < 2.5f, "random points / random point : 20 tirages musicaux, audibles, crete max " + juce::String (worst, 2));
    }

    // 13. l'interface s'ouvre et se dessine ; option : capture PNG apres 1 s de son (les grains sont reels)
    {
        DdimProcessor p;
        if (argc > 2) p.uiPage = juce::jlimit (0, DdimEditor::numPages - 1, juce::String (argv[2]).getIntValue());
        setParam (p, "mix", 100.f);
        setParam (p, "spray", 300.f);
        if (argc > 2) { PointsController c (p); c.loadSet ("sus2 aerien"); }
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        if (argc > 2 && p.uiPage == 4)
            if (auto* de = dynamic_cast<DdimEditor*> (ed.get())) de->points().setSelection ({ 1, 2 });
        check (ed != nullptr && ed->getWidth() > 0 && ed->getHeight() > 0, "interface creee");
        if (argc <= 1)
        {
            // hasard "musical" : 25 tirages, tous finis, audibles et sans exces
            auto* de = dynamic_cast<DdimEditor*> (ed.get());
            bool ok = de != nullptr;
            float worst = 0.f;
            for (int k = 0; k < 25 && ok; ++k)
            {
                de->randomize();
                // position jusqu'a 2,5 s dans le passe : on mesure apres 3 s (avant, le buffer est encore vide)
                const auto r = run (p, 48000.0, 2, 2, 512, 5.0, sine (330.0, 0.5f), -1.f, 0.5);
                ok = r.finite && r.peak < 2.5f && rms (r.out, 144000) > 0.002f;
                if (! ok) std::cout << "  info  tirage " << k << " : fini " << r.finite << " crete " << r.peak << " rms " << rms (r.out, 24000) << std::endl;
                worst = juce::jmax (worst, r.peak);
            }
            check (ok, "random : 25 tirages finis, audibles, crete max " + juce::String (worst, 2));
            for (int pg = 0; pg < DdimEditor::numPages; ++pg) de->setPage (pg);
            check (p.uiPage == DdimEditor::numPages - 1, "les 5 pages s'ouvrent");
            // edition a la souris : la vue et l'inspecteur suivent le point
            auto& gv = de->getGrainView();
            const int k = de->points().addPoint (gv.posFromX (gv.plotArea().getCentreX()), gv.pitchFromY (gv.plotArea().getY() + 10.f));
            const auto d = ddim::readPoint (p.apvts, k);
            const auto sc = gv.pointToScreen (d.pos, p.effectivePointPitch (k));
            check (k == 0 && gv.hitPoint (sc) == 0 && std::abs (d.pos - 2000.f) < 30.f && d.pitch == std::round (d.pitch),
                   "vue des grains : double-clic -> point au bon endroit, pitch cale, retrouve sous la souris");
            check (de->points().getPrimary() == 0, "le point ajoute est selectionne (inspecteur)");
        }
        if (argc > 1)
        {
            // un peu de son pour que la vue affiche de vrais grains
            p.setPlayConfigDetails (2, 2, 48000.0, 512);
            p.prepareToPlay (48000.0, 512);
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            juce::Random rnd (7);
            for (int b = 0; b < 94; ++b)
            {
                for (int i = 0; i < 512; ++i) { const float x = rnd.nextFloat() - 0.5f; buf.setSample (0, i, x); buf.setSample (1, i, x); }
                p.processBlock (buf, midi);
                if (b % 8 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (16);
            }
            juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.f);
            juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
            out.deleteFile();
            juce::FileOutputStream os (out);
            juce::PNGImageFormat png;
            check (os.openedOk() && png.writeImageToStream (img, os), "capture " + out.getFullPathName());
        }
    }

    std::cout << (failures == 0 ? "TOUT PASSE" : juce::String (failures) + " ECHEC(S)") << std::endl;
    return failures == 0 ? 0 : 1;
}
