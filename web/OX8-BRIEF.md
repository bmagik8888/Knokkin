# OX8 — 808 ENGINE · design hand-off

**OX8** (formerly OBSIDIAN) — Charleston SC · Eightfold Audio 8FA · 94 presets · 94 car themes.
Reference implementation: this folder (`index.html` + `css/real.css` + `js/real.js`). Screenshots in `screens/`.

The concept is one sentence: **the car is the plugin.** A real, photographic 1980s box Chevy at night, trunk open on two 15s. The interface floats over it as dark glass — knobs on the trunk deck, the 808 sequencer in the trunk, the pads and scope along the bottom. Every preset repaints the car by colour-grading the render.

---

## 1. Canvas

| item | value |
| --- | --- |
| window | 1220 × 800 px, radius 18 px |
| outer frame | 7 px `#0a0b10` bezel + 1 px rgba(255,255,255,.08) hairline |
| page behind | radial `#14151c` → `#05060a` |
| header | 66 px, glass, 1 px bottom hairline |
| glass deck | inset 18 px, bottom 78 px, height 236 px, radius 16 px |
| footer | 78 px full bleed |
| photo stage | full bleed, `assets/doors.jpg` (1568 × 672), object-fit contain, position 50% 6%, blurred duplicate behind |

---

## 2. The photographic stage

The background is a real render, not vector art: a metallic-teal 1980s box coupe in a cyan studio, **both doors open** showing door pods with woofers and tweeters, **trunk open** on a wall of subs, tan leather, chrome five-spoke rims. The plugin is the car: trunk = the 808s, door pods = the mids, big wheels = the knobs.

Nine bodies share the exact same stage, pose and hardware, so a preset only ever changes paint and car:

| body | render | own paint hue | car |
|---|---|---|---|
| BOX SEDAN | `assets/doors.jpg` | 178 | teal 1989 four-door box sedan, wire rims, trunk sub wall |
| BOAT TAIL | `assets/cars/boat.jpg` | 16 | burnt-orange 71 boat-tail coupe |
| FASTBACK | `assets/cars/fastback.jpg` | 288 | blue-violet fastback muscle car |
| MUSCLE SEDAN | `assets/cars/sedan.jpg` | 356 | candy-red four-door, black vinyl roof, white-letter tyres |
| CONVERTIBLE | `assets/cars/vert.jpg` | 76 | lime convertible, gold five-spokes |
| WIDEBODY | `assets/cars/wide.jpg` | 52 | yellow widebody restomod |
| DONK | `assets/cars/donk.jpg` | 316 | magenta 1987 box sedan, lifted, four 15s in the trunk |
| WAGON | `assets/cars/wagon.jpg` | 34 | copper 70s estate, sub wall under the tailgate |
| TRUCK | `assets/cars/truck.jpg` | 190 | turquoise El Camino-style, four 15s in the bed |

Which render a preset wears: neutral paints (saturation < 0.34) wear the BOX SEDAN; every other preset wears the body whose own paint hue is nearest its paint hue, so each preset keeps the right car with the smallest possible colour rotation. `Candy 808`, `Candy Apple`, `Bubblegum`, `Crayon Box`, `Sunday Funnies`, `Toon Boom`, `Kool-Aid`, `Mango`, `Banana Pudding` instead wear `assets/candy.jpg`, ungraded (`--hue: 0`).

`assets/hero.jpg` is the night-street version of the same car, used behind the sheets.

Stack, bottom to top:

0. blurred fill — the same render at `cover`, `blur(34px) brightness(.45)`, so the letterboxed stage has no hard edges
1. `img` — the render, `filter: hue-rotate(var(--hue)) saturate(.78 × --sat) contrast(1.18) brightness(.6 × --bri)`
2. grade — `linear-gradient(180deg, rgba(4,5,9,.94) 0%, rgba(4,5,9,.62) 12%, transparent 32%, rgba(4,5,9,.18) 54%, rgba(3,4,8,.9) 82%, #04050a 100%)` + accent radial at 60% 66%
3. grain — SVG feTurbulence tile, `opacity .16`, `mix-blend-mode: overlay`

### Per-preset grading (this is what makes each car a different paint job)

Each preset paints the same render by rotating its hue. Take the preset paint hex → HSL:

