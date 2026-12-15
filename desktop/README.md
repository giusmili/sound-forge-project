# SonoForge Studio Desktop 0.8

Cette iteration ajoute un mixer leger integre tout en conservant les fonctions d'ergonomie, de pistes audio et de pistes MIDI / Instrument de la version precedente.

## Mixer leger

Le bouton Mixer affiche ou masque une console compacte en bas de la fenetre.

Chaque piste audio dispose d'une tranche avec :

- nom de piste
- vumetre temps reel
- fader de volume vertical
- panoramique
- Mute
- Solo

Chaque piste MIDI / Instrument dispose d'une tranche avec :

- nom de piste
- vumetre temps reel
- fader de volume vertical
- Mute
- indication Basic Synth

Une tranche Master affiche le niveau de sortie et controle le gain general.

Les reglages du mixer et ceux des lignes de pistes pilotent les memes objets audio. Une modification faite dans le mixer est donc immediatement appliquee au moteur audio et synchronisee avec l'interface principale.

## Plugins VST3 (0.10)

Chaque tranche du mixer a un bouton **VST** :

- **Instrument VST3** (pistes MIDI) : remplace le Basic Synth. Les notes de la piste (Tester C4, clavier) sont envoyees au plugin.
- **Insert VST3** (pistes audio et MIDI) : effet place apres les effets internes et avant le fader.
- Ouvrir l'editeur du plugin, le contourner (bypass) ou le retirer depuis le meme menu.
- **Scanner les plugins VST3** : explore `C:\Program Files\Common Files\VST3`. Le resultat est memorise dans `%APPDATA%\SonoForge\plugins\`. Un plugin qui plante pendant un scan est mis en liste noire au scan suivant.

Les plugins et leur etat (presets, reglages) sont enregistres dans le fichier projet `.sfs`. Si un plugin est introuvable a l'ouverture, la piste reste muette pour cet emplacement mais sa reference est conservee et reecrite a l'enregistrement.

Limites connues de cette version : l'automation de leurs parametres n'existe pas, et les modifications de leurs reglages ne sont pas annulables (Annuler/Retablir conserve l'instance chargee).

## Import de fichiers MIDI (0.10)

**Fichier > Importer un fichier MIDI...** (fichiers `.mid` / `.midi`, plusieurs a la fois) :

- Chaque partie musicale du fichier devient une piste MIDI / Instrument : une par piste du fichier, ou une par canal quand une piste melange plusieurs canaux. Les pistes sans note (piste de tempo) sont ignorees.
- Le clip commence a la position du curseur de lecture. Placez le curseur avant d'importer.
- Les notes s'affichent sur la timeline (mini piano roll) et sont jouees par le Basic Synth, ou par l'instrument VST3 de la piste.
- Les changements de tempo du fichier sont convertis en secondes : le clip garde le rythme d'origine, quel que soit le BPM du projet.
- Le clip est enregistre dans le fichier projet `.sfs` (Annuler / Retablir fonctionnent).

Limites : pas encore d'edition des notes ni de deplacement du clip a la souris, le canal 10 (batterie GM) est joue comme un instrument melodique, un saut du curseur au milieu d'une note ne la rejoue pas.

## Export du mixage avec MIDI et plugins

L'export Mixdown rend aussi les pistes MIDI (Basic Synth ou instrument VST3) et les inserts VST3 des pistes audio. Les plugins sont recharges en copies separees avec leur etat : la lecture en cours n'est pas perturbee. Une queue de 3 secondes laisse sonner les fins de notes et de reverb. Un plugin introuvable est signale dans le message de fin d'export (la piste MIDI concernee est alors rendue avec le Basic Synth). Une piste MIDI en Mute n'est pas exportee.

## Effets audio

Chaque tranche du mixer (piste audio ou MIDI / Instrument) possede un bouton FX. Il ouvre un panneau d'effets pour cette piste. Le bouton FX est colore des qu'au moins un effet est actif.

Les six effets sont chaines dans cet ordre, avant le fader et le panoramique :

| Effet | Reglages |
|---|---|
| Filtre | passe-bas / passe-haut, frequence, resonance |
| Distorsion | gain, mix |
| Chorus | vitesse, profondeur, mix |
| Delay | temps (1 a 2000 ms), feedback, mix |
| Echo | temps, feedback, tonalite, mix (repetitions ping-pong qui s'assombrissent) |
| Reverb | taille, amorti, mix |

Double-clic sur un bouton rotatif pour revenir a sa valeur par defaut.

Les effets sont enregistres dans le projet (`effects` par piste). Les projets plus anciens se chargent sans effet actif. Les queues de reverb et de delay continuent de sonner apres la fin d'une note ou pendant la pause, et sont coupees par Mute / Solo.

Limites de cette premiere version : pas d'effet sur le Master, pas de synchronisation des delays au BPM, distorsion sans suréchantillonnage, et les reglages d'effets ne sont pas dans l'historique Annuler / Retablir (comme les faders du mixer).

## Fichiers de projet

Les projets sont enregistres avec l'extension courte **.sfs**. Les sauvegardes automatiques et de secours suivent le meme schema : `nom.autosave.sfs` et `nom.backup.sfs`.

Les projets crees avec une version precedente (`.sonoforge`) s'ouvrent normalement et sont enregistres sous leur nom d'origine. Pour les convertir, utiliser Fichier > Enregistrer sous... : le nom propose est le meme avec l'extension .sfs, et l'ancien fichier n'est pas modifie. Une sauvegarde automatique `.autosave.sonoforge` laissee par une ancienne version est reprise automatiquement pour la recuperation.
## Edition des clips au clic droit

Un clic droit sur un clip audio ouvre un menu :

- Couper ici / Couper au curseur de lecture
- Raccourcir le debut ici / la fin ici (position de la souris)
- Raccourcir le debut / la fin au curseur de lecture
- Dupliquer, Muet, Solo, Supprimer

La position de la souris suit la grille quand Snap Grid est actif. Chaque coupe ou rognage est annulable.

## Export du mixage

Fichier > Exporter le mixage... (ou le bouton Exporter) rend le mixage complet dans un fichier :

- formats : WAV 16 / 24 bits, WAV 32 bits flottant, FLAC 16 / 24 bits
- taux d'echantillonnage : 44100, 48000 ou 96000 Hz
- normalisation optionnelle a -1 dBFS

Le rendu est fait hors ligne, plus vite que le temps reel, sans toucher a la lecture. Il applique les memes effets, volumes, pans, Mute / Solo et gain Master que la lecture. Une queue de 3 secondes est ajoutee quand un effet est actif, pour laisser sonner reverb et delay.

Si le signal depasse 0 dBFS, l'export le signale (echantillons ecretes). Annuler pendant le rendu ne touche pas un fichier existant du meme nom.

Limite : les pistes MIDI / Instrument ne sont pas exportees, car elles n'ont pas encore de clips (le piano roll arrive plus tard).

## Fermeture et menus

SonoForge dispose maintenant d'une barre de menus standard :

```text
Fichier
  Ouvrir projet...
  Enregistrer
  Importer audio...
  Quitter

