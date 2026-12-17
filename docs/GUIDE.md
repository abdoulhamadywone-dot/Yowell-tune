YO WELL 1.2 - Studio vocal intelligent
======================================

Où trouver YO WELL dans Cubase 5
--------------------------------
1. Fermez Cubase, lancez YoWell_VocalStudio_v1.3.0_Setup.exe, puis rouvrez Cubase.
2. Sur une piste audio de voix : Inserts > Pitch Shift > YO WELL.
3. Si YO WELL n'apparaît pas : Périphériques > Informations sur les plug-ins >
   onglet "Plug-ins VST", cliquez sur "Mettre à jour" (Cubase relit le dossier VST3).

Taille de la fenêtre et modules détachables
-------------------------------------------
- Par défaut, YO WELL a la taille d'Auto-Tune (846 x 540). Le bouton "Taille" (en haut)
  propose Petite, Normale, Grande et Très grande. On peut aussi tirer le coin en bas à droite :
  tout reste visible, l'interface s'agrandit ou rétrécit d'un bloc.
- Chaque module a une petite icône en haut à droite : un clic le détache dans sa propre
  fenêtre, que vous agrandissez comme vous voulez (boutons plus gros, plus précis).
  Fermer la fenêtre, recliquer sur l'icône ou cliquer sur l'emplacement vide le rattache.

Autotune (justesse & gamme)
---------------------------
Même moteur et mêmes réglages que KoraVox, sans artefacts (la voix est reconstruite période
par période, formants préservés).
  - AUTOTUNE : allume ou coupe l'autotune. Coupé, la voix passe seulement par le mixage
    (P.Neural, Perfect Vocal, de-esser, compresseur, Cristal) : idéal pour le rap.
  - Tonalité et Gamme : 13 gammes (majeur, mineurs, modes, pentatoniques, blues, chromatique).
    "Tonalité auto" : chantez ou lancez la lecture, YO WELL trouve la tonalité et la règle.
  - Style : Naturel (transparent, garde le vibrato), Moderne (RnB, afro), Robot (hard tune).
  - Vitesse : 0 ms = effet robot, 10-20 ms = moderne, 40-80 ms = naturel.
  - Humaniser : ralentit la correction sur les notes tenues.
  - Flex-Tune : ne corrige que les notes chantées près de la bonne note (garde les glissés).
  - Vibrato : 100 % = vibrato d'origine, 0 % = voix plate, 200 % = vibrato renforcé.
  - Quantité : 0 % = voix d'origine, 100 % = correction complète.

Formant & Perfect Vocal
-----------------------
  - P.Neural : nettoyage par réseau de neurones (souffle, air du micro, ventilateur, pièce).
    La barre "Voix détectée" montre ce que le réseau entend.
  - Formant et Préserver : timbre de la voix. Chaleur : légère saturation à lampe.

Cristal (nouveau)
-----------------
La voix cristalline à la mode : "Éclat" ajoute des harmoniques et de l'air dans les aigus,
"Halo" place la voix une octave au-dessus dans une réverbération brillante et large.

Assistant Perfect (en haut)
---------------------------
Lancez la lecture et cliquez sur "Assistant Perfect" : il écoute la voix une douzaine de
secondes, puis règle tout seul le niveau, le nettoyage P.Neural, le coupe-bas, l'EQ, le
de-esser, le compresseur et la tonalité. Un nouveau clic propose "Relancer" ou "Annuler".

Préréglages
-----------
Studio Naturel, Modern Rap / Hard (robot), Voix Chaude, Pop Aérée, Afro / Mélodique,
Podcast, Rap - mix sans autotune, Pop Cristal.

Langues
-------
Français, English, العربية, Pulaar, Soninké, Wolof. Les textes sont aussi dans
C:\ProgramData\Yo Well Audio\YO WELL\assets\i18n\*.json : vous pouvez corriger un mot avec le
Bloc-notes (gardez la ligne "_format": 2), puis rouvrir Cubase.

Latence
-------
YO WELL annonce sa latence à Cubase (environ 86 ms), qui la compense automatiquement.
