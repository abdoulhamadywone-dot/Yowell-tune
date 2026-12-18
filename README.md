# YO WELL — Professional Vocal Studio

**Your Voice. Your Identity. Your Sound.**

Studio vocal professionnel temps réel en C++20 / JUCE 8 / CMake, conçu pour Windows **64 bits (`x64` Pro)** et **32 bits (`x86` Lite)** aux formats **Standalone** et **VST3**.

## Nouveautés 1.3.1

- Correction d'une fermeture possible de Cubase quand l'interface est en arabe (défaut de JUCE 8.0.4 dans l'affichage
  du texte de droite à gauche mêlé de chiffres, corrigé).
- Installateur avec l'icône et les images YO WELL, du téléchargement jusqu'à l'installation.

## Nouveautés 1.3

- **Nouveaux boutons 3D** en relief, usinés et crantés, les mêmes que sur CELLAL et MBAAWKA, avec un anneau
  ambré qui suit la valeur.
- **Étiquette « Made By Diagnostic Music (Khus) »** sous le logo, comme sur KoraVox, CELLAL et MBAAWKA ;
  la mention « Studio vocal intelligent » est gravée sous les VU-mètres.
- Le plugin fonctionne entièrement **hors ligne** ; seule la vérification des mises à jour utilise Internet,
  et l'installateur téléchargé est contrôlé (SHA-256) avant d'être lancé.

## Nouveautés 1.2

- **Autotune de KoraVox, en mieux** : même loi de correction (Vitesse, Humaniser, Flex-Tune, Vibrato, Quantité),
  styles Naturel / Moderne / Robot, 13 gammes, bouton **AUTOTUNE** pour couper la correction et ne garder que le mixage.
- **Plus aucun craquement** : limiteur à anticipation (au lieu d'un écrêtage brusque), compresseur à détection RMS,
  voix mono traitée une seule fois (moitié moins de calcul).
- **Cristal** : éclat (harmoniques + air) et halo (voix à l'octave dans une réverbération brillante et large).
- **Interface à la taille d'Auto-Tune**, redimensionnable sans rien perdre, et **modules détachables** dans leurs
  propres fenêtres agrandissables.
- **Aucun « IA » dans les noms** : Assistant Perfect, Formant & Perfect Vocal, P.Neural.
- **Pulaar complet** (et toutes les notes en Do Ré Mi), traductions modifiables dans `assets/i18n` (générées par
  `tools/gen_i18n.py`).

## Nouveautés 1.1 — plugin intelligent

- Assistant de réglage automatique, nettoyage par réseau de neurones (RNNoise 0.2), tonalité automatique,
  correction PSOLA de KoraVox 1.3, plugin VST3 en fichier unique pour Cubase 5 (32 et 64 bits).

## Fonctions

- Autotune : 13 gammes, vitesse, humaniser, flex-tune, vibrato, quantité ; formant -6 à +6 demi-tons.
- Chaîne vocale : coupe-bas, de-esser dynamique, EQ graves / présence / air, compresseur, chaleur, limiteur -0,5 dBFS.
- Cristal : éclat et halo.
- Interface en français (par défaut), anglais, arabe, pulaar, soninké, wolof.

## Compilation Windows (x64 & x86)

```powershell
# Compiler x64 + x86, lancer les tests, charger les deux plugins comme un DAW, créer l'installateur
.\installer\build_windows.ps1
```

Résultat : `dist\YoWell_VocalStudio_v1.3.1_Setup.exe` (un seul installateur 32 + 64 bits) et les plugins
en fichier unique dans `dist\plugins\x86` et `dist\plugins\x64`.
