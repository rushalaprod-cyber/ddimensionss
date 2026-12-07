// Presets d'usine de ddimensionss : 83 reglages reels du moteur, en 16 categories.
// Chaque preset ne liste que les parametres qui different du defaut (voir createLayout) ;
// le test "presets" verifie qu'ils sont tous audibles, sans exces de niveau et distincts deux a deux.
// Index des fenetres : 0 hann, 1 gaussian, 2 hamming, 3 blackman, 4 rectangular.
// Modes de pitch : 0 continu, 1 demi-ton, 2 octave, 3 pas libre.
#include "PresetManager.h"

namespace ddim
{
std::vector<PresetManager::Factory> makeFactoryPresets()
{
    std::vector<PresetManager::Factory> f;
    juce::String cat;
    auto add = [&] (const char* name, const char* desc, std::initializer_list<std::pair<const char*, float>> v)
    {
        PresetManager::Factory p;
        p.name = juce::String::fromUTF8 (name);
        p.category = cat;
        p.description = juce::String::fromUTF8 (desc);
        for (auto& [id, val] : v) p.values.push_back ({ id, val });
        f.push_back (std::move (p));
    };

    cat = "INIT";
    add ("init", "point de départ neutre : grains moyens, un peu de mouvement, mix 50 %.", {});

    cat = "SUBTLE";
    add ("doublage doux", "double discret, juste derrière le son.",
         { { "mix", 20 }, { "size", 80 }, { "density", 30 }, { "position", 30 }, { "spray", 10 }, { "jitter", 60 }, { "spread", 50 }, { "width", 120 } });
    add ("épaississeur", "épaissit sans écho : grains courts, très légère dérive de hauteur.",
         { { "mix", 25 }, { "size", 60 }, { "density", 50 }, { "position", 15 }, { "spray", 8 }, { "jitter", 80 }, { "pitchMode", 0 }, { "pitchRandom", 0.12f }, { "spread", 60 } });
    add ("halo léger", "un halo doux qui traîne derrière les notes.",
         { { "mix", 18 }, { "size", 300 }, { "density", 12 }, { "position", 120 }, { "spray", 60 }, { "jitter", 70 }, { "spread", 70 }, { "highCut", 6000 }, { "feedback", 15 } });
    add ("chorus de grains", "chorus fait de grains désaccordés au hasard.",
         { { "mix", 30 }, { "size", 40 }, { "density", 80 }, { "position", 20 }, { "spray", 15 }, { "jitter", 90 }, { "pitchMode", 0 }, { "pitchRandom", 0.25f }, { "spread", 80 }, { "width", 130 } });
    add ("ombre courte", "une ombre plus sombre, 400 ms derrière.",
         { { "mix", 22 }, { "size", 150 }, { "density", 10 }, { "position", 400 }, { "jitter", 40 }, { "lowCut", 200 }, { "highCut", 8000 }, { "spread", 30 } });
    add ("texture discrète", "un grain fin, presque une poussière, sous le son.",
         { { "mix", 15 }, { "size", 25 }, { "density", 120 }, { "position", 60 }, { "spray", 40 }, { "jitter", 100 }, { "window", 1 }, { "spread", 50 }, { "highCut", 10000 } });

    cat = "WIDE";
    add ("stéréo large", "élargit le son en gardant son centre.",
         { { "mix", 40 }, { "size", 90 }, { "density", 40 }, { "position", 25 }, { "spray", 20 }, { "jitter", 80 }, { "spread", 90 }, { "width", 150 } });
    add ("écarteur", "écarte les côtés, graves laissés au centre (low cut).",
         { { "mix", 35 }, { "size", 50 }, { "density", 60 }, { "position", 12 }, { "spray", 10 }, { "jitter", 85 }, { "spread", 100 }, { "width", 170 }, { "lowCut", 150 } });
    add ("nappe ouverte", "large et un peu longue, pour ouvrir un refrain.",
         { { "mix", 45 }, { "size", 400 }, { "density", 15 }, { "position", 200 }, { "spray", 80 }, { "jitter", 70 }, { "spread", 85 }, { "width", 140 }, { "highCut", 12000 }, { "feedback", 20 } });
    add ("double piste", "imite une deuxième prise jouée à côté.",
         { { "mix", 50 }, { "size", 200 }, { "density", 25 }, { "position", 35 }, { "spray", 15 }, { "jitter", 70 }, { "spread", 100 }, { "width", 160 }, { "pitchMode", 0 }, { "pitchRandom", 0.08f } });
    add ("panorama mouvant", "les grains se baladent de gauche à droite.",
         { { "mix", 40 }, { "density", 18 }, { "position", 150 }, { "spray", 100 }, { "jitter", 60 }, { "spread", 100 }, { "width", 140 }, { "reverse", 15 } });

    cat = "ULTRA WIDE";
    add ("ultra large", "largeur maximale, graves allégés.",
         { { "mix", 50 }, { "size", 100 }, { "density", 50 }, { "position", 30 }, { "jitter", 90 }, { "spread", 100 }, { "width", 200 }, { "lowCut", 180 } });
    add ("hors des enceintes", "le wet sort des enceintes, avec un peu de retour.",
         { { "mix", 55 }, { "size", 250 }, { "density", 30 }, { "position", 80 }, { "spray", 60 }, { "jitter", 85 }, { "spread", 100 }, { "width", 190 }, { "feedback", 25 }, { "lowCut", 250 } });
    add ("mur stéréo", "un mur dense de grains très larges.",
         { { "mix", 60 }, { "size", 60 }, { "density", 150 }, { "position", 40 }, { "spray", 40 }, { "jitter", 100 }, { "window", 1 }, { "spread", 100 }, { "width", 200 }, { "lowCut", 200 }, { "highCut", 14000 } });
    add ("géant", "grains longs, immenses, qui débordent.",
         { { "mix", 50 }, { "size", 600 }, { "density", 12 }, { "position", 300 }, { "spray", 150 }, { "jitter", 70 }, { "spread", 100 }, { "width", 185 }, { "feedback", 35 }, { "highCut", 9000 } });
    add ("180 degrés", "très large et très proche, grains minuscules.",
         { { "mix", 45 }, { "size", 30 }, { "density", 100 }, { "position", 10 }, { "spray", 5 }, { "jitter", 95 }, { "spread", 100 }, { "width", 200 }, { "pitchMode", 0 }, { "pitchRandom", 0.15f }, { "lowCut", 300 } });

    cat = "DEPTH";
    add ("arrière-plan", "recule le son, plus sombre.",
         { { "mix", 35 }, { "size", 180 }, { "position", 500 }, { "spray", 120 }, { "jitter", 60 }, { "highCut", 4000 }, { "spread", 50 }, { "feedback", 20 } });
    add ("profondeur", "de la profondeur sans noyer le son.",
         { { "mix", 40 }, { "size", 250 }, { "density", 25 }, { "position", 800 }, { "spray", 200 }, { "jitter", 70 }, { "highCut", 5000 }, { "lowCut", 100 }, { "feedback", 30 }, { "width", 120 } });
    add ("lointain", "très loin derrière, comme dans une autre pièce.",
         { { "mix", 45 }, { "size", 350 }, { "density", 15 }, { "position", 1500 }, { "spray", 300 }, { "jitter", 70 }, { "highCut", 2500 }, { "spread", 60 }, { "feedback", 40 } });
    add ("couloir", "répétitions serrées et étroites, comme un couloir.",
         { { "mix", 35 }, { "size", 90 }, { "density", 30 }, { "position", 120 }, { "spray", 20 }, { "jitter", 40 }, { "highCut", 3500 }, { "lowCut", 300 }, { "feedback", 45 }, { "spread", 30 } });
    add ("sous l'eau", "étouffé, flottant.",
         { { "mix", 50 }, { "size", 220 }, { "density", 22 }, { "position", 300 }, { "spray", 80 }, { "jitter", 70 }, { "highCut", 900 }, { "feedback", 35 }, { "window", 1 } });

    cat = "SPACE";
    add ("cathédrale de grains", "un grand espace fait de grains, longue queue.",
         { { "mix", 45 }, { "size", 700 }, { "density", 30 }, { "position", 600 }, { "spray", 400 }, { "jitter", 90 }, { "spread", 90 }, { "width", 140 }, { "feedback", 60 }, { "highCut", 7000 }, { "lowCut", 120 }, { "window", 1 } });
    add ("salle", "un espace moyen, naturel.",
         { { "mix", 30 }, { "size", 300 }, { "density", 40 }, { "position", 150 }, { "spray", 120 }, { "jitter", 85 }, { "spread", 80 }, { "width", 120 }, { "feedback", 40 }, { "highCut", 8000 }, { "lowCut", 100 } });
    add ("nuage", "un nuage de grains éparpillés sur une seconde.",
         { { "mix", 50 }, { "size", 450 }, { "density", 60 }, { "position", 1000 }, { "spray", 800 }, { "jitter", 100 }, { "spread", 100 }, { "width", 150 }, { "feedback", 30 }, { "window", 1 } });
    add ("espace infini", "presque sans fin : le retour entretient le son.",
         { { "mix", 55 }, { "size", 1200 }, { "position", 1500 }, { "spray", 900 }, { "jitter", 90 }, { "spread", 100 }, { "width", 160 }, { "feedback", 80 }, { "highCut", 6000 }, { "lowCut", 150 }, { "window", 1 } });
    add ("chambre courte", "petite pièce, proche.",
         { { "mix", 28 }, { "size", 70 }, { "density", 80 }, { "position", 40 }, { "spray", 35 }, { "jitter", 95 }, { "spread", 70 }, { "feedback", 30 }, { "highCut", 9000 } });
    add ("plate granulaire", "dense et brillant, façon plaque.",
         { { "mix", 35 }, { "density", 120 }, { "position", 70 }, { "spray", 60 }, { "jitter", 100 }, { "spread", 90 }, { "width", 130 }, { "feedback", 50 }, { "lowCut", 250 }, { "highCut", 12000 }, { "window", 3 } });

    cat = "SHIMMER";
    add ("shimmer octave", "chaque répétition monte d'une octave.",
         { { "mix", 40 }, { "size", 300 }, { "position", 300 }, { "spray", 100 }, { "jitter", 70 }, { "pitch", 12 }, { "pitchMode", 2 }, { "spread", 80 }, { "width", 140 }, { "feedback", 55 }, { "lowCut", 300 } });
    add ("shimmer quinte", "les répétitions montent par quintes.",
         { { "mix", 40 }, { "size", 250 }, { "density", 22 }, { "position", 250 }, { "spray", 80 }, { "jitter", 70 }, { "pitch", 7 }, { "spread", 80 }, { "width", 130 }, { "feedback", 50 }, { "lowCut", 250 } });
    add ("ciel", "shimmer très long et très large.",
         { { "mix", 50 }, { "size", 600 }, { "density", 25 }, { "position", 800 }, { "spray", 400 }, { "jitter", 90 }, { "pitch", 12 }, { "pitchMode", 2 }, { "spread", 100 }, { "width", 160 }, { "feedback", 70 }, { "lowCut", 400 }, { "highCut", 12000 }, { "window", 1 } });
    add ("double shimmer", "deux octaves au-dessus, cristallin.",
         { { "mix", 45 }, { "size", 350 }, { "density", 30 }, { "position", 400 }, { "spray", 200 }, { "jitter", 80 }, { "pitch", 24 }, { "pitchMode", 2 }, { "spread", 90 }, { "width", 150 }, { "feedback", 45 }, { "lowCut", 500 }, { "highCut", 14000 } });
    add ("shimmer sombre", "shimmer filtré, plus doux.",
         { { "mix", 40 }, { "size", 400 }, { "density", 18 }, { "position", 500 }, { "spray", 200 }, { "jitter", 75 }, { "pitch", 12 }, { "pitchMode", 2 }, { "spread", 80 }, { "feedback", 60 }, { "lowCut", 200 }, { "highCut", 4000 } });

    cat = "PITCH";
    add ("octave dessous", "une octave plus bas, collée au son.",
         { { "size", 150 }, { "density", 25 }, { "position", 40 }, { "spray", 10 }, { "jitter", 60 }, { "pitch", -12 }, { "pitchMode", 2 }, { "spread", 30 } });
    add ("octave dessus", "une octave plus haut.",
         { { "mix", 45 }, { "size", 100 }, { "density", 30 }, { "position", 30 }, { "spray", 10 }, { "jitter", 60 }, { "pitch", 12 }, { "pitchMode", 2 }, { "spread", 30 } });
    add ("quinte", "harmonise à la quinte (+7 demi-tons).",
         { { "mix", 45 }, { "density", 25 }, { "position", 30 }, { "spray", 10 }, { "jitter", 60 }, { "pitch", 7 } });
    add ("quarte dessous", "harmonise à la quarte en dessous (-5).",
         { { "mix", 45 }, { "size", 140 }, { "density", 25 }, { "position", 35 }, { "spray", 10 }, { "jitter", 60 }, { "pitch", -5 } });
    add ("tierce majeure", "harmonise à la tierce majeure (+4).",
         { { "mix", 40 }, { "size", 110 }, { "density", 25 }, { "position", 30 }, { "spray", 10 }, { "jitter", 60 }, { "pitch", 4 }, { "spread", 50 } });
    add ("désaccord", "léger désaccord, effet chorus épais.",
         { { "size", 80 }, { "density", 40 }, { "position", 20 }, { "spray", 10 }, { "jitter", 80 }, { "pitch", 0.15f }, { "pitchMode", 0 }, { "pitchRandom", 0.2f }, { "spread", 90 }, { "width", 140 } });

    cat = "VOCALS";
    add ("voix doublée", "double une voix lead, sans flanger.",
         { { "mix", 30 }, { "size", 90 }, { "density", 30 }, { "position", 25 }, { "spray", 8 }, { "jitter", 70 }, { "pitchMode", 0 }, { "pitchRandom", 0.1f }, { "spread", 80 }, { "width", 130 }, { "lowCut", 150 } });
    add ("voix aérienne", "de l'air et de l'espace autour de la voix.",
         { { "mix", 30 }, { "size", 300 }, { "position", 200 }, { "spray", 80 }, { "jitter", 70 }, { "spread", 80 }, { "width", 140 }, { "feedback", 30 }, { "lowCut", 300 }, { "highCut", 10000 } });
    add ("chœur", "plusieurs voix légèrement différentes.",
         { { "mix", 45 }, { "size", 150 }, { "density", 50 }, { "position", 40 }, { "spray", 25 }, { "jitter", 90 }, { "pitchMode", 0 }, { "pitchRandom", 0.3f }, { "spread", 100 }, { "width", 150 }, { "lowCut", 200 } });
    add ("harmonie octave", "une voix une octave au-dessus, discrète.",
         { { "mix", 35 }, { "density", 30 }, { "position", 30 }, { "spray", 10 }, { "jitter", 60 }, { "pitch", 12 }, { "pitchMode", 2 }, { "spread", 60 }, { "lowCut", 250 } });
    add ("voix fantôme", "voix lointaine, en partie à l'envers.",
         { { "mix", 40 }, { "size", 400 }, { "density", 15 }, { "position", 600 }, { "spray", 200 }, { "jitter", 70 }, { "reverse", 60 }, { "spread", 80 }, { "feedback", 35 }, { "lowCut", 300 }, { "highCut", 7000 } });
    add ("adlib granulaire", "des morceaux de voix éparpillés à des hauteurs au hasard.",
         { { "size", 60 }, { "density", 15 }, { "position", 300 }, { "spray", 250 }, { "jitter", 70 }, { "pitchRandom", 7 }, { "spread", 100 }, { "feedback", 20 }, { "lowCut", 300 } });

    cat = "LEAD";
    add ("lead épais", "épaissit un synthé lead.",
         { { "mix", 35 }, { "size", 70 }, { "density", 45 }, { "position", 20 }, { "spray", 10 }, { "jitter", 85 }, { "pitchMode", 0 }, { "pitchRandom", 0.12f }, { "spread", 70 }, { "width", 130 } });
    add ("lead écho", "écho rythmique filtré (375 ms).",
         { { "mix", 35 }, { "size", 200 }, { "density", 6 }, { "position", 375 }, { "spray", 0 }, { "jitter", 10 }, { "spread", 60 }, { "feedback", 45 }, { "highCut", 6000 }, { "lowCut", 200 }, { "window", 3 } });
    add ("lead octaves", "ajoute l'octave basse, avec un peu de retour.",
         { { "mix", 40 }, { "density", 30 }, { "position", 30 }, { "spray", 10 }, { "jitter", 60 }, { "pitch", -12 }, { "pitchMode", 2 }, { "spread", 50 }, { "feedback", 20 } });
    add ("lead brillant", "octave haute légère, sans graves.",
         { { "mix", 30 }, { "size", 90 }, { "density", 35 }, { "position", 60 }, { "spray", 20 }, { "jitter", 70 }, { "pitch", 12 }, { "pitchMode", 2 }, { "spread", 70 }, { "lowCut", 800 } });
    add ("lead stutter", "répétitions hachées et régulières.",
         { { "mix", 45 }, { "size", 40 }, { "density", 12 }, { "position", 60 }, { "spray", 0 }, { "jitter", 0 }, { "window", 4 }, { "spread", 50 }, { "feedback", 30 } });

    cat = "KEYS";
    add ("piano rêveur", "piano qui flotte, longues traînées.",
         { { "mix", 35 }, { "size", 350 }, { "density", 15 }, { "position", 400 }, { "spray", 150 }, { "jitter", 70 }, { "spread", 80 }, { "width", 130 }, { "feedback", 40 }, { "highCut", 7000 } });
    add ("rhodes chorus", "chorus large pour claviers électriques.",
         { { "mix", 35 }, { "size", 60 }, { "density", 60 }, { "position", 15 }, { "spray", 8 }, { "jitter", 90 }, { "pitchMode", 0 }, { "pitchRandom", 0.2f }, { "spread", 90 }, { "width", 140 } });
    add ("clavier lointain", "clavier repoussé loin derrière.",
         { { "mix", 45 }, { "size", 260 }, { "position", 900 }, { "spray", 300 }, { "jitter", 70 }, { "highCut", 3000 }, { "feedback", 35 }, { "spread", 60 } });
    add ("clavier inversé", "tous les grains à l'envers : effet bande inversée.",
         { { "mix", 45 }, { "size", 500 }, { "density", 8 }, { "position", 600 }, { "spray", 100 }, { "reverse", 100 }, { "spread", 70 }, { "feedback", 25 } });
    add ("boîte à musique", "octave haute, fine et brillante.",
         { { "mix", 40 }, { "size", 100 }, { "density", 25 }, { "position", 200 }, { "spray", 50 }, { "jitter", 60 }, { "pitch", 12 }, { "pitchMode", 2 }, { "spread", 70 }, { "lowCut", 600 }, { "highCut", 14000 }, { "feedback", 25 } });

    cat = "PADS";
    add ("nappe infinie", "transforme tout en nappe qui ne s'arrête presque pas.",
         { { "mix", 60 }, { "size", 900 }, { "density", 25 }, { "position", 1200 }, { "spray", 800 }, { "jitter", 90 }, { "spread", 100 }, { "width", 150 }, { "feedback", 75 }, { "highCut", 7000 }, { "lowCut", 100 }, { "window", 1 } });
    add ("nappe chaude", "nappe douce et sombre.",
         { { "mix", 55 }, { "size", 600 }, { "density", 30 }, { "position", 400 }, { "spray", 300 }, { "jitter", 80 }, { "spread", 80 }, { "width", 130 }, { "feedback", 50 }, { "highCut", 3500 } });
    add ("étirement", "étire le son sur deux secondes.",
         { { "mix", 70 }, { "size", 1500 }, { "density", 8 }, { "position", 2000 }, { "spray", 500 }, { "jitter", 60 }, { "spread", 70 }, { "feedback", 40 }, { "window", 1 } });
    add ("brume", "brouillard dense de grains éparpillés.",
         { { "mix", 60 }, { "size", 350 }, { "density", 100 }, { "position", 1500 }, { "spray", 1000 }, { "jitter", 100 }, { "spread", 100 }, { "width", 140 }, { "highCut", 5000 }, { "lowCut", 200 } });
    add ("nappe octave", "nappe une octave plus bas.",
         { { "mix", 55 }, { "size", 800 }, { "position", 800 }, { "spray", 400 }, { "jitter", 80 }, { "pitch", -12 }, { "pitchMode", 2 }, { "spread", 90 }, { "feedback", 45 }, { "highCut", 6000 } });
    add ("verre", "nappe haute et cristalline.",
         { { "size", 500 }, { "density", 40 }, { "position", 600 }, { "spray", 300 }, { "jitter", 85 }, { "pitch", 12 }, { "pitchMode", 2 }, { "spread", 100 }, { "width", 160 }, { "feedback", 35 }, { "lowCut", 1000 } });

    cat = "BASS";
    add ("basse épaisse", "épaissit une basse en restant presque mono.",
         { { "mix", 25 }, { "size", 60 }, { "density", 40 }, { "position", 15 }, { "spray", 5 }, { "jitter", 80 }, { "spread", 10 }, { "width", 40 } });
    add ("sub octave", "ajoute une octave en dessous, en mono.",
         { { "mix", 40 }, { "size", 150 }, { "density", 25 }, { "position", 30 }, { "spray", 5 }, { "jitter", 60 }, { "pitch", -12 }, { "pitchMode", 2 }, { "spread", 0 }, { "width", 0 }, { "highCut", 2000 } });
    add ("basse grain", "grain court et sec sur la basse.",
         { { "mix", 40 }, { "size", 25 }, { "density", 30 }, { "position", 20 }, { "spray", 5 }, { "jitter", 40 }, { "window", 2 }, { "spread", 10 }, { "width", 50 }, { "highCut", 5000 } });
    add ("basse fantôme", "un écho sombre de la basse.",
         { { "mix", 30 }, { "size", 200 }, { "density", 12 }, { "position", 250 }, { "spray", 50 }, { "jitter", 60 }, { "spread", 20 }, { "width", 60 }, { "highCut", 1200 }, { "feedback", 25 } });
    add ("808 étiré", "808 prolongée une octave plus bas.",
         { { "mix", 45 }, { "size", 400 }, { "density", 10 }, { "position", 100 }, { "jitter", 40 }, { "pitch", -12 }, { "pitchMode", 2 }, { "spread", 0 }, { "width", 30 }, { "highCut", 3000 }, { "feedback", 20 } });

    cat = "DRUMS";
    add ("drums stutter", "répète des tranches de batterie, sec.",
         { { "size", 60 }, { "density", 8 }, { "position", 120 }, { "spray", 0 }, { "jitter", 0 }, { "window", 4 }, { "spread", 30 } });
    add ("batterie diffuse", "batterie éclatée en grains autour d'elle.",
         { { "mix", 35 }, { "size", 50 }, { "density", 100 }, { "position", 50 }, { "spray", 50 }, { "jitter", 100 }, { "spread", 100 }, { "width", 140 }, { "highCut", 9000 } });
    add ("drums inversés", "batterie à l'envers, comme aspirée.",
         { { "mix", 40 }, { "size", 300 }, { "density", 6 }, { "position", 400 }, { "spray", 80 }, { "jitter", 30 }, { "reverse", 100 }, { "spread", 60 } });
    add ("glitch drums", "morceaux de batterie à des hauteurs au hasard.",
         { { "size", 20 }, { "density", 25 }, { "position", 150 }, { "spray", 300 }, { "jitter", 80 }, { "window", 4 }, { "pitchRandom", 12 }, { "spread", 100 } });
    add ("room de grains", "une petite pièce faite de grains.",
         { { "mix", 25 }, { "size", 80 }, { "density", 70 }, { "position", 25 }, { "jitter", 100 }, { "spread", 90 }, { "width", 130 }, { "feedback", 25 }, { "lowCut", 300 }, { "highCut", 8000 } });
    add ("drums cassés", "rythme désordonné, en partie à l'envers.",
         { { "mix", 45 }, { "size", 40 }, { "density", 15 }, { "position", 250 }, { "spray", 200 }, { "jitter", 90 }, { "reverse", 40 }, { "window", 3 }, { "spread", 80 }, { "lowCut", 150 } });

    cat = "FX";
    add ("robot", "grains réguliers très courts : voix robotique (100 Hz).",
         { { "mix", 60 }, { "size", 15 }, { "density", 100 }, { "position", 10 }, { "spray", 0 }, { "jitter", 0 }, { "window", 4 }, { "spread", 0 } });
    add ("ralenti", "le son traîne une quinte plus bas.",
         { { "mix", 60 }, { "size", 400 }, { "density", 10 }, { "position", 300 }, { "spray", 0 }, { "jitter", 20 }, { "pitch", -7 }, { "spread", 30 }, { "feedback", 20 } });
    add ("chipmunk", "une octave et une quinte au-dessus.",
         { { "mix", 55 }, { "size", 60 }, { "density", 40 }, { "position", 15 }, { "spray", 5 }, { "jitter", 60 }, { "pitch", 19 } });
    add ("radio", "bande étroite, mono : petit haut-parleur.",
         { { "mix", 60 }, { "size", 50 }, { "density", 50 }, { "position", 20 }, { "spray", 10 }, { "jitter", 70 }, { "lowCut", 800 }, { "highCut", 3000 }, { "spread", 0 }, { "width", 0 } });
    add ("rétro inversé", "longs grains à l'envers, avec retour.",
         { { "mix", 55 }, { "size", 800 }, { "density", 6 }, { "position", 1000 }, { "spray", 300 }, { "reverse", 100 }, { "spread", 80 }, { "feedback", 40 }, { "highCut", 6000 } });

    cat = "EXPERIMENTAL";
    add ("chaos", "tout au hasard : position, hauteur, sens, panoramique.",
         { { "mix", 60 }, { "size", 30 }, { "density", 200 }, { "position", 2000 }, { "spray", 1000 }, { "jitter", 100 }, { "pitchMode", 0 }, { "pitchRandom", 12 }, { "reverse", 50 }, { "spread", 100 }, { "width", 180 }, { "feedback", 30 } });
    add ("machine cassée", "grains minuscules et carrés, hauteurs par pas de 3.",
         { { "mix", 55 }, { "size", 10 }, { "density", 40 }, { "position", 500 }, { "spray", 500 }, { "jitter", 100 }, { "window", 4 }, { "pitchMode", 3 }, { "pitchStep", 3 }, { "pitch", 3 }, { "pitchRandom", 9 }, { "spread", 100 } });
    add ("spirale", "chaque répétition descend d'une quarte.",
         { { "size", 200 }, { "position", 300 }, { "spray", 50 }, { "jitter", 60 }, { "pitch", -5 }, { "feedback", 80 }, { "spread", 90 }, { "lowCut", 150 }, { "highCut", 8000 } });
    add ("microtonal", "pas de quart de ton : +3,5 demi-tons.",
         { { "size", 150 }, { "density", 30 }, { "position", 100 }, { "spray", 50 }, { "jitter", 70 }, { "pitchMode", 3 }, { "pitchStep", 0.5f }, { "pitch", 3.5f }, { "pitchRandom", 1.5f }, { "spread", 80 }, { "feedback", 30 } });
    add ("poussière", "300 grains de 5 ms par seconde : une poussière de son.",
         { { "mix", 65 }, { "size", 5 }, { "density", 300 }, { "position", 1500 }, { "spray", 1000 }, { "jitter", 100 }, { "window", 1 }, { "spread", 100 }, { "width", 150 }, { "highCut", 12000 } });
    add ("trou noir", "deux octaves plus bas, longs grains, en partie à l'envers.",
         { { "mix", 70 }, { "size", 1800 }, { "density", 6 }, { "position", 3500 }, { "spray", 500 }, { "jitter", 70 }, { "pitch", -24 }, { "pitchMode", 2 }, { "reverse", 50 }, { "feedback", 60 }, { "highCut", 2000 }, { "spread", 80 } });
    return f;
}
}