```
if (paintSat < 0.34) { --hue: 0; --sat: 0.96 + paintLight * 0.28; --bri: 1.46 + paintLight * 0.22 }  /* cream / silver keep the render's own teal, lifted to studio brightness */
else {
  shift  = ((paintHue - bodyHue + 540) % 360) - 180   /* bodyHue = the body's own paint hue, see the table */
  shift  = clamp(shift, -42, 42)                  /* keep the studio backdrop believable */
  --hue  = shift + "deg"
  --sat  = 0.62 + paintSat * 0.72
  --bri  = 0.66 + paintLight * 0.62
}
--acc  = mix(accent, #ffffff, 0.18)             /* accent lifted for dark glass */
```

The stage multiplies those vars down: `saturate(calc(.78 * var(--sat)))` and `brightness(calc(.6 * var(--bri)))`. The default `OX8` preset (paint `#E6E1D6`) therefore resolves to `saturate(0.94) brightness(0.99)` — the vivid teal studio car, not a grey one.

Accent drives: knob arcs, sequencer bars, NEW LINE button, waveform, chips, active states.

---

## 3. Header (66 px)

Left → right:

1. **Hexagon badge** 34 × 38, gold gradient `#F6D98C → #D08F22 → #8E5C10`, numeral `8`, clip-path hexagon.
2. Wordmark `OX8` 19 px / letter-spacing .28em; under it `808 ENGINE · CHARLESTON SC` 7.5 px rgba(255,255,255,.45).
3. **Preset stepper** (glass pill): `‹` 30 px, name 16 px + `CATEGORY · SIZE · SUBS` 7.5 px, `›` 30 px.
4. Meta `DEMO · F MINOR · 8 BARS · 140 BPM` 8.5 px, BPM in accent.
5. Buttons 32 px: `THEMES` `DRAGON` `808s 94` (count in accent) `PLAY`.

---

## 4. Glass deck (236 px) — knobs + sequencer + NEW LINE

Three columns: knobs 400 px · sequencer flex · side 152 px.

```
bg    linear-gradient(180deg, rgba(20,22,30,.72), rgba(9,10,15,.88))
blur  backdrop-filter: blur(22px) saturate(1.25)
ring  1px rgba(255,255,255,.10) + inset 0 1px 0 rgba(255,255,255,.10)
drop  0 30px 70px -20px rgba(0,0,0,.9)
```

### Knobs (4)

78 px ring · 58 px metal dial · 96 px cell.

| knob | range | default (OX8) |
| --- | --- | --- |
| ROLLS | 0–100 % | 30 |
| SLIDE | 0–100 % | 5 |
| DRIVE | 0–100 % | 0 |
| DENSITY | 0–100 % | 35 |

Ring = `conic-gradient(from 225deg, accent <p×270deg>, rgba(255,255,255,.09) 0 270deg, transparent 0)`, masked to a 20%-thick annulus. Dial = radial metal gradient, 2 px accent needle rotating `-135° + p×270°`. Drag vertically 160 px = full range.

### Sequencer

8 columns, one per bar. Chord labels on top: **Fm · Eb · Bb · Ab · Fm · Eb · Bb · Cm**. Three lanes per column (C2 / F1 / C1). Bars are 7 px pills, `linear-gradient(90deg, accent 55% white → accent)`, glow `0 0 14px accent`. Playhead = 1 px white gradient at 50% opacity.

Default line (bar: note / start / length):

| bar | chord | notes (lane, start, length) |
| --- | --- | --- |
| 1 | Fm | L1 6% 62% |
| 2 | Eb | L1 10% 48% |
| 3 | Bb | L0 0% 50% · L1 50% 36% |
| 4 | Ab | L0 2% 55% |
| 5 | Fm | L1 5% 55% |
| 6 | Eb | L1 2% 60% |
| 7 | Bb | L0 0% 52% · L1 52% 40% |
| 8 | Cm | L2 0% 70% |

### NEW LINE

Full-height accent-outline button, `NEW LINE` 10 px + `generate` 7 px. Writes a fresh 8-bar line into the roll. Under it: readouts TAIL 100% · VOLUME 0.0 dB · SUB.

---

## 5. Footer (78 px)

