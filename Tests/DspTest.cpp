// Tests hors DAW de ddimensionss. Retour 0 = tout passe, 1 = au moins un echec.
// Usage : ddimensionssTest [capture.png [page]]
#include "../Source/PluginProcessor.h"
#include <iostream>
#include <chrono>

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

    // 13. l'interface s'ouvre et se dessine ; option : capture PNG apres 1 s de son (les grains sont reels)
    {
        DdimProcessor p;
        if (argc > 2) p.uiPage = juce::jlimit (0, 2, juce::String (argv[2]).getIntValue());
        setParam (p, "mix", 100.f);
        setParam (p, "spray", 300.f);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        check (ed != nullptr && ed->getWidth() > 0 && ed->getHeight() > 0, "interface creee");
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
