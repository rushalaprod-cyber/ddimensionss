// Tests hors DAW de ddimensionss. Retour 0 = tout passe, 1 = au moins un echec.
#include "../Source/PluginProcessor.h"
#include <iostream>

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

// sinus 1 kHz, renvoie l'ecart max entre sortie et entree * gain attendu, et detecte NaN / inf
float runSine (DdimProcessor& p, double sr, int inCh, int outCh, int block, float expectedGain, bool& finite)
{
    p.setPlayConfigDetails (inCh, outCh, sr, block);
    p.prepareToPlay (sr, block);
    juce::AudioBuffer<float> buf (juce::jmax (inCh, outCh), block);
    juce::MidiBuffer midi;
    float maxErr = 0.f;
    finite = true;
    long t = 0;
    for (int b = 0; b < (int) (sr / block); ++b)   // 1 seconde
    {
        buf.clear();
        for (int i = 0; i < block; ++i, ++t)
        {
            const float x = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * (double) t / sr);
            for (int ch = 0; ch < inCh; ++ch) buf.setSample (ch, i, x);
        }
        juce::AudioBuffer<float> ref; ref.makeCopyOf (buf);
        p.processBlock (buf, midi);
        for (int ch = 0; ch < outCh; ++ch)
            for (int i = 0; i < block; ++i)
            {
                const float y = buf.getSample (ch, i);
                if (! std::isfinite (y)) finite = false;
                if (b > 2)   // apres le lissage des parametres
                    maxErr = juce::jmax (maxErr, std::abs (y - ref.getSample (0, i) * expectedGain));
            }
    }
    p.releaseResources();
    return maxErr;
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    std::cout << "ddimensionss " << JucePlugin_VersionString << " : tests" << std::endl;

    // 1. phase 1 : le signal passe sans modification (wet = dry)
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int block : { 32, 512, 2048 })
        {
            DdimProcessor p;
            bool finite = false;
            const float err = runSine (p, sr, 2, 2, block, 1.f, finite);
            check (finite && err < 1.0e-5f, "stereo transparent, " + juce::String (sr) + " Hz, bloc " + juce::String (block)
                                                + " (ecart " + juce::String (err, 8) + ")");
        }

    // 2. mono -> mono et mono -> stereo
    {
        DdimProcessor p;
        bool finite = false;
        check (runSine (p, 48000.0, 1, 1, 256, 1.f, finite) < 1.0e-5f && finite, "mono -> mono transparent");
    }
    {
        DdimProcessor p;
        bool finite = false;
        check (runSine (p, 48000.0, 1, 2, 256, 1.f, finite) < 1.0e-5f && finite, "mono -> stereo : l'entree sort sur les deux canaux");
    }

    // 3. gains d'entree / sortie
    {
        DdimProcessor p;
        setParam (p, "input", 6.f);
        setParam (p, "output", -6.f);
        bool finite = false;
        check (runSine (p, 48000.0, 2, 2, 512, 1.f, finite) < 1.0e-4f && finite, "input +6 dB puis output -6 dB = gain unite");
        setParam (p, "output", 0.f);
        const float g = juce::Decibels::decibelsToGain (6.f);
        check (runSine (p, 48000.0, 2, 2, 512, g, finite) < 1.0e-4f && finite, "input +6 dB = x2");
    }

    // 4. sauvegarde / rechargement de l'etat
    {
        DdimProcessor a, b;
        setParam (a, "mix", 73.f);
        a.uiPage = 2;
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        check (std::abs (b.apvts.getRawParameterValue ("mix")->load() - 73.f) < 0.05f && b.uiPage == 2,
               "etat sauve et recharge (mix, page)");
    }

    // 5. dispositions de bus
    {
        DdimProcessor p;
        using CS = juce::AudioChannelSet;
        auto layout = [] (CS i, CS o) { juce::AudioProcessor::BusesLayout l; l.inputBuses.add (i); l.outputBuses.add (o); return l; };
        check (p.checkBusesLayoutSupported (layout (CS::stereo(), CS::stereo())), "bus stereo accepte");
        check (p.checkBusesLayoutSupported (layout (CS::mono(), CS::mono())), "bus mono accepte");
        check (p.checkBusesLayoutSupported (layout (CS::mono(), CS::stereo())), "bus mono -> stereo accepte");
        check (! p.checkBusesLayoutSupported (layout (CS::create5point1(), CS::create5point1())), "5.1 refuse");
    }

    // 6. l'interface s'ouvre et se dessine ; option : capture PNG (ddimensionssTest capture.png)
    {
        DdimProcessor p;
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        check (ed != nullptr && ed->getWidth() > 0 && ed->getHeight() > 0, "interface creee");
        if (argc > 1)
        {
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
