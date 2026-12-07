# Where the kits come from

`bank.bin` is what the firmware carries: seven kits, 31 sections (26 grooves and 5 fills), mono, packed as 4-bit
ADPCM, 725 KB in all. A kit is one set of drums at one tempo. `tools/prep_bank.py` made the bank from the files listed
in `kits.txt`: it takes two bars for a groove and one bar for a fill, brings every section to the same loudness, finds
the drum hits for the slices and marks each slice kick, snare or hat. `bank.json` records what it measured. AMEN and
FUNK are kept at 22,050 Hz; CHIPHERO, DISCO, DNBGTR and FATED at 14,700 Hz; BUMP and DISCO's C at 11,025 Hz.

Every kit in this bank may be shared. The files it was made from are not in this repository; the table says where
each comes from, and how to make the ones made here again.

| Kit | Tempo | Section | Made from | Source |
|---|---|---|---|---|
| AMEN | 165 | A | `cw/cw_amen02_165.wav` | Royalty-free Amen loops by Dmitriy "Cyberworm" Vasilyev, as carried by [CHOPPAH](https://github.com/profikid/fm1-break-choppah) (`breaks/cw`) |
| | | B | `cw/cw_amen08_165.wav` | the same |
| | | C | `cw/cw_amen16_167.wav`, bars 3 and 4 | the same |
| | | fill | `cw/cw_amen06_169.wav`, bar 2 | the same |
| FUNK | 113 | A, B | the VIBE edition's FUNK kit, made in code | this repository: `pikovibe/kits.c`, played into WAV files by `tools/kits_render.c` |
| CHIPHERO | 160 | A to D, fill | the VIBE edition's CHIPHERO kit, made in code | the same |
| DISCO | 119 | A to D, fill | the VIBE edition's DISCO kit, made in code | the same |
| DNBGTR | 170 | A to D, fill | the VIBE edition's DNBGUITAR kit, made in code | the same |
| BUMP | 97 | A to D, fill | the VIBE edition's BUMP kit, made in code | the same |
| FATED | 193 | A to D, fill | `fated encounter`, bars 1, 17, 33 and 49 to 50, over Cyberworm's `cw_amen17_175`, `cw_amen14_175` and `cw_amen09_175` brought from 175 to 193, a snare roll for the fill | "fated encounter" by PPEAK, CC BY 4.0 ([opengameart.org](https://opengameart.org/)): music by PPEAK; the Amen loops as above |

The kits made in code are rendered by the `kits` job of `.github/workflows/vibe-build.yml` (`cc -O2 -o kits_render
tools/kits_render.c -lm`, then `./kits_render OUTDIR`): 16-bit mono WAV files at 22,050 Hz, two bars a groove and
one bar for the fill. FATED's tune sits over the drums as it was written (it is never stretched); the drums are
brought to its tempo.

The Amen loops are offered royalty free by their maker. "fated encounter" is by PPEAK under the Creative Commons
Attribution 4.0 licence: credit PPEAK wherever the kit goes. Neither is covered by this repository's MIT licence: they
remain their makers'. To build PIKOVIBE with other kits, list other files in `kits.txt` (its head says how) and run
`tools/prep_bank.py`. `kits-owner.txt` lists the bank of the owner's own build (3.6.1: breaks off records and kits
from sample packs, not in this repository and not to be shared).
