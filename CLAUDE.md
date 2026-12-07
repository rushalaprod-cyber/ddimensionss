# ddimensionss : instructions pour Claude

Réponds à rush en français, sans jargon inutile.

- Contraintes DSP : rien qui alloue, verrouille ou touche le disque dans `processBlock`. Tout buffer est alloué dans `prepareToPlay`.
- Ne jamais dire qu'une fonction marche sans l'avoir testée (`Tests/DspTest.cpp`, lancé en CI).
- Design : style VENOM (`Source/ui/Venom.*`), textes en minuscules.
- Écosystème : `skin.applyLayout()` à la fin de `resized()` ; chaque nouveau contrôle passe par `skin.registerControl` (id `p<page>.<paramètre>` pour les contrôles d'une page).
- Après un push, surveiller GitHub Actions et prévenir rush quand les installeurs sont prêts.
