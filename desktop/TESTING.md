# SonoForge Studio 0.10.0 - Guide de test Windows

## Deplacement de la fenetre 0.8.2

Glisser le grand titre SonoForge Studio dans le bandeau de l'application.
La fenetre doit suivre la souris. Un double-clic sur ce titre agrandit ou
restaure la fenetre. Les boutons et le selecteur de projets restent independants.
La barre de titre Windows conserve son comportement habituel.

## Regression de stabilite MIDI 0.8.2

- Ajouter une piste MIDI, cliquer Tester C4 puis immediatement Annuler.
- Retablir la piste, cliquer Tester C4 puis Supprimer sur la piste.
- Annuler et retablir cette suppression plusieurs fois.
- Refaire ces operations avec le Mixer ouvert.
- Enregistrer un projet MIDI puis le rouvrir alors qu'une piste MIDI existe deja.
- Verifier la fermeture pendant le test C4.

Aucune de ces operations ne doit planter. Les controles sont detruits avant
leurs pistes afin que leur destructeur ne lise pas une piste deja liberee.

Test automatise : `ctest --test-dir build -C Release --output-on-failure`.
La cible SonoForgeTests repete 50 cycles et verifie qu'une restauration
echouee conserve les pistes existantes. Elle verifie aussi le rendu du
synthetiseur, le silence MIDI, l'import et le transport WAV et la sauvegarde
d'un projet audio/MIDI avec conservation du volume et du mode muet.

Compilation Windows avec limitation de la consommation memoire :

```powershell
$env:_CL_ = "/MP2"
cmake --build build --config Release --parallel 1
ctest --test-dir build -C Release --output-on-failure
```

Compilation sans tests :
`cmake -S desktop -B build -DBUILD_TESTING=OFF`.

## 1. Fermeture

Tester successivement :

- le bouton X de la fenetre
- le bouton Quitter
- Fichier > Quitter

Modifier d'abord le projet afin de verifier la fenetre :

```text
Enregistrer
Ne pas enregistrer
Annuler
```

Chaque choix doit avoir le comportement attendu.

## 2. Piste Audio

Cliquer sur + Audio ou utiliser :

```text
Piste > Ajouter piste audio...
```

Choisir un WAV ou MP3 puis verifier lecture, waveform, volume, pan, Mute et Solo.

## 3. Piste MIDI / Instrument

Cliquer sur + MIDI ou utiliser :

```text
Piste > Ajouter piste MIDI / Instrument
```

Une ligne violette Instrument doit apparaitre.

Verifier :

- nom Instrument 1, Instrument 2...
- Instrument : Basic Synth
- bouton Tester C4
- volume
- Mute
- Supprimer

Cliquer Tester C4. Un son de synthese court doit etre audible sur la sortie audio active.

## 4. Projet MIDI

Ajouter une piste MIDI, modifier son volume ou Mute, puis enregistrer le projet.

Fermer SonoForge, relancer et ouvrir le .sfs.

La piste MIDI doit etre restauree avec ses reglages.

## 5. Ancien projet

Ouvrir un ancien projet .sonoforge (versions 0.6 a 0.9.0) : il s'ouvre et s'enregistre sous son nom.

Il doit continuer a s'ouvrir normalement.

## Limites MIDI 0.7

Cette version valide le type de piste instrument et le routage sonore. Elle ne contient pas encore :

- piano roll
- clips MIDI
- edition de notes
- clavier MIDI externe
- VST3

Ces fonctions arrivent sur cette base.

## Effets audio 0.9.0

- Ouvrir le Mixer, cliquer FX sur une piste : le panneau d'effets s'ouvre.
- Activer Reverb, Delay ou Echo sur une piste MIDI et jouer Tester C4 : une queue doit etre audible apres la note.
- Le bouton FX reste colore tant qu'un effet est actif ; Mute coupe les queues.
- Enregistrer, rouvrir le projet : les reglages d'effets sont conserves.
- Ouvrir un projet cree avant 0.9.0 : aucun effet actif, aucun message d'erreur.
- ctest -C Release : MidiLifetime et EffectsDsp doivent passer.


## Clic droit sur un clip et export 0.9.1

- Clic droit sur un clip audio : le menu s'ouvre et le clip ne bouge pas.
- Couper ici / Raccourcir ici : le resultat correspond a la position de la souris (grille si Snap est actif).
- Annuler restaure le clip, y compris apres un rognage.
- Fichier > Exporter le mixage... : choisir format et taux, nommer le fichier, suivre la progression, ouvrir le fichier produit dans un lecteur externe.
- Annuler pendant l'export : aucun fichier partiel ne reste.
- Un projet avec seulement des pistes MIDI affiche "Rien a exporter".
- ctest -C Release : MidiLifetime, EffectsDsp et MixdownRender doivent passer.


## Extension .sfs et Enregistrer sous 0.9.1

- Fichier > Enregistrer sur un nouveau projet propose `projet.sfs`.
- Ouvrir un ancien `.sonoforge` : il s'ouvre ; Enregistrer l'ecrit sous son nom d'origine.
- Fichier > Enregistrer sous... propose le meme nom en `.sfs` ; apres validation le titre de la fenetre change et l'ancien fichier reste intact.
- Fermer le programme sans enregistrer apres une modification, relancer, cliquer Recuperer : le travail revient (autosave `.autosave.sfs`).