8 pads (C1 D#1 F1 G#1 B1 C#2 E2 G2) 58 × 44 glass keys with Hz under each · waveform lane (SVG polyline, accent, `drop-shadow 0 0 6px`) · `NOW WEARING <preset>` right aligned.

---

## 6. 808 bank (`808s 94`)

Full-window sheet over a 10% photo backdrop: title `808 BANK`, pills `808s · 94` `BASS · 32` `YOURS · 0`, ESC.

Left: the 94 names in 4 columns, 11.5 px, selected row = accent 18% fill + 2 px accent left bar.

Right: live preview card 372 px — graded render, preset name, `CATEGORY · SIZE · SUBS`, three colour chips (paint / accent / tail), TAIL / DEPTH / SUBS, and a `WEAR IT` accent button.

---

## 7. Theme bank

Title row + category chips (ALL / ORIGINAL / URBAN / MUSIC / ELEMENTS / FOOD / SPACE / RETRO / GAMING / NATURE / SPORTS / STUDIO / HOLIDAYS / CARTOON) on a second row, PREV / NEXT right.

Grid 5 × 4 = 20 cards per page, 5 pages. Each card is the same render with that preset’s grade, 10 px name + 7 px category over a bottom gradient. Selected card: accent 1 px border + 24 px accent glow.

Footer: `94 CARS · PAGE n/5`, RANDOM on the right.

---

## 8. Dragon page

Left 250 px: GENRE (Trap / Drill / Phonk / R&B / Memphis / Jersey / Afrobeats / Lo-Fi), KEY (F minor / C minor / G minor / D# minor / A minor / B minor), LENGTH 4 / 8 BARS, `GENERATE LINE`, toggles LEGATO · SLIDES / FILTER · OFF.

Right: 12 engine knobs in a 4 × 3 grid + 9 FX chips (MANGLER · DESTROY · BITCRUSH · PHASE · CHORUS · FLANGE · ECHO · SPACE · VERB).

Bottom: `LINE PREVIEW` — the same 8-bar sequencer strip, so the user sees what GENERATE LINE wrote.

| engine knob | range | default |
| --- | --- | --- |
| UNISON | 1–8 | 1 |
| DETUNE | -200–200 | 124 |
| SPREAD | 0–100 | 55 |
| LEVEL | 0–100 | 70 |
| DRAGON | 0–100 | 0 |
| SUB | 0–100 | 0 |
| FM | 0–100 | 0 |
| SWING | 0–100 | 2 |
| CUTOFF | 0–100 | 100 |
| RESO | 0–100 | 0 |
| ATTACK | 0–200 | 9 |
| RELEASE | 0–400 | 5 |

---

## 9. Type

Inter / Segoe UI / system-ui. Numerals in values are 11 px 600. Labels 7–8 px, letter-spacing .18–.22em, uppercase, rgba(255,255,255,.4–.45). No display face needed — the photograph is the drama.

---

## 10. Files

```
index.html      the mockup (open in a browser)
css/real.css    all styling
js/real.js      grading, knobs, sequencer, banks
js/data.js      94 presets + knob definitions
assets/doors.jpg  main stage (BOX SEDAN) — doors open on speaker pods, trunk on subs
assets/hero.jpg   night-street version of the same car, behind the sheets
assets/candy.jpg  painted candy car (candy / cartoon presets)
assets/cars/      the rest of the lot: boat, fastback, sedan, vert, wide, donk, wagon, truck
OX8-REFERENCE-STUDY.md  what each reference image contains and where it was used
screens/01-plugin-face.png   1240 × 820
screens/02-808-bank.png
screens/03-theme-bank.png
screens/04-dragon.png
OX8-names.csv   the 94 names as data
paper.html      earlier flat-vector direction (superseded)
```

---

## 11. The 94 names

6 originals + 88 new. Paint / accent / tail are the exact hexes the mockup uses.

### ORIGINAL (6)

| name | paint | accent | tail | subs |
| --- | --- | --- | --- | --- |
| OX8 | #E6E1D6 | #E9A93C | #DE4B3F | duo |
| Candy 808 | #BADF4C | #E8433F | #E8433F | quad |
| Bubble | #63C9C2 | #F0C24B | #E24C46 | solo |
| Slab Sound | #E87A2E | #F6D06B | #D93A2B | duo |
| Memphis Tape | #CC3A34 | #F0C24B | #FF5A4D | duo |
| Low Country | #2E5A46 | #E8C46A | #E24C46 | solo |

### URBAN (10)

| name | paint | accent | tail | subs |
| --- | --- | --- | --- | --- |
| Block Party | #E2543C | #F5C445 | #E03B2E | duo |
| Trap House | #7A3B2E | #E8A33C | #E04A38 | solo |
| Neon Alley | #2E3A8C | #F050C8 | #F0479E | quad |
| Corner Store | #C8A24A | #E8513C | #D93A2B | duo |
| Gas Station | #4E8B6A | #F2D06B | #E24C46 | duo |
| Back Lot | #5A5E66 | #E9A93C | #DE4B3F | quad |
| Curb Crawl | #7B4FD1 | #F2D06B | #F0479E | solo |
| Southside | #2B6E8F | #F0C24B | #E24C46 | duo |
| Hood Night | #1F2A44 | #E9A93C | #DE4B3F | quad |
| Project Blues | #3A5FA8 | #F2E2A8 | #E04A38 | solo |

### MUSIC (12)

| name | paint | accent | tail | subs |
| --- | --- | --- | --- | --- |
| Phonk | #9270E4 | #F060D0 | #F0479E | quad |
| Drill | #3B7F6E | #E8D24A | #E24C46 | duo |
| R&B | #6A3E7A | #F2C6D8 | #E04A38 | solo |
| Trap | #B33B3B | #E9C46A | #D93A2B | duo |
| Lo-Fi | #8A7A5E | #D9C08A | #C2412E | duo |
| Gospel | #2F4A8A | #F2D06B | #E24C46 | duo |
| Jazz | #4A3F6B | #E8A33C | #DE4B3F | solo |
| Afrobeats | #2E8A5A | #F2C24B | #E03B2E | duo |
| Reggaeton | #2E7F8A | #F0603C | #E04A38 | quad |
| Rage | #8A1E3C | #F0503C | #FF5A4D | solo |
| Baile | #C63A7A | #F2C24B | #F0479E | duo |
| Jersey | #3A3F7A | #F07A3C | #DE4B3F | quad |

### ELEMENTS (10)

| name | paint | accent | tail | subs |
| --- | --- | --- | --- | --- |
| Andesite | #E6E1D6 | #E9A93C | #DE4B3F | duo |
| Obsidian | #2A2A32 | #B47BFF | #F0479E | quad |
| Basalt | #4A4A50 | #E9A93C | #DE4B3F | duo |
| Magma Core | #C2412E | #F2A03C | #FF5A4D | solo |
| Quartz | #E4E0EC | #8A6BC8 | #E04A38 | duo |
| Slate | #6A7078 | #C6CDD6 | #C2412E | quad |
| Pumice | #B8B2A6 | #8A8172 | #D93A2B | duo |
| Cinder | #7A4438 | #E8803C | #FF5A4D | solo |
| Granite | #8E8A84 | #3A3F4A | #C2412E | duo |
| Ironclad | #3E4450 | #C8A24A | #E04A38 | quad |

### FOOD (7)

| name | paint | accent | tail | subs |
| --- | --- | --- | --- | --- |
| Mango | #E8A02E | #F2D06B | #D93A2B | duo |
| Mint Chip | #4FAE8E | #7A4E3A | #C2412E | quad |
| Candy Apple | #D82E3A | #B6D94C | #FF5A4D | duo |
| Grape Drank | #6B3FA0 | #F060C8 | #F0479E | solo |
| Kool-Aid | #E8402E | #F2C24B | #FF5A4D | quad |
| Peach Cobbler | #E8A06B | #B04A2E | #D93A2B | duo |
| Banana Pudding | #EBD36A | #C8A24A | #C2412E | duo |

### SPACE (7)

| name | paint | accent | tail | subs |
| --- | --- | --- | --- | --- |
| Supernova | #8A2E6B | #F060C8 | #F0479E | quad |
| Nebula | #3A2E8A | #6FE0E8 | #DE4B3F | solo |
| Comet | #2E6BA8 | #F2D06B | #E24C46 | duo |
| Orbit | #2E3A5A | #E9A93C | #E04A38 | quad |
| Eclipse | #23202E | #F2A03C | #FF5A4D | duo |
| Lunar | #C6CBD6 | #5A6070 | #C2412E | solo |
| Asteroid | #6A6258 | #E8C46A | #D93A2B | duo |

### RETRO (7)

| name | paint | accent | tail | subs |
| --- | --- | --- | --- | --- |
| Synthwave | #B02E8A | #45D8E8 | #F0479E | quad |
| Jukebox | #7A2E2E | #E8C46A | #E04A38 | duo |
| VHS | #3A6E8A | #F050C8 | #DE4B3F | solo |
| Arcade Carpet | #4A2E7A | #F0C24B | #F0479E | quad |
| Cassette | #D8C8A0 | #C2412E | #C2412E | duo |
| Polaroid | #E8E2D2 | #6A7078 | #D93A2B | duo |
| Chrome 88 | #B8BEC8 | #2A2A32 | #C2412E | quad |

### GAMING (7)

| name | paint | accent | tail | subs |
| --- | --- | --- | --- | --- |
| Retro Console | #C2412E | #E8C46A | #E04A38 | duo |
| Speedrun | #2E8A4A | #F2D06B | #E24C46 | quad |
| Boss Fight | #7A1E2E | #F2A03C | #FF5A4D | solo |
| Power Up | #E8C22E | #2E8A4A | #C2412E | duo |
| Loot Drop | #6B2E9A | #45D8E8 | #F0479E | quad |
| Checkpoint | #2E6B7A | #E8C46A | #E24C46 | duo |
| Final Stage | #2A2A44 | #F0603C | #FF5A4D | solo |

### NATURE (8)

| name | paint | accent | tail | subs |
| --- | --- | --- | --- | --- |
| Cypress | #2E4A3A | #A8B86A | #E04A38 | duo |
| Swamp Moss | #4A5A32 | #C8C46A | #C2412E | quad |
| Kudzu | #4A6E32 | #E8D26A | #E24C46 | duo |
| Low Tide | #4A6E7A | #D8C8A0 | #D93A2B | solo |
| Palmetto | #2E5A46 | #E8C46A | #E04A38 | duo |
| Pine Barren | #35462E | #C8A24A | #C2412E | quad |
| River Bend | #2E5A6E | #C6D8E8 | #E24C46 | duo |
| Marsh Grass | #8A8A4A | #E8E2C6 | #D93A2B | solo |

### SPORTS (6)

| name | paint | accent | tail | subs |
| --- | --- | --- | --- | --- |
| Hurdle | #C24A2E | #E8C46A | #FF5A4D | duo |
| Fast Break | #2E6BA8 | #F2D06B | #E24C46 | quad |
| Slider | #2E8A6A | #E8E2C6 | #C2412E | duo |
| Overtime | #8A2E3A | #E9A93C | #E04A38 | solo |
| Ring Ready | #B02E2E | #F2D06B | #FF5A4D | quad |
| Kickoff | #2E4A8A | #E8C46A | #DE4B3F | duo |

### STUDIO (6)

| name | paint | accent | tail | subs |
| --- | --- | --- | --- | --- |
| 8FA Gold | #C8A24A | #F2E2A8 | #D93A2B | duo |
| Midnight Mix | #23233A | #6A5AC8 | #F0479E | quad |
| Brass Bus | #A87A3A | #E8C46A | #C2412E | solo |
| Tape Room | #4A4A42 | #D8C8A0 | #E04A38 | duo |
| Master Print | #2A2A2A | #E8E2D2 | #C2412E | quad |
| Monitor Grey | #6A6E72 | #E9A93C | #D93A2B | duo |

### HOLIDAYS (4)

| name | paint | accent | tail | subs |
| --- | --- | --- | --- | --- |
| Juneteenth | #B02E2E | #2E8A4A | #FF5A4D | duo |
| Blockoween | #E87A2E | #4A2E7A | #E04A38 | quad |
| Christmas Lights | #2E6B3A | #E8402E | #C2412E | solo |
| New Year Drop | #2A2E4A | #E8C46A | #F0479E | duo |

### CARTOON (4)

| name | paint | accent | tail | subs |
| --- | --- | --- | --- | --- |
| Bubblegum | #F08AB0 | #45D8E8 | #E04A38 | duo |
| Sunday Funnies | #E8D24A | #E8402E | #FF5A4D | quad |
| Toon Boom | #45C8E8 | #F0603C | #D93A2B | duo |
| Crayon Box | #F0603C | #45D8E8 | #C2412E | solo |

---

## 12. Controls to build

- `‹ ›` and arrow keys step presets; every step re-grades the render, renames the preset, reloads drum values and writes a new line.
- Knob drag: vertical, 160 px = full range, ring + needle + value update together.
- THEMES / DRAGON toggle their sheet; ESC returns to the studio.
- Pads are one-shot 808 hits; waveform animates while held.
---

## 13. Background scenes (KNOKKIN')

Ten photographs of empty night streets sit in `assets/scenes/`. They are real photographs of different kinds of street: no car, no people (only the market has shoppers, far away and out of focus). The downtown and boulevard shots have small shop signs, but they are out of focus and cannot be read. The car goes in front.

| street | file | base hue |
| --- | --- | --- |
| DOWNTOWN | `assets/scenes/downtown.jpg` | 168 |
| THE HOOD | `assets/scenes/hood.jpg` | 38 |
| PALM BOULEVARD | `assets/scenes/boulevard.jpg` | 330 |
| FREEWAY | `assets/scenes/highway.jpg` | 34 |
| BACK ALLEY | `assets/scenes/alley.jpg` | 40 |
| THE BRIDGE | `assets/scenes/bridge.jpg` | 42 |
| HILL STREET | `assets/scenes/hill.jpg` | 38 |
| NIGHT MARKET | `assets/scenes/market.jpg` | 34 |
| WAREHOUSE ROW | `assets/scenes/industrial.jpg` | 220 |
| SUBURB | `assets/scenes/suburb.jpg` | 222 |

Every theme parks on a street: there are no lots, no roadside and no indoor scenes. `lot.jpg`, `stadium.jpg`, `club.jpg` and `openroad.jpg` stay in the folder but no rule uses them.

Every theme in the Holidays family, twenty-four of them, has a photograph shot for the season instead of a graded street: Christmas (snow, house lights, a lit tree), Lunar New Year (red lanterns, fireworks), New Year and Independence (fireworks over the street), Halloween (fog, pumpkins, porch lights), Thanksgiving (autumn leaves, porch lights), Valentine (pink lights and hearts in the windows), Easter (blossom, pastel lights), Hanukkah (a lit menorah in a window, blue and white lights, snow), Diwali (oil lamps along the kerb, gold fairy lights, rangoli), Day of the Dead (marigolds, candles, paper cut banners, fog), Boxing Day (snow, wreaths, parcels by the doors), Mardi Gras (purple, green and gold lights, masks, confetti), St Patrick (green lights, shamrocks on the shops, mist), Kwanzaa (a kinara in a window, red, black and green ribbons, harvest baskets by the door), April Fools (balloons, bunting, chalk hopscotch on the wet high street), Mother's Day (hanging baskets and a florist's display on a terrace row), Father's Day (a grill on the porch, a lit workshop), New Year's Eve (fireworks over a lit shopping street), Groundhog (snow, a low stone wall, warm porches), Juneteenth (red, black and green bunting over a row of porches), Earth Day (leafy shopfronts and wooden planters), Cinco de Mayo (paper cut banners over a fruit market) and Lantern Festival (a lane of red and gold lanterns in mist). Those files replace the rendered JPGs of the same name in `assets/scenes/export/`, so the plugin and the sheet pick them up with no other change. The stage draws no moving weather over those 24: the picture already shows its snow, rain, fog or fireworks, so the run-time layer stays off for them and the flake in the photo is never crossed by a falling one. WET is the exception: the ten wet seasonal themes (Valentine, St Patrick, Easter, April Fools, Mother's Day, Father's Day, Thanksgiving, Kwanzaa, Diwali, Mardi Gras) show a wet street with no falling rain, so light rain draws over them.

The 158 KNOKKIN' themes are read from `Themes.cs` into `js/knokkin-themes.js`. Each theme gets its own street, the same way the plugin does it:

- **Street** from the family and the name. Every family has a short list of streets that fit it (for example Food gets the night market, downtown, the boulevard, the suburb and the hill), and a hash of the theme name picks one, so neighbours in a family rarely repeat. A name that names a street wins over that pick: Surf and Watermelon go to the boulevard, Motorsport and Storm to the freeway, Subway and Noir to the back alley, Comet and Aurora to the bridge, Golf and Sakura to the hill street, Chocolate and Mango to the market, Concrete and Minimal to the warehouse row, Forest and Christmas to the suburb. Across the 158 themes every street gets between 12 and 24 themes.
- **Weather** from the name: snow for Christmas, Hanukkah, Arctic, Ice, Hockey and the like; rain for Rain, Storm, Noir, Drill, Lightning and the like; fog for Halloween, Smoke, Dream, Forest and the like; clear for New Year, Independence, the boulevard and the bridge.
- **Grade** from the accent: a small `hue-rotate` (clamped to ±6 degrees), a `saturate` from the accent, and a `soft-light` wash of the accent and the second accent. When the theme colour is far from the street's own colour, the street loses some of its cast and takes more of the theme's light, so a red theme does not sit on a green street.
- **Weather is drawn on top**: snow flakes, rain streaks or fog haze, then a vignette and film grain.

`contact-sheet.html` shows all 158 themes at once, with the place and the weather under each, so a wrong match is easy to see. Each tile loads that theme's exported JPG, so the sheet shows exactly what the plugin shows; it draws the scene in the page only when the file is missing. The page is taller than one screenshot, so **SAVE SHEET PNG** draws the whole page into one canvas and posts it to the dev server; `screens/contact-sheet.png` is the saved sheet (1225 x 6554).
`scenes.html` shows one theme big, with the eight places as thumbnails, a family filter and a **SAVE JPG** button. `js/knokkin-themes.js` holds the theme list; `js/knokkin-scenes.js` holds the place, weather and grade rules for both pages.

---

## 14. KNOKKIN' mockup (our own design)

`knokkin.html` is our own design of the KNOKKIN' face, built from a study of the C# app in `CraftAnything/VSTs/Knokkin'/app`. It is a mockup, not a port: the layout, the type and the controls are ours.

- **The car is the plugin.** The stage holds one car render with the trunk and the doors open. Hotspots on the car open the 808 bank, the theme bank and the stereo deck, and write a new line.
- **Three rails.** Left: the skin and its three colours, then the street the skin parks in (a thumbnail from `assets/scenes/`), then genre, key and tempo. Right: the 808 with its scope and root, then the line with NEW KNOKK and EDIT IN PIANO ROLL.
- **The deck strip** holds the four knobs (ROLLS, SLIDE, DRIVE, DENSITY), the line with four bar locks, and the readouts.
- **Sheets:** 808 BANK (40 sounds, a card with the car, root, length and WEAR IT), THEME BANK (159 skins, family filter, RANDOM) and STEREO DECK (LCD with genre, key, length and a spectrum, 4/8 bars, LEGATO, FILTER, GENERATE LINE, 14 tone knobs and 9 FX).
- **One colour system.** A skin sets `--bg`, `--acc` and `--acc2` on the window; the face, the knobs, the line and the car all read those three values. The car is repainted by turning the photo's own teal to the accent hue.
- Files: `knokkin.html`, `css/knokkin.css`, `js/knokkin.js`. It uses `js/knokkin-themes.js` for the skins and `js/knokkin-scenes.js` for the street each skin parks in.

### Exported streets

`assets/scenes/export/` holds one JPG for every theme: 158 files, 1392 x 752, each named after its theme (`New Year.jpg`, `Cherry.jpg`, `R&B.jpg`), so the set drops into the plugin as it is. `manifest.csv` in the same folder lists the file, the theme, the family, the place and the weather. `export.html` rebuilds the whole set: it renders each theme and posts the JPEG to the dev server, which writes the file. It exports the street clean, with no painted weather: the plugin and the mock-up stage draw the moving weather, so a fixed drop never sits behind a moving one. The 24 themes that keep their own photograph are skipped, so a re-export cannot overwrite them. The save route (`/__save`) is in `server.js` and the folder is `assets/scenes/export/`.
