# YO WELL — Professional Vocal Studio : Architecture Technique

**Slogan :** *Your Voice. Your Identity. Your Sound.*

## 1. Vue d'ensemble du moteur et séparation des threads

Le logiciel est conçu selon une séparation stricte entre trois domaines d'exécution afin de garantir **zéro interruption audio, zéro allocation dans le callback temps réel et une latence minimale** :

1. **Thread Audio Temps Réel (`processBlock`)**
   - Aucune allocation dynamique (`new`, `malloc`, `std::vector::push_back`, `juce::String`).
   - Aucun verrou (`std::mutex`), aucun accès disque, aucun chargement de modèle IA.
   - Protection matérielle contre les dénormaux (`juce::ScopedNoDenormals`).
   - Chaîne de traitement déterministe :
     1. **Input Trim & High-Pass Filter** (Butterworth 24 dB/oct ou 12 dB/oct)
     2. **Dynamic De-Esser** (détecteur passe-bande 4–10 kHz + réduction douce de sibilance)
     3. **Pitch Detector (YIN / Autocorrélation normalisée par différence cumulée)** + **Scale Quantizer** (avec lissage de *Retune Speed* et préservation de vibrato *Humanize*)
     4. **LPC Formant-Preserving Pitch & Formant Shifter** (analyse LPC Levinson-Durbin + blanchiment glottique + décalage de hauteur par double-phaseur Hann synchronisé + resynthèse all-pole avec déformation spectrale contrôlée des formants)
     5. **AI Vocal Cleaner** (mode DSP spectral temps réel ou inférence asynchrone via worker thread dédié pour ONNX Runtime)
     6. **Vocal Channel Strip** (EQ musical 3 bandes : Warmth / Presence / Air, Compresseur optique/FET à coude doux, Saturation harmonique douce, Limiteur de sécurité -0.1 dBFS, Mix Dry/Wet)
   - Émission de télémétrie vers l'UI via un **Ring Buffer SPSC wait-free** (`LockFreeQueue`).

2. **Thread Worker IA (Asynchrone)**
   - Exécute les modèles ONNX Runtime hors du thread audio lorsque l'utilisateur active le nettoyage vocal avancé avec modèle `.onnx`.
   - Chargement et libération des sessions ONNX exécutés exclusivement hors temps réel.

3. **Thread UI (`MessageManager` / 60 Hz Timer)**
   - Lit la télémétrie depuis le `LockFreeQueue` (courbe de pitch brut/corrigé, note détectée, déviation en cents, spectre, réduction de gain du compresseur/de-esser, charge CPU).
   - Interface minimaliste sombre (`#0A0C10`), accent bleu électrique (`#00A8FF`), multilingue instantané.

---

## 2. Matrice Windows x64 vs x86 (32 bits)

| Caractéristique | Windows 64 bits (`x64` Pro) | Windows 32 bits (`x86` Lite) |
|---|---|---|
| Compilateur / ISA | MSVC `x64` (SSE2/AVX2 auto-vectorisation) | MSVC `Win32` (`/arch:SSE2`) |
| Budget mémoire tampon DSP | Complet (`2048` FFT, `512` frames historique pitch) | Réduit (`1024` FFT, `256` frames historique pitch) |
| Pipeline IA (`VocalAiProcessor`) | Modèle ONNX complet FP32 (`YOWELL_AI_LITE=0`) | Modèle ONNX quantifié INT8 Lite ou DSP spectral (`YOWELL_AI_LITE=1`) |
| Formats compilés | Standalone `.exe` + Plugin `VST3` 64 bits | Standalone `.exe` + Plugin `VST3` 32 bits |
| Installateur Windows | `YoWell_Setup_x64.exe` (`Program Files`) | `YoWell_Setup_x86.exe` (`Program Files (x86)`) |

---

## 3. Architecture Multilingue (i18n)

- Langue par défaut : **Français (`fr`)**.
- Langues intégrées et prêtes pour traduction complète :
  - **Anglais (`en`)**
  - **Arabe (`ar`)** — drapeau `isRightToLeft()` supporté dans l'architecture UI.
  - **Pulaar (`ff`)**
  - **Soninké (`snk`)**
  - **Wolof (`wo`)**
- Les chaînes sont centralisées par clés typées (`Localization::Key`) avec repli automatique vers le français si une clé est manquante dans une langue en cours d'enrichissement.
