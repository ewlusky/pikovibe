# Where the kits come from

`bank.bin` is what the firmware carries: seven kits, 31 sections (26 grooves and 5 fills), mono, packed as 4-bit
ADPCM, 719 KB in all. A kit is one set of drums at one tempo. `tools/prep_bank.py` made the bank from the files listed
in `kits.txt`: it takes two bars for a groove and one bar for a fill, brings every section to the same loudness, finds
the drum hits for the slices and marks each slice kick, snare or hat. `bank.json` records what it measured. AMEN and
THINK are kept at 22,050 Hz; HERO, SCORPIO, RJPASIN and FATED at 14,700 Hz; BUMP, SCORPIO's C and fill and HERO's fill,
with little above 5.5 kHz, at 11,025 Hz. The files it was made from are not in this repository.

HERO, RJPASIN, BUMP and FATED were put together for PIKOVIBE: a break from the kits below or from the owner's libraries,
brought to the tempo of a piece of music, with that music's parts (stems) coming in from A to D, and a fill in which
the band plays on into the next part.

| Kit | Tempo | Section | Made from | Source |
|---|---|---|---|---|
| AMEN | 165 | A | `cw/cw_amen02_165.wav` | Royalty-free Amen loops by Dmitriy "Cyberworm" Vasilyev, as carried by [CHOPPAH](https://github.com/profikid/fm1-break-choppah) (`breaks/cw`) |
| | | B | `cw/cw_amen08_165.wav` | the same |
| | | C | `cw/cw_amen16_167.wav`, bars 3 and 4 | the same |
| | | fill | `cw/cw_amen06_169.wav`, bar 2 | the same |
| THINK | 113 | A | `Lyn Collins - Think (part1).wav`, bars 1 and 2 | Lyn Collins, Think (About It), 1972: the break, from a collection of drum breaks sampled off records |
| | | B | `Lyn Collins - Think (part2).wav`, bars 5 and 6 | the same |
| HERO | 160 | A to D, fill | the song's bass, keys, organ and synth chords, bars 1 to 4, over the grooves and fill of a fast live rock kit (Focusrite Drum Pack, Rock 162 BPM) | 1UP Sample Pack (DBM), the song Hero, from its stems |
| SCORPIO | 119 | A | `Dennis Coffey - Scorpio (part1).wav`, bars 3 and 4 | Dennis Coffey, Scorpio, 1971: the break, from the same collection |
| | | B | `... Scorpio (part2).wav`, bars 1 and 2 | the same |
| | | C | `... Scorpio (part2).wav`, bars 3 and 4 | the same |
| | | D | `... Scorpio (part4).wav`, bars 1 and 2 | the same |
| | | fill | `... Scorpio (part3).wav`, bar 4 | the same |
| RJPASIN | 170 | A to D, fill | `guitar-5-g-minor-fx` and `guitar-5-lead-g-minor-fx` (170 BPM), bars 1 to 8, over a rolling drum-and-bass break with a snare roll for the fill | RJPasin's guitar loops |
| BUMP | 97 | A to D, fill | the upright bass, piano chords, keys, trumpet, guitar and vinyl noise of the song Soiree, bars 1 to 4, over the Roach Clip break (from the same collection) brought from 98 | Native Instruments, Jazz Hop: the song Soiree, from its stems |
| FATED | 193 | A to D, fill | `fated encounter`, bars 1, 17, 33 and 49 to 50, over a 175 BPM jungle break brought to 193, a snare roll for the fill | "fated encounter" by PPEAK, CC-BY 4.0 (opengameart.org): music by PPEAK |

The tempo is the one the kit plays at; the records' bars were cut from played downbeat to played downbeat and brought
to it (by less than one part in a hundred).

The Amen loops are offered royalty free by their maker. "fated encounter" is by PPEAK under the Creative Commons
Attribution 4.0 licence: credit PPEAK wherever the kit goes. HERO, RJPASIN and BUMP come from the sample libraries of the
repository's owner. THINK, SCORPIO and the Roach Clip break are bars of the records named, the breaks that this kind
of music has been made from for forty years; the repository's owner chose to have them in this build. None of these
is covered by this repository's MIT licence: they remain their makers' and their owners'. To build PIKOVIBE
with other kits, list other files in `kits.txt` (its head says how) and run `tools/prep_bank.py`.
