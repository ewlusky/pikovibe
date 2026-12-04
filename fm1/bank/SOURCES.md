# Where the kits come from

`bank.bin` is what the firmware carries: six kits, 22 sections (17 grooves and 5 fills), mono, 22,050 Hz, packed as
4-bit ADPCM, 729 KB in all. A kit is one set of drums at one tempo. `tools/prep_bank.py` made the bank from the files
listed in `kits.txt`: it takes two bars for a groove (or one bar, played twice) and one bar for a fill, brings every
section to the same loudness, finds the drum hits for the slices and marks each slice kick, snare or hat. `bank.json`
records what it measured. The files it was made from are not in this repository.

| Kit | Tempo | Section | Made from | Source |
|---|---|---|---|---|
| AMEN | 165 | A | `cw/cw_amen02_165.wav` | Royalty-free Amen loops by Dmitriy "Cyberworm" Vasilyev, as carried by [CHOPPAH](https://github.com/profikid/fm1-break-choppah) (`breaks/cw`) |
| | | B | `cw/cw_amen08_165.wav` | the same |
| | | C | `cw/cw_amen16_167.wav`, bars 3 and 4 | the same |
| | | fill | `cw/cw_amen06_169.wav`, bar 2 | the same |
| JUNGLE | 175 | A | `huge/cw_amen_jungle.wav` | Cyberworm's "Huge Amen Break Loops Collection", as carried by CHOPPAH (`breaks/huge`) |
| | | B | `huge/cw_amen_funk1.wav` | the same |
| | | C | `huge/cw_amen_funk2.wav` | the same |
| | | fill | `huge/cw_amen_finger.wav`, bar 2 | the same |
| PUNK | 166 | A | `Full_Beat_166.wav` | Focusrite Drum Pack, HEAVY, 166 BPM |
| | | B | `Ride_Beat_Punk_166.wav` | the same |
| | | C | `Full_Beat_Double_166.wav` | the same |
| | | D (one bar) | `Full_Blast_Beat_166.wav` | the same |
| | | fill | `Fill_2_166.wav` | the same |
| FUNK | 124 | A | `Groove[124] Dramatized 2.wav` | Native Instruments, Drum Breaks (Dramatization Kit) |
| | | B | `Groove[124] Dramatized 6.wav` | the same |
| | | C | `Groove[124] Dramatized 4.wav` | the same |
| | | fill | `Fill[124] Dramatized 4.wav`, bar 2 | the same |
| NEON | 110 | A | `MMP_EP8_110bpm_4bar_Drum_Loop_01_(Full)_V1.wav` | MMP Essentials Pack 08, Cyberpunk |
| | | B | `MMP_EP8_110bpm_4bar_Drum_Loop_01_(Beat)_V2.wav` | the same (the pack has no fill for it) |
| DRAMA | 92 | A | `Groove[92] Drama 2.wav` | Native Instruments, Drum Breaks (Drama Kit) |
| | | B | `Groove[92] Drama 7.wav` | the same |
| | | fill | `Fill[92] Drama 1.wav` | the same; it begins late in its bar, and the bar's first beats are groove A's |

The tempo is the one the kit was played at; where a file's own tempo differs a little (the names say), the bars are
taken at the file's tempo and play at the kit's.

The Amen loops are offered royalty free by their maker. PUNK, FUNK, NEON and DRAMA come from the sample libraries of
the repository's owner, who chose to have them in the public build. They are not covered by this repository's MIT
licence: they remain their makers'. To build PIKOVIBE with other kits, list other files in `kits.txt` (its head says
how) and run `tools/prep_bank.py`.
