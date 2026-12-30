# How it works

This page describes version 2.1.3, for Kingdom Come: Deliverance 1.9.8 (Steam build 22623230).

## Why the game's own contact shadows stop at about 3 m

Four limits stack up, and no console variable changes the reach (`r_ShadowsScreenSpace` only turns them on: 0 off, 1 sun, 2 all lights).

| Limit | Where | Effect |
|---|---|---|
| Distance fade | `CalculateDetailSSShadow` in `ShadowCommon.cfi` | Full strength up to 2 m from the camera, gone at 3 m. |
| Tiny ray | same function | 16 steps, the last one 3.4 cm from the surface. |
| First cascade only | renderer, `FX_DeferredShadowPass` | Only pixels in the nearest sun shadow cascade get them. |
| Cascade edge fade | `DeferredShadowPS` in `ShadowMaskGen.cfx` | They fade out at that cascade's border. |

They also skip grass, leaves and cloth as receivers.

## How the shadows are drawn

The method is [Bend Studio's screen space shadows](https://www.bendstudio.com/blog/inside-bend-screen-space-shadows/) from Days Gone. The plugin `KCDFarContactShadows.asi` runs it on the game's own graphics device.

1. **When.** The game draws the sun shadows cascade by cascade into a mask. After the last cascade the plugin does its work, then puts back every graphics state it changed.
2. **Where the sun is.** A small compute shader finds the sun's place on the screen from the game's camera matrix and splits the screen into up to 8 dispatches around it.
3. **The search.** The main compute shader walks in lines of pixels toward the sun through the game's depth picture. For every pixel it checks each pixel on the way: 124 for Quality, 60 for Performance. If one is in front of the line to the sun, the pixel is in shadow.
4. **Soft ends.** Within the first 4 pixels a single blocking pixel gives full shadow, so contact points stay dark. Beyond them the result is the average of 4 groups of samples, and the last 8 samples fade out.
5. **Into the picture.** A full-screen draw puts the result into the game's sun shadow mask. The darker value wins, so the game's normal shadows stay as they are.

Shadows reach over the whole view and fade out between 2.5 and 4 km. The sky is skipped, and surfaces turned away from the sun get no contact shadow, because the sun does not reach them anyway.

Their length is counted in pixels of the render resolution. With DLSS or FSR upscaling the picture is rendered smaller, so the same number of pixels covers more of it.

The compiled shaders are part of the plugin, because Proton's shader compiler can't build this source.

## Rules added for this game

- **Thin blockers.** Depth alone doesn't tell how thick something is. A blocker only a few pixels wide with free space on both sides (rope, stick, wire) counts as thin, so it doesn't cast a shadow like a wall.
- **Grass and leaves** receive contact shadows, and the thin rule does not apply to them. The averaging in step 4 softens them: a blade one pixel wide gives about a quarter of a full shadow.
- **Hanging cloth** (tents, awnings, laundry, curtains) is a thin sheet that the sun shines through, so its folds and seams would cause dark wedges.
  - It never casts a contact shadow, and gets none where the sun shines through it from behind. The sunlit side gets them as usual.
  - It is recognised by its material values: translucent, with the translucency colour of one of the game's cloth presets. Where plants share a preset, the specular value decides. Seams blended over the cloth are included.

## Torches, candles and other local lights (experimental, off by default)

With `LightShadows = 1` in the settings file, other lights get contact shadows as well.

- **Where.** The game computes all local lights in one compute shader, `TiledDeferredShadingCS`. While the switch is on, the plugin gives the game a copy of it with one addition: before a light is added to a pixel, a short ray goes from the pixel toward that light through the depth picture. If something is in the way, that light gets darker there.
- **Which lights.** Point lights and spotlights, both with and without a shadow map of their own. Lights without one gain the most, for example the candles on a desk. Area lights and the engine's ambient fill lights are left out.
- **How far.** The ray is up to 0.5 m long and takes up to 32 steps. The shadows fade out toward 30 m from the camera.
- **Which shader.** `Engine/shadercache.pak` holds 28 compiled variants of it. The plugin recognises 25 by their checksum and has a changed copy of each. It leaves anything else alone, for example the 3 variants of the engine's experimental full GI mode (`e_svoTI_IntegrationMode 2`).
- **Off means off.** If the switch is off when the game starts, the plugin does not hook the creation of shaders at all. That is why turning it on for the first time needs a restart.

## Why it needs a plugin and a shader

The mod's pak holds a changed `ShadowMaskGen.cfx`, the game's sun shadow shader. It lets the plugin turn the shader's own contact shadows off and draw better ones, and it holds the fallback (below).

A pak alone is not enough. `Engine/shadercache.pak` holds precompiled versions of the two sun shadow shaders (`shadowmaskgen@deferredshadowps.fxcb` and `@deferredshadowvs.fxcb`), and the game keeps using those even when a mod brings new source.

The plugin hooks the function that opens a shader cache file, `CResFile::mrOpen`, and answers "not there" for those two:

1. About 2 s after the start the game loads every cached shader, before it opens the mods' paks. The two files are always refused here.
2. After about 6 s it looks up the sun shadow shader again. The plugin reads the source the game would compile, and refuses the cached file only if that source is this mod's.

So without the mod's pak the game uses its own shaders and has its normal sun shadows. With it, the game compiles the mod's shader once and keeps the result.

The plugin holds no addresses. It finds each function through a text that only that function uses, then checks the code around it. If something doesn't match exactly once, it changes nothing and writes the reason to `KCDFarContactShadows.log`.

## Settings

- **The row in the graphics settings.** The page `MM_AdvancedGraphics.xml` is a flow graph. The plugin adds the row to its text in memory while the game loads it, and connects it to a console variable, `r_FarContactShadows`. It works next to the rows of the DLSS mod.
- **Strength and thickness** come from `KCDFarContactShadows.ini`, which is read again when it changes.
- **Off** uses the game's own contact shadow function. At the Low shadow setting (`r_ShadowsScreenSpace 0`) there are no contact shadows at all, as in the original game.
- **To the shader.** The plugin writes the settings into the constants of the sun shadow pass before it runs, and puts the old values back afterwards.

## Fallback

If the graphics device or the game's pictures are not where the plugin expects them, the changed `ShadowMaskGen.cfx` draws the contact shadows itself: 24 steps toward the sun (12 for Performance), over 6 % of the distance to the camera, in every cascade. For Quality one more pass covers what lies past the last cascade. These shadows are coarser. The log then says `using the shader's ray`. If the pictures were missing only for a while, the plugin tries again after a pause.

## Proton / Steam Deck

The game compiles `ShadowMaskGen.cfx` when it runs, and under Proton that is done by Proton's own compiler (vkd3d-shader). Several versions can't build the game's shadow helper functions, and a failed compile means no sun shadows at all. The mod's shader therefore has its own copies of those functions, with the same maths in plain floats. The game's originals stay in place for every other shader.

All 128 variants of it compile with Microsoft's compiler and with the vkd3d-shader versions of Proton 9, 10, 11 and Experimental (640 of 640, test bench in `tools/compat/`). Proton 8 and older can't build it and are not supported.

## Known side effects

- Only what is on the screen can cast a contact shadow. A blocker outside the picture or hidden behind something else casts none.
- The grass along the Vranik palisade and a few small forest roots share a tent's material values, so the mod treats them as cloth.
- If a game update changes `ShadowMaskGen.cfx`, the mod's copy hides the new version. `build.sh` reports when the game's file differs from 1.9.8.
