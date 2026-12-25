# Changelog Hitchord

## 1.5.2 (25 déc. 2026)
- Barre de presets : les flèches ◀ ▶ restent toujours affichées, même pendant un réglage.
- Le menu des presets s'ouvre centré sur la barre.
- Taille par défaut de la fenêtre : elle est gardée dans tous les cas (projet rouvert, chaîne ou preset rappelé), et les fenêtres déjà ouvertes la suivent.
- Menus communs avec une majuscule à chaque mot.

## 1.5.1 (20 déc. 2026)
- Nom de fabricant « Nine Hands DSP » au lieu de « NINE HANDS | DSP » : REAPER range désormais le plugin dans le dossier « Nine Hands DSP » (il coupait l'ancien nom au « | » et affichait « NINE HANDS »). Les projets existants retrouvent le plugin normalement.

## 1.5.0 - 19 decembre 2026
- Joystick : 10 positions regulieres au lieu de 8 (une tous les 36 degres) : min, 7, maj7, 9, add9, sus4, 5, 6, dim, aug. « 5 » est la quinte seule (power chord) ; en mode Extend, add9 devient sus2. Memes accords que les touches noires du clavier MIDI.
- Joystick rendu en 3D dans ses dix directions ; il suit aussi les touches noires « 5 » et « add9 » (il restait au centre).
- Frontiere un peu collante entre deux positions, pour ne pas hesiter entre deux accords voisins.
- Joystick MIDI : ses huit directions franches gardent leur accord ; add9 et 5 se trouvent de part et d'autre du bas. Menus, Lead et Drums : toujours huit directions.

## 1.4.0 - 18 decembre 2026
- Les 24 sons ANALOG sont refaits pour que chacun ait son identite. Nouveaux outils du moteur : filtres 12 dB, passe-bande et passe-haut, filtre voyelle, phaser, modulation en anneau, souffle, filtre par paliers aleatoires, hachage, glissade de hauteur a l'attaque, reduction de definition.
- Ecart mesure entre un son et son plus proche voisin : presque double en moyenne (0,73 -> 1,36), minimum 0,42 -> 0,81.
- Memes noms, memes places dans la liste ; un projet qui utilise un son ANALOG sonnera donc autrement.
- Menu clic droit d'une touche : « Reset this chord » remet bien l'accord a zero (son numero etait aussi celui d'une couleur).
- Clavier MIDI, octave C2 : sol# et la# ne doublent plus min et 7. sol# = 5 (quinte, power chord), la# = add9 (sus2 quand le joystick est en Extend). Les dix touches noires de deux octaves donnent dix accords differents.

## 1.3.1 - 18 decembre 2026
- Clavier MIDI : les touches noires donnent maintenant les 8 directions du joystick. Octave sous do 4 : min, 7, maj7, 9, sus4 (comme avant) ; octave voisine : 6, dim, aug, min, 7 ; puis une octave sur deux.
- Deux noires voisines dans l'octave sous do 4 : do# + re# = aug, fa# + sol# = dim, sol# + la# = 6.
- Corrige : relacher une touche noire alors qu'une autre est tenue ne remet plus l'accord de base.

## 1.3.0 - 18 decembre 2026
- Moteur analogique epaissi : jusqu'a 12 oscillateurs par note (paires multiples desaccordees), synchronisation d'oscillateur, reinjection dans le filtre (grondement), ensemble a lignes a retard, saturation d'accord en deux etages avec graves a part, poids vers 190 Hz et presence vers 2,3 kHz.
- Les 14 sons ANALOG de la 1.2.0 sont repris : filtre plus resonant et plus ouvert, plus de sub, plus de largeur. Un projet qui les utilise sonnera donc autrement.
- 10 sons satures de plus : Iron Wall, Reese Choir, Torn Sync, Acid Cathedral, Growler, Magma Brass, Fuzz Monks, Sludge, Overheat, Black Sun.
- Toy Piano refait : partiels metalliques bien plus forts, mecanique et caisse en bois, accord plus approximatif. 4 variantes : Broken Toy (tiges qui frisent), Music Box, Crushed Toy (sature), Haunted Toy.
- 14 presets de plus.

## 1.2.0 - 18 decembre 2026
- Nouveau moteur analogique (Analog.h) : jusqu'a 8 oscillateurs par note avec derive lente, filtre en echelle 24 dB non lineaire par canal, frequence double, variations d'une note a l'autre.
- 14 sons ANALOG. Epais : Ladder Pad, Monolith, Velour, Slow Titan, Amber Strings, Fat Poly, Pulse Choir, Sub Cathedral. Satures : Burnt Pad, Molten Titan, Rust Strings, Furnace, Torn Velvet, Doom Ladder (saturation par note, puis colle legere sur l'accord, graves preserves).
- Worn Upright : vrai piano droit ancien Francis Bacon (CC0, FreePats), desaccord naturel garde.
- Toy Piano : modele physique de tiges frappees (aucun enregistrement libre de piano jouet a licence claire).
- Page SOUNDS : onglets ALL, KEYS, ANALOG, AMBIENT, SYNTH, OTHER.
- 16 presets de plus, dont 13 ANALOG.

## 1.1.0 - 18 decembre 2026
- 25 nouveaux sons (53 en tout). Les 28 premiers ne changent pas, les projets existants non plus.
- Vrais instruments, echantillons libres CC0 (VCSL, VSCO 2 CE, piano electrique de Jeff Learman ; voir assets/samples/LICENCES.txt) : piano de concert a 2 forces de jeu, piano feutre, piano electrique, piano FM, carillon, section de cordes, orgue, verres frottes, vibraphone a l'archet.
- 16 nappes AMBIENT : moteur spectral (12 banques calculees, boucles parfaites, stereo reelle), gel d'instruments reels (piano, verre, cordes, vibraphone), jusqu'a 3 couches qui respirent, filtre a mouvement lent propre a chaque note.
- 2 reverbs : Shimmer (la queue monte d'une octave) et Cosmos (16 s).
- 18 presets, dont 16 AMBIENT. Banques chargees en arriere-plan et partagees entre les instances.
- Ecartes : banques a licence floue ou non commerciale.

## 1.0.1 - 18 decembre 2026
- La boule striee qui tournait d'un bloc est remplacee par un soufflet en caoutchouc : pied immobile, plis qui s'inclinent avec la tige.
- Bouton orange agrandi de 50 % : chapeau 1,5 fois plus large, flanc finement crante (96 crans), reflet satine sans point blanc ; il se deplace sans jamais sortir de la bague ni cacher les reperes.
- 4 inclinaisons par direction au lieu de 2, et un mouvement continu entre deux positions (avant : sauts).
- Bague et cuvette strictement identiques sur toutes les images, reflet du chapeau adouci.
- Trois icones fournies (clavier, onde, selecteur) posees sur KEY, SOUND et MODE, redessinees en vectoriel, dans la couleur du texte du bouton.
- Molette de volume refaite d'apres la photo « Molette de volume anthracite crantee » : stries photographiques, 16 positions par cran (avant : 8), la lumiere reste en haut quand elle tourne, flou de mouvement quand elle tourne vite.

## 1.0.0 - 18 decembre 2026
Premiere version.
- Facade compacte validee (Ink, Noir, Brick), 3 skins en plus (Ivory, Lilac, Olive), couleurs modifiables element par element, skins a sauver, importer et exporter, skin de demarrage.
- 7 touches d'accords, joystick 8 directions x 5 modes, 10 gammes, renversements, octave et couleur verrouillable par touche.
- 28 sons synthetises, 8 kits, 10 styles de rythme x 8 variations, effets.
- 11 modes : Play, Strum, Lead, Drone, Arp, Repeat, Seq, Drums, Beats, Sample, Mixer.
- Ajouts : looper de notes 6 pistes (son, tonalite et tempo modifiables apres coup), glisser du MIDI vers le DAW, capture des 8 dernieres mesures, jeu au clavier (blanches = accords, noires = joystick, zone melodie dans la gamme), sorties separees, pedale d'expression en MIDI Learn (filtre, effets, passage d'un accord a l'autre), voicings ouverts / larges et graves degages, changement d'accord cale au temps.
