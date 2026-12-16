# Audit des Licences & Conformité Commerciale — YO WELL

Toutes les dépendances retenues sont compatibles avec une commercialisation propriétaire sous réserve de respecter leurs conditions :

| Composant | Rôle | Licence | Notes de conformité commerciale |
|---|---|---|---|
| **JUCE 8** | Framework Audio & UI + Wrapper VST3 | **Dual-license** : GPLv3 ou **JUCE Commercial (Starter / Indie / Pro)** | Le code source de YO WELL n'utilise aucun module tiers GPLv3. Pour distribution commerciale propriétaire, acquérir la licence commerciale JUCE adaptée au chiffre d'affaires. |
| **VST3 SDK (intégré via JUCE)** | Format de plugin VST3 | **Dual-license Steinberg VST3** (Propriétaire gratuit après accord de licence Steinberg ou GPLv3) | Signer l'accord de licence VST3 gratuit avec Steinberg avant commercialisation binaire. |
| **RNNoise 0.2** (`third_party/rnnoise`) | Nettoyage vocal par réseau de neurones | **BSD 3 clauses** | Libre d'utilisation commerciale, garder la notice de copyright ci-dessous. |
| **Moteur DSP YO WELL** (`src/dsp/`) | Correction de hauteur PSOLA (issue de KoraVox), assistant vocal, De-Esser, EQ, Compresseur | **Propriétaire Yo Well Audio** | 100 % code original écrit pour YO WELL. |
| **Inno Setup** (installateurs `.iss`) | Installateur Windows unique (32 + 64 bits) | **Inno Setup License (permissive)** | Libre d'utilisation pour des installateurs commerciaux sans redevance. |


## RNNoise 0.2 (nettoyage vocal par réseau de neurones)

YO WELL contient RNNoise 0.2 et son modèle (third_party/rnnoise), sous licence BSD à 3 clauses :

Copyright (c) 2007-2017, 2024 Jean-Marc Valin
Copyright (c) 2023 Amazon
Copyright (c) 2017, Mozilla
Copyright (c) 2005-2017, Xiph.Org Foundation
Copyright (c) 2003-2004, Mark Borgerding

Redistribution and use in source and binary forms, with or without modification, are permitted
provided that the following conditions are met: redistributions of source code must retain the
above copyright notice, this list of conditions and the following disclaimer; redistributions in
binary form must reproduce the above copyright notice, this list of conditions and the following
disclaimer in the documentation and/or other materials provided with the distribution; neither
the name of the Xiph.Org Foundation nor the names of its contributors may be used to endorse or
promote products derived from this software without specific prior written permission.
THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR
IMPLIED WARRANTIES ARE DISCLAIMED (full text: third_party/rnnoise/COPYING).

## Moteur de correction de hauteur

Le moteur PSOLA (src/dsp/kv) vient de KoraVox (même auteur que YO WELL).
