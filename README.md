# YO WELL — Professional Vocal Studio

**Your Voice. Your Identity. Your Sound.**

Studio vocal professionnel temps réel en C++20 / JUCE 8 / CMake, conçu pour Windows **64 bits (`x64` Pro)** et **32 bits (`x86` Lite)** aux formats **Standalone** et **VST3**.

## Fonctionnalités V1

- **Détection & Correction de Hauteur Temps Réel** : Détecteur YIN haute précision + quantificateur musical (Chromatic, Major, Natural Minor, Harmonic Minor, Pentatonic Maj/Min, Dorian) avec réglage *Retune Speed*, *Humanize* (préservation du vibrato) et *Correction Amount*.
- **Préservation & Décalage des Formants (LPC)** : Blanchiment glottique et resynthèse par filtre en treillis PARCOR (stabilité mathématique garantie) + déformation spectrale indépendante (`-6` à `+6` demi-tons).
- **Nettoyage Vocal IA (STFT + ONNX Runtime asynchrone)** : Réduction de bruit adaptative temps réel + support optionnel de modèles `.onnx` exécutés hors du thread audio (mode complet `x64`, mode allégé `x86`).
- **Chaîne Vocale Complète** : Coupe-bas (HPF), De-Esser dynamique, EQ vocal 3 bandes (*Graves / Présence / Air*), Compresseur doux, Chaleur harmonique et Limiteur de sécurité `-0.1 dBFS`.
- **Interface Minimaliste & Multilingue** : Fond noir profond (`#090B10`), accent bleu électrique (`#00A8FF`), Français par défaut + Anglais, Arabe (RTL), Pulaar, Soninké, Wolof.

## Compilation Windows (x64 & x86)

```powershell
# Compiler et tester x64 + x86
.\installer\build_windows.ps1 -Arch All -Config Release
```
