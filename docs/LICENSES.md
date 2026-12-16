# Audit des Licences & Conformité Commerciale — YO WELL

Toutes les dépendances retenues sont compatibles avec une commercialisation propriétaire sous réserve de respecter leurs conditions :

| Composant | Rôle | Licence | Notes de conformité commerciale |
|---|---|---|---|
| **JUCE 8** | Framework Audio & UI + Wrapper VST3 | **Dual-license** : GPLv3 ou **JUCE Commercial (Starter / Indie / Pro)** | Le code source de YO WELL n'utilise aucun module tiers GPLv3. Pour distribution commerciale propriétaire, acquérir la licence commerciale JUCE adaptée au chiffre d'affaires. |
| **VST3 SDK (intégré via JUCE)** | Format de plugin VST3 | **Dual-license Steinberg VST3** (Propriétaire gratuit après accord de licence Steinberg ou GPLv3) | Signer l'accord de licence VST3 gratuit avec Steinberg avant commercialisation binaire. |
| **ONNX Runtime** (optionnel) | Inférence IA vocale | **MIT License** | Libre d'utilisation commerciale avec mention de copyright MIT dans la notice légale. |
| **Moteur DSP YO WELL** (`src/dsp/`) | Détection de pitch, LPC formant, Pitch Shifter, De-Esser, EQ, Compresseur | **Propriétaire Yo Well Audio** | 100 % code original écrit pour YO WELL. |
| **Inno Setup** (installateurs `.iss`) | Installateurs Windows x64 / x86 | **Inno Setup License (permissive)** | Libre d'utilisation pour des installateurs commerciaux sans redevance. |
