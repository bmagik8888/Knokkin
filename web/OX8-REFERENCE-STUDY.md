# OX8 — reference study

What was in the four reference images, detail by detail, and where each detail lives in the build.

---

## Image 1 — "EARLY 2000s" Trix car (real photograph)

A 1980s American B-body four-door sedan painted like a cereal box, shot at a gas station at midday.

**Body**
- Long flat hood, boxy three-box silhouette, thick C-pillar, upright rear glass, chrome bumpers front and rear.
- Two-tone paint, hard break line along the belt line: candy-apple **red** body and front clip, **lime green** roof, C-pillars and trunk lid.
- Everything glossy — clear-coat reflections of the canopy columns run down the doors.

**Graphics (all hand-painted, brushed, not stickers)**
- 3D **"Trix"** wordmark in green with a white outline and a hard black drop shadow, angled across the front door.
- The **rabbit mascot** drawn beside it, mid-run, white/grey with a pink nose.
- **"Candy Paint"** script in white on the rear quarter panel.
- **Scattered cereal pieces** — rings and puffs — spread across both doors, the front fenders and the quarters, each one outlined in black with a white highlight dot.

**Hardware**
- 24-inch **lime-green five-spoke wheels** with deep red lips and red drums/calipers behind them.
- Chrome door handles, chrome window surrounds, dark tint on every window.
- Lowered stance, tyres tucked.

**Setting and light**
- QuikTrip forecourt: red canopy columns, concrete apron, blue sky, tree line, a 79¢ price board.
- Hard midday sun from the left, crisp short shadows, strong specular highlights on the paint.

**Title treatment**
- "EARLY 2000s" in white and lime 3D letters, oblique, with a drop shadow.

**Taken into OX8:** the idea that a preset is *paint + graphics + wheel colour*, not just a colour. The candy palette (red / lime) is the reference for `Candy 808`, `Candy Apple`, `Bubblegum`, `Kool-Aid`, `Mango`, `Banana Pudding`, `Crayon Box`, `Sunday Funnies` and `Toon Boom`, which wear the painted candy render instead of the studio car.

**Not taken:** the mascot and wordmark are someone else's IP — the plugin gets its own motif (the 8FA hexagon), never a cereal character.

---

## Image 2 — teal studio sedan (stock PNG sample)

- 1980s **Cadillac-style four-door**, metallic teal, both front doors wide open.
- **Tan leather interior** visible through the openings; chrome side mouldings and handles; low stance.
- **24-inch chrome five-spoke rims** with teal inserts and black tyres, polished to a mirror.
- Backdrop is a **cyan-to-blue vertical gradient** with no floor, no shadow — the car floats.
- Watermarked stock preview (circles), plus a "PNG / Digital Download" caption. Not usable as an asset.

**Taken into OX8:** this is the exact staging of the main render — doors open, chrome rims, tan interior, gradient studio — rebuilt as a photoreal render so it can be licensed freely.

---

## Images 3 and 4 — flat vector speaker cars (Shutterstock comps)

Two colourways of the same drawing: **red / near-black** and **slate blue / yellow cones**. Both watermarked.

**Composition**
- Front three-quarter view, driver's door swung wide, trunk lid up.
- No background; a single soft ground shadow (image 3) or none at all (image 4).

**Door card (the important part)**
- **Four round woofers** in a 2 × 2 block, plus **two small tweeters** above them.
- Cones are flat circles with a darker centre cap and a thin ring.

**Trunk**
- One **large subwoofer** mounted in a black carpeted panel, plus a second, smaller one behind it.
- Trunk interior is matte black; the lid's underside is body colour.

**Other details**
- Five-spoke wheel with a flat face, dark tyre, no tyre lettering.
- Tinted glass drawn as flat near-black shapes with no reflection.
- Body: rounded 1990s import coupe, not boxy; side skirt and a small lip.

**Taken into OX8:** the **speaker counts and placement** — four woofers + two tweeters on the door pod, a bank of subs in the trunk. Both appear in the photoreal render so the "car is the plugin" story is readable at a glance: the door pods are the speaker pods, the trunk is the sub enclosure, the deck is the knob panel.

**Not taken:** the flat vector style (superseded by the photographic stage) and anything watermarked.

---

## Palette pulled from the references

| use | hex | source |
| --- | --- | --- |
| candy red | `#D2302E` | image 1 body |
| lime | `#B6D94C` | image 1 roof + wheels |
| teal metallic | `#2E8A8F` | image 2 |
| chrome highlight | `#E8EDF2` | image 2 trim |
| tan leather | `#B98A5E` | image 2 interior |
| studio cyan | `#5FC8D8` | image 2 backdrop |
| cone gold | `#F2C230` | image 4 speakers |
| slate | `#7E8AA8` | image 4 body |

These already exist in `js/data.js` as the paint / accent / tail triples for the 94 names.

---

## Detail checklist for whoever builds the plugin

- [ ] Car sits in a **gradient studio**, floor shadow only under the tyres.
- [ ] **Both doors open**, door card = 4 woofers + 2 tweeters, cones facing the viewer.
- [ ] **Trunk open**, two subs visible in a black carpeted well.
- [ ] **Five-spoke chrome rims**, colour inserts matching the preset accent.
- [ ] Paint changes per preset; candy presets get the painted/cereal render.
- [ ] Speaker cones pulse with the 808 envelope.
- [ ] Chrome trim catches a specular line from the top-left.
- [ ] No mascot, no cereal IP, no watermark, no stock text.
