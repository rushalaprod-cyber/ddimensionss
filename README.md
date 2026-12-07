# ddimensionss

Nom provisoire du projet GRANULAR SPACE : delay granulaire et outil de sound design (VST3, AU, application autonome), macOS et Windows.

Membre de l'écosystème de rush : look et disposition personnalisables depuis le hub (module `modules/eco_skin`, copié depuis `rushalaprod-cyber/ecosysteme`, spec 1, commit 69449c8).

Design : style VENOM de ravenn (`Source/ui/Venom.*`), police Aldine fournie par rush.

## État

Phase 1 (squelette) : le son passe sans modification (gain d'entrée, mix, gain de sortie). Le moteur granulaire arrive en phase 2. Feuille de route : https://claude.ai/artifact/X1ymhz9qFm6m9VaHkUbLWm

## Compiler

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target ddimensionss_VST3 ddimensionssTest
build/ddimensionssTest_artefacts/Release/ddimensionssTest
```

JUCE 8.0.12 est téléchargé automatiquement (ou `external/JUCE-8.0.12`). Sur GitHub Actions, chaque push produit l'installeur macOS (.pkg) et Windows (.exe) dans les artefacts du build.

Les codes plugin (`Ddmn` / `Ddms`) sont provisoires : à figer avant la première sortie publique, puis ne plus jamais les changer.
