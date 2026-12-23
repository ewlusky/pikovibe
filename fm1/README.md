# PIKOVIBE for the FM-1

A break machine that you play together with a ghost. It runs inside the FM-1, on its own chip, with no computer.

It holds nine drum kits. A kit is one set of drums at one tempo with two to four grooves, A to D (a verse, a chorus,
a bridge), and most have a recorded fill. OCT+ and OCT- step through the kit's grooves and ARP plays its fill; each
lands on the next eighth note at the same place in the bar, so the beat never breaks.

The groove that plays is cut into sixteen slices across the white keys. The black keys are eleven effect keys. Each
holds one of a library of forty-two punch-in effects, for as long as you hold it, and eight of them listen to how hard you lean
on the key. Hold a key and the knobs are that key's own: K1 to K3 shape its effect, K4 locks it on with a twist to
the right and lets it go with a twist to the left (or, a click at a time, locks it part of the way, so that it comes
and goes with the beats as the dice fall), and SELECT gives the key another effect. One knob brings in the
ghost: a second, invisible player who presses those same slices and effect keys for you, in time, in the tape-glitch
manner of the Erica Synths Pikocore XL. Every press it makes shows on the key lights. A line on the screen follows the
place the sound is really read from, so rolls, reverses, brakes and scratches all show. One button keeps what just
happened going round, one grabs it to tape, and one puts everything back.

