# ddimensionss

Nom provisoire du projet GRANULAR SPACE : delay granulaire et outil de sound design (VST3, AU, application autonome), macOS et Windows.

Membre de l'écosystème de rush : look et disposition personnalisables depuis le hub (module `modules/eco_skin`, copié depuis `rushalaprod-cyber/ecosysteme`, spec 1, commit 69449c8).

Design : style VENOM de ravenn (`Source/ui/Venom.*`), police Aldine fournie par rush.

## État

Phase 2 : moteur granulaire (buffer circulaire de 8 s, 128 grains, fenêtres Hann / gaussienne / Hamming / Blackman / rectangulaire, size, density, position, spray, jitter, pitch). Trois pages : easy, advanced, experimental. La vue centrale montre les grains réellement joués (position, transposition, taille). Feuille de route : https://claude.ai/artifact/X1ymhz9qFm6m9VaHkUbLWm

## Compiler

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target ddimensionss_VST3 ddimensionssTest
build/ddimensionssTest_artefacts/Release/ddimensionssTest
```

JUCE 8.0.12 est téléchargé automatiquement (ou `external/JUCE-8.0.12`). Sur GitHub Actions, chaque push produit l'installeur macOS (.pkg) et Windows (.exe) dans les artefacts du build.

Les codes plugin (`Ddmn` / `Ddms`) sont provisoires : à figer avant la première sortie publique, puis ne plus jamais les changer.
