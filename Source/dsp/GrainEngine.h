#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cmath>

// Moteur granulaire de ddimensionss.
//
// L'entree (plus le retour de feedback) est ecrite en continu dans un buffer circulaire stereo de 8 s.
// Un ordonnanceur fait naitre des grains (DENSITY grains / s, JITTER sur l'instant de naissance).
// Chaque grain relit SIZE ms pris POSITION ms derriere la tete d'ecriture (+/- SPRAY), a la vitesse
// 2^(PITCH/12) (+/- PITCH RANDOM), a l'endroit ou a l'envers (REVERSE = probabilite), multiplie par une
// fenetre, et place dans l'espace stereo (SPREAD = panoramique aleatoire par grain).
// La somme des grains passe dans deux filtres (LOW CUT, HIGH CUT), est renvoyee dans le buffer
// (FEEDBACK, borne et sature en douceur), puis elargie ou retrecie (WIDTH, mid/side).
// FREEZE arrete l'ecriture : les grains continuent de lire la matiere figee.
//
// Temps reel : tout est alloue dans prepare(). process() n'alloue rien, ne verrouille rien.
namespace ddim
{
enum class Window { hann = 0, gaussian, hamming, blackman, rectangular, count };

constexpr int maxPoints = 16;   // points de grains places a la main (emplacements fixes = parametres fixes)

// Un point : un emetteur de grains place a la main (position dans le passe, pitch), avec son niveau,
// son panoramique, sa taille, sa cadence et sa probabilite de lecture a l'envers.
// Spray, jitter, pitch random, fenetre, filtres, feedback, width et freeze restent globaux.
struct PointParams
{
    bool on = false, mute = false, solo = false;
    float positionMs = 250.f;    // 0..4000 ms derriere la tete d'ecriture
    float pitchSemis = 0.f;      // deja quantifie selon le mode de paliers global
    float gain = 1.f;            // niveau lineaire du point (mix)
    float pan = 0.f;             // -1..1, centre du panoramique (SPREAD ajoute de l'aleatoire autour)
    float sizeMs = 120.f;
    float density = 8.f;         // grains par seconde
    float reverse = 0.f;         // 0..1
};

struct GrainParams
{
    float sizeMs = 120.f;        // duree d'un grain
    float density = 20.f;        // grains par seconde
    float positionMs = 250.f;    // distance derriere la tete d'ecriture
    float sprayMs = 0.f;         // variation aleatoire de position (+/-)
    float jitter = 0.f;          // 0..1 : instabilite de l'instant de naissance
    float pitchSemis = 0.f;      // transposition (deja quantifiee selon le mode de paliers)
    float pitchRandom = 0.f;     // +/- demi-tons aleatoires par grain
    float reverse = 0.f;         // 0..1 : probabilite qu'un grain soit lu a l'envers
    float spread = 0.f;          // 0..1 : panoramique aleatoire par grain
    float width = 1.f;           // 0..2 : largeur stereo du wet (1 = inchange)
    float feedback = 0.f;        // 0..0.95 : retour du wet dans le buffer
    float lowCutHz = 20.f;       // passe-haut du wet (20 = inactif)
    float highCutHz = 20000.f;   // passe-bas du wet (20000 = inactif)
    bool freeze = false;
    Window window = Window::hann;
    float cloud = 1.f;           // 0..1 : niveau du nuage (les grains reglés par les potards globaux)
    std::array<PointParams, maxPoints> points {};
};

// evenement envoye a l'interface (une naissance de grain), sans verrou
struct GrainEvent
{
    float position01 = 0.f;      // 0 = tete d'ecriture, 1 = 4 s derriere
    float pitchSemis = 0.f;      // transposition reelle du grain
    float sizeMs = 0.f;
    float amp = 0.f;
    float pan = 0.f;             // -1..1, panoramique reel du grain
    bool reversed = false;
    int source = -1;             // -1 = nuage, 0..15 = point
};

class GrainEngine
{
public:
    static constexpr int maxGrains = 512;   // reserve partagee par le nuage et les 16 points
    static constexpr double bufferSeconds = 8.0;
    static constexpr float maxPositionMs = 4000.f;
    static constexpr int windowSize = 2048;
    static constexpr float maxFeedback = 0.95f;

    void prepare (double sampleRate, int maxBlock);
    void reset();
    // in : 1 ou 2 canaux (lus), out : 2 canaux (ecrits, wet seul), n echantillons
    void process (const float* const* in, int numIn, float* outL, float* outR, int n, const GrainParams&);

    int activeGrains() const noexcept { return numActive.load (std::memory_order_relaxed); }
    bool isFrozen() const noexcept { return frozenFlag.load (std::memory_order_relaxed); }

    // file d'evenements pour l'interface : ecrite par le thread audio, lue par UN lecteur (l'interface)
    static constexpr int eventCapacity = 4096;
    int readEvents (GrainEvent* dest, int maxCount);

    static float windowValue (Window w, float phase01);

private:
    struct Grain
    {
        bool active = false;
        double readPos = 0.0;    // index absolu (non replie) dans le buffer
        double rate = 1.0;       // negatif = lecture a l'envers
        int length = 0, age = 0, fade = 0;
        float gainL = 1.f, gainR = 1.f;
        const float* window = nullptr;
        int src = 0;             // 0..15 = point, maxPoints = nuage (index du niveau lisse)
    };

    // filtre a variable d'etat (Simper / TPT) : stable meme si la frequence bouge
    struct Svf
    {
        float ic1 = 0.f, ic2 = 0.f;
        void reset() { ic1 = ic2 = 0.f; }
        inline void tick (float x, float g, float k, float& lp, float& hp) noexcept
        {
            const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.f * v1 - ic1;
            ic2 = 2.f * v2 - ic2;
            lp = v2;
            hp = x - k * v1 - v2;
        }
    };

    void spawn (const GrainParams&, int src);
    inline float readHermite (int ch, double pos) const noexcept;
    void pushEvent (const GrainEvent&) noexcept;

    double sr = 48000.0;
    int bufSize = 0, mask = 0;
    juce::AudioBuffer<float> ring;
    juce::int64 writeCount = 0;          // nombre total d'echantillons ecrits (s'arrete pendant le freeze)
    std::array<Grain, maxGrains> grains {};
    std::array<int, maxGrains> activeList {}, freeList {};   // indices : on ne parcourt que les grains actifs
    int numAct = 0, numFree = 0;
    // une horloge par point + niveaux lisses (16 points + nuage) : mute / solo / mix sans clic
    std::array<double, maxPoints> ptPhase {}, ptThreshold {};
    std::array<bool, maxPoints> ptWasOn {};
    std::array<float, maxPoints + 1> srcGain {}, srcNorm {};
    float gainSmooth = 0.002f;
    std::array<std::array<float, windowSize + 1>, (size_t) Window::count> tables {};
    double phase = 0.0, threshold = 1.0;
    float normGain = 1.f;
    juce::Random rng { 0x0dd1 };
    std::atomic<int> numActive { 0 };
    std::atomic<bool> frozenFlag { false };

    // chemin wet : filtres, feedback, largeur
    Svf lowCut[2], highCut[2];
    float lcHz = 20.f, hcHz = 20000.f;   // frequences lissees (d'un bloc a l'autre)
    float fbGain = 0.f, fbPrev[2] {}, dcX[2] {}, dcY[2] {}, dcR = 0.999f;
    float inFade = 1.f, inFadeStep = 0.f;
    float widthNow = 1.f;
    bool wasFrozen = false;

    juce::AbstractFifo fifo { eventCapacity };
    std::array<GrainEvent, eventCapacity> events {};
};
}
