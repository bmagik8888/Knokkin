# KNOKKIN' theme backgrounds

This folder adds the 158 theme streets to the plugin.

## What the plugin reads

`assets\scenes\export\` holds one JPG per theme, named after the theme (`Christmas.jpg`, `R&B.jpg`, `New Year's Eve.jpg`), plus `manifest.csv`. The manifest gives each theme's file, place and weather. The app looks a theme up by its name, so a new file works as soon as it is in that folder. A theme with no file falls back to the drawn street, so the stage never goes empty.

## Add or refresh the themes

Double-click **`add-themes.cmd`**, or run it in a terminal:

```
add-themes.cmd                          copies the set from the mockup folder
add-themes.cmd -Build                   copies, then builds the plugin
add-themes.cmd -From "D:\my\export"     copies from another folder
```

The script copies the JPGs and `manifest.csv` into `assets\scenes\export\`, deletes files that are no longer in the set, and says how many themes it found and if any theme has no file.

## Add one theme by hand

1. Save the picture as `assets\scenes\export\<theme name>.jpg`, 1392 x 752.
2. Add a row to `manifest.csv`: `file,theme,family,place,weather` — for example `Christmas.jpg,Christmas,Holidays,SUBURB,SNOW`.
3. Start the plugin. No rebuild is needed unless the file did not exist at the last build.

The weather word (`SNOW`, `RAIN`, `FOG` or `CLEAR`) tells the stage which moving weather to draw over the picture. The 24 Holiday photographs take a weather word too, but the stage draws no moving weather over them: the picture already shows its snow, rain, fog or fireworks, and two weathers at once read as frozen drops behind falling ones. WET is the exception: a wet street photo has no falling rain in it, so light rain draws over it.

## Where the set comes from

`C:\Users\BMagix\CraftAnything\VSTs\Knokkin'\web\assets\scenes\export` — made by `export.html` and the seasonal photos in that project. `contact-sheet.png` in that project's `screens` folder shows all 158.
