# YO WELL — Professional Vocal Studio

**Your Voice. Your Identity. Your Sound.**

Studio vocal professionnel temps réel en C++20 / JUCE 8 / CMake, conçu pour Windows **64 bits (`x64` Pro)** et **32 bits (`x86` Lite)** aux formats **Standalone** et **VST3**.

## Nouveautés 1.1 — plugin intelligent

- **Assistant IA** : écoute la voix une douzaine de secondes puis règle tout seul le niveau, le nettoyage IA,
  le coupe-bas, l'EQ, le de-esser, le compresseur et la tonalité (annulable en un clic).
- **Nettoyage IA par réseau de neurones** (RNNoise 0.2, modèle intégré) : souffle, bruit d'air du micro,
  ventilateur, ronflement. Fonctionne en 32 et 64 bits, environ 1,5 % d'un cœur.
- **Tonalité automatique** : trouve la tonalité et la gamme du morceau à partir du chant.
- **Correction de hauteur sans artefacts** : moteur PSOLA de KoraVox 1.3 (plus de son métallique ni de flanger).
- **Cubase 5** : plugin VST3 en fichier unique, installé en 32 bits et en 64 bits par un seul installateur.
- **Look KoraVox** : mêmes couleurs, boutons et panneaux que les plugins précédents.

## Fonctions

- Correction de hauteur (gammes : Chromatique, Majeure, Mineure naturelle / harmonique, Pentatoniques, Dorien),
  vitesse, humanisation (vibrato préservé), intensité ; formant -6 à +6 demi-tons.
- Chaîne vocale : coupe-bas, de-esser dynamique, EQ graves / présence / air, compresseur, chaleur, limiteur -0,1 dBFS.
- Interface en français (par défaut), anglais, arabe, pulaar, soninké, wolof.

## Compilation Windows (x64 & x86)

```powershell
# Compiler x64 + x86, lancer les tests, charger les deux plugins comme un DAW, créer l'installateur
.\installer\build_windows.ps1
```

Résultat : `dist\YoWell_VocalStudio_v1.1.0_Setup.exe` (un seul installateur 32 + 64 bits) et les plugins
en fichier unique dans `dist\plugins\x86` et `dist\plugins\x64`.
