YO WELL 1.1 - Studio vocal intelligent
======================================

Où trouver YO WELL dans Cubase 5
--------------------------------
1. Fermez Cubase, lancez YoWell_VocalStudio_v1.1.0_Setup.exe, puis rouvrez Cubase.
2. Sur une piste audio de voix : Inserts > Pitch Shift > YO WELL.
3. Si YO WELL n'apparaît pas : Périphériques > Informations sur les plug-ins >
   onglet "Plug-ins VST", cliquez sur "Mettre à jour" (Cubase relit le dossier VST3).

Le bouton "Assistant IA" (en haut)
----------------------------------
Lancez la lecture de la voix et cliquez sur "Assistant IA". YO WELL écoute la voix une
douzaine de secondes, puis règle tout seul :
  - le niveau d'entrée (voix ramenée vers -18 dBFS),
  - le nettoyage IA (selon le bruit de fond mesuré entre les phrases),
  - le coupe-bas (sous les notes les plus graves chantées),
  - l'EQ graves / présence / air (comparé à une voix bien équilibrée),
  - le de-esser et le compresseur (selon la dynamique de la voix),
  - la tonalité et la gamme de la correction.
Après coup, un clic sur le bouton propose "Relancer l'assistant" ou "Annuler les réglages de l'IA".

Le bouton "Tonalité auto" (panneau Justesse & gamme)
----------------------------------------------------
Chantez ou lancez la lecture : YO WELL trouve la tonalité (par ex. "Ré mineur") et règle
la tonalité et la gamme de la correction.

Nettoyage IA
------------
Un réseau de neurones (RNNoise) sépare la voix du bruit : souffle, bruit d'air du micro,
ventilateur, ronflement de la pièce. 0 % = voix intacte, 100 % = nettoyage complet.
La barre "Voix détectée par l'IA" montre ce que le réseau entend.

Correction de hauteur sans artefacts
------------------------------------
Même moteur que KoraVox 1.3 : la voix est reconstruite période par période (PSOLA).
Pas de son métallique ni d'effet "flanger", formants préservés.
  - Vitesse : 0 ms = effet robot, 20-50 ms = moderne, 100 ms et plus = naturel.
  - Humaniser : garde le vibrato du chanteur et adoucit les notes tenues.
  - Intensité : quantité de correction.

Latence
-------
YO WELL annonce sa latence à Cubase (environ 85 ms), qui la compense automatiquement.