This is version 4.5 (the change list is at the end): STOP is silence whatever is locked, the tape's loop comes back
in step, a scene's keys and dice are its own from the step it lands on, and there is room in the flash again for what
comes next. Since 4.4, kit 10, YOURS, a kit of your own in the FM-1's spare flash
(RESAMPLE the tape's loop into it, or write one from a computer), a ghost that learns from how you play, and SWAP, a
kit made of the parts of others. Since 4.3, A/B on a tap of SAVE, VARY and NEW for the dice, an idle ghost,
ROULETTE (two breaks, turn and turn about), ACCENT (an accent lane) and SUB, a sine under every kick. Since 4.2, the cymbals' air rebuilt over every part kept at a low rate, a
voice of its own for the FM-1's built-in speaker, stereo by the kind of each slice on headphones, kits matched in loudness, and each part's rate and coding chosen by ear. Since 4.0, every effect has three settings, and each one changes the
sound so that it is heard (a test turns every one of the 126 and listens); the long holds have jobs of their own:
PLAIN (FX), KEEP four and eight bars (SEQ) and SYNC (SEL), so the FM-1 follows a MIDI clock; and while an effect
sounds, a little picture of it moves in the header in time with the music. The bank has nine kits. Version 3.0 brought the library of thirty-two effects (after the Pocket Operators' punch-in
effects and the effects DJ mixers and DJ software share), any of them on any key, each key with settings and a lock
of its own. 3.1 turned its ten breaks into six kits with sections: the same drums in a main groove, a B, a C and a
fill, to move between as a song does. The two buttons that were the pitch are the section now; a BEND key with its
lock on is the transpose. 3.2 adds the part lock, the first thing here that plays by chance and is not the ghost: a
key locked at 25, 50 or 75 % has its effect for that share of the beats, on beats picked by dice that repeat before
they change (`app/db_dice.h`, the dice of dicebox, the library of chance FMLOOP and FINGERPAINT share). 3.3 adds six effects that play by a rule
of their own, the RULE kind at the end of the library: JAM cuts the kit's other grooves in, WALK lets the groove
wander off and come home, MARKOV plays it again by its own habits, EUCLID spreads its kicks and snares evenly, LIFE
grows ratchets that live and die, and CHAOS is one knob from a tight loop to no pattern at all. They roll the same
dice, so what they play comes round again, and the row of steps on the screen shows where they acted. 3.4 gives
the dice a page of their own (LFO twice): what the ghost, the rules and the part locks play is a PATTERN with a
number, PHRASE long, that moves on as fast as DRIFT says, from never to always, and HUMAN plays its hits as a hand
would. And the fill can come by itself (hold ARP: EVERY so many bars, CHANCE, SIZE, and THEN the next groove), so
a kit left alone plays on as a song. 3.5 has new kits, nine of them: the breaks off the records (Think, Apache,
Scorpio, The Champ, the Funky Drummer), a jazz-hop band and a fast live kit beside the Amen and the funk kit. 3.6 is the bank for the release: seven kits, and all but THINK
have four grooves, A to D, and a fill the band plays into: the Amen, Think and Scorpio off the records, a chip song
over a live break (HERO), RJPasin's guitars over a rolling break (RJPASIN), a late-night jazz bump on vinyl (BUMP) and a
game tune over a jungle break (FATED). The bank after 3.6 has nine: a jazz break with RJPasin's guitar at 125
(KENSHIN) and the Apache break with its bongos at 116 (APACHE) fill the gap between the funk records and the fast kits;
HERO and BUMP move through chords from groove to groove, a near copy is gone from SCORPIO, and each part is kept at the
rate its own sound needs. It is built on [fm1-base](https://github.com/charlesvestal/fm1-base), in floating point and
in stereo, with recorded drums.

## Install

Open **https://evanlusky.com/fm1/native/** in a browser that speaks Web MIDI (Chrome or Edge on a computer, the
MIDIWeb app on an iPhone), plug the FM-1 in by USB and press Install under PIKOVIBE. The page restarts the FM-1 into
its update mode and writes the package; the FM-1 comes back as PIKOVIBE. Any other FM-1 firmware goes back on the same
way.

The kits take most of the FM-1's flash (the megabyte holds 711 KB of drums), so PIKOVIBE's code reaches further up
than most firmwares'. Installing it writes over what another firmware saved in that part of the flash on the same
FM-1, a song FMLOOP kept, for one, and a scene saved in PIKOVIBE takes the place of the settings another firmware
keeps on that FM-1 (FINGERPAINT's, for one). The panel calibration is kept. Scenes saved with 3.0 are replaced by 3.1's
factory scenes, because a scene now names a kit and a section.

**PIKOVIBE without an FM-1: an `.rfm1` file** (4.5). [RemoteFM1](https://remotefm1.com) is a free app that runs FM-1
firmwares on an iPad, an iPhone or a Mac, as an instrument of its own or as an AUv3 instrument inside a host such as
AUM, and in a browser at remotefm1.com. `pikovibe-fm1-<version>.rfm1` (1 MB) is PIKOVIBE for it: the same engine, kits,
effects, scenes and screen, built from the same sources, with the app's panel in place of the FM-1's and the sound
as the FM-1's headphones get it (stereo: the voicing for the FM-1's own speaker stays out). `fm1/build.sh rfm1`
builds it, and the `fm1-build` workflow builds it for every push that touches `fm1/` (its `pikovibe-fm1-rfm1`
artifact, for a signed-in GitHub user, for as long as GitHub keeps artifacts). On an iPad or an iPhone, open the
file from Safari's downloads or from Files and choose RemoteFM1, or use the app's "Add firmware…"; in a browser,
drop it on remotefm1.com. The app keeps what SAVE kept and what RESAMPLE put in kit 10, with its own state. Notes
and a MIDI clock pass both ways in the file, so it follows a clock and plays notes as the FM-1 does where the app
hands them on. The kit page (kit 10 from a computer, the backups, the scenes put back) does not reach it: at the
fm1-base commit this is built with, an `.rfm1` takes the screen reader's SysEx and drops any other, so kit 10 there
holds only what RESAMPLE puts in it. Checked here with the format's own test and by a script that plays it as a
host app does (a key, PLAY in stereo, STOP, SAVE with what the knobs set, RESAMPLE into kit 10, and second starts
from the saved images); notes and a clock from a host are by the sources only, and it has not been opened in the
RemoteFM1 app itself.

## In a minute

1. **PLAY.** The kit's groove A runs. At first the ghost only touches it now and then.
2. **A white key** plays its slice at once, louder the harder you hit it. Hold it and it repeats; hold several and
   they take turns. Let go and the groove is where it would have been: you never lose the beat.
3. **A black key** is an effect for as long as it is down. The first eight read pressure: lean on ROLL and it rolls
   faster, on BEND and the tape sinks deeper.
4. **Hold a black key and turn K1, K2 or K3**: the screen names the effect and the knobs are its settings. The key
   keeps them.
5. **Hold a black key and twist K4 to the right**: the effect is locked on and you can let go. The key's light stays
   at half and its box on the screen turns amber. Hold the key and twist K4 to the left to let it go, or tap **FX**
   and every locked key lets go at once. While the groove is stopped, a lock on an effect that sounds by itself or
   holds the sound (ROLL, BOUNCE, BUILD, NOISE, STOP, SCRATCH, STRETCH, HALF) rests, so STOP is silence; it is
   there again under a white key, and with PLAY.
   **Turn K4 one click at a time instead** and the lock goes OFF, 25%, 50%, 75%, ON. In between, the effect comes
   and goes by itself: it is there for two, four or six of every eight beats, on beats the dice picked. The key's
   light blinks the pattern, its box on the screen fills on those beats, and under K4 eight pips show them. The
   pattern plays twice at least, and DRIFT (step 13) says how long it stays after that. Like it? Tap **SEQ** (KEEP)
   and it stays. Had enough? FX. Stop and **PLAY** rolls new dice; hold **HOME** and the locks are the scene's
   again, as saved.
6. **Hold a black key and turn SELECT**: the key takes the next effect of the library, forty-two of them in eight
   kinds (CUT, TAPE, FILTER, DIRT, MOTION, LEVEL, SPACE, RULE). One effect can sit on two keys with different
   settings: a ROLL in sixteenths beside a ROLL in triplets. The newest are at the end, so one turn of SELECT to the
   left from ROLL is SWAP, two SUB, three ACCENT, four ROULETTE, and the six rules before them go from CHAOS (five)
   back to JAM (ten).
7. **K1 on the first page is GHOST.** Turn it up and the ghost plays more: cuts, and whatever is on the black keys.
   At 0 the groove is plain. **Hold FX** for PLAIN at any time: the ghost goes quiet and KEEP lets go, and every
   knob stays where you put it (hold FX again, or turn GHOST, and the ghost is back). Holding **HOME** is the other
   way back: the whole scene as it was saved.
8. **OCT+ is the kit's next groove**: B, then C and D where the kit has them, then round to A. **OCT-** is the one
   before, and both together are A. The change comes on the next eighth note at the same place in the bar, so it
   works in the middle of a bar too. The two buttons' lights say which groove plays: neither for A, OCT+ for B, OCT-
   for C, both for D.
9. **ARP is FILL.** Tap it and the kit's fill plays from the next eighth note to the bar line, then the groove is
   back. Hold it and the fill plays on, bar after bar. Tap ARP and then OCT+, and the fill leads into the next
   groove. A kit with no fill (THINK) has the ghost go all in for as long as ARP is held (a quick tap: for the next
   eighth note).
   **While ARP is held the four knobs are the fill's own page.** Turn K1 (EVERY) and the fill comes by itself at the
   end of every 2, 4, 8 or 16 bars. K2 (CHANCE) is how often it really does, K3 (SIZE) how much of that bar it takes,
   and K4 (THEN) what follows it: the same groove, the kit's next one, or any other. EVERY 8 BARS with THEN at NEXT
   is a song that walks through the kit's grooves by itself. EVERY back at OFF and it is yours alone again.
10. **SEQ is KEEP**: the last two bars of cuts and keys, the ghost's and yours, go round and round. A slice you
    play over them joins in; an effect you press over them is heard and not kept, so the loop stays as it was. SEQ
    again sets it free.
11. **REC** grabs the bars you just heard as a tape loop that keeps running in time. REC again adds a layer. Hold REC
    and the loop is wiped. Turn ALGORITHM and play another kit over your own loop. (Just after a wipe, a new BARS or a
    new tempo, the tape has not heard its bars yet: REC then says TAPE ARMED, and the loop is on as soon as it has.)
12. **Hold HOME** and everything is back as the scene was saved: each key's effect, settings and lock, KEEP let go,
    the ghost and every echo cleared, the bar starting again. **Hold SAVE** and the scene is what you have now.
    **Tap SAVE** for A/B: what plays now is kept as A, and you go on changing it (that is B). Tap again and A is back
    on the next bar, every knob, key and lock as it was and the ghost playing A's dice; again, and B is back as you
    left it. Hold SAVE on the one you like. Another scene, or HOME held, forgets the two.
13. **LFO a second time is the DICE page.** What plays by chance here (the ghost, the rules, the part locks) is
    not noise: it is a pattern, and this page is its four knobs.
    - **PHRASE** (K3) is how long the pattern is before it comes round: 2, 4, 8 or 16 bars.
    - **DRIFT** (K2) is how fast it moves on. At 0 it never changes: the ghost is a sequence the dice wrote once. In
      between, every so often two bars of the phrase are rolled again, and you hear the new version twice at least
      before the next change. At 100 nothing ever comes back.
    - **PATTERN** (K1) says which dice. At NEW every PLAY rolls one of ninety-nine, and the small number beside NEW
      says which one is playing. Like it? One click of K1 to the right and it is that number from now on, the same at
      every PLAY and after every power-up once the scene is saved. Any other number is another pattern to try.
    - **HUMAN** (K4) plays the ghost's and the rules' hits as a hand would: softer and duller on some steps, hardly
      at all on the beat, by a pattern that comes round with the phrase. The groove itself is not touched.
    Hold **HOME** and the pattern starts again from its first bar, whatever DRIFT has done to it since.
    **Hold LFO** (on any page) for **VARY**: from the next bar the two bars that play are rolled again, and the part
    locks pick other beats; the rest of the pattern stays as it was. Each hold is one more. **On the DICE page, hold
    LFO** for **NEW**: another of the ninety-nine from the next bar, its number beside NEW (or, when PATTERN names a
    number, PATTERN names the new one). The first VARY or NEW keeps what played before as A, so a tap of SAVE takes it
    back (step 12). Under KEEP they wait until KEEP lets go.
    **The ghost learns from you** while PATTERN is at NEW: how far from the groove's own slice you jump on the white
    keys, where in the two bars you jump, and which black keys you reach for. After sixteen of your cuts it begins to
    play more like you, up to half of what it chooses after forty-eight; the newest habits count most, and HOME held
    forgets them. A numbered PATTERN plays exactly as it always did.

SELECT by itself is the tempo (or tap SEL), ALGORITHM picks the kit, PRESETS picks one of sixteen scenes, each with
its own set of effects on the keys.

## The screen

From the top: the name, or what you just did, with the tempo and a square that blinks on the beat. While an effect
sounds, the name gives way to a little picture of it, moving with the music, and its name: CUT effects stack the
slice's copies and light the one that plays, TAPE effects turn two reels with the sound's own playhead (so STOP winds
them down and REVERSE and SCRATCH turn them back), a FILTER moves its curve, DIRT bends a wave, MOTION lays waves over
each other, LEVEL pumps, pans, chops or hisses, SPACE throws copies or rooms, and a RULE lights its cells. The fill
is two sticks on a drum, and when a scene lands a light runs across the groove. Then the groove's
outline in its sixteen slices. **The white line is where the sound is read from at this instant**, and the thin grey
one is where the groove is underneath; when they part, something is bending time. The slice that sounds is lit: white
when your key plays it, pink when the ghost cut to it. Under it, the sixteen steps of the two bars: which one is now,
and what happened at each (pink the ghost, white you, green while KEEP is on; where a rule acted, an amber pip for
another slice, a thin line for a step it let go by, a box in two, three or four pieces for a step it played that many
times). Then the eleven black keys, each with
three letters for the effect it holds: white under your finger, pink under the ghost's, amber when locked (a part
lock is an amber frame that fills on its beats), with a bar for the pressure. Then the pages and the four knobs of
the page shown (the LFO button has two pages: its tab reads GHOST or DICE, and the two pips beside the name show
which; while ARP is held the line reads FILL and the knobs are the fill's). While a black key is held that line names
the key's effect and says what it does, and the four knobs
under it are the key's: its three settings, and LOCK (for a part lock, eight pips: the beats its effect is there for,
the tall one the beat it is at). Then the
tape loop, and at the foot the kit, the letters of its grooves with the one that plays lit (FILL in pink while a fill
plays), the scene and a hint for the way back.

The last line is the hint's. Figures of the machine itself show there only when they are news, in red: **CPU** when
the load passes 85 percent, **LAG** when the buttons and knobs went unread for 40 ms or more, and **OVER** counting
blocks that took too long; none should show. (A key press reaches the sound within one block and the wait for it,
about 3 ms: the keys are read a thousand times a second by a timer of their own, so the screen can never make one
late.)

## Every control

Each setting is on one control and each control has one job on a page. The tables below are made from the same file
the firmware is built from (`app/pv_map.h`), and the build fails when a setting is on two controls, a button is
idle, an effect or one of its settings is read by nothing, or this page no longer matches.

<!-- map:begin (made by tools/check_map.py from app/pv_map.h: change that file, then run check_map.py --write) -->

### Buttons

| Button | What it does |
|---|---|
| PLAY | Start and stop. Every start rolls new dice, unless the DICE page's PATTERN names one |
| REC | Tape: grab the last bars as a loop. Again: add a layer, again: the layer is done. Hold: wipe the loop |
| SEL | Tap tempo. Hold: SYNC on or off. On (as it starts), a MIDI clock that comes in sets the tempo and keeps the bars in line, and its START and STOP start and stop |
| SEQ | KEEP: the last two bars of cuts and keys, the ghost's and yours, go round and round. Again: free. Hold: KEEP four bars, hold again eight, then two: the bars up to the press |
| ARP | FILL: the kit's fill, from the next eighth note to the bar line; held on, it plays on. A kit with no fill: the ghost goes all in instead. While it is held the knobs are the FILL page: the fill that comes by itself |
| FX | Every lock lets go, the part locks too. Hold: PLAIN, the bare break: the ghost goes quiet and KEEP lets go, and every knob stays where it is. Hold again, or turn GHOST: the ghost is back |
| HOME | PLAY page. Hold: RESET, back to the scene as saved: the keys' effects and locks, KEEP let go, the ghost and every tail cleared, the bar starts again |
| LFO | GHOST page. Again: the DICE page. Hold: VARY, the two bars that play and the part locks' beats rolled again from the next bar, the rest of the pattern as it was. Hold it on the DICE page: NEW, a pattern of its own from the next bar. The first of either keeps what played as A (SAVE: back to it) |
| ENV | FEEL page |
| EDIT | SLICE page |
| GLO | TAPE page. Hold: RESAMPLE, the tape's loop (two bars of it) kept for good as the next groove of kit 10, TAPE, up to four, the oldest giving way; it plays on meanwhile. A kit from the computer there goes only on a second hold |
| SAVE | A/B: what plays now is kept as A, and you go on with B. Again: A, on the next bar; again: B, as you left it. Hold: save the scene, with what is on the keys (it plays on while the flash is written). Hold it with FX held too: the sixteen factory scenes are back as this version has them, and what was saved is gone |
| OCT- | SECTION: the kit's groove before this one, round to the last. With OCT+: back to A |
| OCT+ | SECTION: the kit's next groove, round to A. With OCT-: back to A |

### Knobs and keys

| Control | What it does |
|---|---|
| SELECT | TEMPO. With a black key held: the effect on that key, through the whole library |
| ALGORITHM | KIT: a change lands on the next eighth note |
| PRESETS | SCENE 1 to 16: loads on the next bar, at once when stopped |
| K1 | the first setting of the page shown, or of the key held |
| K2 | the second |
| K3 | the third |
| K4 | the fourth setting of the page shown. With a black key held: its lock. A twist to the right locks the effect on, a twist to the left lets it go. A click at a time it goes OFF, 25%, 50%, 75%, ON: between the ends the effect is on for that share of the beats, two, four or six of every eight, on beats the dice pick. More lock adds beats to the ones already there. The pattern is two bars, and DRIFT (DICE page) says how often the dice pick again. KEEP holds the pattern; PLAY rolls new dice |
| White keys (16) | Play slice 1 to 16 at once. Hold to repeat it, hold several to cycle them. Let go: the groove carries on where it would have been |
| Black keys (11) | The effects, for as long as they are held; the first eight answer pressure. Hold one: K1 to K3 shape it, K4 locks it (all the way, or part of the way), SELECT gives the key another effect |
| MASTER | Volume |

### Pages (K1 to K4)

**PLAY** (HOME)

| Knob | Setting | Range | Starts at | What it does |
|---|---|---|---|---|
| K1 | GHOST | 0 to 100 | 25 | how much the ghost plays the slices and the black keys for you |
| K2 | DJ FILTER | -50 to +50 | 0 | left: low-pass, middle: off, right: high-pass |
| K3 | DRIVE | 0 to 100 | 20 | clean, then saturated, then folded |
| K4 | GATE | 5 to 100 | 100 | how much of each slice sounds |

**GHOST** (LFO)

| Knob | Setting | Range | Starts at | What it does |
|---|---|---|---|---|
| K1 | CUTS | 0 to 100 | 60 | how often the ghost jumps to another slice |
| K2 | ROLLS | 0 to 100 | 50 | how often it reaches for the keys that repeat and rearrange: roll, bounce, triplet, shuffle, half, and the rules (jam, walk, markov, euclid, life, chaos) |
| K3 | WARPS | 0 to 100 | 35 | how often it reaches for the keys that move the tape: bend, stop, scratch, stretch, reverse |
| K4 | COLORS | 0 to 100 | 35 | how often it reaches for the keys that colour the sound: filters, dirt, motion, level, space |

**FEEL** (ENV)

| Knob | Setting | Range | Starts at | What it does |
|---|---|---|---|---|
| K1 | SWING | 0 to 100 | 0 | pushes every second eighth note late |
| K2 | AGE | 0 to 100 | 10 | tape wow, hiss and dullness |
| K3 | WIDTH | 0 to 100 | 50 | how far the slices spread across the stereo field |
| K4 | TOUCH | OFF, LIGHT, NORMAL, FIRM | NORMAL | how the keys answer velocity and pressure |

**SLICE** (EDIT)

| Knob | Setting | Range | Starts at | What it does |
|---|---|---|---|---|
| K1 | START | 1 to 16 | 1 | which slice is step 1 |
| K2 | LENGTH | 1 to 16 | 16 | how many steps the groove loops over |
| K3 | SNAP | 0 to 100 | 100 | slices start on the even grid (0) or on the drum hits (100) |
| K4 | TIME | TAPE, GRAIN | TAPE | TAPE: pitch follows tempo. GRAIN: pitch stays |

**TAPE** (GLO)

| Knob | Setting | Range | Starts at | What it does |
|---|---|---|---|---|
| K1 | BARS | 1, 2, 4 | 2 | how many bars REC grabs |
| K2 | LEVEL | 0 to 100 | 80 | the tape loop's volume |
| K3 | SPEED | HALF, NORMAL, DOUBLE, REVERSE | NORMAL | the tape loop's speed |
| K4 | FADE | 0 to 100 | 0 | how much the old layers fade when a new one is added |

**DICE** (LFO again)

| Knob | Setting | Range | Starts at | What it does |
|---|---|---|---|---|
| K1 | PATTERN | NEW to 99 | NEW | which dice everything that plays by chance uses. NEW (0): every PLAY rolls one of the ninety-nine. 1 to 99: that one, the same every time. From NEW, one click to the right takes the one that plays now |
| K2 | DRIFT | 0 to 100 | 25 | how fast what the dice made moves on. 0: it stays as it is. Higher: now and then two bars of the phrase are rolled again, and heard twice before the next. 100: nothing comes back |
| K3 | PHRASE | 2 BARS, 4 BARS, 8 BARS, 16 BARS | 4 BARS | how long the ghost's and the rules' pattern is before it comes round |
| K4 | HUMAN | 0 to 100 | 0 | the ghost's and the rules' hits softer and duller on some steps, as a drummer's ghost notes, by a pattern that comes round with the phrase |

**FILL** (ARP held)

| Knob | Setting | Range | Starts at | What it does |
|---|---|---|---|---|
| K1 | EVERY | OFF, 2 BARS, 4 BARS, 8 BARS, 16 BARS | OFF | the fill comes by itself, at the end of every so many bars |
| K2 | CHANCE | 0 to 100 | 100 | how often it does come when its bar is there |
| K3 | SIZE | 1/4, 1/2, 1 BAR | 1/2 | how much of that bar the fill takes: its last quarter, its second half, all of it |
| K4 | THEN | STAY, NEXT, ANY | STAY | after a fill that came by itself: the same groove, the kit's next one, or any other of its grooves |

### The top row

| Setting | Control | Range | Starts at | What it does |
|---|---|---|---|---|
| TEMPO | SELECT | 60 to 300 | 165 | beats a minute |
| KIT | ALGORITHM | the kits | the first | which kit plays: one set of drums, its grooves and its fill; a change lands on the next eighth note, with no gap |
| SECTION | OCT- and OCT+ | A, B, C, D | A | which of the kit's grooves plays (a kit has two to four); a change lands on the next eighth note, in place |

### The effects (SELECT's order)

Any of them can sit on any black key. K1 to K3 are the effect's own settings while its key is held; K4 is the key's lock (a quick twist: on or off; click by click: 25%, 50%, 75%, where the effect comes and goes). The last column is the GHOST page's knob that decides how often the ghost reaches for a key with that effect.

| Effect | Kind | What it does | Pressing harder | Its knobs while the key is held | Ghost |
|---|---|---|---|---|---|
| ROLL | CUT | The slice that sounds repeats. The repeats keep to the bar's grid, so 3/16 or a triplet rate lands back on the one. CHAR gives the roll a character; with ANY the pattern's dice pick one each time a roll begins, the same each time round. | faster | K1 **RATE** (1/2, 3/8, 1/4, 3/16, 1/8, 1/8T, 1/16, 1/16T, 1/32, 1/32T, 1/64, 1/64T, 1/128, starts at 1/16): how often it repeats; pressure makes it faster<br>K2 **BEND** (-50 to +50, starts at 0): each repeat lower (left) or higher (right)<br>K3 **CHAR** (FADE, EVEN, SLOWS, SWING, GALLOP, 3-3-2, PAIR, DICE, ANY, SWELL, starts at EVEN): what the repeats do as they go. EVEN: as they are. FADE away, or SWELL up from quiet, over sixteen repeats. SLOWS: a rate slower every beat, from the top again after two bars. SWING: long, short. GALLOP and 3-3-2 leave repeats out in those figures. PAIR takes turns with the slice a beat away. DICE: the pattern's dice write the figure. ANY: they pick the character | ROLLS |
| BOUNCE | CUT | Repeats like a bouncing ball. They speed up over the first half of OVER and slow down over the second, quieter in the middle, as the Pocket Operator's bouncing ball. | (no change) | K1 **OVER** (1/2, 1 BAR, 2 BARS, starts at 1 BAR): it speeds up over the first half of this and slows down over the second<br>K2 **TOP** (1/16, 1/32, 1/64, 1/128, starts at 1/64): the fastest it gets<br>K3 **BEND** (-50 to +50, starts at 0): the pitch falls (left) or climbs (right) with the speed | ROLLS |
| BUILD | CUT | A riser: repeats double, the lows drain. Quarters, eighths, sixteenths, thirty-seconds over OVER while a high-pass climbs. Let go on the one. The ghost leaves this one to you. | (no change) | K1 **OVER** (1 BAR, 2 BARS, 4 BARS, 8 BARS, starts at 2 BARS): how long the build takes to reach the top<br>K2 **LIFT** (0 to 100, starts at 70): how far the lows drain away on the way up<br>K3 **RISE** (0 to 100, starts at 30): how far the pitch climbs | never |
| TRIPLET | CUT | The beat in triplets. Three of every four sixteenths, evenly spaced across the beat (the Pocket Operator's 6/8). | (no change) | K1 **PICK** (1 2 3, 1 2 4, 1 3 4, 2 3 4, starts at 1 2 3): which three of a beat's four sixteenths play<br>K2 **GRID** (1/8T, 1/16T, 1/4T, starts at 1/8T): three a beat, six a beat, or three across two beats<br>K3 **ACCENT** (0 to 100, starts at 30): the first of every three loud, the other two softer, down to ghost notes | ROLLS |
| SHUFFLE | CUT | The steps trade places. A pattern, not noise: DICE and the step decide, so the same number is always the same shuffle. | more of them | K1 **SIZE** (1/8, 1/4, 1/2, starts at 1/8): the pieces that trade places: an eighth, a beat or half a bar<br>K2 **REACH** (BEAT, BAR, ANY, starts at BAR): how far away a step's stand-in comes from<br>K3 **DICE** (1 to 16, starts at 1): which shuffle: a number is always the same one | ROLLS |
| HALF | CUT | The groove slowed down: half time. The groove at half speed (or SPEED's); at the start of every window it catches up with the bar. GRAIN keeps the pitch where it was. | (no change) | K1 **WINDOW** (1/4, 1/2, 1 BAR, starts at 1/2): the first half of every window is what plays<br>K2 **SPEED** (1/2, 2/3, 3/4, 1/4, starts at 1/2): how slow: half (an octave down), two thirds (a fifth), three quarters (a fourth) or a quarter<br>K3 **PITCH** (TAPE, GRAIN, starts at TAPE): the pitch falls with the tape, or grains keep it where it was | ROLLS |
| BEND | TAPE | The pitch falls or climbs, in time. The tape's speed, so the groove still lands on the beat. At GLIDE 0 with its lock on it is a transpose. | further | K1 **DEPTH** (-24 to +24, starts at -12): how many semitones the tape falls (left) or climbs (right) at full pressure<br>K2 **GLIDE** (0 to 100, starts at 30): how slowly it gets there<br>K3 **CYCLE** (HOLD, 1 BAR, 1/2, 1/4, 1/8, starts at HOLD): stays bent, or dives from the pitch to DEPTH again every bar, half bar, beat or eighth | WARPS |
| STOP | TAPE | Tape brake; lets go with a spin-up. | a harder brake | K1 **BRAKE** (0 to 100, starts at 40): how long the tape takes to stop; pressure brakes harder<br>K2 **SPIN-UP** (0 to 100, starts at 20): how long it takes to come back<br>K3 **THEN** (STAY, REWIND, AGAIN, starts at STAY): once stopped: silence, the record spun back, or up to speed and braked again | WARPS |
| SCRATCH | TAPE | The record is pushed and pulled. | faster | K1 **RATE** (1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32, starts at 1/8): one push and pull lasts this long; pressure makes it faster<br>K2 **REACH** (0 to 100, starts at 50): how far the record moves<br>K3 **EDGE** (0 to 100, starts at 0): smooth, or chopped as with a crossfader | WARPS |
| STRETCH | TAPE | Grainy slow motion, down to a freeze. | slower | K1 **AMOUNT** (0 to 100, starts at 50): how slow; full pressure freezes<br>K2 **GRAIN** (0 to 100, starts at 40): the grains' size<br>K3 **SPRAY** (0 to 100, starts at 10): how far the grains scatter | WARPS |
| REVERSE | TAPE | Plays backwards, in time. Each eighth backwards, or a whole beat, half bar or bar mirrored (LENGTH), still landing on the beat. ODDS leaves some pieces the right way round: the dice pick which, the same each time round. | (no change) | K1 **LENGTH** (1/8, 1/4, 1/2, 1 BAR, starts at 1/8): what plays backwards: each eighth, or a whole beat, half bar or bar mirrored<br>K2 **SWELL** (0 to 100, starts at 0): each backwards piece fades in from nothing, as a reversed cymbal<br>K3 **ODDS** (10 to 100, starts at 100): how many of the pieces play backwards; the dice pick which, the same each time round | WARPS |
| SWEEP | FILTER | A filter sweep: low, high, band, notch. With TIME it sweeps by itself over that long each time the key goes down. | further | K1 **TYPE** (LOW, HIGH, BAND, NOTCH, starts at LOW): a low-pass that closes, a high-pass that opens, a band or a notch that climbs<br>K2 **PEAK** (0 to 100, starts at 60): the resonance<br>K3 **TIME** (NOW, 1/4, 1/2, 1 BAR, 2 BARS, 4 BARS, starts at NOW): how long the sweep takes by itself. NOW: as fast as the key | COLORS |
| WAH | FILTER | A filter that swings in time. Or climbs, jumps from place to place, or opens with every drum hit (an envelope filter). | deeper | K1 **RATE** (2 BARS, 1 BAR, 1/2, 1/4, 1/8, 1/8T, 1/16, starts at 1/4): one swing there and back lasts this long<br>K2 **SHAPE** (SWING, CLIMB, JUMP, DRUMS, starts at SWING): there and back, a climb, a new place every time, or opened by each drum hit<br>K3 **PEAK** (0 to 100, starts at 55): the resonance | COLORS |
| VOWEL | FILTER | A mouth: the beat says A, E, I, O, U. | more of it | K1 **VOWEL** (0 to 100, starts at 20): A, E, I, O, U and everything between<br>K2 **TALK** (STILL, 2 BARS, 1 BAR, 1/2, 1/4, 1/8, starts at STILL): the mouth moves in time, from VOWEL on<br>K3 **PEAK** (0 to 100, starts at 60): how sharp the vowel is | COLORS |
| KILL | FILTER | Lows, mids, highs or all of it drops out. A kill switch: echoes and the room ring on through the gap. FLICK throws it in and out in time, as a DJ does on the EQ. | (no change) | K1 **BAND** (LOWS, MIDS, ALL, HIGHS, starts at ALL): what drops out<br>K2 **FADE** (0 to 100, starts at 10): how slowly it goes and comes back<br>K3 **FLICK** (HOLD, 1/4, 1/8, 1/16, starts at HOLD): held out, or flicked out and back in time | COLORS |
| RADIO | FILTER | A small speaker, with grit. | narrower | K1 **TUNE** (0 to 100, starts at 50): where the band sits, low to high<br>K2 **NARROW** (0 to 100, starts at 60): how narrow the band is<br>K3 **GRIT** (0 to 100, starts at 40): how hard the little speaker is driven; past the middle the station drops in and out | COLORS |
| FUZZ | DIRT | Hard distortion. | more | K1 **GAIN** (0 to 100, starts at 60): how hard<br>K2 **BAND** (-50 to +50, starts at 0): only the lows are distorted (left), everything (middle), only the highs (right)<br>K3 **OCTAVE** (0 to 100, starts at 0): an octave above, as from an octave fuzz | COLORS |
| CRUSH | DIRT | Sample rate and bit depth fall. | lower | K1 **RATE** (0 to 100, starts at 60): how far the sample rate falls<br>K2 **BITS** (0 to 100, starts at 40): how far the bit depth falls: down to one, a square buzz, at any loudness<br>K3 **DROPS** (0 to 100, starts at 0): the digital line breaks up: samples stick and drop out, as a scratched CD | COLORS |
| RING | DIRT | A ring modulator: bells, metal, robots. MELODY makes it sing: the note hops around a minor pentatonic in time. | more | K1 **NOTE** (E1 to E6, starts at A3): the note it is multiplied by<br>K2 **WAVE** (SINE, SQUARE, SAW, NOISE, starts at SINE): what it is multiplied by: bells, robots, a buzz, or static<br>K3 **MELODY** (OFF, 1 BAR, 1/2, 1/4, 1/8, starts at OFF): the note hops around a minor pentatonic from NOTE, in time, as the dice say | COLORS |
| COMB | DIRT | A tuned metallic ring. What goes in while the key is down rings on after it. | more ring | K1 **NOTE** (E1 to E5, starts at A2): the note it rings at<br>K2 **RING** (0 to 100, starts at 70): how long it rings<br>K3 **SPREAD** (0 to 100, starts at 30): left and right tuned apart | COLORS |
| FLANGE | MOTION | A jet passing over. | deeper | K1 **RATE** (8 BARS, 4 BARS, 2 BARS, 1 BAR, 1/2, 1/4, starts at 2 BARS): one sweep there and back lasts this long<br>K2 **MANUAL** (0 to 100, starts at 0): how long the delay it sweeps around: a jet (short) or a slow metal chorus (long)<br>K3 **FEEDBACK** (-50 to +50, starts at +30): the jet's whistle: hollow (left) or sharp (right) | COLORS |
| PHASE | MOTION | A slow swirl. | deeper | K1 **RATE** (8 BARS, 4 BARS, 2 BARS, 1 BAR, 1/2, 1/4, starts at 1 BAR): one swirl there and back lasts this long<br>K2 **STAGES** (2, 4, 6, 8, starts at 4): how many all-passes: a hint, a swirl, or deep notches<br>K3 **FEEDBACK** (0 to 100, starts at 50): how strongly it sings | COLORS |
| WOW | MOTION | The pitch wobbles in time. | deeper | K1 **RATE** (1 BAR, 1/2, 1/4, 1/8, 1/8T, 1/16, 1/32, starts at 1/8): one wobble lasts this long<br>K2 **SPREAD** (0 to 100, starts at 0): left and right wobble against each other: seasick and wide<br>K3 **SHAPE** (SINE, TRILL, DRUNK, starts at SINE): smooth, between two pitches, or wherever it likes | COLORS |
| FM | MOTION | The pitch wobbles at a note's speed. Growls at low notes, bells at high ones. | deeper | K1 **NOTE** (E1 to E6, starts at A2): how fast the wobble is, as a note<br>K2 **WAVE** (SINE, SQUARE, SAW, starts at SINE): the wobble round, hard or buzzing<br>K3 **ZAP** (OFF, 1/4, 1/8, 1/16, starts at OFF): the wobble falls from high to NOTE every beat, eighth or sixteenth: a laser | COLORS |
| UNISON | MOTION | Copies of it, detuned and wide. | more | K1 **DETUNE** (0 to 100, starts at 40): how far apart the copies are tuned<br>K2 **VOICES** (2, 4, 6, starts at 2): how many copies<br>K3 **SPREAD** (0 to 100, starts at 80): the copies in the middle, or out to the sides | COLORS |
| OCTAVE | MOTION | A second voice, above or below. A fourth, a fifth or an octave away, still in time. SECOND adds a third voice (a chord); CLIMB feeds the voice back so it spirals on up or down. | more of it | K1 **SHIFT** (-12, -7, -5, +5, +7, +12, starts at +12): the second voice's interval in semitones<br>K2 **SECOND** (OFF, +7, +5, -5, -7, +12, -12, starts at OFF): a third voice at another interval: a chord<br>K3 **CLIMB** (0 to 100, starts at 0): the voice fed back into itself: it climbs (or falls) on and on | COLORS |
| CHOP | LEVEL | A trance gate: cut up in time. | deeper | K1 **RATE** (1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32, starts at 1/16): how often it chops<br>K2 **RHYTHM** (EVEN, 3-3-2, OFFBEAT, DICE, starts at EVEN): every piece, x..x..x., the offbeats, or a rhythm the dice wrote<br>K3 **SOFT** (0 to 100, starts at 0): hard edges, or a tremolo | COLORS |
| PUMP | LEVEL | Ducks on every beat, as under a kick. Or under the kicks that really play (SOURCE KICKS): a sidechain. | deeper | K1 **RATE** (1/2, 1/4, 1/8, 1/16, starts at 1/4): how often it ducks<br>K2 **SOURCE** (BEAT, KICKS, starts at BEAT): it ducks on the beat (RATE), or under the kicks that really play<br>K3 **CURVE** (DIP, BREATH, HOLD, BACK, starts at DIP): a quick dip, a long breath, held down until just before the next, or backwards: it sinks into the next beat | COLORS |
| PAN | LEVEL | Left and right, in time. | wider | K1 **RATE** (1 BAR, 1/2, 1/4, 1/8, 1/16, starts at 1/8): one trip there and back lasts this long<br>K2 **SHADE** (0 to 100, starts at 0): the side it leaves goes dark instead of quiet, as a speaker turning away<br>K3 **SHAPE** (SMOOTH, HARD, HITS, DICE, starts at SMOOTH): gliding, jumping, a side for each hit, or a place the dice pick | COLORS |
| NOISE | LEVEL | Noise: hiss, vinyl, bursts or a riser. BURSTS land on the backbeat like an extra snare; RISER climbs for as long as the key is held, for a build. | louder | K1 **TYPE** (HISS, CRACKLE, BURSTS, RISER, starts at HISS): tape hiss, vinyl, bursts on the backbeat, or a whoosh that climbs while held<br>K2 **COLOR** (-50 to +50, starts at +20): dark (left) or bright (right)<br>K3 **RIDE** (0 to 100, starts at 0): steady (0), or only where the drums hit, and louder there (100) | COLORS |
| ECHO | SPACE | A throw into a tape echo that rings on. Only what plays while the key is down goes in; the repeats carry on after it. | (no change) | K1 **TIME** (1/16, 1/8T, 1/8, 3/16, 1/4, starts at 3/16): the time between repeats<br>K2 **REPEATS** (0 to 100, starts at 55): how long it goes on: one slap (0) to nearly for ever<br>K3 **TONE** (-50 to +50, starts at -15): every repeat darker (left) or thinner (right), the first too | COLORS |
| VERB | SPACE | A throw into a room. Only what plays while the key is down goes in; the tail carries on after it. GATED cuts the room off a fixed time after each hit, as on the 80s gated snare. | (no change) | K1 **SIZE** (0 to 100, starts at 55): the room's size<br>K2 **DAMP** (0 to 100, starts at 50): how fast the highs die<br>K3 **GATED** (OFF, 1/8, 1/16, 1/32, starts at OFF): the room, bigger, cut off this long after each hit: the gated snare | COLORS |
| JAM | RULE | The kit's other grooves cut in. The same place in another of the kit's grooves for as long as SIZE says, then back, with no gap. Which beats jam is a pattern as long as the PHRASE (DICE page), not noise. | more often | K1 **CHANCE** (0 to 100, starts at 40): how often another groove cuts in<br>K2 **REACH** (NEXT, ANY, FILLS, starts at ANY): the kit's next groove, any of its grooves, or its fills as well<br>K3 **SIZE** (1/8, 1/4, 1/2, 1 BAR, starts at 1/4): how long each visit lasts | ROLLS |
| WALK | RULE | The groove wanders off and back. The groove is played from a little earlier or later, a STEP at a time, as recorded. At every PHRASE (DICE page) it starts from its own place again, so the walk is a pattern. | more restless | K1 **STEP** (1/8, 1/4, 1/2, starts at 1/4): how far it moves at a time<br>K2 **RANGE** (1/4, 1/2, 1 BAR, starts at 1/2): how far from its place it may stray<br>K3 **PULL** (0 to 100, starts at 40): how strongly its own place draws it back | ROLLS |
| MARKOV | RULE | The groove re-played by its own habits. It has learnt what follows a kick, a snare and a hat in this groove, and makes up a line of its own from that, each drum taken from the nearest place it is played. | wilder | K1 **WILD** (0 to 100, starts at 60): how far it strays from the groove as played<br>K2 **LOOP** (1/2, 1 BAR, 2 BARS, 4 BARS, starts at 1 BAR): the line it makes up comes round this often<br>K3 **SOURCE** (GROOVE, KIT, starts at GROOVE): each drum from this groove, or from any of the kit's grooves | ROLLS |
| EUCLID | RULE | Kicks and snares, evenly spaced. HITS spread as evenly as they go over STEPS: 3 over 8, 5 over 8, 7 over 16. Each one starts the groove's next kick or snare; STEPS that do not divide the bar turn against it. | louder | K1 **HITS** (1 to 16, starts at 5): how many kicks and snares<br>K2 **STEPS** (2 to 16, starts at 8): over how many eighth notes they are spread<br>K3 **TURN** (0 to 15, starts at 0): the pattern starts this many steps later | ROLLS |
| LIFE | RULE | Ratchets that live and die by a rule. Sixteen cells, one a step of the two bars. A live cell plays its step twice (harder: three, four times). Every RATE the colony moves on a generation by RULE; one that dies out or stands still starts again. | more hits each | K1 **RULE** (30, 54, 90, 110, 150, 184, starts at 110): how a cell's neighbours decide whether it lives: 30 wild, 90 and 150 in mirrors, 110 in clumps, 184 marches along the bar<br>K2 **START** (0 to 100, starts at 25): how many cells are alive to begin with<br>K3 **RATE** (2 BARS, 1 BAR, 1/2, 1/4, starts at 1 BAR): how often the colony moves on a generation | ROLLS |
| CHAOS | RULE | One knob from a tight loop to chaos. The logistic map picks the slice. Low, it settles on one: a stutter. Further, it flips between two, then four, then never repeats. | more chaos | K1 **CHAOS** (0 to 100, starts at 35): one slice (0), two, four, then no pattern at all<br>K2 **SPAN** (1/4, 1/2, 1 BAR, 2 BARS, starts at 1/2): the stretch of the groove it picks from, around where the groove is<br>K3 **SIZE** (1/8, 1/4, starts at 1/8): how long each pick lasts | ROLLS |
| ROULETTE | RULE | Every other bar from another kit. Two breaks at once, turn and turn about: a bar of this one, a bar of another kit's groove at the same place, and the wheel picks another every EVERY bars. Lighter pressure lets some of the other's turns go by. | more often | K1 **EVERY** (2 BARS, 4 BARS, 8 BARS, 16 BARS, starts at 8 BARS): how long the other break stays before the wheel picks another<br>K2 **FROM** (NEAR, ANY, starts at NEAR): a groove near this tempo (it plays at this tempo, so a far one comes in higher or lower), or any other kit's<br>K3 **SPLIT** (BAR, HALF, BEAT, starts at BAR): a bar each, half a bar each, or a beat each | ROLLS |
| ACCENT | LEVEL | Steps thrown louder, dark or echoed. An accent lane over the two bars: HITS of the steps WHICH allows, the dice ranking which first, the same each time round, thrown LOUD (up to 2.5 times as loud, the steps between a little softer), DARK (a filter throw) or into the ECHO (with ECHO's own settings). | harder | K1 **KIND** (LOUD, DARK, ECHO, starts at LOUD): what an accent does: louder (the rest softer), darker (a filter throw), or into the echo, with ECHO's settings<br>K2 **WHICH** (DICE, KICKS, SNARES, OFFBEAT, starts at DICE): the steps it may take: any (a pattern of the dice's), the groove's kicks, its snares, or the offbeat eighths<br>K3 **HITS** (1 to 8, starts at 4): how many of those steps in the two bars, the dice ranking which first | COLORS |
| SUB | LEVEL | A sine under every kick, tuned. Each kick that starts, the break's own, a key's, the ghost's or a roll's repeat, starts it again, as an 808 under the break. NOTE tunes it to the song. It goes in under the colours, the echo and the room. Headphones or speakers: the FM-1's own speaker plays nothing that low. | louder | K1 **NOTE** (E, F, F#, G, G#, A, A#, B, C, C#, D, D#, starts at G): its note, from E (41 Hz) up to D sharp (78 Hz): G for a song in G or C, D for one in D<br>K2 **LENGTH** (0 to 100, starts at 50): how long it rings: a short thump (0) to a boom of a second or more (100)<br>K3 **DROP** (0 to 100, starts at 30): how far above NOTE each one starts and falls from: a plain sine (0), a punch, a long dive (100) | COLORS |
| SWAP | RULE | One drum from another kit. A kit made of the parts of others, as on a drum machine's parts page: the groove plays on, and every KICK (or SNARE) in it is that drum from another kit, from the nearest place that kit's groove plays it. ALL swaps every hit, each for its own kind: this groove's rhythm in the other kit's sounds. KIT counts on from this one, GROOVE picks which of its grooves. Lighter pressure swaps some of the hits, by the pattern's dice. | more of its hits | K1 **PART** (KICK, SNARE, ALL, starts at KICK): which drum comes from the other kit, or ALL of them, each hit for one of its own kind<br>K2 **KIT** (1 to 8, starts at 1): which kit it comes from, counted on from this one: 1 the next, 2 the one after it, and round again past the last<br>K3 **GROOVE** (SAME, A, B, C, D, starts at SAME): which of that kit's grooves: the one with this groove's letter, or A to D (a kit with fewer, its last) | ROLLS |

### What the black keys hold in each factory scene

Left to right. The first eight keys feel pressure; the last three are switches.

| Scene | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 AMEN | ROLL | BEND | STOP | SCRATCH | STRETCH | SWEEP | CRUSH | COMB | ECHO | VERB | REVERSE |
| 2 THINK | ROLL | BOUNCE | BEND | STOP | TRIPLET | SWEEP | PHASE | SWAP | ECHO | VERB | REVERSE |
| 3 HERO | ROLL | TRIPLET | BEND | STOP | OCTAVE | SWEEP | CRUSH | PUMP | ECHO | VERB | KILL |
| 4 SCORPIO | ROLL | TRIPLET | BEND | SCRATCH | WAH | VOWEL | FLANGE | ACCENT | ECHO | VERB | KILL |
| 5 RJPASIN | ROLL | JAM | CHAOS | STOP | SCRATCH | STRETCH | CRUSH | CHOP | ECHO | VERB | REVERSE |
| 6 BUMP | ROLL | HALF | BEND | STOP | STRETCH | SWEEP | OCTAVE | NOISE | ECHO | VERB | BUILD |
| 7 RUSH | ROLL | ROLL | LIFE | TRIPLET | SCRATCH | CRUSH | SUB | CHOP | ECHO | BUILD | REVERSE |
| 8 WARP | ROLL | CHAOS | STRETCH | SCRATCH | FM | VOWEL | CRUSH | RING | ECHO | VERB | REVERSE |
| 9 SWUNG | ROLL | EUCLID | BEND | STOP | WAH | SWEEP | UNISON | PUMP | ECHO | VERB | HALF |
| 10 WIDE | ROLL | HALF | BEND | STOP | WOW | WAH | PHASE | PAN | ECHO | VERB | REVERSE |
| 11 DUB | ROLL | HALF | BEND | STOP | SWEEP | PHASE | FLANGE | COMB | ECHO | VERB | KILL |
| 12 MASH | ROLL | JAM | ROULETTE | SCRATCH | STRETCH | CRUSH | RING | CHOP | ECHO | BUILD | REVERSE |
| 13 TAPE | ROLL | HALF | BEND | STOP | SCRATCH | STRETCH | WOW | FLANGE | ECHO | VERB | REVERSE |
| 14 GLITCH | ROLL | MARKOV | LIFE | SCRATCH | CRUSH | FM | RING | CHOP | ECHO | KILL | REVERSE |
| 15 HALF | ROLL | TRIPLET | BEND | STOP | STRETCH | SWEEP | FUZZ | OCTAVE | ECHO | VERB | REVERSE |
| 16 BLANK | ROLL | BEND | STOP | SCRATCH | STRETCH | SWEEP | CRUSH | COMB | ECHO | VERB | REVERSE |

<!-- map:end -->

## The effect keys

- **A key holds an effect and three settings of its own.** The same effect on another key has other settings.
  When SELECT moves a key on to another effect and later comes back to the first, it returns with the settings it
  last had on a key (until the FM-1 is switched off; a saved scene keeps what is on its keys for good).
- **A locked key** sounds as it does held down without pressure. Press it and your finger takes over, pressure and
  all; let go and it is still locked. FX lets every lock go; K4 to the left lets the held key's go.
- **A part-locked key** is a locked key that comes and goes. At 25, 50 and 75 % its effect is on for exactly two,
  four and six of the eight beats of every two bars, never by luck none or all. Each key has its own dice. More lock
  only adds beats to the ones that were there, so 25 % up to 75 % and back is the same 25 %. A pattern plays twice
  (four bars) before the next, so the ear gets it before it moves. KEEP holds the pattern of its two bars; the same
  dice are the ghost's, so each PLAY rolls new ones and RESET replays them from the top. Stopped, it keeps time with
  the tempo all the same. Try it on SWEEP, CRUSH, ECHO or HALF.
- **The rules** (JAM, WALK, MARKOV, EUCLID, LIFE, CHAOS) are held, shaped and locked like any effect, and one is
  in force at a time: the one under your finger, else a locked one, else the ghost's. What a rule plays is worked
  out from the dice and the place in the four bars, so it is a pattern, not noise: it comes round, and a knob turned
  back gives back what was there. A part lock is good on them: JAM at 50 % is the other grooves for half of the
  beats. KEEP keeps what a rule played while you or the ghost held it; a rule that is locked stays on over KEEP,
  still answers its knobs, and its two bars go round too. Each PLAY rolls new dice, RESET the same ones again.
- **Two keys with one effect, both on:** there is one of each effect in the machine, so one key's settings count.
  A key under your finger comes before a locked one, a locked one before the ghost's, and the later press before
  the earlier.
- **The ghost plays what is on the keys.** On the GHOST page, ROLLS is how often it reaches for the keys that repeat
  and rearrange, WARPS for the ones that move the tape, COLORS for all the others; the table above says which is
  which. Put other effects on the keys and the ghost plays those. It leaves BUILD to you.
- **A scene keeps all of it**: which effect is on each key, the settings, the locks. Hold SAVE to keep them, hold
  HOME to have the scene's back.
- ECHO, VERB and COMB take in only what plays while their key is on; what they made rings on after it.

## Scenes

A scene is every setting at once: the kit and its groove, the tempo, the ghost, its dice (the DICE page) and the
fill that comes by itself (the FILL page), the effect on each key with its settings and its lock. PRESETS steps through sixteen; while it plays, the new one lands on the next bar. Hold SAVE to keep the
settings as they are in the scene shown (a `*` by its number means it has changes you have not saved). Hold HOME to
throw the changes away.

| | Scene | What it is |
|---|---|---|
| 1 | AMEN | the AMEN kit at 165, a little ghost |
| 2 | THINK | the Think break at 113, the shouts and the tambourine left in, a little worn; BOUNCE, TRIPLET and SWAP (one drum from another kit) on the keys; the kit has no fill, so every four bars the ghost goes all in for half a bar |
| 3 | HERO | the chip song over a live break at 160, driven; TRIPLET, OCTAVE, CRUSH, PUMP and KILL; a fill every four bars and then the next part: left alone it plays the song through |
| 4 | SCORPIO | the band at 119, worn and warm; WAH, VOWEL, FLANGE, ACCENT, KILL; the ghost's hits as a hand's (HUMAN 40), a fill every four bars |
| 5 | RJPASIN | RJPasin's guitars over a rolling break at 170, the chords moving from A to D; JAM, CHAOS, STRETCH, CRUSH, CHOP: the ghost in glitches, and a fill every four bars into the next part |
| 6 | BUMP | late-night jazz on vinyl at 97: upright bass, then the piano, the keys, the trumpet and the guitar over a slowed break; OCTAVE, NOISE and BUILD; every eight bars a fill and then the next part: left alone it plays on as a song |
| 7 | RUSH | the AMEN's B at 174, two ROLL keys (sixteenths, sixteenth triplets), LIFE, CHOP and BUILD, and SUB locked on: a sine under every kick; a pattern that moves on fast (DRIFT 60) |
| 8 | WARP | FATED's B at 186, the game tune bent in time and coloured by the ghost; CHAOS, FM, VOWEL, RING |
| 9 | SWUNG | BUMP's C at 100, the trumpet, swung; EUCLID, WAH, UNISON, PUMP, HALF; HUMAN 60, and a fill at the end of six in ten of its four bars |
| 10 | WIDE | SCORPIO's C at 112, the whole band, wide and worn; WOW, WAH, PHASE, PAN |
| 11 | DUB | KENSHIN at 125: the jazz guitar and its break in echoes; PHASE, FLANGE, COMB, KILL |
| 12 | MASH | HERO at 180, every other bar another kit's groove (ROULETTE locked on), the ghost nearly all in; JAM, RING, CHOP, BUILD; nothing comes back (DRIFT 100), and every second bar may end in a short fill and another part |
| 13 | TAPE | SCORPIO's B at 119, the band in bends, brakes and scratches; WOW and FLANGE; a phrase of sixteen bars |
| 14 | GLITCH | the AMEN's C at 160: grains and crushed rolls; MARKOV, LIFE, FM, RING, CHOP, KILL; PATTERN 14 with DRIFT at 0: two bars the dice wrote once, the same at every PLAY |
| 15 | HALF | the AMEN at 84, half speed and an octave down; FUZZ and OCTAVE |
| 16 | BLANK | the AMEN with no ghost: yours to shape |

## The kits

Nine kits. A kit is one set of drums at one tempo: its grooves (two bars each) and its fill (one bar). Every
section is cut on its drum hits and brought to the same loudness, and each slice is marked kick, snare or hat, so
that when the ghost swaps one for another it still sounds like drumming. When the ghost cuts to another section it
stays inside the kit. With TIME at TAPE the pitch follows the tempo, as a record's would; at GRAIN the pitch stays.
Turning ALGORITHM changes the kit and leaves the tempo where it is.

| Kit | Played at | Grooves | Fill | What it is |
|---|---|---|---|---|
| AMEN | 165 | A B C | yes | three cuts of the Amen |
| THINK | 113 | A B | no | Lyn Collins, Think (About It): the drums with the tambourine and the shouts; FILL sends the ghost all in |
| HERO | 160 | A B C D | yes | a chip song (1UP Sample Pack, Hero) over a live break: bass, then keys, organ, synth chords; the chords move i, iv, v, i from A to D |
| SCORPIO | 119 | A B C | yes | Dennis Coffey, Scorpio: A the drums alone, then the congas, bass and guitar come in |
| RJPASIN | 170 | A B C D | yes | RJPasin's guitar over a rolling drum-and-bass break: rhythm guitar, the lead from C, an octave up at D |
| BUMP | 97 | A B C D | yes | a late-night bump on vinyl over the Roach Clip break: upright bass, piano, keys, trumpet, guitar; D goes up a fourth |
| FATED | 193 | A B C D | yes | PPEAK's game tune "fated encounter" over a jungle break |
| KENSHIN | 125 | A B C | yes | a jazz break under RJPasin's guitar loop "Kenshin", the chords i, iv, v; the fill builds back to A |
| APACHE | 116 | A B | no | the Incredible Bongo Band, Apache: the drums and the bongos; FILL sends the ghost all in |

The kits are the ones the repository's owner kept after listening to a hundred and eighteen, picked so that each
sounds like no other. A fill is a transition: the band plays into it. Each part is kept at the rate its own sound
needs (tools/prep_bank.py `rate=auto`): the lowest of 11,025 to 22,050 Hz at which it loses no more than -8.75 dB of
what the ear hears of it (its A-weighted energy: the ear hears 1 to 6 kHz best and the bass little), so the hats and
cymbals decide, not the bass. A dark record or a low-passed band costs half the room of a bright one, and nine kits
fit where seven did. The kits are matched in loudness (BS.1770, as heard on headphones and through a small speaker),
each moved as a whole so its build-up from A to D stays, and every part is coded with its noise shaped to sit under
the drums' loud bands.
No two grooves of a kit are near copies: prep_bank measures every pair (the bands, the chords two beats at a time, the
kinds of the slices) and names any that are. A scene saved by an earlier version plays the kit now in its place, and
FX held with SAVE held brings the factory scenes of this version.

Where each comes from: [bank/SOURCES.md](bank/SOURCES.md).

### Kit 10: YOURS

A tenth kit lives in a part of the FM-1's flash that no install touches, so it stays through updates and restarts.
Another firmware may keep its own things there (AFTERGLOW keeps its sound bank in the same place): one written over
the other leaves kit 10 empty, never broken, as its sums no longer match.
It comes two ways.

**RESAMPLE** (hold GLO). The tape's loop (REC: the bars just heard, with everything the ghost, the keys and the
effects did to them) is kept for good as the next groove of kit 10, TAPE: TAPE 1 is its groove A, TAPE 2 its B, and so
on to D. The sound plays on while it is written (a second or two). When there is no room, or there are four already,
the oldest gives way. Two bars of the loop are kept (all of it if it is one bar), from a bar's start, at the tape's
own rate, or half of it when a long loop would take more than half the room; brought to the kits' loudness; cut in
sixteen slices on the eighth notes, each marked kick, snare or hat as the bank's slices are, so the ghost cuts it as it cuts
the bank's kits. The room is 147 pieces of 1,024 samples: about 6.8 seconds at 22 kHz (two takes of two bars at 174,
or four at 11 kHz). A kit that came from a computer goes only on a second hold within four seconds (the first says
HOLD AGAIN). A loop with nothing on it is not kept (THE LOOP IS SILENT).

**From a computer.** The kit page (`fm1/tools/yours.html`, in Chrome or Edge, with the FM-1 on USB and PIKOVIBE
stopped) writes a kit over USB-MIDI. Drop WAV loops of one or two bars on it (cut at the bar line; it guesses the
bars and the tempo from the length, and either can be set): each becomes a groove (A to D) or a fill, cut on its
hits, marked kick, snare or hat, brought to the kits' loudness and coded as the bank is, at the highest rate at which
they all fit the 147 pieces (22,050, 16,000, 11,025 or 8,000 Hz; the page's own resampler takes them there, with
what would fold back 80 dB down or more). Hear plays each as the FM-1 will. The page says
what kit 10 holds, saves the kit as a .pvu file to send again later, and can take it off. A kit of a PIKOVIBE bank
goes in too: `tools/pvu.py pack bank.bin --kit N` makes the .pvu. Without a browser, `tools/yours_send.mjs` sends
a .pvu (or erases kit 10) from a command line with the page's own code, over any Web MIDI-style module for Node.
Once a kit has come whole, the FM-1 is on it: KIT is at 10 and TEMPO at the tempo the kit was played at, so PLAY
plays it as it was made (4.5; a 4.4 stays where it was: turn ALGORITHM to 10 and set TEMPO).

**Ready-made kits** (4.5). The page's second part starts with a library of kits made for kit 10, [`kits/`](kits):
DUSK (95, hip-hop), FLOOR (128, house), LIQUID and ROLLER (174, drum and bass). Each is a card. Hear plays the kit
in the browser as the FM-1 will, its highs rebuilt as the FM-1 rebuilds them; the letters change the groove at the
next bar and FILL plays the fill once. Use takes it as the kit to write. They are made as the firmware's own kits
are (`tools/kitlib.py`): every part at the rate its own sound needs, the rates chosen together so that the kit
fills the 147 pieces; as loud as the nine kits, and trimmed for the built-in speaker against them. A .pvu file
dropped on the page gets a card of its own. Opened from the disk the page has no library: it comes with the page
on the web.

**Kept on a computer** (4.5). The same page saves what the FM-1 holds, over the same cable, and the FM-1 may play
meanwhile: nothing on it changes. "Save kit 10 from the FM-1" makes a .pvu file that the page writes again, the takes
RESAMPLE made too, which cannot be made again (put back, they play as they were, and the next RESAMPLE starts a new
kit of takes). "Its grooves as WAV" gives each groove as the FM-1 holds it, at the kit's rate. "Save the scenes" keeps
the sixteen scenes as SAVE kept them in a .pvs file (a change not saved yet is not in it). Before the page writes
over a kit of takes or takes it off, it saves that kit first, unless you untick the box. `tools/yours_send.mjs read
OUT.pvu` and `scenes-read OUT.pvs` do the same from a command line, and `tools/pvu.py check` checks either file.

**Scenes put back** (4.5). The page's fifth part takes a .pvs file and puts its sixteen scenes in the place of all
sixteen on the FM-1 (it saves the ones there first, unless you untick the box). Stop the FM-1 first. It checks the
file as it checks its own scenes at power-on, so a file saved by an older PIKOVIBE goes in too, with what that
version did not have yet as a fresh scene has it; a file that is not whole, or one from a later PIKOVIBE, changes
nothing. Then the screen says SCENES FROM THE COMPUTER and the FM-1 is at the scene that was in hand when the file
was saved. TOUCH stays as the panel has it. It is the way back after FX and SAVE held (the factory's scenes), and
after another firmware has saved its own settings where PIKOVIBE keeps its scenes. `tools/yours_send.mjs
scenes-write IN.pvs` does the same from a command line.

A scene with KIT at 10 plays whatever YOURS holds; with none there it plays kit 9.

## MIDI

Notes play it too, over USB or the MIDI jack: 36 to 51 (C1 up) are the sixteen slices, with velocity; 60 to 70 (C4
up) are the eleven black keys. ALL NOTES OFF and ALL SOUND OFF (CC 123 and 120, what a DAW sends when it stops) let
go of everything a note holds. To a computer or a phone the FM-1 is also a USB sound card, so it can be recorded
with no other cable.

A MIDI clock is followed (SYNC, on as it starts; hold SEL to turn it off and on). The tempo comes from the clock's last
eight beats, timed where they landed, to the hundredth of a beat a minute (TEMPO shows it to the nearest whole one);
the steps are pulled gently to the clock's bar lines, counted from its START; START and CONTINUE start PIKOVIBE and
STOP stops it. When the clock stops for a second, TEMPO stays where the clock left it.

The tape and RESAMPLE work under a clock as they do without one. No clock's ticks are quite even, so the tempo read
from one moves by a hair at every beat: the tape keeps the bars it has heard through that, and its loop is as long
as the bars are at the tempo of the moment REC makes it. A clock that really changes tempo (enough to make the loop
a 64th of a second longer or shorter) starts the tape's bars again, as a turn of TEMPO does: REC just then says TAPE
ARMED, and the loop is on when the bars are in. A clock that stops, or SYNC switched off, hands the tempo back to
TEMPO's whole number, a hair from the clock's, and that starts them again too. So does, now and then, a rough
clock, one whose ticks land more than 4 ms off their time with BARS at 4 (8 ms at 2, 16 ms at 1): its loop comes
once the clock has held still for the bars, and fewer BARS help.

## What it does with the FM-1's chip

| The board has | PIKOVIBE uses it for |
|---|---|
| Key velocity and pressure, read from the key matrix with no change to the hardware (20 of the 27 keys) | Slices that answer how hard they are hit; eight effect keys that answer how hard they are leant on |
| A floating-point unit | The whole engine in floating point: interpolated tape speed, smooth filters, real saturation, forty-two effects, the top of each part rebuilt over its cut as it plays |
| Two processor cores | The reverb runs on the second core beside everything else (a unit whose second core fails plays on with one) |
| Memory that code can run from | What every block runs is copied there at power-on, so a block does not wait for the flash's cache: the longest takes 59 % of its time on an FM-1, where it took 73 % |
| Stereo output | WIDTH (each slice placed by its kind, in two bands), a ping-pong echo, a stereo comb and room, PAN, UNISON |
| The headphone jack's switch | Stereo on headphones. With the jack empty, the built-in speaker (which plays the left channel only, nothing under about 280 Hz, and peaks at 560-700 Hz) gets the sound in mono with a voice of its own: the bass it cannot play taken out, the peak halved, 7 dB more and a limiter near the top of MASTER, each groove and fill trimmed for it |
| Audio in blocks of 128 frames, half the usual | A key reaches the sound one block sooner |
| Flash that is read in place | The kits stay packed in the flash (695 KB of the megabyte) and are unpacked a piece at a time, so any slice of any section is ready at once and changing the kit or the section leaves no gap |

## Building and testing it

```
sh fm1/build.sh check     # the one-job-per-control check and the engine's bench tests: a C compiler, Python 3, numpy
sh fm1/build.sh host      # the whole firmware in fm1-base's simulator, played by the scripts in fm1/app/tests
sh fm1/build.sh rfm1      # the firmware for host apps, fm1/out/pikovibe-fm1-<version>.rfm1 (needs Emscripten, Node
                          # and Python 3 with Pillow)
sh fm1/build.sh           # the FM-1 package, fm1/out/pikovibe-fm1-<version>.fwsc (needs JieLi's toolchain, Linux)
```

`.github/workflows/fm1-build.yml` does all four on GitHub for every push that touches `fm1/` or the files the
`.rfm1` carries (`CREDITS.md`, `LICENSE`, `LICENSES/`).

- `tools/check_map.py` reads the control table and fails when a setting is listed twice, two settings share a knob,
  a button or a knob has no job or two, the firmware handles a button's action anywhere but in its one place, an
  effect or a setting of one is read by nothing, a name does not fit the screen, a factory scene asks for something
  the library or the bank does not have, or the tables above are out of step. It then breaks each rule on purpose and checks
  that it notices.
- `test/test_engine.py` plays scripts through the real engine and measures what comes out: that the sound is the
  groove at the place the playhead says (every groove of every kit, plain, played by hand, and with the ghost all
  in), that the groove underneath never loses its place, that a new section, a new kit and the fill land on the next
  eighth note in place and the fill ends on the bar line, that RESET gives the very samples of a fresh start, that every setting changes the sound and
  no two in the same way, that nothing clips, that the tape loop never drifts from the beat. For the library: that
  each of the forty-two effects changes the sound, stays within its level and lets go cleanly, that each of their
  hundred settings does something no other does, that a locked key sounds exactly as a held one, and that the
  ghost plays what is on the keys. For the part lock: that it is on for exactly its share of the beats, that more
  lock only adds beats, that each pattern plays twice at least, stays for good at DRIFT 0 and never comes back at
  100, that the same seed gives the same samples, and that KEEP holds it and RESET restarts it. For the pattern:
  that the ghost's and a rule's steps come round with a PHRASE of 2, 4, 8 and 16 bars at DRIFT 0, in pairs between
  and never at 100; that PATTERN names the dice whatever PLAY rolled; that HUMAN softens hits and changes none; that the ghost, after
  twelve bars of your cuts, jumps where you did and on the beats, and a numbered PATTERN not at all. For
  the fill that comes by itself: that it is on its bar and its part of the bar and nowhere else, as often as CHANCE
  says, and that THEN moves the groove. For the rules: that JAM, EUCLID and LIFE play step for step what the same rule
  written again in the test says, that the same dice give the same pattern, that the sound stays at the playhead and
  at the groove's level, that KEEP keeps them and that a part lock plays them on its beats only; that SWAP plays
  another kit's kicks on the kicks and nothing else of it (its snares on the snares, every hit for ALL), fewer the
  lighter it is leant on. `test/dicetest.c`
  holds the dice themselves to twenty promises.
- `app/tests/*.txt` press the simulated FM-1's buttons, keys and knobs and check what the firmware did, with
  screenshots and recordings.
- `tools/yours_check.mjs` holds the kit page's own code to `tools/pvu.py`, which writes kit 10's bytes as the FM-1
  checks them: a kit the page makes passes that check, its frames are pvu.py's byte for byte, and what Hear plays is
  what the engine decodes. Against a model of the FM-1's side it reads a kit and the scenes back whole: from a ring
  that starts anywhere, through answers lost on the way, a busy FM-1 and a take that lands meanwhile; and it puts
  scenes back, with every refusal said in words. The FM-1's own answers are held to the same frames in the simulator
  (`pvu.py hostscript` writes that script), and a take RESAMPLE made there is read back off the wire and checked as
  a kit. The kit library is held to its index (`tools/kitlib.py check`: each file's size and sum, the FM-1's own
  check, the kit the index describes); `yours_check.mjs` reads each kit with the page's code, holds what Hear
  rebuilds of its highs to the builder's figures within 1 dB, and writes it to the model FM-1 and reads it back.
  In the simulator each is sent as the page sends it (`kitlib.py hostscript` writes that script): it is then the
  kit in hand, at its tempo, and each groove and the fill play from the place the kit says.
  `pvu.py scenescript` writes the script that puts scenes back there: they are read back byte for byte, they
  are there after a restart, files as 3.1 and 3.3 kept them are grown, and each thing that must be refused (it
  plays, PLAY in between, a changed byte, another mark, a later version's, a store that fails, a take in between)
  leaves the scenes as they were.
- `test/random_player.py` hands the simulated FM-1 to forty players who press, hold, turn and play anything for half a
  minute, with a MIDI clock, a computer's kits (damaged ones too), headphones, a flash that refuses and the power gone at any
  moment. Then the hands are off. It fails when PLAY does not stop what plays, when anything sounds 15 seconds after STOP
  (whatever is locked), when PLAY is no music afterwards, when a saved scene is not there as it was after a power cut, and
  on a hang or a sanitizer's finding. A player who found something leaves a script that plays it again.
- `tools/demos.py OUTDIR` plays the sixteen scenes, every effect and the ghost through the engine by itself and
  writes them as WAV: what it sounds like, before anything is installed.
- `tools/emu_tap.js`, pasted into the FM-1 emulator's page, measures what any firmware sounds like there (level, tone,
  width, hits a bar, how much comes back two bars later), and `tools/compare.py` takes the same figures of the engine
  on the bench: PIKOVIBE beside CHOPPAH is in [DESIGN.md](DESIGN.md).
- `tools/hw_panel.js` plays a real FM-1 from a web page over USB (its buttons, keys, knobs and MASTER, and what its
  screen reader says), and `tools/hw_an.py` takes the same figures from a recording of the FM-1's own USB sound: the
  real unit beside the bench is in [DESIGN.md](DESIGN.md), "On the real FM-1".

How it is made, what was learned from the Pikocore, CHOPPAH and LOAF BREAKER sources, and how each part goes back to
the VIBE edition: [DESIGN.md](DESIGN.md).

## Licence and credits

MIT (the repository's `LICENSE`). Built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal
and [felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita, both MPL-2.0, fetched at pinned commits
when it is built; nothing of theirs is copied into this repository. The ghost's manner follows the open
[pikocore](https://github.com/schollz/pikocore) and [zeptocore](https://github.com/schollz/_core) firmwares by Zack
Scholl, read for how they decide and written anew. The effect library's list follows the punch-in effects of Teenage
Engineering's Pocket Operators and the effects catalogued in pestrela's
[DJ knowledge base](https://pestrela.github.io/dj_kb/effects/); every effect is written here from its description.
The dice and the rules owe their ideas to Mr-Roboto's [fm1-tangram](https://github.com/Mr-Roboto/fm1-tangram) (seeds
by lane, and a change that is heard twice before the next), to Vald Labs' [Vekte](https://valdlabs.com/) and Ravik
(the families of generators, density apart from chance), to the OXI One's stochastic modes and to Squarp's Hapax
(chance by the beat); the code is written here.
The kits are listed in [bank/SOURCES.md](bank/SOURCES.md).
The `.rfm1` carries its credits and the licence texts with it: the repository's `CREDITS.md` (these credits as
plain text, with the kit FATED's: "fated encounter" by PPEAK, CC BY 4.0) and fm1-base's credits; this repository's
`LICENSE` and what is in its `LICENSES/` (pikocore's notice); fm1-base's and felucca-bsp's licences; and Emscripten's
and musl's, whose runtime is compiled in. `test/rfm1_play.mjs` looks for each of them in the file.

## Changes in 4.5

- **ROLL has characters.** Hold ROLL and turn K3: where RAMP was there is CHAR, what the repeats do as they go.
  EVEN is the roll as it was. FADE and SWELL are RAMP's two ends, over sixteen repeats. SLOWS runs down, a rate
  slower every beat, and starts again after two bars; lean on the key and it holds its speed. SWING is long, short.
  GALLOP and 3-3-2 leave repeats out in those figures, and the one before rings on. PAIR takes turns with the slice
  a beat away: kick, snare, kick, snare. With DICE the pattern's dice write the figure, a bar at a time (which of
  every eight repeats sound; the first and the fifth always do), and with ANY they pick the character each time a
  roll begins: both are the same every time round, come back with RESET and change with NEW. Every character goes
  with every RATE and every BEND. The ghost's rolls have the key's character too: RUSH (scene 7) has ANY on its
  second roll, GLITCH (scene 14) DICE.
  A scene saved before 4.5 keeps what it had: RAMP to the left is FADE, RAMP at 0 EVEN, RAMP at 8 or more SWELL
  (FADE sits left of EVEN and SWELL at the far right for that). Only a RAMP of 1 to 7, a swell of a beat at most,
  now plays the character of that number.
- **Kit 10 and the scenes, kept on a computer.** The kit page has a fourth part, "Keep what the FM-1 holds": kit 10
  as a .pvu file it writes again (the takes RESAMPLE made too), its grooves as WAV, and the sixteen scenes as a .pvs
  file, read over USB while the FM-1 plays or stands. Before the page writes over a kit of takes, or takes it off,
  it saves that kit first. (The FM-1's side is one more message, READ; a 4.4 says so and the page's buttons stay
  grey.)
- **Scenes put back.** The page's fifth part puts a .pvs file's sixteen scenes back on the FM-1, stopped: the way
  back after the factory's scenes (FX and SAVE held) or after another firmware has saved over them. The FM-1
  checks the file as it checks its own scenes at power-on, so older versions' files go in and a damaged one changes
  nothing; TOUCH stays the panel's.
- **Ready-made kits for kit 10.** The kit page lists a library ([`kits/`](kits): DUSK, FLOOR, LIQUID, ROLLER): Hear
  plays one in the browser as the FM-1 will, Use takes it, Write puts it on the FM-1. They are made as the nine kits
  are, at the rates that fill kit 10's room, as loud as the nine. And a kit that has come from the computer is at
  once the kit in hand, at its own tempo: PLAY plays it as it was made. The page asks before it writes over takes
  it has not saved.
- **PIKOVIBE without an FM-1.** The firmware is also built as an `.rfm1` file for the RemoteFM1 app (an iPad, an
  iPhone, a Mac, or remotefm1.com in a browser): the same sources, compiled for the app instead of the chip
  ([Install](#install)). `fm1/build.sh rfm1` makes it, checks it against the format and plays it as a host app does
  (`test/rfm1_play.mjs`). Three things are the app's own there: the sound is the headphones' (stereo, without the
  FM-1 speaker's voicing), the dice roll anew at every PLAY as on the FM-1 (the simulator's stay the same every run,
  for its scripts), and the file carries the credits (`CREDITS.md`, new) and the licence texts.
- **The screen reader's words are 4.5's** (`app/words.tsv`, for the
  [FM-1 Screen Reader](https://github.com/charlesvestal/fm1-reader)): CHAR is said "character", VERB "reverb" and
  3-3-2 "three three two"; A and B are said as letters where A/B speaks, with a pause before what follows; a
  quarter triplet and HALF's speeds (a half, two thirds, three quarters, a quarter) are said as what they are; and
  VARY's and NEW's two lines are two sentences. The list was 3.1's.
- **A recording over USB without crackles.** The FM-1 keeps a block more in hand for the computer that records
  it. PIKOVIBE's busy scenes take about two thirds of a block's time, more than the recording's buffer was set for:
  its first seconds could crackle a few times (the FM-1's own outputs never did). The recording is 3 ms later for
  it. The development readout counts the times the buffer ran dry (`usb 1 dry 0` after `big 0 late 0`: a computer
  records, and none since power-on).
- A roll, a BOUNCE or a BUILD locked on from PLAY or RESET is on the bar's grid. It was a step off it: a roll in
  quarters or halves fell on the "and"s, eighth triplets a sixth of a beat off.
- **STOP is silence, whatever is locked.** A lock on ROLL, BOUNCE, BUILD or NOISE played on by itself after STOP, at full
  level, and a slice let go under a locked STOP, SCRATCH, STRETCH or HALF never ended. Such a lock rests now while the
  break stands and no slice is held. (Of 200 random players 19 left 4.4 sounding; of 2,000 none does now.)
- **The tape's loop is in step after PLAY and RESET**, whenever REC was pressed: it came back up to 3.7 beats out of step
  with the break unless REC had been pressed on the bar.
- **The tape makes its loop under a MIDI clock.** With a clock leading, REC only armed the tape (TAPE ARMED, never
  LOOP ON), so there was no loop and nothing for RESAMPLE: the tempo read from the clock moves by a hair at every
  beat, and each move started the tape's bars again. The loop's length now follows such moves, and only a real
  change of tempo starts the bars again. Found on an FM-1; it had been so since the clock came in 4.0, and the
  simulator's clock was perfectly even, so no test showed it (a script now plays a clock whose ticks are not).
- **RESAMPLE does not keep a silent loop** (REC with nothing playing): it was kept as a groove, brought up to the kits'
  loudness, and the oldest groove went for it. It says THE LOOP IS SILENT.
- Four of the factory's scenes use the effects of 4.3 and 4.4: SWAP in THINK (scene 2), ACCENT in SCORPIO (4), SUB
  locked on in RUSH (7), ROULETTE locked on in MASH (12). Scenes you have saved stay yours; FX and SAVE held bring
  the factory's.
- **A scene is all there from the step it lands on.** A SUB or ACCENT locked on in the scene missed the first kick
  it landed on, and the scene before's could sound once more there; and the scene's PATTERN took a block to arrive,
  so the first two bars after a scene landed, and after RESET, could be another pattern's.
- NEW asked while a VARY waits for the bar lands as the pattern it is (it landed varied once, and stayed so).
- ACCENT locked on is there from the first sample after PLAY and RESET: it eased in over that hit, and the first
  few milliseconds after PLAY were read as the step before the one. That held for every effect that moves in time
  (CHOP, PUMP, PAN, WAH, KILL's FLICK, RING's MELODY): each starts on the one now.
- SAVE held first and FX after it is the factory's scenes too, and only that: FX's own long hold came 40 ms later,
  turned PLAIN on and put the locks its press had let go over the factory's scene.
- The kit page: loops it leaves out (more than four grooves, more than two fills) no longer count when it picks
  the kit's rate, and it marks them.
- **What every block runs, runs from RAM.** The FM-1 reads its code from the flash through a 32 KB cache, and the
  engine's code for a block is larger than that: where a build's code happened to land in the flash decided how
  long its longest block took (1,933 us in 4.4, then 2,222 us and 2,119 us in two builds of 4.5, the same work in
  each). That code, 49 KB of it, is now copied to memory at power-on and runs there. On an FM-1, both builds in
  the same hour with the same script: the longest block takes 1,715 us (59 % of a block's time) where it took
  2,119 us (73 %), a block is a fifth shorter on average, and none takes over 2 ms where three did. Nothing you
  hear changes by it: it is the same code in another place, and the bench and the simulator give line for line
  what they gave. After an install the FM-1 was back in 27 seconds where it took 25
  ([DESIGN.md](DESIGN.md), "What every block runs, from RAM").
- **Room in the flash.** The code that runs from RAM and the start values are stored packed and unpacked at
  power-on (fm1-base's `boot_pack`), the manual's sentences' pointers are out of the FM-1's tables, and RESAMPLE's
  coder reads the same table of steps as the player. With this version's fixes in, ROLL's characters and the
  reading for a computer (400 bytes each), the scenes put back (200), the recording's deeper buffer (120) and the
  kit in hand after a write (80), about 3.3 KB of the 880,572 bytes the image may be were free, where 4.4 had
  1.2 KB; and the block's code, stored packed for RAM (above), takes 22 KB less of the flash than it did there:
  25 KB are free. Nothing you hear or press changes by it; the build prints
  what each function takes (`tools/size_report.py`), so the next feature's cost is seen before it is built.

## Changes in 4.4

- **Kit 10, YOURS** ([above](#kit-10-yours)): a kit of your own that stays in the FM-1's spare flash.
  **RESAMPLE** (hold GLO) keeps the tape's loop for good as a groove of kit 10, TAPE, while it plays on; the kit page
  writes a kit from a computer (a WAV loop, or a kit of a bank).
- **The ghost learns from you** ([the DICE page](#pages-k1-to-k4)): with PATTERN at NEW it picks up where you jump, when,
  and which black keys you use, and plays more like you the more you play. A numbered PATTERN does not change.
- **SWAP**, a new rule (hold a black key, turn SELECT one to the left of ROLL): a kit made of the parts of others, as
  on a drum machine's parts page. The groove plays on and its kicks (PART KICK), its snares (SNARE) or every hit (ALL)
  come from another kit, each from the nearest place that kit's groove plays one: KIT counts on from this one, GROOVE
  picks which of its grooves (SAME: the one with this groove's letter). Leaning lighter swaps fewer, by the dice.
- Every flash erase is now done in windows of about a millisecond with the sound on between them (fm1-base's sliced
  erase), so neither RESAMPLE nor SAVE stops the sound.
- Put right before release, from a review of 4.3 and 4.4:
  - Kit 10 taken away or made smaller while TRIPLET sounded: the triplet's next hits were read from no groove at all.
    Its cycle ends there now.
  - KEEP keeps what ROULETTE and SWAP took from other kits (it played this kit's own slices in their place).
  - SUB and ACCENT under a part lock, the ghost or KEEP act on the first step of the beat, not from the one after;
    ACCENT's HITS counts the right steps for KICKS and SNARES when LENGTH is under 16; SWAP's lighter swaps come
    round with the PHRASE; RESET ends SUB's tone and ACCENT's throw with every other tail.
  - A/B: a tap of SAVE keeps the dice that are on their way to the next bar (NEW's, or the other one's under KEEP),
    and waits for a VARY on its way (A/B AFTER THE BAR, or AFTER KEEP), which used to land on the one that came
    back. NEW and VARY are refused while a scene is on its way (DICE AFTER THE BAR). The unsaved mark stays
    through a switch.
  - Idle: a MIDI note could bring the idle ghost in at once instead of keeping it out, and PLAIN keeps it out now.
  - RESAMPLE: a take that starts ends a kit transfer from the computer that is under way (both write the same
    place); it is refused while a tape layer is being added (AFTER THE LAYER); REC does nothing to the loop while
    a take reads it; the warning before a computer's kit goes says HOLD AGAIN: and the kit's name.
  - A kit from the computer: STRETCH's SPRAY stays inside a section shorter than its reach, and a section that
    names a top the engine does not have, or marks outside the kit, is refused. A refused erase leaves the kit the
    flash still holds in force.
  - A scene that names kit 10 goes on naming it while there is none (a SAVE used to write kit 9 into every such
    scene); SECTION's light, its letter and the screen reader follow a kit 10 that has fewer grooves than before.
    FX and SAVE (the factory's scenes) end PLAIN as RESET does.
  - The kit page refuses a tempo outside 30 to 330 BPM, in a loop or in a .pvu file, which the FM-1 would refuse
    only after the old kit was gone. It brings loops to the kit's rate with a resampler of its own (a windowed sinc
    over 256 samples or more, read round the loop's seam): the top of a loop used to fold back into the kit, and a
    tone 1 kHz over half the kit's rate now comes out 90 dB down. A WAV, FLAC, Ogg or MP3 is read at its own rate,
    so the browser's resampler has no part in it.

## Changes in 4.3

- **A/B.** Tap SAVE and what plays is kept as A while you go on with B; each tap after it brings the other back on the
  next bar, as it was left: every setting, the keys' effects and locks, and the dice, so the ghost plays the same
  pattern it played then. The foot of the screen says which (SCENE 3 A). Holding SAVE still saves, and a hold is never
  a tap first. (After CHOPPAH's A/B compare.)
- **VARY and NEW for the dice** (LFO held). VARY rolls again the two bars that play and the part locks' beats, from
  the next bar, and leaves the rest of the pattern alone; NEW (LFO held on the DICE page) is another pattern from the
  next bar without stopping. The first of either keeps A, so a tap of SAVE is an undo. NEW while stopped is what the
  next PLAY plays.
- **ROULETTE**, a new rule (hold a black key, turn SELECT three to the left of ROLL): two breaks at once, turn and turn
  about. A bar of this one, then a bar of another kit's groove at the same place, and every EVERY bars (2 to 16) the
  wheel picks another. FROM NEAR takes grooves that play here within a fifth of their own tempo (the tape runs at the
  tempo, so a far one comes in higher or lower), ANY takes them all; SPLIT trades bars, half bars or beats. Leaning
  lighter lets some of the other's turns go by. PLAY, PATTERN and NEW turn the wheel.
- **ACCENT** (two to the left of ROLL): an accent lane over the two bars. HITS of the steps WHICH allows (any, as a
  pattern of the dice's, or the groove's kicks, its snares, the offbeat eighths), the dice ranking which first and the
  same each time round, thrown LOUD (up to 2.5 times as loud, the steps between a little softer), DARK (a filter
  throw) or into the ECHO, with ECHO's own settings. Leaning harder throws them harder.
- **SUB**, the library's last effect (one to the left of ROLL): a sine under every kick
  that starts, the break's own, a key's, the ghost's or a roll's repeat, as an 808 under the break. NOTE tunes it
  (E to D sharp, 41 to 78 Hz), LENGTH runs from a thump to a boom of a second, DROP from a plain sine to a long dive;
  leaning on the key makes it louder. It goes in under the colours, the echo and the room. On headphones or speakers:
  the FM-1's own speaker plays nothing that low.
- **Idle.** A minute with no touch while it plays (and no MIDI clock leading it, and not under PLAIN), the ghost comes
  in, at 60 at least; any key, button, knob or MIDI note gives it back. Stopped, it waits: it never starts a sound by itself.
- The speaker's voice takes less time (the same sound, bit for bit, as FMLOOP 2.2.1's).

## Changes in 4.2.1

The same PIKOVIBE as 4.2, sound for sound, built on fm1-base's newest code (a62027d, 13 Dec; it was 0a31f39 of
29 Nov), and with a fault mended that only a real FM-1 showed:

- **No late blocks at the end of HERO's bar.** Each of the three heads keeps eight pieces of 1,024 samples decoded.
  Until now a piece had one place among the eight, by its number, and a section 33 pieces long (HERO's) put its last
  piece and its first in the same place, so a head reading across the loop's end decoded both again for every sample:
  up to 33 pieces in one block, 4.8 ms of its 2.9, about once a bar (6 times in two minutes of the sixteen scenes, all
  on HERO). Now a piece goes in any of the eight, over the one read longest ago. The same samples are read, so the
  sound is the same; the rest of the time the heads are a little quicker too (the four points a sample reads are found
  once, not four times).

What the new fm1-base brings:

- **No hung notes from the TRS jack.** A byte coming in on the MIDI jack could be missed, so a last note-off or a Stop
  from a keyboard or a DAW was lost.
- **Installing over another firmware is safe.** Two different firmwares installed one after the other without a
  power-off could leave the FM-1 in the chip's update mode at its first start (the boot guard read the other build's
  words as its own count of failed starts).
- A USB recording no longer drops sound while the flash is written (SAVE of a scene).

And the development readout (`F0 7D 4C 47 F7` over USB MIDI, every fm1-base firmware answers it) now gives the
render's own time, so the load can be measured on a real FM-1 with nobody at its screen: `blk max 812 avg 640 of 2901
n 1723` (microseconds since the last readout: the longest block, the average, a block's budget, the blocks),
`over 0 cpu 22 two 1` (late blocks, the platform's load figure, the second core on), `kit 1 sect 0 run 1 spk 1`,
`big 0 late 0` (blocks over 2 ms and over 90 % of their time) and where the longest block's time went (`w beg .. hd
.. co .. mn ..`: the engine's start, the heads, the colours, the rest; `w job .. end .. out .. on2 ..`: the room or
the wait for the second core, the engine's end, the speaker and the output; `w trig .. step .. dec ..`: slices
started, steps and pieces of ADPCM decoded in it).

## Changes in 4.2

**The highs rebuilt.** Most parts are kept at 11,025 to 15,750 Hz to fit nine kits in the flash, so everything over
about half that rate was gone: the air of the hats and cymbals, 10 to 22 dB under the whole of each part but what makes
a break sound open. The engine now puts it back as it plays: noise over the part's cut (which moves with the speed the
tape is read at, so BEND and the tape tricks carry it along), under a ceiling as high as the recording went, shaped by
the level of the octave just under the cut, so it comes and goes with each hat and crash. Each slice has its own level
(three bits in a spare corner of its section's entry, so the bank is not a byte bigger), set by tools/prep_bank.py to
make the rebuilt top as loud as the recording's own top was in that slice, measured as the engine plays it, and the
bench holds the engine to those levels on every groove. A slice's top is the same noise every time it plays, as a recorded top
would be, so RESET, KEEP and the patterns repeat to the sample. Picked by ear, on an A/B of every kit.

**A voice for the built-in speaker.** Measured on a real FM-1 (a microphone 15 cm in front of it, the jack empty, against
its own USB sound): the speaker plays nothing useful under about 280 Hz (-22 dB at 300 Hz, -8 dB at 400), is level from
about 450 Hz with a bump of +9 dB at 560-700 Hz, and nothing limits it. A break's loudest part is its kick and bass,
under 300 Hz, so on the speaker most of the level went into sound nobody heard. With the jack empty (and no computer
recording the USB sound, which gets the sound as it is), the mono sound now goes through
[app/spk_voice.h](app/spk_voice.h):

- a high-pass at 270 Hz (4th order): what the speaker cannot play no longer uses up the room;
- -5 dB at 590 Hz: half the bump (all of it would cost level where the speaker is strongest);
- +7 dB, and a limiter that looks 1.45 ms ahead, so no sample is clipped and the drums keep their attack. The voice
  comes before MASTER, so the limiter is set by MASTER: it only takes what would clip at the output, which happens
  near the top of the pot. Short of it, the +7 dB and the trims come through whole and nothing pumps;
- each groove and fill's own trim for the speaker (-3.2 to +6 dB; bank.json `speaker_db` for each section): what the
  part loses through the speaker's curve against what the bank's parts usually lose is given back, so the speaker
  keeps the balance the headphones have. A jazz groove that is mostly upright bass (BUMP B) loses 14 LU there and a
  break with its cymbals 2. The kits, 2 LU apart on headphones, come out 1.8 LU apart through the speaker's curve
  (without the trims: 4 LU, and the grooves 13).

Checked on a real FM-1 with a microphone 15 cm from the speaker, every kit at its own tempo, at a third of MASTER:
4.2 is 2.9 LU (AMEN) to 8.7 LU (BUMP) louder than 4.1.1, the most where the speaker lost the most, and nothing is
limited at that volume. Through the speaker the kits are 2.9 LU apart (leaving out RJPASIN, whose takes varied by
2.7 LU), as in the USB recording (2.8); without the voice they were 8.9 apart. The speaker's curve predicted each
groove's loss within about 1 LU for most kits; where the microphone heard more, it decides (kits.txt `spk=`): BUMP's
A, 2.3 LU under in two rounds, gets 2 dB more, and RJPASIN's A, about 2 LU over, 2 dB less. The voice switches off for a USB recording, and the high-pass costs nothing that was heard.
Headphones and the USB sound do not change. The voice is one header with no platform calls, for the other firmwares
to copy.

## Changes in 4.1.1

Measured on a real FM-1 (12-10, a microphone at its speaker, the jack empty): the built-in speaker plays the left
channel only. With the jack empty the sound is now folded to mono, each side (L + R) / 2, gliding over a few ms when a
plug goes in or out, so whatever sits to the right (PAN, the echo's right taps, UNISON's copies, a hat placed wide) is
no longer lost or quieter on the speaker. Headphones keep the stereo. (4.1 gave the speaker a third of WIDTH, which on
one channel only tilted the hits' levels by where they stood.)

## Changes in 4.1

From an outside review of the sound (12-10):

- **Stereo by kind.** Each slice sits between the speakers by what it is, in two bands split at 2 kHz: a kick's body in
  the middle with the hats over it a little to one side, a snare's crack off to one side (beat 2 and beat 4 opposite),
  hats and rests wide, eighth by eighth; the ghost's cuts and a roll's repeats swing body and all. The slices used to
  carry the whole mix, so 4.0 was close to mono (sides 19 dB under the middle even at WIDTH 100). The two sides always
  add up to the mono sound, so nothing is lost on a speaker that plays both. The FM-1 reads its headphone jack: on the
  speaker, which may play one side only, the spread is a third of WIDTH's.
- **The kits match in loudness.** Kits were 3.1 LU apart on headphones and 7.4 LU on a small speaker (the bass-heavy
  ones lost most); now 2.0 and 2.6. Each kit moves as a whole (AMEN -2.9 dB to APACHE +2.1 dB), so A to D still
  builds.
- **The rates go by ear.** A part's rate is chosen by what it loses of its A-weighted energy, not of its energy, which
  the bass decides. The parts that lost most of their top (RJPASIN A to D, BUMP A, KENSHIN: up to 28 % of what the ear
  hears) now lose at most 13 %; bright parts that had room to spare give it back. 21 parts are kept at 11,025 Hz
  instead of 26, and the bank is 8 KB smaller (695 KB).
- **Quieter coding.** The ADPCM encoder searches 8 paths at a time for the codes whose error, weighed by the part's own
  spectrum, is least, so the noise sits under the drums' loud bands. Measured against the same parts coded the old
  way: the share of the sound where the noise rises over the masking threshold drops from 7.2 % to 2.5 % (median of
  the 36 parts), and the noise above 2 kHz is 1.3 dB lower. The firmware decodes it as before.
- **The status line is the hint's.** KEY and CPU are gone from the corner; CPU, LAG and OVER show only when they are
  news.

## Changes in 4.0.1

Found by running 4.0 on the FM-1's chip in the emulator, driven by the remote panel:

- FX held for PLAIN let every lock go first (FX's press is its tap). The hold now puts the locks back as they were,
  and the scene's SAVE mark too; a tap of FX still lets them go.
- After SEQ held, the screen said KEEP THE LAST 2 BARS over KEEP 4 BARS. It says the bars KEEP really holds.

## Changes in 4.0

- **Every effect has three settings, and each is heard.** The eleven effects that had a DEPTH or MIX knob doing what
  pressure does got a setting with a job of its own instead, and every effect that had fewer than three got the rest.
  Some of them: TRIPLET plays 1/8T, 1/16T or 1/4T with an ACCENT; HALF slows to 1/2, 2/3, 3/4 or 1/4, by tape or
  grain; STOP can THEN rewind or spin up AGAIN; REVERSE has a LENGTH, a SWELL and ODDS; SWEEP is a low-pass, a
  high-pass, a band or a notch; KILL takes the lows, the mids, the highs or all of it, held or FLICKed in time; RING
  has four waves and a MELODY; UNISON has 2, 4 or 6 voices; OCTAVE adds a SECOND voice (a chord) and can CLIMB; CHOP
  has RHYTHMs; PUMP has four CURVEs (DIP, BREATH, HOLD, BACK) and can duck under the KICKS that really play; PAN can
  turn its far side dark (SHADE) or jump with the HITS; NOISE is hiss, crackle, bursts on the backbeat or a riser,
  and can RIDE the hits; ECHO goes from one slap to nearly for ever, its TONE on every repeat; VERB can be GATED;
  RADIO's GRIT drops the station in and out; MARKOV can learn from the whole KIT. The test in `test/test_engine.py`
  turns every setting of every effect to its far end and checks that the difference is heard.
- **FX held: PLAIN.** The ghost goes quiet and KEEP lets go; every knob stays where it is. Held again, or GHOST
  turned, and the ghost is back. (HOME held is still RESET, the scene as saved.)
- **SEQ held: KEEP four bars**, held again eight, then two again: the bars up to the press of SEQ.
- **SEL held: SYNC**, and the FM-1 follows a MIDI clock: its tempo, its bar lines, its START and STOP.
- **A picture for every effect** in the header while it sounds, moving in time; drumsticks for the fill; a light
  across the groove when a scene lands.
- **Nine kits.** KENSHIN (a jazz break with RJPasin's guitar through i, iv, v at 125) and APACHE (the break with its
  bongos at 116) join; HERO and BUMP move through chords from groove to groove; SCORPIO's near copy is gone. Each
  part is kept at the rate its own sound needs, so nine fit where seven did.
- **PUMP's quick rates stutter**: at 1/8 and 1/16 the dip takes more of its step.

## Changes in 3.6.1 (the QA pass)

3.6's kits and scenes, unchanged; what a player could trip over is mended:

- After an update that did not go through (the installer stopped, the wrong file), the sound came back at once
  instead of staying silent until the FM-1 was switched off and on.
- SAVE held just after PRESET was turned while playing (the next scene waits for the bar) says SAVE AFTER THE BAR
  and writes nothing; it used to write the last scene's settings over the next one.
- WOW and FM fade out with the key instead of jumping back to full depth for a moment (a click and a lurch).
- BEND at a slow GLIDE gets all the way back to the tape's own speed.
- A MIDI note let go while a finger holds the same black key is let go; ALL NOTES OFF is obeyed.
- A save the flash refuses leaves every scene as the store has it (a failed factory restore no longer leaves the
  factory scenes in memory for the next save to write over yours).
- On a kit with no fill (THINK), a quick tap of ARP between two steps is heard.
- Reads one past the end of the sine table and of the delay lines (FM, COMB, ECHO) are gone.

