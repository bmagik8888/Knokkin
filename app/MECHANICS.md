# How the original works (and what this rebuild copies)

Source: the original plug-in (a JUCE VST3, version 0.2.2). Its screen is a web page embedded in the
program (index.html, read as text from the file) and its sound engine is native code, read with Ghidra.
Everything below is written in our own words and our own code; nothing is pasted.

## Parameters (table at 0x1806126f0, 56 bytes per row: id, name, min, max, default, centre, format)

| id     | shown as | range      | default | format  |
|--------|----------|------------|---------|---------|
| train  | Train    | 0..17      | 0       | choice of 18 808 sounds |
| stops  | Density  | 0..100     | 40      | percent |
| slide  | Slide    | 0..100     | 0       | percent |
| tail   | Tail     | 0..100     | 100     | percent (hidden on the face) |
| drive  | Drive    | 0..100     | 0       | percent |
| volume | Volume   | -24..+6 dB | 0       | decibels (hidden on the face) |
| rolls  | Rolls    | 0..100     | 30      | percent |

Face shows ROLLS, SLIDE, [NEW LINE die], DRIVE, DENSITY; the 808 picker top left; SAVE MIDI top right.
Window: face laid out at 760 x 470, native window 1.5x (uiWidth default 1140, clamp 760..2280; 0x1803a1f40).

## Line writer (the page's "gen" script)

- Grid: 96 ticks per bar (a 16th = 6 ticks). Notes live in MIDI 22..40 (A#0..E2); roots from C1 (24),
  A#/B may drop to A#0/B0.
- Loop length snaps to 1, 2, 4 or 8 bars: 2^round(log2(seconds*bpm/240)), max 8.
- BPM and key are read from the file name ("... 140 BPM F Min.wav") when present.
- Key: the diatonic set that best covers the chroma (in-set +1, out-of-set -1.4), tonic = relative minor
  unless the bass clearly lives elsewhere. One triad per beat, scored root 1, third .6, fifth .8, bass 3.5,
  prior .5; a change costs .3 on a bar line, .6 mid-bar, 1 on beats 2/4 (Viterbi).
- fast = clamp((bpm-100)/24, 0, 1).
- Hits per bar target = 1 + 8*(density/100)^2 + 0.9*(1-fast).
- Roll chance = rolls/100. Slide chance = (slide/100)^2.6, halved under 120 BPM.
- Phrase of 8 bars: A B A C A B A D. A starts on the one; B sometimes empty, sometimes = A; C is a roll
  bar on the rolls knob, else B again half the time; D is busier (+2 hits), a roll at rolls*1.5.
- Template weight: exp(-|hits - target - nudge| / 1.1); a roll template adds 3 to the nudge.
- Every stop is its chord's root; a roll keeps its pitch; the phrase end may jump an octave (20% chance).
- Slides: into a change from a stop within an 8th (p*0.7), a pickup an 8th before a change (p*0.5),
  or between close stops of different pitch (p*0.3).
- Every stop holds to the next one (wrapping), max 255 ticks.
- Seeded RNG (mulberry32): same seed + knobs + loop = same line. NEW LINE draws a new seed.
- MIDI: format 0, 96 PPQ (4 MIDI ticks per grid tick), channel 1, velocity 100, tempo meta; a note into a
  slide overlaps the next by 2 MIDI ticks, otherwise ends 2 ticks early.

## Engine (render 0x180530410, trigger 0x1805313c0, voice 0x180531670, shaper 0x1805319c0, prepare 0x180530170)

- Samples per tick = sr * 60 / bpm / 24 (bpm defaults to 140 when unknown).
- Each sample is played pitched: rate = 2^((note - root)/12) * sampleRate/sr, root about 24 (C1)
  per sound (table 0x1806dea80, 23.96..24.44), cubic (Hermite) interpolation.
- Two voices: a new stop moves the sounding voice to the second slot (released) and starts fresh.
- Slide: if the stop is flagged slide and the voice is still above 0.05, the pitch glides instead:
  per-sample coefficient 1 - exp(-1/(tau*sr)), tau = (slide*0.25/100 + 0.03)/3 s.
- Release: 1 - exp(-1/(0.006*sr)) per sample (6 ms) once the hold ends; voice dies under 1e-4.
- Click guard fade 1 ms (sr*0.001 samples).
- Tail: t = tail/100; if t^8 < 1, tau = 3t^2/(1 - t^8) + 0.06 s, gain *= exp(-1/(tau*sr)) each sample;
  at 100 the sample plays as recorded.
- Drive: d = drive/100; pre = 1 + 5d; post = 0.4/pre + 0.6; mix = min(10d, 1).
  out = (tanh(x*pre)*post - x)*mix + x, tanh computed with first-order anti-aliasing (log cosh).
- Volume: gain = 10^(volume/20). Parameter changes are smoothed with a 10 ms one-pole.
- Mono output sums both channels * 0.5.

## Our own content (the original's is the vendor's)

- The 18 808 recordings are replaced with 18 synthesized 808s (sine body with a pitch drop, harmonic
  "grit", a click), with our own names.
- Your own 808s: "+ ADD YOUR 808…" in the 808 list, or a WAV dropped on the 808 box, adds it to the list
  (remembered in %APPDATA%\Subline\my808s.txt; right-click removes it). Each is trimmed of leading silence,
  levelled to a 0.82 peak and tuned by ear: normalised autocorrelation (25..130 Hz) over 250 ms starting
  150 ms after its peak, the shortest clear peak within 85% of the best, refined between samples. That
  pitch becomes its root, so the engine plays the line's notes in tune (same as the original's per-sound
  root table). Our own feature; the original ships a fixed set of 18.
- CAPTURE (our own; the original listens to the DAW instead): records what the computer plays (WASAPI
  loopback of the default output, shared mode, up to 30 s; silence filled in once sound has started), then
  finds the tempo (onset envelope in 10 ms hops, autocorrelation at 1/2/4 beats over 70..180 BPM, folded into
  85..170), the beat grid (comb over phases), and the bar line (of the four beats, the one where the heard
  chords change most), and analyses from there as a loop. Tested on made-up recordings starting mid-bar:
  120 and 140 BPM found, bar lines within 15 ms.
- The learned rhythm templates are replaced with our own small set of one-bar rhythms in the same
  shape (role 1/2/4, roll or not, hit list).
- Bar locks: a locked bar keeps its notes through NEW LINE and through knob rewrites (the original's face has a
  padlock under every bar; index.html drawMap/locks). Our padlocks sit at each bar's top right.
- The standalone app has its own transport (PLAY/STOP, BPM) because there is no DAW.

## Themes (our own; the original ships one look)

- The original has a single dark face: background `#050506`, panel `#0e0f12`, text `#dbdcde`, dim `#94959f`,
  accent `#ff3030`. Its page carries no theme list (string search finds no "holiday", "cartoon" or theme bank).
- This rebuild has 160 skins in 13 families: Holidays (24), Cartoon (14), Sports (14), Nature (12), Space (12),
  Retro (12), Urban (12), Food (10), Elements (10), Studio (11), Music (10), Gaming (8) and Hood Cars (11).
  Round 7 added 44; the house skin "Redline" (charcoal `#050506`, red `#ff3030`, brass `#e8c48a`) was added
  after the reference's dark red face and is the first-run look.
- RANDOM (the die button in the theme bank, or the R key there) wears any skin from the whole bank and turns
  the bank to its page; SHUFFLE stays inside the family being shown.
- Each skin is a palette (background, two inks, accent, second accent, light/dark) plus one of 35 quiet
  backdrop motifs drawn from simple shapes. Text, panels, edges and knobs are derived from the background and
  accent, so every skin stays legible; light skins switch the deck labels and the page scrim to their light
  variants. Theme choice is remembered in `%APPDATA%\EightFoldAudio\theme.txt`.
- No vendor artwork, logo or audio is used; the motifs are plain circles, stars, leaves, waves and so on.

## Name and signature (our own)

- The app is now called OBSIDIAN by EightFold Audio. The 8FA badge is drawn from lines: a hexagon in the
  theme's two accents, an 8 made of two stacked rings, F and A as strokes, and an underline. It sits left of
  the name in the header and is the window icon. The skin formerly called "OCHO Signature" is "8FA Signature"
  (a saved choice under the old name is carried over).

## Piano roll (our own; the original has none)

- The original's binary has no editing tools: a search for quantize, velocity, legato, arpeggio and snap finds
  only library text (JPEG quantization, JUCE MIDI controller names, JUCE sampler velocity ranges;
  evidence ev_c8f2294d...). Every rule below is our design, in the manner of a DAW piano roll.
- Notes: start and length on the 96-tick bar, pitch C0..C8 (12..108), velocity 1..127, pan -100..100,
  fine pitch -100..100 cents, slide, mute, one of 16 colours. Chords are allowed.
- Playback: the lowest note of each stack is the 808 line (glide and slides as before); the other notes play on
  7 chord voices at 0.8 gain. Each note stops at its own length (release as set on the Dragon page). Pan is
  applied per voice (gain min(1, 1-pan) left, min(1, 1+pan) right); fine pitch adds cents to the note.
- Tools: draw (P), paint (B), select (E), slice (C), erase (D), mute (T). Right-click erases with any tool.
  Shift-click toggles a slide; Ctrl-click adds to the selection; the right edge of a note resizes it; ALT
  turns snap off while held. New notes take the last length used (default a 1/16).
- Snap: none, 1/32, 1/16 triplet, 1/16, 1/8 triplet, 1/8, 1/4, 1/2, bar (3, 4, 6, 8, 12, 24, 48, 96 ticks).
- Chord stamps: off, octave, power, major, minor, sus2, sus4, dim, aug, maj7, min7, dom7, min9, add9.
- Operations (on the selection, or every note when none is selected): quantize (start and end to the snap),
  chop (into snap-length pieces), glue (same pitch, touching or overlapping), legato (each note to the next
  start; the last to its bar's end), arpeggiate (a stack becomes upward steps of one snap), strum (stack offset
  2 ticks per note, ends kept), flip in time, flip in pitch, humanize (velocity ±16, timing ±1 tick),
  to key (out-of-key notes down a semitone), duplicate (after itself, rounded up to a beat), slide on/off,
  halve and double length, select all, clear, new line.
- Keys: Delete, Ctrl+A, Ctrl+D, Ctrl+C/X/V (paste at the pointer), Ctrl+B duplicate, Ctrl+Q quantize,
  Ctrl+L legato, Ctrl+G glue, Ctrl+U chop, Ctrl+Z undo, Ctrl+Y or Ctrl+Shift+Z redo, arrows transpose
  (Shift/Ctrl for an octave) and nudge (Shift for a bar), S slide, M mute, +/- zoom.
- Lane under the grid: velocity, pan or fine pitch; drag to draw values, right-click resets. Wheel scrolls,
  Shift+wheel scrolls in time, Ctrl+wheel zooms time, Ctrl+Shift+wheel zooms rows, Alt+wheel sets velocity.
  The ruler starts playback from where you click. KEY ROWS lights the key's notes; CHORDS lights the loop's
  chord tones beat by beat.
- MIDI export from an edited line writes every unmuted note with its own length and velocity.
- Scale chooser (round 8, our own list from common theory; the person asked for "all the scales in FL Studio";
  FL Studio itself was not available to study here, so the list is the usual DAW scale-highlighting set and is
  marked estimated): chromatic, major, minor, harmonic minor, melodic minor, major/minor pentatonic, blues,
  major blues, dorian, phrygian, lydian, mixolydian, locrian, phrygian dominant, whole tone, diminished (W-H and
  H-W), major and dominant bebop, arabic, hungarian minor, neapolitan major/minor, enigmatic, persian,
  in sen, hirajoshi, egyptian, spanish 8-tone (30). Any of 12 roots; default follows the loop's key.
- The scale lights its rows and keys (root strongest, out-of-scale rows dimmed). IN SCALE moves drawn, painted,
  stamped and dragged notes to the nearest scale note (ties go down); arrow keys then step by scale degree
  (Shift/Ctrl still move an octave). TO SCALE moves existing notes to the nearest scale note.

## Sounds (round 8)

