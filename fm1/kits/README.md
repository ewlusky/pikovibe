# Ready-made kits for kit 10

Kits for PIKOVIBE FM-1's kit 10, YOURS: each `.pvu` is the image the FM-1 takes, the same file the kit page saves and
writes. The page (`../tools/yours.html`) lists them from `index.json` as cards: Hear, Use, then Write to the FM-1.
From a command line: `node ../tools/yours_send.mjs --webmidi MODULE.js write dusk.pvu`.

| Kit | Tempo | | Grooves |
|---|---|---|---|
| DUSK | 95 | hip-hop | A B, a fill |
| FLOOR | 128 | house | A B C, a fill |
| LIQUID | 174 | drum and bass | A B C D, a fill |
| ROLLER | 174 | drum and bass | A B C D, a fill |

`../tools/kitlib.py` built them, as `prep_bank.py` builds the firmware's nine kits: two bars a groove and one bar a
fill, every part kept at the rate its own sound needs with the rates chosen together so that the kit fills kit 10's
147 pieces (73.5 KB of sound), the highs over each part's cut marked for the FM-1 to rebuild, as loud as the nine
kits and trimmed for the built-in speaker against them. `index.json` says what each holds: its size and CRC-32,
tempo, grooves and fills, and for each part its rate, its slices' kinds and how loud its rebuilt highs are.
`kitlib.py check .` holds the files to it, and `fm1/build.sh check` runs that.

They need PIKOVIBE FM-1 4.4 or later; from 4.5 the FM-1 goes to kit 10 at the kit's tempo once it has come. The
loops they were made from are not in this repository, and neither is the list that names them.
