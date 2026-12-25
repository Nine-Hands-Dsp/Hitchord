# Changelog Hitchord

## 1.7.1 (25 déc. 2026)
- Une taille de fenêtre changée à la main (menu Plugin Size ou coin tiré à la souris) vaut tant que la session est ouverte, même si la fenêtre est fermée puis rouverte. Elle n'est plus enregistrée : à la réouverture du projet, la fenêtre est à la taille par défaut.

## 1.7.0 (25 déc. 2026)
- La fenêtre s'ouvre tout de suite à la bonne taille : la taille par défaut choisie, jamais une autre avant.
- Une taille changée dans une fenêtre (menu Plugin Size ou coin tiré à la souris) est gardée, à la taille exacte, et enregistrée avec le projet.
- Default Size : une taille par défaut pour ce plugin (This Plugin) ou pour tous les plugins NINE HANDS | DSP (All My Plugins). Le dernier choix gagne : il s'applique à toutes les fenêtres, dans tous les projets.
- Un preset rappelé ou une annulation ne change jamais la taille d'une fenêtre.

## 1.6.0 - 25 decembre 2026
- Nouveau mode Vocoder : en tenant un accord, la voix envoyee dans l'entree du plugin fait parler ou chanter l'accord. Le niveau de la voix se regle tout seul.
- Reglages du vocodeur dans la page PLAY : Vocoder Formant (-12 a +12 demi-tons), Vocoder Breath (consonnes plus ou moins presentes), Vocoder Dry (accord d'origine melange).
- Sans voix branchee, l'ecran indique d'envoyer une piste dans l'entree du plugin.
- Annuler et retablir les reglages : Ctrl+Z, Ctrl+Shift+Z ou Ctrl+Y, et dans le menu principal. L'automation du DAW ne remplit pas l'historique.
- Effets au hasard : ligne Randomize en bas de la page EFFECTS, et Randomize Effects dans le menu principal.
- Corrige : un bloc audio de plus de 8192 echantillons (rendu hors ligne avec un tres grand tampon) donnait du silence.
- Noms des reglages et des menus avec une majuscule a chaque mot.

## 1.5.2 - 25 decembre 2026
- Barre de presets : les fleches restent toujours affichees, meme pendant un reglage.
- Le menu des presets s'ouvre centre sur la barre.
- Taille par defaut de la fenetre gardee dans tous les cas (projet rouvert, chaine ou preset rappele) ; les fenetres deja ouvertes la suivent.
- Menus communs avec une majuscule a chaque mot.

## 1.5.1 - 20 decembre 2026
- Nom de fabricant « Nine Hands DSP » : REAPER range le plugin dans le dossier « Nine Hands DSP ». Les projets existants retrouvent le plugin normalement.

## 1.5.0 - 19 decembre 2026
- Joystick a 10 positions regulieres : min, 7, maj7, 9, add9, sus4, 5, 6, dim, aug. En mode Extend, add9 devient sus2. Memes accords que les touches noires du clavier MIDI.
- Le joystick s'incline dans ses dix directions et suit aussi les touches noires « 5 » et « add9 ».
- Entre deux positions, l'accord en cours tient un peu plus longtemps.
- Joystick pilote en MIDI : ses huit directions gardent leur accord. Menus, Lead et Drums : toujours huit directions.

## 1.4.0 - 18 decembre 2026
- Les 24 sons ANALOG sont refaits, chacun avec son caractere propre. Memes noms, memes places dans la liste ; un projet qui utilise un son ANALOG sonnera autrement.
- Clavier MIDI : les dix touches noires de deux octaves donnent dix accords differents (plus de doublons min et 7).
- Corrige : « Reset This Chord » remet bien l'accord a zero.

## 1.3.1 - 18 decembre 2026
- Clavier MIDI : les touches noires donnent toutes les directions du joystick.
- Corrige : relacher une touche noire alors qu'une autre est tenue ne remet plus l'accord de base.

## 1.3.0 - 18 decembre 2026
- Sons ANALOG plus epais et plus types ; un projet qui les utilise sonnera autrement.
- 10 sons satures de plus : Iron Wall, Reese Choir, Torn Sync, Acid Cathedral, Growler, Magma Brass, Fuzz Monks, Sludge, Overheat, Black Sun.
- Toy Piano refait et 4 variantes : Broken Toy, Music Box, Crushed Toy, Haunted Toy.
- 14 presets de plus.

## 1.2.0 - 18 decembre 2026
- 14 sons ANALOG : Ladder Pad, Monolith, Velour, Slow Titan, Amber Strings, Fat Poly, Pulse Choir, Sub Cathedral, Burnt Pad, Molten Titan, Rust Strings, Furnace, Torn Velvet, Doom Ladder.
- Deux pianos : Worn Upright (piano droit ancien, legerement desaccorde) et Toy Piano.
- Page SOUNDS rangee par familles : ALL, KEYS, ANALOG, AMBIENT, SYNTH, OTHER.
- 16 presets de plus.

## 1.1.0 - 18 decembre 2026
- 25 nouveaux sons (53 en tout) : pianos, piano electrique, cordes, orgue, carillon, verres, vibraphone, et 16 nappes AMBIENT. Les projets existants ne changent pas.
- Reverbs Shimmer et Cosmos.
- Presets AMBIENT et KEYS.

## 1.0.1 - 18 decembre 2026
- Joystick plus realiste a sa base ; mouvement continu entre deux positions.
- Bouton du joystick agrandi de 50 %.
- Nouvelle molette de volume.
- Icones sur KEY, SOUND et MODE.

## 1.0.0 - 18 decembre 2026
Premiere version.
- 7 touches d'accords, joystick, 10 gammes, renversements, octave et couleur verrouillable par touche.
- 28 sons, 8 kits, 10 styles de rythme x 8 variations, effets.
- 11 modes : Play, Strum, Lead, Drone, Arp, Repeat, Seq, Drums, Beats, Sample, Mixer.
- Looper 6 pistes, glisser du MIDI vers le DAW, capture des 8 dernieres mesures, jeu au clavier MIDI, sorties separees, pedale d'expression en MIDI Learn, skins.