- The list is split into tabs: 808s (40: the 24 before plus 16 new), BASS (32: synths, subs and plucks, 16 new)
  and YOURS (the person's WAVs). The arrows and the wheel step only through sounds of the same kind; the header
  shows which list and the position, e.g. "808s · 3 OF 40". All stock sounds are synthesized here from numbers.

## Trunk car (round 9, our own drawing)

- The deck's centre is no longer the die: an original vector drawing of a lifted full-size sedan seen from the
  rear three-quarters, trunk popped with two subwoofers, tweeters and a neon-lit lid carrying two 6x9s and the
  8FA mark. Click the car for a NEW LINE (what the die did). The paint is the skin's accent as candy paint.
- The subs push out with the engine's output level (Engine.Meter: peak follower, ~150 ms fall); tail lights,
  trunk light and neon brighten with it; the body rocks up to 1.4 units; the rims spin while it plays.
- BODY cycles the street styles this look comes from: BOX (square full-size), BUBBLE (rounded 90s), DONK (early
  70s, long hood, big chrome), GLASSHOUSE (tall roof, big glass), SLAB (candy, pop trunk, wire "elbow" rims that
  poke out). RIMS cycles 22, 24, 26, 28 and 30 inches; bigger rims lift the body. Default BOX on 28s; the choice
  is kept in %APPDATA%\EightFoldAudio\car.txt. A "Hood Cars" skin family (10) joins the theme bank.
- The Bass Dragon page is renamed BASS DESIGNER (header button DESIGNER): the left side is the LINE WRITER, the
  right the TONE SHAPER, then the FX RACK; the DRAGON knob is now GROWL (same engine stage). The TONE SHAPER
  exposes the full four-stage amp envelope: ATTACK 0..200 ms (default 0), DECAY 1..2000 ms (default 300),
  SUSTAIN 0..100 % (default 100) and RELEASE 1..400 ms (default 6, the original's release). Decay and sustain
  feed the same amp stage as the engine's existing decay/sustain coefficients (Engine.cs). These four values
  are settings from the person's Bass Dragon screens, not measurements of Bayse.

## Rendered car and new face (round 10, our own)

- The main face now follows the layout of the person's other mock-up: the car large across the top (a studio
  photo look), a control strip below with the four knobs, the line with bar locks, NEW LINE, EDIT IN PIANO ROLL
  and an 808 scope (the loaded sound's first 120 ms and its root frequency).
- The car is rendered in 3D by our own small ray-marcher (CarRender.cs): rounded solids for body, cabin,
  wheel arches, trunk well, open lid (68 degrees), sub box, bumpers, frame and axles, wheels with tyres, lips,
  spokes and caps per rim design; a soft key light with soft shadows, contact shadows, ambient occlusion, a
  cyclorama backdrop tinted by the skin, and clear-coat paint, chrome, tinted glass and rubber materials. Two
  samples per pixel, a filmic curve and gamma. It renders on a background thread (about 2-3 s) when the body,
  rims, skin or window size change; sub cones, lid neon, 6x9s, tail-light glow and the plate are drawn over it
  each frame through the same camera so they pump with the 808.
- Bodies: BOX, BUBBLE, DONK, GLASSHOUSE, SLAB and VIC (a late-90s full-size sedan in the Crown Victoria mould:
  round body, big rear glass, body-colour bumpers, full-width tail lamp). The model name is not printed in the app.

## The car is the plugin (round 11, our own)

- The car fills the top of the window; a glass panel with the knobs, the line, NEW LINE and EDIT overlaps its
  bottom, and a row under it shows the line's notes with their frequencies (A4 = 440 Hz, equal temperament),
  an 808 scope and the skin being worn (after the layout in the person's other mock-up).
- The car's parts are controls (a ring and a label on each part): the subs open the 808 BANK, the lid opens the
  THEMES, the open door's speaker panel opens the DESIGNER, the near rear wheel changes the RIMS, the side
  changes the BODY, the tail lights PLAY/STOP, the hood writes a NEW LINE. The lid's underside is an LED screen
  that plays the line with a playhead; the door panel has two mids and a tweeter that move with the 808.
- More real: the driver's door is open on its front hinge (66 degrees) and the cabin is hollow, with seats, dash
  and steering wheel; the floor is polished and reflects the car; the trunk has white LEDs and a coloured wash.
  A rough render shows in a moment and the finished one replaces it (about 10 s, then cached).
- The 808 bank is a full page with a card (the car, the sound's root, frequency and length, its scope) and WEAR
  IT; clicking a sound plays it. The theme bank's cards show the car rendered in each skin's paint. The designer,
  themes and pickers have the car dimmed behind them.

## Bass Dragon study (a different Unison Audio plug-in, not part of Bayse)

- The original binary contains no "unison" or "dragon" text and its engine has exactly two sample voices
  (functions 0x180531670 and 0x180530410, already documented above). Bass Dragon is therefore treated as a
  separate product whose feature list is read from the 42 supplied sales-page and UI screenshots, and
  re-implemented here in our own code. No vendor audio, presets or graphics are copied.
- Feature list from the pages: 30 genre families plus a fusion setting; a key; a 4- or 8-bar line; one-button
  generation; legato/glide; FM; a resonant filter; amplitude ADSR; swing; and a nine-slot FX rack.
- Genre table (our own numbers, 31 rows): each genre carries a four-bar degree progression, its chord
  qualities, a density multiplier, a roll multiplier, a slide multiplier, a swing default and an optional
  register offset. The writer multiplies its target hits, roll chance and slide chance by these, and
  GENERATE writes a stock progression in the chosen key and length.
- Unison stack (our own): 1 to 8 copies of the sample per note, spread evenly from -detune/2 to +detune/2
  cents, each panned across a stereo arc by the spread amount, gain scaled by 1/sqrt(n) and a level trim
  (0.6 + 0.4*level/100). Unison = 1 is exactly the original's single read head per voice.
- Dragon stage (our own): a sub-octave sine under the voice, a slow 18..62 Hz growl oscillator driven by the
  DRAGON knob, and a tanh fold with gain 1 + 2.4*dragon/100; the folded signal is mixed back 60% at full
  dragon. Values are settings, not measurements of the vendor plug-in.

## The photographic stage (round 13)

- Source: the person's own OX8 design hand-off in `%USERPROFILE%\Mock-up Desigins` — `OX8-BRIEF.md`
  section 2 and its renders (`assets/doors.jpg`, `assets/cars/*.jpg`, `assets/candy.jpg`, `assets/hero.jpg`),
  all 1568 x 672. The brief says the stage is "a real render, not vector art"; those renders are copied into
  `app/assets/` (the app's own build output) and used as the car. No vendor (Cymatics) image is used.
- Nine bodies share the same pose/hardware and differ by paint: BOX SEDAN (own hue 178), BOAT TAIL 16,
  FASTBACK 288, MUSCLE SEDAN 356, CONVERTIBLE 76, WIDEBODY 52, DONK 316, WAGON 34, TRUCK 190. A skin wears the
  body whose own hue is nearest its paint hue (circular distance); paints with saturation under 0.22 keep the
  BOX SEDAN. Candy/cartoon skins wear `candy.jpg`. (brief section 2)
- Grading a photograph (brief section 2): `shift = clamp(((paintHue - bodyHue + 540) mod 360) - 180, -42, 42)`;
  saturation and brightness follow the paint's HSL. This rebuild applies `sat = 0.72 + 0.55*paintSat`,
  `bri = 0.98 + 0.26*paintLight` and contrast 1.14 (the brief's 0.62+0.72/0.66+0.62/1.18 are tuned for its
  CSS stack; these are adapted, hence estimated), turns only the hue in HSL, and caches the result per body,
  paint and size. The PAINT control adds a manual -60..60 degree turn on top (our addition, estimated).
- Layout: the photograph is fitted whole and centred in the 746 x 300 stage under the header, with the glass
  deck overlapping its bottom edge (brief section 1). The car's parts keep their roles as controls, anchored by
  fractions measured on `doors.jpg`: subs .29/.455, lid .175/.255, door pod .775/.63, rear wheel .60/.80,
  body .46/.385, tail .335/.53, front .93/.60. Those fractions are ours (estimated) since the renders share
  one framing.
- Only the parts that must move are drawn over the photo: two soft accent glows on the sub cones and a red bloom
  on the tail lamps, both scaled by the 808 level (0.05..0.22 alpha). No flat speaker artwork is overlaid, so the
  photograph stays photographic.
- The sheets (themes, designer, banks) sit over `hero.jpg`, the night-street render of the same car, graded to
  the skin and dimmed 78%. Theme cards and the 808 card grade a small copy of the render, which is why a page of
  24 cards paints without a stall. All of these numbers are in mechanics.json under the `stage` group.

## Scenes, the cut-out car and the trunk rattle (round 14)

- The person asked for a different background behind the car per skin ("the hood, the club, Walmart, driving on
  the road") and for the trunk to rattle while the 808 plays. Unity and Unreal are not installed on this
  machine (`C:\Program Files\Unity` and `C:\Program Files\Epic Games` do not exist), so the scenes are drawn by
  the app with GDI+ from gradients, silhouettes and lights; no shop logo, brand art or vendor image is used.
- Five scenes (`app/Scenes.cs`): THE HOOD (a block at dusk: houses, porch lights, lamps, trees, puddles), THE
  CLUB (beams, speaker stacks, a floor crowd and close silhouettes at the lens), WALMART LOT (a generic
  big-box facade with a cool lit sign band, window bays, poles, parking lines and far cars), THE ROAD (a sunset
  highway: hills, treeline, poles, lane lines, speed streaks) and STUDIO (the clean backdrop the car was shot
  in). A skin picks its scene by family: Hood Cars and most Urban skins the hood, Music/Gaming the club,
  Sports/Food and store-like Urban skins the lot, Retro/Nature/Space the road, Cartoon/Elements/Studio the
  studio, Holidays the hood. A pick made with the SCENE control is remembered per skin in
  `%APPDATA%\EightFoldAudio\scenes.txt` (our design).
- The car leaves its studio backdrop: `Stage.MaskOf` walks in from every border of the 1568x672 render and
  removes the smooth teal gradient it can reach with a colour-continuity threshold of 10 (sum of absolute RGB
  steps), then a disk-3 opening (one erode and one dilate) rubs off the floor reflection wisps and only the
  largest 4-connected piece is kept; that mask is cached per file. `Stage.CarCut` draws the car, scales the
  mask with the same cover transform, feathers the alpha and re-paints the body: where a pixel's own hue is within
  about 70 degrees of the render's paint hue (and it has some colour) it turns toward the skin's hue, so a teal
  render can wear red paint while its tan interior, chrome and glass keep their own colour; for colourless skins
  the old silver grade is kept. A scene cast is then mixed in the shadows (hood warm 22%, club magenta 30%, lot
  cool 20%, road amber 26%; studio none). The mask, the paint weighting and the cast are our design, estimated
  from the renders.
- `Hero` paints the scene first, then the car over it at 90% of the stage height (leaving a strip of ground
  under the tyres) and 1.2% down from the top; the scene carries the contact shadow under the car, so the car
  sits on the ground rather than floating.
- Trunk rattle: while the engine plays (`Level` = engine meter, or 0.6 while a screenshot is drawn) the car is
  drawn in 40 horizontal bands. Band displacement is `0.0046*stageWidth*(0.35+level)` scaled by a rear weight
  (1.25 - 0.9*row, clamped 0.30..1), so the rear/lid area moves most; a ghost of the trunk-lid rectangle
  (x .10..0.43, y .00..0.34 of the car, alpha 0.38) swings by 2.1x that amount, and rattle arcs plus dust
  specks leave the seal (alpha 0.10..0.38 with level). The amount is our design, tuned so the car still reads
  as a photograph in a still frame.
- Scene life: THE ROAD and THE HOOD draw a tail-light bloom; THE CLUB adds dark head/shoulder silhouettes along
  the bottom edge in front of the car, swaying with the level. The scene chip at the stage's top right cycles
  the five scenes and writes the skin's pick.
- NEW LINE and GENERATE now roll the four knobs (ROLLS 18..76% x genre roll, SLIDE 0..46% x genre slide, DRIVE
  0..58% x (0.55 + 0.55 x genre density), DENSITY 16..70% x genre density) unless that knob's padlock is on;
  locked knobs keep their value and the line is then rewritten from the new values. Padlock state is saved in
  `%APPDATA%\EightFoldAudio\knoblocks.txt`. Ranges and biases are our design (estimated).

## Window size and a grounded car (round 15, our own)

Bayse's own editor size isn't one of the seven parameters at 0x1806126f0. This sizing is our own design (estimated).

- The face is laid out at 760 x 470 and drawn at any window size (it scales evenly and centres).
- The SIZE chip at the top right steps through 60, 75, 90, 100, 115, 130, 150, 175, 200 and 250 %. Left-click or + makes it bigger; right-click or − makes it smaller. Ctrl + / Ctrl − / Ctrl 0 (100 %) do the same. Any edge or the corner grip sizes it freely. The window never gets smaller than 60 % or bigger than the screen. The last size and position are kept in %APPDATA%\EightFoldAudio\size.txt.
- Car cut-out: the backdrop walk used to eat black tyres where they met the floor shadow. After the car piece is chosen, it grows back into near-black, colourless pixels ("rubber": brightest channel < 78, channel spread < 15) in the lower 55 % of the photo. Pixels within 3 % of the photo height of the car become solid tyre. Pixels out to 6 % become a soft black floor shadow (quadratic fade, 80 % at most, box-blurred by h/70), painted black rather than with the studio floor.
- A contact shadow follows the car's lowest pixel in each column: a wide pool under the body, plus dark blots where a column is the lowest point of its neighbourhood (tyres, bumper corners). It tightens by up to 8 % with the bass level.

## KNOKKIN', one car and street per skin, trunk-only knock, the stereo deck (round 16, the person's requests)

None of these come from Bayse (its seven parameters at 0x1806126f0 hold no skins or cars); all are our own design.

- Name: the plugin is KNOKKIN' (badge, title, deck faceplate, line label, program title).
- Car per skin: the candidate bodies are those whose own paint lies within 75 degrees of the skin's accent hue (every body for a grey or black skin). A hash of the skin's name picks one, so skins of the same colour still drive different cars. Choosing a skin resets the BODY and PAINT overrides, and the theme cards show the same car. Fixed along the way: a thumbnail used to dispose the shared car photo, which made later stage renders fail silently, so the old car stayed on screen. A failed render now retries, and the name and trunk controls follow the car actually on screen.
- Background per skin and car: hash(skin | car) mirrors the street or not, and sets its mood (clear night, blue hour, golden hour, rain, fog or neon), a sky hue (46/255 over the top 62 %) and 3–6 lights of its own. Hood Cars, Music and Studio skins keep their family's street; the rest pick the hood, the club, the Walmart lot or the road from hash(skin) % 4. A street you pick with SCENE is still remembered per skin.
- Knock and rattle: the body is drawn still. Only each car's trunk rectangle (read off its photo; the truck's bed is on the right) is redrawn as 14 x 12 tiles over it. A smooth field moves each tile: sin(pi u) x sin(pi v^0.75), zero at the trunk's edges, x1.6 on the lid. Amplitude is 0.0055 x stage width x (0.25 + level), with a knock term level^1.5 x sin(19t).
- Random buttons: a die between the 808 picker and the 8FA badge picks any 808 except the current one. A THEME die on the car stage, beside SCENE, picks any skin from the whole bank.
- STEREO DECK (it used to be BASS DESIGNER; the header button is DECK): a car head unit with a chrome bezel, brushed faceplate, screws, disc slot and REL button. A glass LCD shows the genre (tap it), the key (tap it), the length and a 24-band spectrum following the 808 level. Rubber LED buttons cover 4/8 bars, legato and filter, plus a lit GENERATE LINE. The 14 tone knobs sit on the right, the 9 effects are the numbered preset buttons, and AUX/USB ports are decoration.

## West Coast and more genres, everything in scale, Donk/Reese/Sub sounds, the capture ear, pattern modes (round 17)

All of these are our own design, built from the person's requests and from the features listed on 808 Finder 2's page in their pictures. That page's code, art and names were not used.

- **Genres:** West Coast (i–iv–bVII–bVI minor, bouncy, long slides, few rolls, swing 20), Rage, Plugg, Detroit and Boom Bap. That makes 35 families plus Fusion.
- **Everything in scale:** written lines, lines heard in a capture or loop, imported MIDI, and both MIDI and WAV exports land on the nearest note of the current scale (the piano roll's scale, or the loop's key), ties going down. IN SCALE in the piano roll starts on. The self-test exports every genre and reads the files back: 371 notes, 0 outside F minor.
- **MIDI import:** LOAD and drag-and-drop accept .mid files (format 0/1, any channel, the file's tempo when there is no loop audio). Notes fold into the 808 octaves and then onto the scale: F#1, B1, E2 become F1, Bb1, Eb2 in F minor.
- **Sounds:** DONK (8; a knock with a fast pitch drop and a pitch-tracking ringing band-pass), REESE (8; 2–3 detuned saws, a swept low-pass, drive) and SUBS (8; sine, triangle and soft-clipped, one an octave lower). Each family has its own tab in the bank.
- **Capture ear** (NeuralNote-style controls, our own DSP detector rather than its trained network): LP (low-pass, default 280 Hz), SENS 60, SPLIT 50, MIN 90 ms, BENDS on. It applies a 2x 2-pole low-pass, decimates by 8, and runs YIN at 28–260 Hz (512-sample windows, hop 64). A note starts when sound begins, on an energy jump (ratio 1.9 − 0.7·split) or on a 3-frame pitch jump (1.3 − 0.7·split semitones). The first 70 ms of a note are ignored for pitch (the 808 punch). A glide without a new hit becomes a slide. Notes are folded into the 808 register and snapped to 1/16. On a rendered demo line it matched 9/9 notes in time and pitch. CAPTURE and LOAD now use the heard bass line (FOLLOW · BASS).
- **Pattern** (on the stereo deck): CREATIVE (one root note per chord, sliding to nearby roots), COMPLEX (the genre writer), SUB with HOLD, BARS, HALF, BEATS or PUSH (every beat an 8th early). FOLLOW switches between ROOTS and the heard BASS line; SPIN writes a new pattern.
- **Grid · range · names:** Q OFF, 1/16, 1/8, 1/4 or BAR (default 1/16); 808 range LO/HI (default 22..46); OCT −2..+2; note names FL C5, STD C4 or ABL C3. Each line is finished with the scale, the range, the octave and the grid, in that order.

## The car cut-out, redone (round 18, the person's pictures of bad doors and tyres)

Our own matting, in Matte.cs:
1. Walk the backdrop in from the borders (colour steps < 10).
2. Model the empty studio: average the backdrop in 16-px cells, then fill the car's cells by 400 rounds of neighbour averaging.
3. Holes: patches of ≥ 350 px inside the outline that are within 20 (teal cars 17) of that model are removed: door gaps, open windows, the convertible's cabin.
4. Ground: every photo's three visible tyres are measured as ellipses (Stage.Bodies Wheels, photo pixels). Below the line through the tyre bottoms, everything except the tyres is removed. Two sill lines remove the floor under the doors (near tyre shoulder to the front tyre at 45 % of its height) and under the trunk (near to rear at 10 %). Dark or teal floor is also removed upward from the ground line, up to 140 px.
5. Tyres are kept whole, except light or teal floor caught in the outer 12 % of an ellipse's lower half.
6. Keep the largest piece and fill pin-holes under 350 px. Pull the outline in by 1 px, soften it with a 3x3 average, and take out cyan spill at 85 % in a 4-px edge band and at 50 % elsewhere (not on the teal cars).

Car choice: the two teal cars (Box Sedan, Truck) were shot against a wall of their own colour, which shows through their glass. They only wear teal skins (within 35 degrees of their hue), so their glass never turns another colour. The --mattes option writes every car's cut-out over a flat card for checking. The --cutouts <dir> option writes the same cut-outs as transparent PNGs, 840 px wide, which the web mockup hangs over its street. The page shows the car about 700 to 800 px wide, so 840 is enough to stay sharp and the whole set is about 2 MB instead of 8 at full size.


## Round 20 - the person's changes

Bayse has no genres, themes or scenes of its own (finding fnd_2), so everything here is our own and marked estimated.

- **Empty line at start.** The plug-in opens with no notes so CAPTURE can come first; KNOKK, LOAD, CAPTURE or GENERATE fill it.
- **KNOKK** replaces NEW LINE everywhere (front button, the car's hotspot, the piano roll). **KNOKK BANK** replaces 808 BANK; picking a sound or WEAR IT keeps the bank open, only ESC returns to the front.
- **Genre on the front**: name + usual BPM range (opens the genre page), a die (random genre) and a lock (the die leaves a locked genre alone). The genre page keeps you on it after a pick and shows the genre's tempo lesson.
- **Genre tempo** (`Gen.Tempos`): picking a genre with no loop of your own sets the tempo to its typical BPM; with a captured or loaded loop the loop's tempo stays and the status says whether it fits, works half-time or double-time, or sits outside the range. Ranges are common production conventions:

| Genre | BPM range | starts at |
|---|---|---|
| Hip Hop | 85-100 | 92 |
| West Coast | 88-100 | 94 |
| Trap | 130-150 | 140 |
| Drill | 138-145 | 142 |
| Phonk | 125-145 | 135 |
| R&B | 60-90 | 75 |
| Pop | 100-130 | 118 |
| House | 118-128 | 124 |
| Tech House | 124-128 | 126 |
| Techno | 125-140 | 132 |
| Trance | 135-142 | 138 |
| Drum & Bass | 170-176 | 174 |
| Dubstep | 138-142 | 140 |
| Future Bass | 130-160 | 150 |
| Jersey Club | 130-145 | 140 |
| Garage | 130-136 | 132 |
| Grime | 138-142 | 140 |
| Afrobeats | 95-115 | 105 |
| Dancehall | 90-110 | 100 |
| Reggaeton | 88-100 | 95 |
| Latin | 90-120 | 100 |
| Funk | 100-120 | 110 |
| Disco | 110-125 | 120 |
| Soul | 70-100 | 85 |
| Gospel | 70-100 | 84 |
| Jazz | 80-140 | 110 |
| Lo-Fi | 70-90 | 80 |
| Ambient | 60-90 | 70 |
| Rock & Metal | 100-160 | 130 |
| Country | 85-120 | 100 |
| Synthwave | 80-118 | 100 |
| Rage | 140-165 | 150 |
| Plugg | 140-160 | 150 |
| Detroit | 95-110 | 100 |
| Boom Bap | 85-95 | 90 |
| ??? Fusion | 80-170 | 128 |

- **Scenes belong to themes** (`Streets.For`): no scene control any more. Each theme parks its car outside at night in a place read from its name (downtown storefronts, the hood, a palm boulevard, a stadium street, a store lot, the open road with a roadside stop) with its own weather and decorations, drawn in the style of the person's two street photos: wet asphalt with long light streaks, storefront glow, kerb lamps with light cones, haze, a little depth of field, bloom and a teal/warm grade.
- **Seeing the weather move:** `Subline.exe --frames <dir> --theme <n>` draws the face at the times in `--at` (default `0,0.5,1` seconds), writes `frame-0.00s.png`, `frame-0.50s.png` and `frame-1.00s.png`, and exits. The face is frozen at each time, so three frames show the drops in three places.
- **What a frame costs:** the real window (826 x 653 on this screen) paints one frame in about 20 ms; before the profiling pass below it was 25 to 26 ms. The parts, from `KNOKKIN_TIMING=1`: the strip under the car 6.2 ms, the faint sheen over the face 4.8, the stage's own text and hotspots 3.4, the stage's backdrop and car 2.6, the stage vignette and fade 1.1, the weather 0.8. The offscreen `--screenshot` window is a different story: it costs 90 ms a frame, because the first picture copied into a hidden window stalls for about 39 ms, and that stall does not happen in a window a person can see. Three things were drawn again every frame and are now drawn once at the window's size and copied: the stage vignette and the fade to the panel (7 to 8 ms), the sheen over the face (one to two), and the street and car layers (already cached). `--runtiming <file.txt> --seconds 5` shows the real window for a few seconds and writes how long each painted frame took; `KNOKKIN_TIMING=1` also records the parts of one steady frame.
- **What the weather costs:** measured at the largest stage (1119 x 450), one weather layer takes about 1.9 ms for snow, 2.2 ms for rain, 2.4 ms for fog and 1.0 ms for a clear night, over three runs of 200 frames each. Two full-stage gradient fills and a large glow ellipse were removed to get there; before those changes snow and rain cost 9.7 and 12.1 ms. In the real face at 1860 x 1061 the snow layer adds about 5 ms to a frame, rain under 1 ms. The drops are drawn without anti-aliasing, and the haze on the road is three flat bands tinted with the theme colour instead of a big ellipse, because a flat ellipse shows its own curved edge on the street. `--weathertime <file.txt>` repeats the measurement; `KNOKKIN_NOWEATHER=1` draws the stage without the layer, to compare.
- **The weather moves on the stage** (`SceneLife.cs`): snow falls in three depths and is carried by a gusting wind, rain falls as long streaks with fast near drops and slow far ones, fine drizzle fills the air, rings spread where the rain lands, fog slides past in bands, and a mist lies on the road. The 808 level pushes the gust and the fall speed up, so the weather answers the bass. Every drop is placed from its index and the clock, so nothing is stored and a frame costs the same at any size. Each drop travels over a span that starts and ends off the stage, so drops and fog bands enter and leave off screen and never pop in at an edge. A theme whose photograph carries its own weather (the 24 Holidays, `Backdrops.HasOwnWeather`) gets no moving layer, so the picture's own snow or rain is the only weather on the stage. WET is the exception: a wet street photo has no falling rain in it, so light rain draws over it.
- **The stage shows that theme's exported photograph** (`Backdrops.cs`): the 158 streets exported from the KNOKKIN' mockup sit in `app/assets/scenes/export/` with `manifest.csv`, which gives each theme's file, place and weather. The picture is cropped to the stage's shape (never stretched) and the line under the car's name reads the place from the same manifest. A theme with no photograph falls back to the drawn street above, so the stage never goes empty. To change a match, re-export in the mockup and run `app\add-themes.cmd` (`-Build` also rebuilds); it copies the set, deletes files that are no longer in it, and reports any theme with no picture. `app\THEMES.md` has the details. The build copies those files to the output folder.


## Round 22 - length, whole MIDI files, Neural Note, bigger bank

- **Length**: a new session starts on **8 bars**. BARS on the front (click longer, right-click shorter, or the wheel) and SHORTER / LONGER on the deck step through 1, 2, 4, 8, 16, 32 and 64 bars; stretching repeats the chords and the line to fill the new bars. Loops read from audio can now be up to 64 bars (was 8).
- **MIDI files load whole**: every note of the file is kept and the loop grows to the file's length in whole bars (up to 256), instead of cutting it to the current loop.
- **Neural Note** (from neuralnote.co, studied this round): NeuralNote is a free Apache-2.0 audio-to-MIDI plug-in. v2 runs the MuScriptor model (103M-1.4B parameters, 210 MB-2.7 GB, weights under CC BY-NC 4.0, so not for commercial use); v1 ran Spotify's Basic Pitch. This plug-in ships Basic Pitch (Apache-2.0, 230 KB, assets/neural) and runs it with ONNX Runtime on this computer. Steps and numbers are Basic Pitch's own: 22 050 Hz mono, 43 844-sample windows with 30 frames (7 680 samples) of overlap and 3 840 samples of lead-in, 86 frames/s x 88 keys of note and onset likelihoods, 15 frames trimmed at each window edge, onsets also inferred from 1-2 frame rises, onset peaks above the onset threshold (0.5) start notes that last until the frame likelihood stays under the frame threshold (0.3) for 11 frames, notes of 127.7 ms or less are dropped, then the melodia trick, then frames to seconds with the 0.0018 s alignment. NeuralNote's controls: NOTE SENS = 1 - onset threshold, SPLIT SENS = 1 - frame threshold, MIN NOTE, plus a key RANGE; changing them re-makes the notes without running the network again. KEEP BASS LINE keeps only the lowest note at each moment. USE AS 808 LINE folds the kept notes into the 808 register and the scale (1/32 grid); SAVE MIDI writes the notes as found. Checked: a bounced F-minor demo line (Fm Db Eb Cm) came back as F1, C#1, D#1 notes in 2.3 s for 20.6 s of audio.
- **Bank**: every section (808s, BASS, DONK, REESE, SUBS) now holds 55 sounds; the new ones use the same recipes with their own settings from a fixed seed.


## Round 27 - Baton Rouge

- New genre **Baton Rouge** (Louisiana street rap): progression i, bVI, iv, v (minor, major, minor, minor), density x1.15, rolls x1.35, slides x1.25, swing 4; usual tempo 140-165 BPM, new lines at 150 (half-time bounce). Our own numbers, estimated. The genre page now fits seven rows of genres.


## Round 28 - KNOKKIN' as a plug-in (app/plugin)

- A JUCE 8 project (CMake) builds KNOKKIN' as a **VST3 instrument** (Windows and Mac), an **AU** (Mac) and a standalone app. Windows was built and tested here; the Mac build needs a Mac with Xcode (`build-mac.sh`) or GitHub's machines (`.github/workflows/build.yml`).
- Carried over from the desktop code, not re-invented: the sound recipes (Make808, Bass, Pluck, Donk, Reese, Sub, with the hand-made list generated from Sounds.cs and every section topped up to 55), the engine's voice pair with glide, TAIL decay, the original's anti-aliased tanh DRIVE and VOLUME in dB, and the line writer (mulberry32 RNG, the one-bar templates, A B A C A B A D, chord placement, rolls, slides, early releases, Relink, the MIDI file writer) with the 37 genres and their tempos generated from Gen.cs.
- In a DAW: MIDI notes play the 808 (overlapping notes glide when SLIDE > 0); KNOKK writes a line for genre, key and bars (1-64); with PLAY LINE WITH DAW the line follows the host's PPQ position and tempo and is sent out as MIDI; DRAG MIDI drags the line into the DAW as a .mid clip; line, seed, sound and knobs are saved with the project.
- Tested without a DAW (`KnokkinTest`): 275 sounds built in about 0.9 s, an 8-bar Trap line of 30 stops played for 13.7 s with sound, 35 MIDI note-ons out, a MIDI note in played while stopped, the line survived a save and reload. `KnokkinTest --host` loaded the finished KNOKKIN.vst3 as a DAW does: found as an instrument by EightFold Audio, a note played (peak 0.76), the editor opened.
- Not in the plug-in yet: piano roll, Neural Note, CAPTURE, theme bank and moving street, unison/FX deck. No AAX (Pro Tools).

## Round 29 - the plug-in finished for Windows and Mac, on GitHub

- The plug-in now carries **all 160 themes** (each theme's street with its own car, exported by `Subline.exe --stageexportall`), with a theme menu grouped by family, BACK / FORWARD through the themes worn and RANDOM; the theme's colour runs through the knobs and rims, and the theme is saved with the project.
- **Line editing** in the plug-in: click an empty 16th step to add a stop (the note under the mouse, in the 808 register), click a stop to remove it, drag it up or down to change its note, right-click to make it slide in; every stop rings to the next (Relink).
- **Builds on GitHub** (`bmagik8888/Knokkin`, branch `plugin-windows-mac`, pull request #1): `.github/workflows/plugin.yml` builds Windows (VST3 + app) and Mac (universal VST3 + AU + app) on every push, runs KnokkinTest and loads the VST3 as a DAW does. Both passed (Mac: 275 sounds, HOST PASS, the binary holds both arm64 and x86_64). Apple Silicon Mac runners were repeatedly unavailable, so the Mac job runs on an Intel Mac and builds the universal plug-in there.
- On the Mac the labels use Helvetica Neue at 90% (no Segoe UI there) so every one fits on one line.
- The finished plug-ins are in `app/dist`: KNOKKIN-Plugin-Windows.zip (with an install script) and KNOKKIN-Plugin-Mac.zip (with install-mac.command, which copies the VST3 and AU into ~/Library/Audio/Plug-Ins, lifts the download quarantine and signs them for that Mac).

## Round 30 - the rest of the app in the plug-in, drag and drop, installed

- **DECK page**: the desktop engine carried over in full (Engine.cs and Fx.cs): unison 1-8 with detune and spread, growl (Dragon) and sub, FM, swing (off-beat 16ths up to half a 16th late), the 4-pole filter (LP24, LP12, BP, HP) with cutoff and reso, the amp envelope (attack, decay, sustain, release), legato modes, and the nine effects in signal order with their settings. All are DAW parameters, saved and automatable. Output level now matches the desktop (the mid of both voices, no extra trim).
- **ROLL page**: a full-size piano roll of the line with a keyboard and note names: click to add or remove, drag up/down for the note, drag a note's end for its length (early release), right-click to slide, wheel to zoom, shift+wheel to scroll.
- **NEURAL page**: Basic Pitch (the desktop's Neural.cs, ported to C++) in ONNX Runtime 1.20.1, loaded at run time from beside the plug-in so a missing library only switches Neural Note off. CAPTURE records what comes into KNOKKIN's side-chain input (the computer's input in the standalone app), up to a minute; LOAD AUDIO or drop a WAV/AIFF/FLAC/MP3; NOTE SENS, SPLIT SENS, MIN NOTE and RANGE re-make the notes without running the network; USE AS 808 LINE (1/32 grid at the DAW tempo, folded into the 808 register, length rounded up to 1-64 bars); DRAG MIDI of the notes.
- **Drag out**: MIDI (the line), WAV (the line rendered offline at 44.1 kHz, 24-bit stereo, through the deck and effects, plus a second of tail) and SOUND (the 808 one-shot). **Drop in**: a .mid becomes the line (all of it, lowest voice), audio goes to Neural Note.
- Tested (KnokkinTest): 275 sounds, Trap line of 30 stops played with MIDI out, WAV 3.9 MB and sound written, Neural Note found 24 notes (22 in the bass voice) in the plug-in's own 14.7 s render in 0.5 s, the four pages drawn; the installed VST3 loaded as a DAW does (HOST PASS).
- **Installed** on this computer: C:\Program Files\Common Files\VST3\KNOKKIN.vst3 (it replaced the older "Knokkin" plug-in there).

## Round 31 - Pro Tools (AAX)

- Pro Tools only loads AAX plug-ins, and release Pro Tools only loads AAX plug-ins signed through PACE. Building AAX needs Avid's AAX SDK, which comes only with a (free) Avid developer account and may not be redistributed; neither the SDK, PACE's tools nor Pro Tools is on this computer (other vendors' .aaxplugin files are in Common Files\Avid\Audio\Plug-Ins).
- The plug-in project now builds `KNOKKIN.aaxplugin` (category: software generator, identifier audio.eightfold.knokkin) as soon as the SDK is at `plugin/ThirdParty/aax-sdk` or `AAX_SDK_PATH`, puts Neural Note's engine inside it, and signs it with PACE's wraptool when `PACE_ACCOUNT`, `PACE_WCGUID` and `PACE_SIGN_ID` are set; unsigned it opens in Pro Tools Developer. `build-aax.cmd`, `install-protools.cmd`, `install-protools-mac.command` and `PRO-TOOLS.md` cover the steps. The GitHub workflow builds the AAX on both platforms when the `AAX_SDK_URL` secret is set.
- Not verified: no AAX was compiled here (no SDK), and the GitHub run of 2026-12-10 was not started because the account's Actions spending limit was reached.

## Round 32 - FL Studio

- KNOKKIN is in FL Studio's plug-in list: the entry FL had for the older "Knokkin" (Plugin database\Installed\Generators\VST3\Knokkin.fst/.nfo) now points at the new KNOKKIN.vst3 (class id ...-61754B6E6B38, "EfauKnk8"). The old entry is kept in app/shots/fl-backup.

## Round 33 - the plug-in looks and works like the desktop app
- The plug-in's screen is the desktop face redrawn in its own units (760 x 470, default 150% = 1140 x 705, SIZE 60-250%): same header, 808 picker and die, badge, commands, car with its seven part controls, RESET, theme back/die/forward, genre chip with die, lock and tempo lesson, four knobs with padlocks, TAIL/VOLUME/BPM/BARS/LOOP/808 minis, KNOKKIN' LINE with bar padlocks, KNOKK, EDIT ROLL, NEURAL NOTE, note chips, 808 scope, NOW WEARING.
- Pages match the desktop: KNOKK BANK (5 tabs, 3 columns, card with WEAR IT), STEREO DECK (LCD, SHORTER/LONGER, GENERATE LINE, legato, filter, capture ear, 14 tone knobs, 9 effect presets, pattern and grid rows), THEME BANK (families, 24 cards a page, RANDOM, SHUFFLE, PREV, NEXT), GENRE (37 genres, RANDOM, LOCK, BACK, tempo ruler and lesson), KEY, NEURAL NOTE, the piano roll.
- KNOKK rolls the unlocked knobs for the genre (MainForm.RandomizeKnobs), keeps locked bars, and the line is finished like the desktop (scale, 808 range, octave, quantize). RESET puts knobs, tail, volume, paint, body and bar locks back and empties the line.
- BODY and PAINT work in the plug-in: the desktop exports each street and each car unpainted (Subline --pluginstage), and the plug-in paints the car with CarCut's rule.
- Checked: KnokkinTest PASS (knob lock and bar lock kept), host test PASS on the built VST3, front and deck pictures side by side with the desktop's.

## Round 34 - the plug-in's weather
- The plug-in's street now moves like the desktop's SceneLife: snow, rain with rings, light rain on wet streets, fog bands, lamplight motes and road haze, driven by the 808 level. Holiday photographs with their own weather get none, as on the desktop (themes.txt column 13).
- Checked: KnokkinTest PASS, host test PASS, front picture compared with the desktop's.

## Round 37 - genre styles and sounds, the bass engine, deck RANDOM/LOCK, trunk rattle
- Plug-in writer: each genre has its own style (Writer.h styleFor): one-bar rhythms from sparse to dense by DENSITY, note movement (roots, root-fifth, octave jumps, walking, funk), 808 rolls for the trap family, a slide amount and a note length (house 9 ticks, techno/trance 5, disco/synthwave/rock 10, jazz 20, country 18, trap 808s ring to the next hit).
- Picking a genre loads a sound made for it (PluginProcessor soundForGenre): e.g. Trap 808 Boulder/Quarry..., Drum & Bass a Reese, Baton Rouge a Donk, House an organ bass, Jazz a fretless.
- DONK and REESE sounds play an octave above the line (Sound.play = 12); every sound in the bank is checked to sound (KnokkinTest --sounds: 0 silent).
- CAPTURE and LOAD use the bass engine (Basic Pitch) with no Neural Note page: capture in a playing DAW starts on the next bar line and is cut to whole bars; a loaded loop's tempo is the DAW's or the whole-bar tempo closest to the genre (a tail up to 1.5 s is allowed and cut); the network's delay is taken off; the key comes from Krumhansl profiles plus the bar-line notes; chords are one per beat from the longest bass note; KNOKK then writes the genre's patterns over those chords. FOLLOW BASS (where NEURAL NOTE was) and LOOP ON/OFF.
- STEREO DECK: RANDOM rolls the 14 tone knobs, filter, legato and the 9 effects; LOCK keeps them (plug-in and desktop).
- Plug-in stage: the trunk knocks in a 10x8 tile grid, bass rings leave the trunk, the subs glow and the tail lamps bloom while it plays (Hero.DrawCar/DrawBassWaves/DrawStageLife).
- Checked: KnokkinTest PASS (follow: F minor, 140 BPM, 8 bars from a 140 BPM loop with a tail; deck random rolled and lock kept), host test PASS, all 275 sounds sound.

## Round 38 - keys in # and b, scales, KNOKK FINDER, more ideas per genre
- Plug-in KEY page: 24 keys, black keys shown with both names (C# / Db); spelling AUTO (as the key is written), # SHARPS or b FLATS for every note name; 12 scales the line is snapped to (KEY'S OWN, HARMONIC MINOR, MELODIC MINOR, DORIAN, PHRYGIAN, LYDIAN, MIXOLYDIAN, LOCRIAN, MINOR PENT, MAJOR PENT, BLUES, PHRYGIAN DOM). Desktop key page shows both names too.
- NEURAL NOTE renamed KNOKK FINDER (plug-in and desktop), range defaults to the low end (up to C3). In the plug-in a capture or loaded loop ends as a pattern idea on the found bass line; KNOKK gives more; FOLLOW BASS (deck) plays the exact heard line.
- Writer: 4-12 one-bar rhythms per style, B/C/D bars jitter up to two steps and vary (a hit pushed a 16th 35%, a pickup into the next bar 45% on D, a hit dropped 15%). CREATIVE = the same rhythms with a melodic 808 (root/octave/fifth/seventh/third), slides x1.6 +0.08, rolls x1.3.
- The genre die and genre picks write a new pattern in that genre (plug-in and desktop).
- Checked: KnokkinTest PASS, host test PASS. Not installed: FL Studio was running and held the old plug-in file.

## Round 39 - MIDI KITS from the person's own packs
- The plug-in reads the person's MIDI folders (list in %APPDATA%\EightFoldAudio\knokkin-midi-folders.txt, 43 entries; right-click KITS on the deck adds a folder) on a background thread and caches a summary in knokkin-kits.txt there. Their 1026 files gave 1026 patterns: 885 808, 139 bass, 2 Reese; Trap 830, Rage 69, Hip Hop 39, R&B 27, Drill 20, West Coast 11, Lo-Fi 10, Pop 10, Latin 10 (21 s to read the first time).
- Per file: tempo from the name (else the file, else 140), home key from the name (else the bar-line notes), lowest voice only, origin at the bar of the first note, 1/2/4/8 bars, slides where notes overlap, lengths kept.
- KITS is the default pattern mode. KNOKK and genre picks choose a pattern matching the genre and the sound section (with family fallbacks: Phonk/Plugg/Detroit/Baton Rouge/Jersey use Trap; Grime uses Drill; Boom Bap/Lo-Fi/West Coast use Hip Hop...), move it onto the key's home note in the 808 register, keep its rhythm, lengths and slides, and repeat it to the loop's bars. No kit for the genre (House, Techno...) = the genre's own style.
- No MIDI file is copied into the plug-in or the repository.
- Checked: KnokkinTest --kits (1026 patterns, Trap/Drill/R&B/West Coast/Rage use kit patterns, House falls back), KnokkinTest PASS, host test PASS. Not installed: FL Studio held the old plug-in.

## Round 40 - installed for testing, everything on GitHub
- Windows' permission prompt was cancelled, so the new plug-in went to the per-user VST3 folder (%LOCALAPPDATA%\Programs\Common\VST3\KNOKKIN.vst3, no admin needed) and FL Studio's two KNOKKIN entries (.fst/.nfo) were rewritten to load it from there (FL event 213 and FLdt sizes adjusted). Host test PASS on that copy. The old copy in Common Files\VST3 is still there until the installer is run with permission.
- The installer now moves an in-use plug-in file aside, so it works with the DAW open.
- GitHub: branch pushed, PR #1 merged into master, release v1.0-windows with the Windows zip.

## Round 41 - no hang on exit, smoother, Knokk Finder only reads
- FL Studio hung on exit ("Finalizing", not responding): the finder's ONNX Runtime library was freed, and the kit reader's thread waited for, while the plug-in's DLL unloaded (inside Windows' loader lock). Both singletons now live for the whole process and are shut down when the last KNOKKIN instance closes, on the host's thread. The engine is also loaded on the finder's thread, never the screen's.
- LOAD and drag-and-drop only read the sample: Knokk Finder finds the bass line, key and chords and KNOKK writes ideas on it (LOOP stays off; LOOP ON plays it). A dropped or loaded MIDI file is read the same way (its lowest voice, its tempo) instead of becoming the line as it is.
- Smoother: the stage (street, car, shade) and the frosted backdrop are made once at the window's pixels and copied 1:1; every label's glyphs are laid out once; while playing only the car scene, the line, the notes, the scope and the capture light are redrawn; the audio thread no longer allocates memory. A full frame draws in about 18 ms at 1140 x 705 in software.
- Checked: KnokkinTest PASS, host test PASS on the installed copy (%LOCALAPPDATA%\Programs\Common\VST3, which FL Studio's entry points to).

## Round 42 - the FL Studio piano roll in EDIT ROLL
- Plug-in EDIT ROLL rebuilt on the desktop's piano roll layout (panel 24,112 712x320; grid, keyboard, ruler, velocity lane, scroll bar) with FL Studio's way of working: tools DRAW, PAINT, SELECT, SLICE, ERASE, MUTE (keys P, B, E, C, D, T); SNAP NONE, 1/32, 1/16 T, 1/16, 1/8 T, 1/8, 1/4, 1/2, BAR (ALT places freely); click draws with the last length, drag moves, the edge resizes, right-click deletes, SHIFT+drag copies, CTRL+drag selects; velocity lane (drag; ALT+wheel on a note); wheel scrolls notes, CTRL+wheel zooms, SHIFT+wheel scrolls time; double-click the ruler fits.
- Edit tools on the selection (or all): QUANTIZE (Ctrl+Q), CHOP (Ctrl+U), GLUE (Ctrl+G), LEGATO (Ctrl+L), ARP (root, octave, fifth, octave at the snap), FLIP in time and upside down, HUMANIZE (velocity +-15, length +-2), RANDOM (pitches in the scale, same rhythm), TO SCALE, DUPLICATE (Ctrl+B), SLIDE (S), MUTE (M), half and double length, COPY / CUT / PASTE (Ctrl+C/X/V), delete (Del), transpose (arrows, Shift = octave), nudge (left/right by the snap), select all (Ctrl+A), UNDO / REDO (Ctrl+Z / Ctrl+Y, 100 steps).
- View: KEY ROWS (the scale's rows lit, home note marked), CHORDS (ghost chord tones per beat), IN SCALE (drawn and moved notes land in the scale), zoom, FIT, DRAG MIDI.
- The line now carries velocity (1-127, played and exported) and a mute flag (kept, not played or exported). The 808 is one voice, so the roll stays one note at a time (no chord stamps or strum).
- Checked: KnokkinTest PASS (chop 33 -> 257, undo -> 33, redo -> 257, muted notes leave an empty MIDI file), host test PASS on the installed copy.

## Round 43 - car doors and missing parts, YOUR SOUNDS, MIDI kept by date
- Cars: WIDEBODY and DONK photos had a second, open door; repaired copies (assets/cars/wide-fix.jpg, donk-fix.jpg) show one closed door, with the body painted over the gap and the front wheel rebuilt. WAGON, BOX SEDAN and WIDEBODY lost body panels in the cut-out (the backdrop walk took them for studio); each body now has KEEP shapes that are always car, and the hole filler only marks glass where the pixel looks like the studio behind it. All eight cut-outs checked on red (shots/cut-sheet.png); the plug-in's stage pictures exported again.
- YOUR SOUNDS (plug-in): the KNOKK BANK has a sixth tab, YOURS. + FILES and + FOLDER (or dropping files and folders on the tab) copy 808s, basses, donks, subs and Reese basses into Documents/KNOKKIN/Sounds/<pack>; a folder becomes a pack and a cover/artwork/folder picture in it becomes its artwork (ARTWORK picks another). TYPE sets what the pack is (808, BASS, DONK, SUB, REESE; guessed from the names, DONK and REESE play an octave up like the bank's). REMOVE (pressed twice) takes a pack out; the person's own files stay. Each sound is read at 44.1 kHz and its note found (autocorrelation from 80 ms, after the pitch drop, snapped to the nearest note within a third of a semitone), so it plays the line in tune. The library is read in the background; a session remembers the chosen sound by type and name; the header, scope, card, arrows and random die follow it; changing genre keeps it; MIDI KITS pick patterns for its type.
- MIDI kept like a drum plug-in: every MIDI dragged or saved (the line, and Knokk Finder's notes) is also written to Documents/KNOKKIN/MIDI/<YYYY-MM-DD>/ as "KNOKKIN - <genre> - <key> - <BPM> BPM - <type> <sound> - <time>.mid"; the same MIDI twice is kept once.
- Checked: KnokkinTest --yours PASS (made-up 808s at A1, C1 and F#1 found at exactly 33, 24 and 30; C2 plays at 65.6 Hz; the session reopens with the sound; the line is kept in the dated folder; the test's pack and file are removed again), full KnokkinTest PASS, --sounds 0 silent, host test PASS on the installed copy.

## Round 44 - the doors hang open again
- Round 43 read "extra door" the wrong way round: on WIDEBODY and DONK the extra door was the closed one painted on the body, next to the open speaker door. Both now use their original photos with the open door kept and the closed door turned into an open doorway (assets/cars/wide-open.jpg, donk-open.jpg): the interior below the window (seat, kick panel, sub box, carpet, door sill) comes from the Muscle Sedan photo's own open doorway, warped row by row into each doorway, with the sedan's red sill recoloured to the car's paint, the Donk's leather toned tan to match its dash, a shadow inside the rear edge and a dark hinge pillar. The STEREO DECK hotspot points at the open door again (.79, .50). The repaired closed-door photos (wide-fix, donk-fix) are gone; the plug-in's stage pictures were exported again and its cut-outs checked on red.

## Round 45 - clean, professional car cut-outs
- The person saw parts of the cars missing over the streets. The hand-made matte (colour walk + studio model) left blocky stair-step edges along roofs and lids, square holes in windows, a dark box behind each open trunk lid, comb-like drips under bumpers and sills, and lost pillars on the teal cars.
- Each photo now has a learned mask beside it (assets/doors.mask.png, assets/cars/*.mask.png): made once offline with an image-segmentation network (IS-Net "isnet-general-use", run at 1024 x 1024 through ONNX Runtime by app/tools/carmask, scaled back to the photo) - smooth anti-aliased edges, every pillar, mirror, strut, lid and door kept whole. Matte.cs uses it when present and only adds on top: the straight ground cuts (everything below the line through the tyres' bottoms and under the sills, feathered over a pixel), whole tyres, the largest piece only (stray floor specks go), and any gap closed in on all sides filled with the photo (see-through rear side windows on the Muscle Sedan and Donk). Windows keep the photo's own glass and reflections (the studio's cyan in them is toned down with the rest of the spill) instead of the old blocky tinted-glass patches. Without a mask the old matte still runs.
- Plug-in stage pictures exported again; all eight cut-outs checked on green and on their streets in both apps.

## Round 46 - public on GitHub, the Mac plug-in built
- The repository (github.com/bmagik8888/Knokkin) is public; personal folder paths in the notes and theme script were made generic first, and nothing secret was in it. Public repositories build on GitHub's machines for free, so the January 1 schedule is gone; the workflow runs on every plug-in change or from the Actions tab.
- The Mac build compiled, then its self-test crashed on quit ("mutex lock failed"): the debugger (now run by the workflow whenever the Mac test fails) showed the text-layout cache in FaceKit.h freeing CoreText fonts during exit, after macOS's font service was gone. The cache now lives on the heap (never freed at exit) and is emptied when the last KNOKKIN window closes. On a Mac, ONNX Runtime also stays loaded after the last KNOKKIN closes (only the model is released).
- Mac run: KnokkinTest PASS and host test PASS on GitHub's macOS machine. Release v1.0-mac has KNOKKIN-Plugin-Mac.zip (VST3 + AU + standalone app, Apple Silicon and Intel, ad-hoc signed, with install-mac.command). The Windows plug-in got the same fix, was installed again and re-uploaded to v1.0-windows.

## Round 47 - Windows and Mac together on GitHub
- Release v1.0 ("KNOKKIN' 1.0 for Windows and Mac", marked Latest) carries all three downloads: KNOKKIN-Plugin-Windows.zip (VST3 + standalone), KNOKKIN-Plugin-Mac.zip (VST3 + AU + standalone, from the green Mac run) and KNOKKIN-Windows-x64.zip (the desktop program, published again self-contained for win-x64 with Subline.exe renamed KNOKKIN.exe, so it has the open doors and the new cut-outs; checked by running its --screenshot). The repository's front page (README.md) opens with a Download section linking each file through releases/latest, and its status now says both platforms are finished. The older v1.0-windows and v1.0-mac releases stay for links already shared.

## Round 48 - drill swoops (Jay Cactus), the DAW leads
- Studied the person's drill and Jay Cactus 808 MIDI (51 files, then 62 with the Starter Kit and Tier 4 808s found on the drive): his slide is a *swoop* - a short note (1/16 to 1/10 of a beat) an octave up (42%), a fifth (11%), a minor third, minor sixth, two octaves... starting together with the real 808 note, so a gliding 808 dives from it into the note. About 27% of notes swoop, mostly late in the bar (beats 2 to 4); notes sit on an 8th grid, half-beat lengths, many repeats.
- The line now carries a swoop per note (Writer.h `swoops`, semitones). It plays (the high note, then the engine glides into the note over the swoop's length: Engine::noteOn glideSeconds), goes out as MIDI from the plug-in and into dragged/saved MIDI as the short high note with the note (exactly how his files write it), renders into WAVs, and is kept by the session (state 5 x ticks).
- MIDI KITS read swoops from the files (a short higher note starting within 0.07 beat of a longer lower one) instead of dropping them; every file with "drill" or "cactus" in its folder or name is Drill (cache file knokkin-kits-v2.txt). The Jay Cactus Starter Kit 808 folder and five Tier 4 808/bass files were added to the person's MIDI folders. Drill: 62 patterns, 41 with swoops.
- KNOKK in Drill (COMPLEX and CREATIVE): new 8th-grid rhythms from his files (long note on the one, movement on beats 2-4), and swoops on ~25% of notes with his interval weights; SLIDE sets how many.
- EDIT ROLL: swoops are drawn (the short high note and its dive into the note); SWOOP button and W key toggle an octave swoop on the selected notes; the hover readout says "SWOOP +12".
- The DAW leads: while it plays, KNOKKIN plays its line in time and every PLAY shows STOP (the car's PLAY hotspot too); when the DAW stops, KNOKKIN stops, its own PLAY included.
- Checked: KnokkinTest PASS with new checks (drill swoops 25-32% with his heights, every swoop in the MIDI file, kept by the session; plays with the DAW and stops with it), --kits, --yours, --sounds, host test on the installed copy.
- Not done: the YouTube channel's videos can't be watched from here; what was learned comes from his MIDI files on the person's drive.

## Round 49 - FL Studio slide notes the right way round, Unison drill kits, no crash on exit
- FL Studio crashed on exit (Windows "not responding / reporting the problem"): two picture caches in StageArt.h (painted cars, theme cards) were static and freed while FL unloaded the DLL, after Direct2D had shut down. They now live on the heap (never freed at unload) and are emptied when the last KNOKKIN window closes, like the text cache.
- Slide notes: Image-Line's manual says a slide note makes the note it overlaps glide *to the slide note's pitch*, reaching it at the slide note's end, and the pitch stays there. Round 48 had it backwards (a dive from above). Now Engine::slideTo glides the playing note to the slide note's pitch over 1/12 of a beat (FL's "1/3 step", the length his are drawn with) and keeps it; note-off still matches the note. Recounted in Jay Cactus's files: 608 slide notes at note starts in 1562 notes (39%: +12 x226, +7 x72, +3, +8, +19, +24, +15, +14...), 126 more in the middle of held notes (read now as a note that slides in and holds to the held note's end), all 1/16 to 1/6 of a beat long. Drill KNOKK writes ~35-40% with those weights; the test checks an octave slide note sounds exactly 2.00x the note.
- MIDI out and dragged MIDI keep FL's own slide-note shape: the note, plus a 1/12-beat slide note starting with it. EDIT ROLL draws slide notes FL-style (a short note at the pitch reached, slide triangle, a faint bend); the button is SLIDE NOTE (W). Slide notes may go down too (-24..+36).
- Timing studied at 1/48-beat resolution: Jay Cactus 808s 95% on the straight 8th/16th grid, Unison drill 808 loops 91%, Unison Drill & UK bass loops 100%, Unison UK Drill & UK Grime kicks 95% - drill 808s are not triplets; the "1/3" is the slide-note length.
- MIDI KITS: the Unison Free Drill 808 loops and the six Unison UK Drill & UK Grime kick patterns are Drill kits (a kick pattern rings to the next hit, the 808 following the kick). Files deeper than Windows' 260-character path limit were silently skipped; they're now read through Windows' long-path form. Drill: 70 patterns. Everything is read from the person's drive and never copied.
- Unison Bass Dragon and 808 Machine aren't installed on this computer, and their sounds and MIDI are Unison's product: they can't be copied into KNOKKIN. The person's own Unison packs on the drive are read like the other MIDI packs, and their sound folders can be added with YOUR SOUNDS (+ FOLDER).

## Round 50 - the desktop app gets drill slide notes and drill rhythms (same rules as the plugin)

These are the plugin's round-48/49 drill rules (learned from the person's Jay Cactus and Unison drill MIDI, not from Bayse: Bayse has no slide-note or drill code, fnd_2), now in the desktop app's own writer and engine.

- Line.Swoop / PNote.Swoop: a slide note in semitones from its note (-24..+36, 0 = none). Gen.Write (Drill) sets it; the piano roll's SLIDE NOTE button steps it through +12, +7, +3, +24, -12, off.
- Sound: Engine.SlideTo glides the playing 808 to note + swoop over 1/12 of a beat (Line.SwoopBeats; FL's "1/3 step"): glide coefficient 1 - exp(-1 / (max(0.004, seconds/3) x 44100)), seconds = (1/12) x 60 / BPM. The pitch stays there until the note ends. `--drillcheck` measures a C1 with an octave slide note at 130.0 Hz against 65.0 Hz without (2.00x).
- Drill rhythm: the 10 one-bar 8th-grid patterns {0}, {0,72}, {0,60,84}, {0,48,72,84}, {0,36,60,72,84}, {0,48,60,72,84}, {0,36,48,60,72,84}, {0,36,48,60,66,72,84}, {0,24,48,60,72,84,90}, {0,12,36,48,60,72,84} (96 ticks a bar). DENSITY x genre density picks the base pattern; the B and C bars move -2..+2 patterns, the D bar is one or two busier. B, C and D vary: 35% one hit pushed a 16th, D 45% gains a pickup at 84 or 90, 15% one hit left out. Drill multiplies the slide chance by 1.4.
- Drill slide notes: on each note without a slide-in, chance min(0.9, (0.18 + 0.42 x SLIDE/100) x where[8th of the bar]), where = .35 .25 .7 1.1 1.35 1.6 1.45 1.6. Interval weights: +12 226, +7 72, +3 36, +8 35, +19 23, +24 22, +15 20, +14 19, +5 17, +10 14 (608 slide notes in the person's files). At SLIDE 50 the desktop writer puts a slide note on 47% of notes, 46% of them an octave (`--drillcheck`, 200 lines).
- Scale lock snaps the slide note's pitch into the scale too, keeping it as an interval from the snapped note.
- MIDI: each slide note is written FL's way: a note at note + swoop, starting with the note, 1/12 of a beat long (8 MIDI ticks at 96 PPQ), velocity of the note.
- Not ported (desktop still lacks it): the plugin's MIDI KITS library (Jay Cactus / Unison drill pattern files read from the person's folders) and DAW play/stop sync, which only make sense inside a DAW plug-in.

## Round 51 - plugin: UK drill bounce and melodic slide notes, CAPTURE that listens, kit rhythms, pattern history, MIDI on key, FL-style roll

Not from Bayse (it has none of this, fnd_2/fnd_3): from the person's own drill MIDI (Jay Cactus Icy 808 MIDIs Vol. 2, Dixon Beats, Unison UK Drill & UK Grime kits), their requests, and FL Studio's piano-roll conventions.

- Studied first: the person's UK Drill & UK Grime kits (Unison Blueprint, 140 BPM, 4 bars) put the snare on beat 3 of every bar, hats in 3+3+2 groupings (0, 0.75, 1.5 beats) with 1/6-beat triplet rolls, kicks sparse and syncopated (0, 5.5, 7.5, 8, 9.75 beats...). 2414 of 2590 notes in their drill 808 files sit on the 16th grid, mostly 8ths; the rest are slide notes. "Active [143bpm] Bm": B3 hits sliding to F#4 and C#5; F#4 D4 C#4 B3 each sliding an octave up; C#4 hits sliding C#5 A4 G#4 F#4 down the scale; B3 hits sliding B5 B4 B5 B4. Slide notes are 0.05-0.18 beat long and start with their note.
- The person's "1/3 beat": decided (they leave questions to the builder) as UK drill's bounce on FL's 1/3-beat grid (triplet 8ths, 8 ticks of 24 a beat). Writer.h write(): per bar, chance (0.7 at the end of every 2nd bar, 0.28 elsewhere) x (0.75 + DENSITY/200) of a bounce cell: {72,80,88} 50%, {80,88} pickup 22%, {48,56,64} 18%, {64,72,80,88} 10%; bounce notes ring 8 ticks.
- Drill slide notes are melodic now (was: random intervals per note): each run of hits an 8th or less apart gets one shape with chance 0.3 + 0.6 x SLIDE/100 (a lone long note 0.35 x that): octave on every hit 38%, fall down the key's scale from the octave 30%, climb +3 +7 +12 +14 +15 16%, bounce +24/+12 16% (a lone note: octave 70%, climb 30%). Plugin test: 137 slide notes on 306 drill notes, 74 octaves, 59 moving within runs.
- COMPLEX and CREATIVE take their rhythm from the person's MIDI kits for the genre and sound type (same genre family only; seed picks the pattern), 8% of off-bar hits moved a 16th; genres without kits keep their style patterns. KITS is unchanged.
- CAPTURE listens to the computer's own sound (Windows WASAPI loopback of the default output, Loopback.cpp) as well as the side-chain, because FL gives an instrument no audio input. It starts on the next bar line while the DAW plays, KNOKKIN's own line is silent while capturing, silent gaps are padded so bars stay in time. Each finished bar: Beat.h hearKicks() finds the kicks (low band below 150 Hz, onsets as a 10 ms rise, peaks 70 ms apart above max(0.28 x loudest, 2.2 x median), the sound card delay found between -20 and +90 ms by aligning to 16ths, each kick snapped to the nearest 16th or 1/3-beat step) and the 808 is rewritten on them; it finishes at the loop's bar count (max 16) while the DAW plays. Then Knokk Finder finds the chords and every KNOKK (COMPLEX, CREATIVE, KITS) keeps landing on the kick until FOLLOW ROOTS. Test beat: 13/13 kicks, 0 extra, delay 20 ms.
- Front UNDO / REDO: every KNOKK (and capture) is kept (300), PATTERN n/N under KNOKK; Ctrl+Z / Ctrl+Y off the roll page.
- MIDI on key: dragged, saved and sent MIDI is the line + 36 semitones (kMidiShift): the 808's C1 is MIDI 60, FL's C5, where 808 samples and FL's roll start (the person's drill MIDI sits at 49-66). MIDI coming in from C3 (48) up is read back 36 lower. Note names on the screen are the exported ones.
- Piano roll (FL Studio's ways): PAN lane beside VELOCITY (tab or V switches; per-note pan in the engine), Ctrl+drag in the lane selects by time and shades the selection, left-drag sets the note under the mouse (only selected ones when some are), right-drag draws a straight ramp; right-drag deletes notes it crosses; middle-drag moves the view; Ctrl+click a key selects every note of that pitch; double-click a note steps its slide note +12, +7, -12, off. Keys: Ctrl+Up/Down octave, Ctrl+Left/Right previous/next note, Ctrl+I invert selection, Ctrl+Ins/Del insert/remove space, Shift+Left/Right shorter/longer, Shift+Q quantize starts, Alt+A arp, Alt+R random, Alt+Q quantize, Alt+L legato, Alt+U chop, Alt+G glue, Alt+Y flip, Alt+K to scale, Alt+H humanize, Space play/stop; plus the earlier Ctrl+A/C/X/V/B/D/Q/L/U/G/Z/Y, Del, arrows, P B E C D T tools, S slide, W slide note, M mute.
- Desktop app: not changed this round.

## Round 52 - CAPTURE as accurate as LOAD, kit-shaped COMPLEX and CREATIVE, front PATTERN with lock, effect levels, the car's controls, FL piano roll; the desktop app the same

- CAPTURE accuracy (plugin Loopback.cpp, Beat.h, finishCapture): the computer's sound is placed on the sound card's own clock (WASAPI packet QPC time, 100 ns), so a gap becomes silence of the right length; the bar line is marked by time on that clock; the capture's delay is measured from its kicks (a first kick within 250 ms sets it; else -20..+90 ms aligned to 16ths) and taken off before Knokk Finder listens, so the loop starts on its bar line as a LOADed file does. The kick detector's own lag (7.5 ms, measured) is taken off. Test: the same beat LOADed and CAPTUREd 75 ms late gives the same low notes (16/16, 18/18, 27/29 within 30 ms over runs) and a measured delay of 74.5-78.5 ms. While following a captured kick, the 808 hits only on it (no drill bounces or chord-change notes added): 52/52.
- Desktop CAPTURE and LOAD now find the low end with the same neural network as the plug-in's Knokk Finder (Beat.NeuralLow: lowest voice up to C3, the 16th-grid delay, onto the bar grid), the DSP detector only when the network isn't there; CAPTURE lines up on its kick (Beat.HearKicks, 250 ms) and the 808 follows the kick.
- COMPLEX and CREATIVE from a kit take its note lengths, its octave jumps (COMPLEX) or its whole melody on each chord's root (CREATIVE), and its own slide notes, besides its rhythm (Rhythm.ivs / lens / swoops).
- Front PATTERN chip (CREATIVE > COMPLEX > KITS > SUB, right-click back) and its lock: locked (default) the mode stays; unlocked, KNOKK picks CREATIVE, COMPLEX or KITS. Saved with the session.
- Each of the nine effects has a LEVEL 0-150% (default 100%): dry + (effect - dry) x level, per effect, in signal order (plugin params fx<n>lvl; desktop FxSlot.Level). Bars under the effect buttons; drag, click or wheel.
- The car: STEREO DECK and PLAY come from inside the vehicle (the cabin: door point moved 0.15 of the picture toward the trunk and 0.09 up - estimated per body), KNOKK sits on the door.
- Piano roll (FL Studio's manual): note properties box on double-click (velocity, pan, slide note, porta, mute, start bar:step:tick, length; the whole selection when the note is in it; ACCEPT / RESET); ZOOM (Z) and PLAY (Y) tools, N paint; Ctrl+click note toggles it in the selection, Ctrl+click empty deselects, Ctrl+drag new selection, Ctrl+Shift adds; ruler drag selects a time; Shift+click and drag draws to length; resize from the start edge; after clicking, Shift keeps the pitch and Ctrl the time; Ctrl+right-drag zooms to a box; middle-drag on the keys zooms rows; Alt+click in the lane resets; Alt+wheel the lane value (Ctrl+Alt fine, Shift+Alt nudges); Backspace snap off/on; PgUp/PgDn zoom; F lane; Shift+I invert; Alt+arrows 1-tick nudge; Alt+M / Alt+Shift+M mute/unmute; Alt+K limit, Alt+X levels, Alt+W claw, Alt+O LFO, Alt+E riff (KNOKK); S slide note, O porta; F1 / KEYS shows the sheet. The desktop roll got the same keys and Alt tools (no ZOOM/PLAY tools or properties box there yet).
- Desktop parity: the writer (drill 1/3-beat bounce, melodic slide-note runs, kit rhythms with their shape, captured-kick rhythm), KITS read from the plug-in's kit list (%APPDATA%\EightFoldAudio\knokkin-kits-v3.txt, same 1045 patterns), MIDI out +36 and names in that octave, front UNDO/REDO pattern history, PATTERN chip + lock, effect levels, car controls.

## Round 53 - more 808 MIDI, Baton Rouge 808s, the desktop roll finished

- Kits: the person's Hertzquarter Sounds "Intentions" R&B (35) and "Examination" Trap (69) 808 MIDI folders added; the library now reads 1149 patterns (R&B 62, Trap 868, Drill 70...). The desktop reads the same list.
- The person confirmed: UK drill's "1/3 beat" is the triplet-8th bounce (as written), and their FL uses FL Studio ASIO (44.1 kHz, 512 samples, 66 ms), which the computer-sound CAPTURE hears.
- Baton Rouge (NBA YoungBoy / Fredo Bang): written from what defines the sound, not from their recordings (we can't listen to YouTube here; nothing of theirs is copied). Own style instead of trap kits (kit family "Baton Rouge"): one-bar rhythms {0,36} {0,30,48} {0,18,36,66} {0,30,36,66,84} {0,18,42,60,78} {0,18,30,48,66,84} {0,12,36,54,72,90} {0,18,36,48,66,78,90} (dotted-8th pushes, 16th doubles), slide x1.9; pitch walk 6: on the beat the root (70%) or its octave, off the beat b7 below 35% / fifth below 25% / third 18% / root 12% / octave 10%, the last hit before a chord change leads in from a step above (55%); glide into a moved note within a beat with chance min(0.95, 0.45 + 0.5 x SLIDE/100); an octave dip on the last hit of every second bar (60%). Sound: long distorted 808s (Avalanche, Fault Line, Magma Core, Iron Horn, Furnace). Test: 54-60% of notes off the chord root, 39-49% glide in, dotted pushes in every line. All numbers estimated.
- Desktop piano roll: note properties box on double-click (velocity, pan, fine, slide note, porta, mute, start, length; the selection takes it), ZOOM (Z) and PLAY (Y) tools, N paint, Ctrl+drag selects (Ctrl+Shift adds), Ctrl+click empty deselects.

## Round 54 - Baton Rouge and Detroit from the person's MIDI, the QUAKE stage, front arrows, FL's Space and ruler

- The person's rule: Baton Rouge (NBA YoungBoy / Fredo Bang) 808s have no slide notes, no glides and no 1/3-beat bounce. Measured in their Warpath 808 MIDI (Back-Off, Can't Believe It, Dr. Slime x2, High Speed x2, Risk It All, Opp Out, Perfect Timin, Street Runna, Take Me On; 140-180 BPM): 0 overlapping notes, 0 slide notes, long legato notes (1-4 beats) ringing to the next; a two-bar call and answer - calls on 1 and 2 (or 1 and the "and" of 2), a short octave stab on the "and" of 3, a push on 4; answers on 2 and the "and" of 3 (and 4); the 8th bar fills with 16ths or a 32nd roll on beat 4 and runs down from the octave; mostly the root, the answer's last hit stepping to the minor third, second or fifth. Writer.h / Gen.cs: calls {0,72} {0,24} {0,36} {0,36,72} {0,24,60,72} {0,24,72,84}, answers {24} {24,60} {24,60,84} {24,60,72} {24,36,60,84}, fills {24,60,84,90} {24,60,72,76,84} {24,36,60,72,78,84} {24,48,60,72,84,90}; octave stab 50% on a short hit at 60; answer-end step 45%; slide 0 (also in CREATIVE). Tempo range 140-180, typical 162.
- Detroit, measured in ShotCalla x3, Creep Low, Big Chicken P (174-189 BPM): the 3-3-2 dotted-quarter bounce - calls {0,36,72} {0,36,72,84} {0,24,48,72}, answers {24,60} {24,60,84} {24,48,72}, fills {48,60,72,84} {24,48,60,72,84} {24,60,72,78,84,90}; one long note a chord, the fifth on the call's second hit 30%; slide 0. Tempo range 170-190, typical 180 (was 95-110).
- KITS: the person's genre labels (knokkin-kit-genres.txt, "Genre|part of a file name") put those files under Baton Rouge (13) and Detroit (7); both genres are their own kit family, so KITS, COMPLEX and CREATIVE use them. Test: no slide notes, no glides, no 1/3-beat hits, every call on the one (24/24) in CREATIVE, COMPLEX and KITS.
- QUAKE stage (Cymatics QUAKE's documented controls - Shape, Filter, Noise, Width and the Heat / Metal / Push colour modes - our own designs; no public "Quake 2" was found): SHAPE (tilt at 250 Hz, bite), HEAT (uneven tanh drive, tone 600-9600 Hz), METAL (fold + ring 40-900 Hz), PUSH (fast compressor into soft clip, body below 120 Hz), NOISE (hiss riding the level, colour 300-12300 Hz), WIDTH (highs above 60-360 Hz spread by a 12 ms delay, lows mono). Slots 10-15 with LEVEL bars, a second deck row; the existing CUTOFF is the filter. Test: each changes the sound, stays finite, peak under 1.
- Front: arrows either side of the genre; arrows and a die (random CREATIVE / COMPLEX / KITS + KNOKK) beside the PATTERN chip, with its lock.
- In a DAW, Space goes to the DAW (JUCE forwards keys the plug-in doesn't use to the host window), so FL's play/stop runs and KNOKKIN follows its transport; the standalone app plays and stops itself. The roll's ruler: a plain click moves the play position (standalone), Ctrl+drag or double-click-drag selects a time range (FL).

## Round 55 - 808 TYPE from four 808 lessons, FAVS for sounds, themes and cars

- Studied (read, nothing copied): Unison's "808 MIDI" guide, The Sonic Secrets' 808 MIDI pack page, WavGrind's "808 Patterns" (nine step patterns) and Splice's "8 levels of 808s" (static, sustain-conscious, friendly neighbour, chord follower, ghost, gliding, reverse glide, etude). Their lessons: leave space, stay in key, a slide is an overlapping note on a mono 808, change something on the last bar of every loop.
- 808 TYPE on the deck (arrows step, right-click goes back): AUTO (the genre's own pattern) and 17 types written as our own rules over the loop's chords (Types808.h / Types808.cs): LOCK TO KICK {0,36,60}/{0,36,84}, CALL & RESPONSE {0,36,78}, LEAVE SPACE {0,72}, BEFORE THE SNARE {0,36}, END-OF-BAR ROLL (two short hits at 84 and 90 every 4th bar), ONE PER BAR, 3-3-2 BOUNCE {0,18,36,48,66,84} short, OCTAVE JUMP (+12 on 36, a step below on 84), DRILL SLIDE (minor third glide, a step-below glide on 60), STATIC (the key's root), SUSTAIN-CONSCIOUS (each note stops halfway to the next), FRIENDLY NEIGHBOR (a step above or below 12 ticks before each chord change), CHORD FOLLOWER (one note per chord change), GHOST 808 (velocity 42, 3 ticks, at 18/66/90, 70%), GLIDING (root, fifth, octave, fifth with glides 0.55 + SLIDE/200), REVERSE GLIDE (an octave up swooping down), 808 ETUDE (chord tones in 8ths). A pickup a step below at 90 ends every 4-bar loop where the type has room. A type switches PATTERN to COMPLEX when needed. Plug-in and desktop.
- FAVS: a 7th tab in the KNOKK BANK with three columns (SOUNDS, THEMES, CARS); click one to use it, right-click takes it away; "+ ADD THIS SOUND / THEME / CAR" adds what you have on. A star by every sound (click it, or right-click a built-in sound); right-click a skin in the THEME BANK. Kept in %APPDATA%\EightFoldAudio\knokkin-favorites.txt ("kind|name"), shared by the plug-in in every DAW and the desktop app. No new theme or car artwork was added this round.

## Round 56 - ROLLS, SLIDE, DENSITY and DRIVE work the original's way on every line

- Read again from the original (its page script "write" and the engine's voice and shaper, Ghidra): DENSITY's stops per bar = 1 + 8 (d/100)^2 + 0.9 (1 - fast), fast = clamp((bpm - 100)/24, 0, 1), and the rhythm with that hit count is drawn (weight exp(-|hits - target - nudge| / 1.1)); ROLLS makes the phrase's 4th bar a roll fill with chance rolls/100 and the 8th with min(1, 1.5 x rolls/100) (bars 1, 3, 5, 7 never roll; a roll = hits within 4 ticks); SLIDE = (s/100)^2.6, halved under 120 BPM, into a chord change from a stop within an 8th (x0.7), a pickup on the old root an 8th before (x0.5), between close stops a different pitch apart (x0.3); the glide's tau = (s x 0.25/100 + 0.03)/3 s; DRIVE = tanh with first-order anti-aliasing (log cosh), pre 1 + 5d, post 0.4/pre + 0.6, mix min(10d, 1). KNOKKIN's engine already used exactly these for the glide and DRIVE (Dsp.h / Engine.cs), and its genre templates used the DENSITY/ROLLS/SLIDE rules.
- What was wrong: KITS (the default), the kit rhythms behind COMPLEX/CREATIVE and the 808 TYPES ignored ROLLS and DENSITY, and SLIDE only changed the glide time. New knob stage on those lines (Knobs.h / Knobs.cs, our own code): measured from the defaults (DENSITY 40, ROLLS 30, SLIDE 0) so a kit at the defaults plays exactly as it is; DENSITY scales each bar's stops by stopsPerBar(d)/stopsPerBar(40) (top: about 9 a bar) - thinning keeps the one and the chord changes and drops 16th offbeats first, filling adds 8ths in the gaps (a pickup before a chord change most) then 16ths, repeating the ringing note; ROLLS above 30 rolls the 4th bar with chance (rolls - 30)/70 x genre roll, the 8th 1.5x that, the 2nd above 60, in 32nds, 16th triplets or 64ths (Baton Rouge / Detroit: 32nds or 16ths, never the 1/3-beat grid), the last 8th or beat of the bar, velocity rising 78 to 110, an octave climb 22%; below 30 the line's own rolls go (all at 0); SLIDE adds the original's three slides with its curve (none for Baton Rouge / Detroit) and the stop before rings into the slide. Turning a knob rewrites the line at once (same seed).
- Tests: plug-in KnokkinTest and desktop --drillcheck: default keeps the line, DENSITY 0/40/100 = 8/24/80 stops on an 8-bar line, ROLLS 100 = 24 roll hits, ROLLS 0 leaves none, SLIDE 100 = 6 slides, Baton Rouge 0.

## Round 57 - the 44 new themes and 6 new cars in both apps

- The plug-in's stage already held 44 new themes (themes.txt rows 161-204: Hood Cars, Police, SUVs, Donks, Classics) and 6 new cars (bodies.txt rows 9-14: CROWN VIC, INTERCEPTOR, SHARK CAMO, PURPLE SLAB, BLACK SUV, SUBURBAN), with their streets (b160-b203.jpg) and car cut-outs (car8-13.png); the plug-in reads them at build time, so a rebuild put them in.
- Desktop: ThemeBank gets the same 44 rows (same names, families, background, accent, accent 2) and four new families (Police, SUVs, Donks, Classics; motifs stripe, ring, diamond, vinyl); Theme.Car names the car a skin drives (the themes.txt car index), so each new skin drives its own car on its own street (assets/scenes/export/<name>.jpg, already there). Stage.Bodies gets the 6 cars after the 8 old ones (same order, same trunk and door fractions as bodies.txt) from assets/cars/{vic,police,shark,purple,suv,suburban}.png: ready cut-outs in the photographs' 7:3 frame, whose own alpha is the matte (Matte.cs: a PNG skips the studio cut-out and the spill band). The new cars have Auto = false, so the older skins keep the cars they had.
- Theme bank (both apps): the 18 family chips shrink together to fit one row; the plug-in's "right-click: favourite" hint moved into the header (it sat on PREV / NEXT).
- FAVS stores cars by name; the desktop's new car names match the plug-in's, so favourite cars are shared.

## Round 58 - the new cars repaired, car over theme, FL transport keys, lane highlight, more MIDI and sounds

- New-car cut-outs repaired once by `KNOKKIN --repaircars <stage> <assets/cars>` (CarRepair.cs; originals kept in assets/cars/orig): small closed holes (up to 3000 px, never touching the outside) filled from the rim inwards (Suburban glass, the Black SUV's bumper strip); thin floor streaks in the lower 38% removed (a pixel whose 11 x 11 neighbourhood is under 30% solid); only the largest piece kept (the scraps under the Interceptor); the Interceptor's torn lower rear rebuilt down to a skirt line (116,338)-(150,362)-(240,386)-(330,392)-(402,392) in the bumper's own colour shaded darker to the ground; its door now says POLICE (the supplied art said POCIE). The plug-in's car8-13.png and the desktop's assets/cars/*.png are the repaired ones.
- Hotspots: bodies.txt gains two optional fields, the cabin point (where you see into the car: STEREO DECK, PLAY beside it), measured for the six new cars (CROWN VIC .66,.40 · INTERCEPTOR .67,.36 · SHARK CAMO .60,.38 · PURPLE SLAB .64,.38 · BLACK SUV .69,.40 · SUBURBAN .71,.46) with their open doors (KNOKK) at .84,.50 · .72,.52 · .69,.56 · .83,.50 · .80,.50 · .80,.56; the older cars keep the estimate from the door. No label sits on another: a label that meets one steps below it (or above at the bottom edge). Both apps.
- Car over the theme: the car picked with BODY (or a favourite car) is kept when the theme changes and remembered by name in %APPDATA%\EightFoldAudio\knokkin-car-pick.txt (shared); RESET goes back to each theme's own car. Test pictures keep the theme's own car.
- FL Studio transport keys: Space play/stop (from the start), Ctrl+Space play/pause (carries on where it paused), Home back to the start, R record (CAPTURE), numpad + / - the next / previous KNOKK pattern. In a DAW these keys are left to the DAW (returned unused, so FL Studio's own transport gets them and KNOKKIN follows it); the standalone plug-in and the desktop app use them themselves.
- Edit roll lane (velocity / pan / fine), as FL and MPC: a drag where no note is (or Ctrl/Shift+drag) highlights every bar in that time (Shift adds), shaded across the lane; a drag on a highlighted bar moves every highlighted value by the same amount (each kept 0..127); right-drag still draws a ramp over the highlight. Both apps.
- MIDI: 86 more folders and files from the person's Kits4Beats packs in knokkin-midi-folders.txt (the old list backed up beside it). Folder scans skip drum-only MIDI (snare, hats, HH, clap, perc, rim, crash, ride, shaker, tom, kick, cymbal, unless the name says 808, bass or sub); files named one by one are always read. New genre words: the drum vault's BONUS (UK/NY drill songs) and "1. DRILL" = Drill, "baton rouge" = Baton Rouge, "new jazz" = Plugg, "midilatino" = Latin, "memphis" = Phonk. The library went from 1,149 to 4,405 patterns (Drill 545, Detroit 40, West Coast 27, Latin 18, Plugg 15, Baton Rouge 14).
- Sounds: 98 drum-kit 808 / bass folders and files are LINKED, not copied (knokkin-sound-folders.txt, shared): 1,533 sounds listed by name, each read from where it is the first time it's chosen (Sound.path / Sound.Linked + EnsureLoaded). A kit folder whose name doesn't say 808/bass/sub gives only its 808s, basses and subs; at most 400 a folder. Plug-in: each linked folder is a pack in YOURS ("Kit - folder"), packs 12 a page with arrows; REMOVE on a linked pack only unlinks it (nothing is deleted). Desktop: YOURS lists them 48 a page with arrows.
- Tests: KnokkinTest PASS, host test PASS, desktop --drillcheck PASS; kit scan 4,405 patterns in 110 s.

## Round 59 - the new cars finished by hand: doors closed, POL | ICE, the Suburban's bumper, no see-through parts

- CROWN VIC and PURPLE SLAB: the rear door was missing (the doorway showed the back seat). CarRepair paints a closed door into the doorway (polygons (668,96)-(742,88)-(746,280)-(752,345)-(724,345)-(712,300)-(697,262)-(672,236) and (637,96)-(718,88)-(752,215)-(757,338)-(688,342)-(668,318)-(655,285)-(640,255)): below the waist line (y 205) each row takes the average paint of the panel just behind the door (x 640-662 / 612-632; past the wheel arch the B-pillar side, x 758-772), so the reflections run on along the car, shaded 5% darker towards the front; above it tinted glass (light to dark, two soft reflection bands) only where the car already is, so the roofline stays; a dark rubber window frame, dark door seams, the waist seal and a handle. The front doors stay open.
- SHARK CAMO: every door shut, the trunk still open. The far side's open door (its glass stuck up over the hood) is cut away; the open rear door is closed: the window shows the cabin cloned from the front window, the door below the waist line (y 262) is fresh camo in the car's own four tones (the front door's paint, teeth left out, sorted by lightness), laid out in soft blobs from two octaves of smooth noise and shaded by the front door's row brightness (smoothed over 17 rows); the C-pillar where the open door's frame stood is camo too.
- INTERCEPTOR: the word runs across both doors the way a police car reads with its front door open: POL on the rear door (a white panel in the open door's own white, the black handle kept) and ICE on the open front door, Impact lettering.
- SUBURBAN: the chrome rear bumper rebuilt from the rear corner (x 128) to where it survived (x 240), shaded like the surviving chrome (column 292), anti-aliased top and bottom edges, the dark strip under it and a rounded end.
- No see-through parts on any of the six: every closed-in transparent area of any size is filled (small ones from their edges, big ones as tinted glass) and every half-transparent pixel with the car on all sides is made solid over dark glass; only the outline keeps its soft edge.
- The STEREO DECK (cabin) point moved into the front door opening on the CROWN VIC (.70,.40) and PURPLE SLAB (.69,.40), and onto the SHARK CAMO's front window (.62,.36).

## Round 60 - doors that look shut, the INTERCEPTOR with every door closed

- Closed rear doors (CROWN VIC, PURPLE SLAB) look like glass, not a slab: the window shows the cabin behind it (the doorway's own pixels, 32%, under a 68% dark tint with two soft reflections), a 4 px black frame (7 px at the B-pillar) with a rounded top-rear corner, and a chrome pull handle (rounded ends, bright top, darker underside, a shadow).
- SHARK CAMO: the rear window has a real shape ((747,161)-(826,163)-(845,257)-(747,258)); its glass shows the cabin mapped across the whole front window (no smeared edge strip); a thin black frame, the C-pillar behind it in camo; the camo blobs are bigger and crisper (noise 52 x 44 px with a 17 x 15 px edge octave) and its palette leaves out seams and shadows (lum under 38); the handle is the front door's own handle copied 62 px back.
- INTERCEPTOR: every door shut, the trunk still open. The B-pillar is a real width (about 14 px, (688,138)-(702,138)-(708,226)-(688,226)); the closed front door's glass runs from it (the cabin seen through the front window carried 34 px left, where the gap and the open door's frame showed); the white band runs across the gap with one thin door seam at x 728 and black below it; POLICE is centred on the seam (POL 608-716, ICE 740-848). The rear panel's front edge stands near-upright ((556,230)-(566,340)).

## Round 61 - real-looking closed doors, the INTERCEPTOR's side rebuilt, the BLACK SUV without the extra door

- Closed rear doors (CROWN VIC, PURPLE SLAB): glass now reads like the car's own windows in these studio photos - pale (RGB about 214 at the top to 144 at the waist) over the doorway's own pixels at 38%, so the seats show through - with a black seal edged in chrome, as Crown Vic window trim.
- INTERCEPTOR: the side between the rear door and the front fender rebuilt as two closed doors, the trunk still open: one white band ((706,227)-(904,229)-(900,343)-(706,343)) in the door's own white, the black B-pillar (x 689-705), one side window to the A-pillar ((706,146)-(862,146)-(900,223)-(706,224)) carrying the rear window's own glass across, the waist seal, the black lower door, door seams at x 707 and along the front edge, and the rear door's black handle copied 160 px forward; POLICE centred on the seam (POL 592-698, ICE 718-824).
- BLACK SUV: the far side's rear door, which stood open past the tailgate, is cut away along the car's own edge (the D-pillar down to the taillight: (96,296)-(140,262)-(175,246)-(205,236)-(300,231)).

## Round 62 - five new cars taken out

- The person, after five rounds of door fixes: "if you can't fix it just take them out". The CROWN VIC, INTERCEPTOR, SHARK CAMO, PURPLE SLAB and BLACK SUV pictures only ever showed their doors open (and the Interceptor's livery was damaged); closing doors by painting never looked like a real car, so those five cars are gone from both apps. Their cut-outs are kept out of the build in app/assets/cars/orig (orig/*.png and orig/removed-r62/car8-12 + win8-12).
- 9 cars now: the original 8 and the SUBURBAN, which is car 8 in the plug-in (car13.png/win13.png renamed car8/win8; bodies.txt rows 9-13 removed). The 24 themes that drove a removed car drive the original car nearest their accent colour (teal-glass cars only for teal colours), with the body name and description in themes.txt and the car index in Themes.cs matching. `--repaircars` now only rebuilds the Suburban's bumper.
- A favourite or a remembered pick of a removed car is simply not found (FAVS says so; the theme's own car shows).

## Round 63 - no more FL Studio freezes, FL-style slide notes, 456 KNOKKIN Originals, Memphis, deck undo

- FL Studio froze ("not responding", 7 times 12/9-12/13) while KNOKKIN waited on its screen thread. Now: the MIDI-kit and YOUR SOUNDS readers run on threads nobody waits for (Background.h: each holds the DLL loaded until it ends, so FL can close KNOKKIN mid-read; closing waits 1.5 s at most); YOUR SOUNDS jobs wait in a queue instead of joining the last one; a sound's samples are shared between list copies (choosing a linked sound copied every loaded sound's audio); the old sound list is let go on the screen thread, never the audio thread.
- Slide notes the FL Studio way: a slide note is a note of its own with its own start (ticks into its note) and length (the glide time); where it starts, the 808 that's sounding glides to its pitch over its length and stays there until the note ends. Saved in sessions ("slides"), played, rendered to WAV and written to MIDI the same way. EDIT ROLL: SLIDE NOTE toggle (FL's slide tool: draw over a note to make its slide note), drag a slide note to move it in time and pitch, drag its end for the glide, right-click deletes it; the SLIDE NOTE edit button puts an octave-down glide on the note's last quarter.
- EDIT ROLL highlighting: a drag from empty space in the notes (top) highlights like the lane (bottom); a click still draws; a drag along the ruler highlights a time. Snap names follow FL: 1/6 BEAT (4 ticks), 1/3 BEAT (8 ticks); drill and Jersey club open the roll on the 1/3 beat.
- CAPTURE on the grid: the capture's delay is found from the kicks on the 16ths, the beats and the bar line together (searched every 0.5 ms), so it can't land a 16th off; what Knokk Finder hears goes on the 16th grid (and the 1/3 beat in drill and Jersey club) instead of the 32nds.
- STEREO DECK: UNDO, REDO, RESET for every knob, button and effect (a change becomes one step once it settles, 100 steps).
- MEMPHIS is its own genre (38th, added last so saved sessions keep theirs): 125-160 BPM, phrygian minor, trap 808 family.
- Genres from the MIDI's own folders, the deepest first, whole words only (a Trap folder in a "Trap vs West Coast" kit is trap; "garage" is never rage), for every genre (afro, dancehall, reggaeton, house, dnb/jungle, gospel...); a pack that names none goes by how it plays (1/3-beat with slides at 135-150 BPM: drill; 168-195 BPM with no slides: Detroit). Kit cache v4.
- KNOKKIN ORIGINALS: 456 bass/808 MIDIs written by app/tools/make_originals.py from each genre's own rhythm, chord moves and technique (12 per genre, 4 bars, on the grid, at the genre's tempo), embedded in the plug-in (originals.zip) and unpacked to Documents/KNOKKIN/MIDI Kits/KNOKKIN Originals/<genre>. MIDI KITS now 4861: every genre has at least 12; Detroit 148, Drill 557, Memphis 13.
- YOUR SOUNDS: every pack and sound gets a KNOKKIN name (a word picked by its folder: "Obsidian 808s" holding "Obsidian 808 01"...), the same in both apps; the pack's and producer's names stay hidden on screen and in saved file names.

## Round 64 - 900 KNOKKIN Originals in every genre, the kit library 20x faster

- KNOKKIN ORIGINALS: 34,200 bass/808 MIDIs, 900 in each of the 38 genres, all different (tools/make_originals.py v2): each one a phrase shape (AAAB, ABAB, ABAC, AABB...), the genre's own progressions or new ones from its degrees, and per-bar changes the genre makes (a hit dropped, a pickup on its grid - the 1/3 beat in drill and Jersey club, never on the beat in house and techno, never a slide or 1/3 beat in Detroit and Baton Rouge - a note moved a step, another chord tone), rolls in trap and rage, walk-ups in the walking genres. No two give the same pattern once moved to one key.
- The generator also writes originals.txt (each pattern as the kit reader reads it); it is inside originals.zip in the plug-in and the desktop app, so the 34,200 are in the library at once instead of 34,200 files being opened; the MIDI files are unpacked to Documents/KNOKKIN/MIDI Kits/KNOKKIN Originals by whichever app opens first (version r64-900).
- MIDI KITS: 38,605 patterns; every genre has at least 900 (Trap 4274, Drill 1445, Detroit 1036, R&B 1022).
- Speed and freezes: the kit summary was written by appending to one string, which copied the whole text for every piece, with the library's lock held (minutes, and FL could wait on that lock). It is now written in one pass, outside the lock, and the summary is read on the background thread too. A full read of every folder: 190 s before, 10 s now.
- The desktop app reads the same originals from its own copy of originals.zip and unpacks the MIDI files the same way; KITS shows the same count in both.

## Round 64b - six genres made over, knobs that answer at once, highlighting in the VEL / PAN lane

- Studied again and remade, 944 each: PLUGG as pluggnb (plugg's sparse 808 under R&B major 7ths and 9ths, major and minor, long notes gliding between chord tones, octave pops), MEMPHIS (90s Memphis underground: busy syncopated 808 kicks with long tails, root, flat second and minor third, phrygian, hardly any slides, 130-160), R&B (90s/2000s and trap-soul: long tied notes under ii-V-I and IVmaj7-iii7-vi7, the next root pushed in on the "and" of 4, ghost 16ths, approach notes; 808 or bass), JERSEY CLUB (the Newark five-kick "bed squeak" pattern, its last three in 1/3-beat triplets or 16ths, short 808s jumping the octave), BOOM BAP (90s New York: short round bass locked to a dusty kick on 1, the "a" of 2 and the "and" of 3, roots, fifths, flat sevenths, chromatic walk-ins, empty beats), BATON ROUGE with NEW ORLEANS BOUNCE (half Baton Rouge street rap, half the Triggerman / Brown beat 3-3-2 bounce written double time at 190-210; never a slide, glide or 1/3 beat). Baton Rouge's range is 140-210 now. KITS: 38,869.
- ROLLS, SLIDE and DENSITY rewrite the line while the knob turns (each value it passes), with the mouse wheel and from the DAW's automation too (the screen checks 30 times a second, the plug-in 4 times without its screen); a line of the person's own (edited, loaded, captured) answers them too, from how it was before the first knob move. DRIVE was already live. The desktop app does the same while the knob turns.
- The VEL / PAN lane highlights like the notes above: a drag that doesn't start on a value's dot draws a box (values inside it are highlighted; a flat box takes the time); a drag on a dot sets values, on a highlighted dot moves them all. Both apps.