Edition
  Annuler
  Retablir

Piste
  Ajouter piste audio...
  Ajouter piste MIDI / Instrument
  Configuration audio...
```

Le bouton Quitter est egalement visible dans l'interface.

Toutes les voies de fermeture utilisent la fermeture securisee :

- bouton X de Windows
- menu Fichier > Quitter
- bouton Quitter
- demande de fermeture du systeme

Si le projet contient des changements non enregistres, SonoForge propose Enregistrer, Ne pas enregistrer ou Annuler.

## Ajout de pistes

Deux acces directs sont disponibles :

```text
+ Audio
+ MIDI
```

### Piste Audio

+ Audio ouvre le selecteur de fichiers audio et ajoute les fichiers choisis comme pistes audio.

L'enregistrement microphone/interface reste disponible avec Record.

### Piste MIDI / Instrument

+ MIDI cree une vraie piste instrument dans le moteur audio.

La premiere implementation contient :

- nom de piste Instrument N
- instrument interne Basic Synth
- volume
- Mute
- bouton Tester C4
- suppression individuelle
- mixage dans le Master
- sauvegarde/restauration dans le projet

Le bouton Tester C4 permet de verifier immediatement que la piste instrument produit du son.

Le piano roll, les clips MIDI, l'entree clavier MIDI et les VST3 seront ajoutes dans les iterations suivantes.

## Format projet

Les nouveaux projets utilisent :

```text
SonoForgeProject
formatVersion = 2
appVersion = 0.8.0
```

Le formatVersion 2 ajoute les pistes MIDI / Instrument.

Les projets formatVersion 1 restent compatibles en lecture.

## Fonctions deja disponibles

- lecture multipiste audio
- enregistrement audio natif
- Play / Pause / Stop
- fermeture securisee
- projets recents
- autosave / backup / recovery
- sauvegarde de projet .sfs (les anciens .sonoforge restent ouvrables)
- Undo / Redo
- Split / Trim
- duplication / suppression
- grille 1/4, 1/8, 1/16
- BPM / snapping
- waveforms
- zoom et navigation
- volume / pan / Mute / Solo
- mixer leger escamotable avec vumetres
- Master avec vumetre
- piste MIDI / Instrument avec Basic Synth

## Prochaine iteration MIDI

- clips MIDI
- piano roll
- creation et edition de notes
- clavier MIDI externe
- choix d'instrument
- puis hebergement VST3

## Compilation Windows

```powershell
cmake -S desktop -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
```
