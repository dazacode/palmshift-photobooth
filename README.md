# Palmshift Photo Booth

[Palmshift](https://github.com/piixell/palmshift) shows an illustration for every car
until a real photo of it is in its `photos` folder. This ScriptHook VI mod takes those
photos in your own game: press **F7** and, for each car without a photo, it spawns the
car a few metres in front of you, waits for it to settle, saves a picture of the middle
of the screen as `<VISE>\palmshift\photos\<id>.jpg`, and removes the car. F7 again stops.
The photos stay on your PC; nothing is uploaded or shipped.

> **Status: 0.1.0, not tested in game yet.** It builds, but the framing (car distance,
> angle and the crop) has not been checked against real screenshots. Expect to adjust it.

Stand on open, flat ground in daylight, with the camera behind you and the HUD as small as
you can make it.

## Install

With [Keystone](https://github.com/dazacode/keystone): put the `photobooth.asi` and
`mod.json` in `mods\dazacode.palmshift-photobooth\`. It needs ScriptHook VI 0.4+ and the
Palmshift mod (it finds the VISE folder that holds `plugins\palmshift.asi`).

## Build

Needs the ScriptHook VI SDK 0.4.0 and Visual Studio 2022 (C++). Set `SHVI_SDK` to the SDK
folder and run `build.cmd`. `tools/gen_catalog.py` makes `src/catalog.inc` from
Palmshift's `Catalog.cs`.

## License

GPL-3.0-or-later (`LICENSE`): the spawning code is VI Menu's trainer engine
(`src/trainer`, GPL). The car list comes from Palmshift (MIT, `LICENSE-PALMSHIFT`).
