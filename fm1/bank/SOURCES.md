# Where the breaks come from

`bank.bin` is what the firmware carries: ten breaks, two bars each, mono, 22,050 Hz (VINYL 14,700 Hz), packed as
4-bit ADPCM, 386 KB in all. `tools/prep_bank.py` made it from the files listed in `breaks.txt`: it takes two bars,
brings every break to the same loudness, finds the drum hits for the sixteen slices and marks each slice kick, snare
or hat. `bank.json` records what it measured. The files it was made from are not in this repository.

| Break | Tempo | Made from | Source |
|---|---|---|---|
| AMEN | 165 | `cw_amen02_165.wav` | One of the sixty royalty-free Amen loops by Dmitriy "Cyberworm" Vasilyev, as carried by [CHOPPAH](https://github.com/profikid/fm1-break-choppah) (`breaks/cw`) |
| JUNGLE | 175 | `WA Breakbeat 175BPM 01.wav` | Waves Factory |
| ROLLER | 170 | `Drum and Bass Rolling 170 bpm.wav` | Ableton Live Core Library |
| DIGISCAT | 174 | `Digi Scat 174 bpm.wav` | Ableton Live Core Library |
| IDM | 155 | `IDM Beat 155 bpm.wav` | Ableton Live Core Library |
| TWOSTEP | 135 | `Two Step Garage 135 bpm.aif` | Ableton Live Core Library |
| JAZZ | 125 | `Jazz Break 125 bpm.aif` | Ableton Live Core Library |
| FUNK | 122 | `Funk 122 bpm.aif` | Ableton Live Core Library |
| DRAMA | 92 | `Groove[92] Drama 2.wav` | Native Instruments, Drum Breaks (Drama Kit) |
| VINYL | 88 | `Break 90s Vinyl 88 bpm.aif` | Ableton Live Core Library |

All but AMEN come from the sample libraries of the repository's owner, who chose to have them in the public build.
They are not covered by this repository's MIT licence: they remain their makers'. To build PIKOVIBE with other
breaks, list other files in `breaks.txt` and run `tools/prep_bank.py`.
