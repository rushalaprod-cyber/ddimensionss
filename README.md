# ddimensionss

Nom provisoire du projet GRANULAR SPACE : delay granulaire et outil de sound design (VST3, AU, application autonome), macOS et Windows.

Membre de l'écosystème de rush : look et disposition personnalisables depuis le hub (module `modules/eco_skin`, copié depuis `rushalaprod-cyber/ecosysteme`, spec 1, commit 69449c8).

Design : style VENOM de ravenn (`Source/ui/Venom.*`), police Aldine fournie par rush.

## État (0.2.0, refonte)

- Interface reconstruite sur la charte VENOM de ravenn (même gabarit 1240 x 880, en-tête, panneaux, potards, pastilles, ligne d'aide, onglets en bas, 12 looks). Aucun zoom au survol.
- 4 pages : play (l'essentiel), grains, pitch, space & tone. Sortie (mix, input, output), crêtes, vue stéréo et espace des grains toujours visibles. Bouton ↺ par panneau.
- Moteur : buffer de 8 s, 128 grains, 5 fenêtres, size, density, position, spray, jitter, reverse, freeze, pitch (+ hasard), spread, width (mid/side), feedback borné (95 %, anti-DC, saturation douce), low cut / high cut dans la boucle, bypass en fondu de 20 ms.
- Pitch par paliers appliqués au son : continu (au centième), demi-ton, octave, pas libre. Nom de l'intervalle, graduations, règle cliquable, molette = un palier, clic droit = paliers et valeur exacte.
- 83 presets d'usine en 16 catégories (INIT, SUBTLE, WIDE, ULTRA WIDE, DEPTH, SPACE, SHIMMER, PITCH, VOCALS, LEAD, KEYS, PADS, BASS, DRUMS, FX, EXPERIMENTAL), presets utilisateur (.ddim dans Documents/ddimensionss/Presets), favoris, recherche, renommer, supprimer, précédent / suivant, * si modifié, undo / redo, random musical, slots A B C D.
- Tests : `Tests/DspTest.cpp` (90 vérifications, dont paliers au son, freeze, feedback, bypass, automation, presets audibles et distincts, sessions).

## Compiler

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target ddimensionss_VST3 ddimensionssTest
build/ddimensionssTest_artefacts/Release/ddimensionssTest
```

JUCE 8.0.12 est téléchargé automatiquement (ou `external/JUCE-8.0.12`). Sur GitHub Actions, chaque push publie l'installeur macOS (.pkg) et Windows (.exe) dans la pré-version GitHub `build-<branche>`.

Les codes plugin (`Ddmn` / `Ddms`) sont provisoires : à figer avant la première sortie publique, puis ne plus jamais les changer.

## État (0.3.0, points de grains)

- 16 points de grains placés à la main dans la vue des grains (double-clic = ajouter, glisser = déplacer, alt = fin, maj + clic ou glisser dans le vide = sélection multiple, molette = mix, flèches = déplacer, suppr = supprimer).
- Chaque point : position, pitch (calé sur les paliers globaux), mix (-inf à +6 dB), pan, size, density, reverse, mute, solo. 160 paramètres automatisables `p01_on` … `p16_solo` (ParameterID version 2), plus `cloud` (niveau du nuage).
- Copier / coller : copy point, paste point, duplicate, copy selection, paste selection, delete, reset. Presse-papiers système (texte XML versionné `ddimensionss-points` v1, validé à l'import) + copie interne partagée entre instances. Clic droit, raccourcis (ctrl/cmd + c, v, maj + v, d, a, z, suppr) et boutons de l'inspecteur. Jamais de suppression silencieuse : si les places manquent, rien n'est collé.
- Jeux de points : navigateur dans l'en-tête de la vue des grains, 16 jeux d'usine, jeux utilisateur `.ddpts` dans Documents/ddimensionss/Points. Les presets `.ddim` contiennent les points.
- Moteur : réserve de 512 grains (liste des grains actifs), une horloge par point, niveaux lissés en 10 ms (mute / solo / mix sans clic). Sessions 0.2.0 : points éteints, cloud à 100 %, son identique à l'échantillon près (testé).
