---
title: Installation
description: Whether this package fits your app, how to install it, and getting the native build ready.
---

# Installation

For adding the player to **your own app** — whether you go on to use nothing but
`<SpriteStudioView>`, or reach for events, part overrides and custom textures.
The install is the same either way. To work on the player or the Rust core
instead, see the [Build Guide](../development/build.md).

**Your app needs a native build.** This page adds the package and gets the build ready; the
[Quick Start](./quickstart.md) builds the app once a pack is in place.

## 1. Check it fits

| | |
|---|---|
| React Native | `0.88` (from `0.88.0`), **New Architecture** |
| React | `19` (from `19.3.0`) |
| React Native Skia | `3` (from `3.13.1`) |
| Reanimated | `4` (from `4.6.0`) |
| Expo | SDK 58 |
| iOS | 15.1+ |
| Android | API 26+, with Vulkan |
| SpriteStudio | projects made in 7.6 or later |

Not supported: **Expo Go** (see step 3) and Windows / tvOS / visionOS.

**On web the package has no implementation.** A web build still succeeds, but rendering one of its
components there throws, so an app that also ships web renders the player only on native (behind a
`Platform.OS !== 'web'` check). For SpriteStudio on the web
use [SpriteStudio Player for Web](https://github.com/cri-middleware/SSPlayerForWeb) instead.
Full detail in [Limitations & Scope](../limitations.md).

## 2. Install

```bash
npx expo install react-native-spritestudio react-native-skia react-native-nitro-modules react-native-reanimated react-native-worklets
```

The other four are what the package needs alongside it — the drawing backend, the JSI bindings,
Reanimated, and the worklets package that Reanimated itself requires as a peer. `expo install` is used
in place of `npm install` because it picks the versions Expo has tested for Reanimated and worklets.

The native core is **not in the npm package**. The first native build — `pod install` on iOS, the
Gradle build on Android — downloads it from the
[SpriteStudio-SDK release](https://github.com/cri-middleware/SpriteStudio-SDK/releases) this version
of the package pins, checks it against the checksum the package carries, and keeps it for later
builds. There is no Rust toolchain to install. Install from npm: the built JavaScript and that pin
are in the published package, not in the git repository.

## 3. Get ready to build

**Expo Go cannot run it.** Expo Go ships a fixed set of native modules and this
one is not among them, so you need a **development build**. Fast Refresh and the
dev menu still work; what you give up is scanning a QR code into someone else's
binary.

**Android's `minSdkVersion` has to be 26**, React Native Skia 3's floor, and React Native projects
default lower. Before the first build, install `expo-build-properties`:

```bash
npx expo install expo-build-properties
```

and add this entry to the `plugins` array in `app.json`:

```json
{
  "expo": {
    "plugins": [
      ["expo-build-properties", { "android": { "minSdkVersion": 26 } }]
    ]
  }
}
```

The first build comes once a pack is in place: [Quick Start](./quickstart.md) ships one, builds
the app and plays it — it adds this package's own entry to the same `plugins` array, beside this one — and autolinking picks the package up on both platforms.
[Preparing assets](./assets.md) explains the conversion behind it.

## Troubleshooting the install

::: details The build fails, or the app crashes on launch

**Two copies of a native module.** This is the common one: keep one copy of
each peer. Check with `npm ls react-native-skia`; in a monorepo, pin every peer
at the root.

**`react-native-worklets` is missing.** Reanimated 4 declares it as a peer of
*its* own rather than depending on it, so your app has to install it. The
command in step 2 already does.

:::

::: details The first build cannot download the native core

The first `pod install` and the first Gradle build download `spritestudio-sdk-static-libs.zip` from
`github.com/cri-middleware/SpriteStudio-SDK/releases`. They go through the proxy the build already
uses: `https_proxy` for `pod install`, `systemProp.https.proxyHost` in `gradle.properties` for
Gradle.

Where github.com cannot be reached, put the archive on a mirror or in a local directory as
`<version>/spritestudio-sdk-static-libs.zip`, and set `REACT_NATIVE_SPRITESTUDIO_BINARIES_URL` to
that location (`https://…` or `file:///…`) for both builds. The version is in
`node_modules/react-native-spritestudio/native/VERSION`. The checksum is still checked, so a mirror
can only serve the same archive.

:::

::: details Which Skia, and which Nitro Modules

`react-native-skia` is React Native Skia 3 (`3.13.1` or newer). `@shopify/react-native-skia` (v2) does
not stand in for it and cannot be installed beside it — remove it first. `react-native-nitro-modules`
must be on the `0.37` line (from `0.37.0`).

:::
