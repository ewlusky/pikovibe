# Where the kits come from

`bank.bin` is what the firmware carries: nine kits, 24 sections (19 grooves and 5 fills), mono, packed as 4-bit ADPCM,
725 KB in all. A kit is one set of drums at one tempo. `tools/prep_bank.py` made the bank from the files listed in
`kits.txt`: it takes two bars for a groove (or one bar, played twice) and one bar for a fill, brings every section to
the same loudness, finds the drum hits for the slices and marks each slice kick, snare or hat. `bank.json` records
what it measured. AMEN, THINK, FUNK and SCORPIO's A are kept at 22,050 Hz; the others, dark old records and a room
kit with little above 7 kHz, at 14,700 Hz. The files it was made from are not in this repository.

| Kit | Tempo | Section | Made from | Source |
|---|---|---|---|---|
| AMEN | 165 | A | `cw/cw_amen02_165.wav` | Royalty-free Amen loops by Dmitriy "Cyberworm" Vasilyev, as carried by [CHOPPAH](https://github.com/profikid/fm1-break-choppah) (`breaks/cw`) |
| | | B | `cw/cw_amen08_165.wav` | the same |
| | | C | `cw/cw_amen16_167.wav`, bars 3 and 4 | the same |
| | | fill | `cw/cw_amen06_169.wav`, bar 2 | the same |
| THINK | 113 | A | `Lyn Collins - Think (part1).wav`, bars 1 and 2 | Lyn Collins, Think (About It), 1972: the break, from a collection of drum breaks sampled off records |
| | | B | `Lyn Collins - Think (part2).wav`, bars 5 and 6 | the same |
| INDIE | 162 | A (one bar) | `Full_Hats_Simple_162.wav` | Focusrite Drum Pack, INDIE, 162 BPM |
| | | B | `Full_Crash_Beat_162.wav` | the same |
| | | fill | `Fill_2_162.wav` | the same |
| FUNK | 124 | A | `Groove[124] Dramatized 2.wav` | Native Instruments, Drum Breaks (Dramatization Kit) |
| | | B | `Groove[124] Dramatized 6.wav` | the same |
| | | fill | `Fill[124] Dramatized 4.wav`, bar 2 | the same |
| CHAMP | 110 | A | `Mohawks - The Champ.wav`, bars 1 and 2 | The Mohawks, The Champ, 1968: the break, from the same collection |
| | | B | the same file, bars 5 and 6 | the same |
| SOIREE | 97 | A | the song's drums and bass, bars 1 and 2 | Native Instruments, Jazz Hop: the song Soiree, mixed from its stems |
| | | B | the whole band, bars 3 and 4 | the same |
| | | fill | bar 4 with the drums alone | the same |
| APACHE | 116 | A | `Incredible Bongo Band - Apache (part1).wav`, bars 1 and 2 | Michael Viner's Incredible Bongo Band, Apache, 1973: the break, from the same collection |
| | | B | `... Apache (part2).wav`, bars 3 and 4 | the same |
| SCORPIO | 119 | A | `Dennis Coffey - Scorpio (part1).wav`, bars 3 and 4 | Dennis Coffey, Scorpio, 1971: the break, from the same collection |
| | | B | `... Scorpio (part4).wav`, bars 1 and 2 | the same |
| | | fill | `... Scorpio (part3).wav`, bar 4 | the same |
| DRUMMER | 101 | A | `James Brown - Funky Drummer (ver.1).wav`, bars 1 and 2 | James Brown, Funky Drummer, 1970: the break, from the same collection |
| | | B | the same file, bars 5 and 6 | the same |

The tempo is the one the kit plays at; the records' bars were cut from played downbeat to played downbeat and brought
to it (by less than one part in a hundred).

The Amen loops are offered royalty free by their maker. INDIE, FUNK and SOIREE come from the sample libraries of the
repository's owner. THINK, CHAMP, APACHE, SCORPIO and DRUMMER are two bars each of the records named, the breaks that
this kind of music has been made from for forty years; the repository's owner chose to have them in this build. None
of these is covered by this repository's MIT licence: they remain their makers' and their owners'. To build PIKOVIBE
with other kits, list other files in `kits.txt` (its head says how) and run `tools/prep_bank.py`.
