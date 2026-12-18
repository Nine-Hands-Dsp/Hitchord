# Changelog Hitchord

## 1.2.0 - 18 decembre 2026
Demande : « je veux plus de sons synthe type Moog, des grosses nappes epaisses et d'autres idem mais legerement sature [...] ajouter un piano toy et piano droit legerement desaccorde. prends des sons de grande qualite ».
- Nouveau moteur analogique (Analog.h) : jusqu'a 8 oscillateurs par note avec derive lente, filtre en echelle 24 dB non lineaire par canal, frequence double, variations d'une note a l'autre.
- 14 sons ANALOG. Epais : Ladder Pad, Monolith, Velour, Slow Titan, Amber Strings, Fat Poly, Pulse Choir, Sub Cathedral. Satures : Burnt Pad, Molten Titan, Rust Strings, Furnace, Torn Velvet, Doom Ladder (saturation par note, puis colle legere sur l'accord, graves preserves).
- Worn Upright : vrai piano droit ancien Francis Bacon (CC0, FreePats), desaccord naturel garde.
- Toy Piano : modele physique de tiges frappees (aucun enregistrement libre de piano jouet a licence claire).
- Page SOUNDS : onglets ALL, KEYS, ANALOG, AMBIENT, SYNTH, OTHER.
- 16 presets de plus, dont 13 ANALOG.

## 1.1.0 - 18 decembre 2026
Demande : « regarde sur internet pour integrer des sons de clavier de grande qualite surtout pour les synth ambiant ».
- 25 nouveaux sons (53 en tout). Les 28 premiers ne changent pas, les projets existants non plus.
- Vrais instruments, echantillons libres CC0 (VCSL, VSCO 2 CE, piano electrique de Jeff Learman ; voir assets/samples/LICENCES.txt) : piano de concert a 2 forces de jeu, piano feutre, piano electrique, piano FM, carillon, section de cordes, orgue, verres frottes, vibraphone a l'archet.
- 16 nappes AMBIENT : moteur spectral (12 banques calculees, boucles parfaites, stereo reelle), gel d'instruments reels (piano, verre, cordes, vibraphone), jusqu'a 3 couches qui respirent, filtre a mouvement lent propre a chaque note.
- 2 reverbs : Shimmer (la queue monte d'une octave) et Cosmos (16 s).
- 18 presets, dont 16 AMBIENT. Banques chargees en arriere-plan et partagees entre les instances.
- Ecartes : banques a licence floue ou non commerciale.

## 1.0.1 - 18 decembre 2026
Demande : « le joystick bouge bizarrement a sa base ».
- La boule striee qui tournait d'un bloc est remplacee par un soufflet en caoutchouc : pied immobile, plis qui s'inclinent avec la tige.
- Demande : « agrandit le bouton orange de 50% » : chapeau 1,5 fois plus large, flanc finement crante (96 crans), reflet satine sans point blanc ; il se deplace sans jamais sortir de la bague ni cacher les reperes.
- 4 inclinaisons par direction au lieu de 2, et un mouvement continu entre deux positions (avant : sauts).
- Bague et cuvette strictement identiques sur toutes les images, reflet du chapeau adouci.
Demande : « un prompt pour avoir une molette plus realiste grace a ChatGPT », puis images fournies (2 molettes et une texture).
- Trois icones fournies (clavier, onde, selecteur) posees sur KEY, SOUND et MODE, redessinees en vectoriel, dans la couleur du texte du bouton.
- Molette de volume refaite d'apres la photo « Molette de volume anthracite crantee » : stries photographiques, 16 positions par cran (avant : 8), la lumiere reste en haut quand elle tourne, flou de mouvement quand elle tourne vite.

## 1.0.0 - 18 decembre 2026
Premiere version.
- Facade compacte validee (Ink, Noir, Brick), 3 skins en plus (Ivory, Lilac, Olive), couleurs modifiables element par element, skins a sauver, importer et exporter, skin de demarrage.
- 7 touches d'accords, joystick 8 directions x 5 modes, 10 gammes, renversements, octave et couleur verrouillable par touche.
- 28 sons synthetises, 8 kits, 10 styles de rythme x 8 variations, effets.
- 11 modes : Play, Strum, Lead, Drone, Arp, Repeat, Seq, Drums, Beats, Sample, Mixer.
- Ameliorations demandees : looper de notes 6 pistes (son, tonalite et tempo modifiables apres coup), glisser du MIDI vers le DAW, capture des 8 dernieres mesures, jeu au clavier (blanches = accords, noires = joystick, zone melodie dans la gamme), sorties separees, pedale d'expression en MIDI Learn (filtre, effets, passage d'un accord a l'autre), voicings ouverts / larges et graves degages, changement d'accord cale au temps.
