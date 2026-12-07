#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cmath>

// Moteur granulaire de ddimensionss (phase 2).
//
// Principe : l'entree est ecrite en continu dans un buffer circulaire stereo. Un ordonnanceur
// fait naitre des grains (DENSITY grains / s, avec JITTER sur l'instant de naissance). Chaque grain
// relit un fragment de SIZE ms, pris POSITION ms derriere la tete d'ecriture (+/- SPRAY), a la vitesse
// 2^(PITCH/12), multiplie par une fenetre (Hann, Gaussienne, Hamming, Blackman, Rectangulaire).
//
// Temps reel : tout est alloue dans prepare(). process() n'alloue rien, ne verrouille rien.
namespace ddim
{
enum class Window { hann = 0, gaussian, hamming, blackman, rectangular, count };

struct GrainParams
{
    float sizeMs = 120.f;        // duree d'un grain
    float density = 20.f;        // grains par seconde
    float positionMs = 250.f;    // distance derriere la tete d'ecriture
    float sprayMs = 0.f;         // variation aleatoire de position (+/-)
    float jitter = 0.f;          // 0..1 : instabilite de l'instant de naissance
    float pitchSemis = 0.f;      // transposition
    Window window = Window::hann;
};

// evenement envoye a l'interface (une naissance de grain), sans verrou
struct GrainEvent
{
    float position01 = 0.f;      // 0 = tete d'ecriture, 1 = fond du buffer affichable
    float pitchSemis = 0.f;
    float sizeMs = 0.f;
    float amp = 0.f;
    float pan = 0.f;             // -1..1 (phase 4 : spatialisation)
};

class GrainEngine
{
public:
    static constexpr int maxGrains = 128;
    static constexpr double bufferSeconds = 8.0;     // memoire du buffer circulaire
    static constexpr float maxPositionMs = 4000.f;
    static constexpr int windowSize = 2048;

    void prepare (double sampleRate, int maxBlock);
    void reset();
    // in : 1 ou 2 canaux (lus), out : 2 canaux (ecrits, wet seul), n echantillons
    void process (const float* const* in, int numIn, float* outL, float* outR, int n, const GrainParams&);

    int activeGrains() const noexcept { return numActive.load (std::memory_order_relaxed); }
    double getSampleRate() const noexcept { return sr; }

    // file d'evenements pour l'interface : ecrite par le thread audio, lue par l'interface
    static constexpr int eventCapacity = 1024;
    int readEvents (GrainEvent* dest, int maxCount);

    static float windowValue (Window w, float phase01);   // pour les tests et l'affichage

private:
    struct Grain
    {
        bool active = false;
        double readPos = 0.0;    // index absolu (non replie) dans le buffer
        double rate = 1.0;
        int length = 0, age = 0, fade = 0;
        float gain = 1.f;
        const float* window = nullptr;
    };

    void spawn (const GrainParams&);
    inline float readHermite (int ch, double pos) const noexcept;
    void pushEvent (const GrainEvent&) noexcept;

    double sr = 48000.0;
    int bufSize = 0, mask = 0;
    juce::AudioBuffer<float> ring;
    juce::int64 writeCount = 0;          // nombre total d'echantillons ecrits
    std::array<Grain, maxGrains> grains {};
    std::array<std::array<float, windowSize + 1>, (size_t) Window::count> tables {};
    double samplesToNext = 0.0;
    float normGain = 1.f;
    juce::Random rng { 0x0dd1 };
    std::atomic<int> numActive { 0 };

    juce::AbstractFifo fifo { eventCapacity };
    std::array<GrainEvent, eventCapacity> events {};
};
}
