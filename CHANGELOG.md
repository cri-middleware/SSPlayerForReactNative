# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Fixed
- **A wrong animation name leaves a measured character as it is.** With `measure`, `setAnimation` with
  a name the pack does not have dropped the measured box, so the character changed size, and a load
  with such a name played another animation of the pack.
- **`ssUnload` during an `ssPreload` frees the pack.** The preload went on to keep the pack and its
  textures until a second `ssUnload` or `ssClearCaches`.
- **Effects and nested instances start right inside an instance that starts partway.** After a seek
  into the middle of an instance without independent playback, those inside it were drawn as at its
  section's start: for one frame while playing, and until the next frame when paused or stopped.

## [7.0.0] - 2026-12-24

### Changed
- **The native core is no longer in the npm package**, which shrinks from about 12 MB to under
  1 MB. The first `pod install` and the first Gradle build download it from the SpriteStudio-SDK
  release the package pins and check it against the checksum the package carries. Builds without
  access to github.com set `REACT_NATIVE_SPRITESTUDIO_BINARIES_URL` to a mirror.
- **The FlatBuffers headers the package ships are 26.12.11, up from 25.12.19.** How a `.ssab` is
  read and drawn does not change.
- **Instance and effect parts with independent playback move only while the player is playing.**
  They used to keep running through a `pause()` (and so `playing={false}`), and after the
  animation finished while another track or a fade was still moving. Now they hold with the player
  and carry on with `resume()`, as SpriteStudio's preview does. A paused player with such parts no
  longer ticks or redraws.

### Fixed
- **An effect part shown again on a stopped player draws its particles at once.** Clearing the
  override that hid it left it empty until the player next played or was seeked.
- **A color or cell override with `overwriteOnNextKeyframe` holds from the start frame.** Set before
  `play()`, or after it and before the first tick, it was handed back to the animation at once on a
  part that has a key on that frame. It now lasts until the next key.
- **An effect part keeps going through a crossfade that changes only its independent playback.** When
  both animations key the same effect on the same frame, it carries on from where it is instead of
  starting over.
- **The Android build raises no Gradle deprecation warnings from this package.** `android/build.gradle`
  set `namespace`, `prefab` and `buildConfig` with the space syntax, which Gradle 9 deprecates and
  Gradle 10 removes.

## [7.0.0-beta.2] - 2026-12-02

### Fixed
- **Textures load with React Native Skia 3.8 and later.** Skia renamed
  `Skia.Image.MakeImageFromEncoded` to `MakeFromEncoded`, so every texture failed to load and
  nothing was drawn.
- **Android builds with React Native Skia 3.11 and later**, which downloads its Skia binaries at
  build time instead of depending on `react-native-skia-graphite-android`.

### Changed
- **React Native Skia `3.13.1` or newer is required** (was `3.6.1`).

## [7.0.0-beta.1] - 2026-11-18

### Added
- **Initial public release.** `react-native-spritestudio`, a React Native player for SpriteStudio
  animations (`.ssab`). The SpriteStudio-SDK Rust runtime and the Skia draw calls run in C++ under
  Nitro Modules (JSI); no vertex passes through JavaScript.
- **Components**: `<SpriteStudioView>`, an ordinary view, and `<SpriteStudioScene>`, which draws a
  whole cast through one canvas and one clock.
- **Drawing**: Normal, Mesh, Shape, Instance and Effect parts; mask and clipping on Normal, Mesh and
  Shape targets; the full framebuffer blend table; PartColor; the thirteen `ss-*` integration shaders.
- **Playback** that follows the display's refresh rate and the speed you set, not the authored fps.
- **Events**: user data, audio cues and signals as callbacks. Audio is reported, not played.
- **Per-part overrides** to recolour, hide or swap a part at runtime, and `fit` / `align` placement.
- **UI**: `react-native-spritestudio-ui`, a package of its own, makes an animation a button whose
  states play its labels, pressable on its parts and still under reduced motion. The player gains
  the calls it is built on: `setAnimationSectionByLabel` / `getLabelTable`, and `getPartQuad` /
  `hitTestPart`.
- **Motion blending**: layer animations on tracks and crossfade between them, through the player
  (`crossfade`, `setTrackAnimation`, `addTrackSource`, per-track speed, loop count and the rest) or
  the `transitionMs` prop. Every event carries the `source` that fired it.
- **Platforms**: iOS 15.1+ and Android API 26+ with Vulkan, on the New Architecture only, with an Expo config
  plugin. On the web the package imports safely but does not play.
- **Documentation**: bilingual (EN/JA) documentation site.

### Known Limitations
- `Nines` and `Text` parts are not drawn, and a masked Effect draws unmasked. These and the other
  constraints are listed in [Limitations & Scope](./docs/limitations.md).
- Constraints inherited from the shared runtime are documented in
  [Shared Limitations](https://cri-middleware.github.io/SpriteStudio-Docs/sdk/limitations/).
