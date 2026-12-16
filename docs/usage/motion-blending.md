---
title: Motion blending
description: Several animations on one character at once, and moving between them without a cut.
---

# Motion blending

Play several animations on one character at once, and move between them without a cut. A walk
underneath, an aim overlay on top, a one-shot reaction crossfading in — from files an animator
authored separately.

## Crossfading with a prop

The common case needs no code: give the view `transitionMs`, and a change of `animation`
crossfades instead of cutting.

```tsx
<SpriteStudioView
  source={SsAssets['Ringo/Ringo']}
  animation={state === 'moving' ? 'walk' : 'wait1'}
  transitionMs={250}
/>
```

With `transitionMs` at `0` (the default) a change sets the new animation up outright and heads
out into it. The first animation of a load is always set up outright — there is
nothing on screen yet to fade from. That outright switch is `setAnimation`, so it also takes any
overlay on tracks above 0 with it; with `transitionMs` above 0 the overlays stay.

::: warning Switch track 0 through one route
With `animation` driving track 0, switch it through the prop and not through the player's
`crossfade(0, …)`, `setTrackAnimation(0, …)` or `setAnimation`. The prop acts only when it
**changes**, so after a switch behind its back, writing the old name again does nothing. The
tracks above 0 are the player's alone.
:::

Everything else on this page goes through the player — the `player` of the view's ref, the one
`onLoad` hands over, or one you own on a scene.

## The model: a stack of tracks

Tracks fold onto the **setup pose** — the parts as they stand with no animation applied, the pose the
`.ssae` defines — in ascending order. Each track has an animation, an **alpha**
(how much of it survives onto the pose below) and a **blend mode**. A track changes only the attributes
its animation keys: an overlay keyed on the head leaves the legs to the tracks below, so laying a
whole-body animation such as Ringo's `attack1` on track 1 is not a partial overlay.

```mermaid
flowchart BT
    setup["Setup pose"]
    t0["Track 0 — 'walk'<br/>the structure"]
    t1["Track 1 — 'aim_up', alpha 0.5, additive"]
    t2["Track 2 — 'blink', alpha 1.0, mix"]
    out["The pose that gets drawn"]

    setup --> t0 --> t1 --> t2 --> out
```

**Track 0 is special.** It is what `setAnimation` lays, and its animation is the one the player
reports: `currentAnimation`, `isPlaying`, `isFinished`, `justLooped`, the frame, the events and
`canvasBox` all follow it (the box a view fits against stays the canvas of the animation the load
started on — see [Basic playback](./basic.md#where-the-box-comes-from)). The tracks above it are overlays.

| Blend mode | What it does |
|---|---|
| `SsTrackBlend.mix` | Lerps toward the track's pose. At alpha 1 the track wins outright |
| `SsTrackBlend.additive` | Adds the track's **offset from the setup pose**, so what is underneath still shows through — the mode for an aim, a lean, a breath |

## Laying an overlay on

`walk`, `run` and `wait1` on this page are Ringo's. The overlays — `aim_up`, `hit_react`, `look_lr`,
`blink` — stand for animations of your own that key only some parts; Ringo has none. A name the pack
does not have is refused with a console warning, and the track is not laid.

```ts
import { SsTrackBlend } from 'react-native-spritestudio'

player.setTrackAnimation(1, 'aim_up') // an overlay
player.setTrackBlend(1, SsTrackBlend.additive)
player.setTrackAlpha(1, 0.5) // half strength

// ... and take it off again
player.clearTrack(1)
```

`clearTrack` refuses track 0 — fade it to alpha 0 instead, which settles the character onto the
setup pose.

::: warning `setAnimation` collapses the stack
Selecting an animation outright lays it on track 0 and takes every other track — overlays, fades
and their settings — with it. Lay overlays again after one. A crossfade on track 0 keeps them.
:::

## Fading, rather than cutting

Fades run on the playback clock: start one and keep drawing. On a paused or stopped player the
fade waits too.

```ts
// Swap what a track is playing, over 400 ms, starting from wherever it is now.
player.crossfade(0, 'run', 400)

// Drive a track's alpha somewhere, over 250 ms.
player.fadeTrack(1, 0, 250) // fade the overlay out
player.fadeTrack(0, 0, 600) // settle the whole character onto the setup pose

player.trackFadeProgress(0) // 0–1, or null when nothing is fading
player.cancelTrackFade(1)
```

### What a crossfade on track 0 changes, and when

The incoming animation takes track 0 over **when the fade begins**, not when it ends:

* `currentAnimation` names it straight after the call, so `setAnimation` with the name the fade
  left behind switches back rather than doing nothing. `onAnimationChanged` fires;
  `onAnimationStarted` does not, because a switch that keeps playing is not a `play()`. The
  canvas follows it too.
* Its cell, visibility and other values that cannot be blended show from the first frame of the
  fade. Its playback state is what `isFinished` and `onAnimationFinished` report: the outgoing
  animation running out during the fade does not finish the player.
* Its events fire from the start; the outgoing animation's fall silent (see
  [Events](#events)).
* It plays with the transport you set — speed, frame rate, frame skip, direction and loop count —
  as if `setAnimation` had switched to it, from the head of its whole length.

Everything the track was playing fades out together, keeping its proportions. A second
`crossfade` during a fade takes the fade in flight over as it stands, so the pose does not jump;
nor does a `crossfade` after `cancelTrackFade`, or from a track mixing several animations.

A box measured with `frameScope="animation"` is not measured again for a crossfade: measuring sets
the animation up, which would collapse the stack.

## Mixing two animations on one track

A track can carry more than one animation, mixed by **weight** — the way a walk and a run blend by
how fast the character moves. Each one is a *source*, named by a handle (a number; not the view's
`source` prop). The package has no per-frame callback for the "every frame" parts below: drive them from
a clock of your own — a `requestAnimationFrame` loop, a Reanimated frame callback, or an interval, as the
example app does:

```ts
const walk = player.trackMainSource(0)!
const run = player.addTrackSource(0, 'run', 0)! // beside the walk, silent for now

// every frame, from the character's speed: t is 0 walking to 1 running
player.setSourceWeight(walk, 1 - t)
player.setSourceWeight(run, t)
```

* Weights are **ratios within the track**: `(0.7, 0.3)` and `(7, 3)` mix alike. The track's
  strength is still its alpha.
* A walk and a run of different lengths drift apart. Lay the run with the track's sync at
  `SsTrackSync.start` (below) to start it in step, or seek it with `setSourceFrame`.
* A handle stays valid until its source is released: a crossfade completing, `setTrackAnimation` or
  `clearTrack` on its track, or `setAnimation`. Handles are reused, so read `trackMainSource` again rather than keep one.

## Starting in step with track 0

An animation laid on a track starts from the head of its section. Lay a run over a walk that is
half-way through its stride and the feet disagree. Set the track's **sync** to
`SsTrackSync.start` and what is laid on it next starts at the **phase** track 0 stands at — how
far through its section it is, from 0 at the start towards 1 at the end — so animations of
different lengths line up by proportion:

```ts
import { SsTrackSync } from 'react-native-spritestudio'

player.setTrackSync(0, SsTrackSync.start) // set it before laying
player.crossfade(0, 'run', 400) // run starts at the walk's phase
```

| Sync | Where a laid animation starts | Suited to |
|---|---|---|
| `SsTrackSync.free` (default) | The head of its section | One-off motions: a blink, a mouth shape, a hit reaction |
| `SsTrackSync.start` | The same fraction of its section as track 0's animation | Cyclic motions over one another: walk and run |

It aligns **once**, when the animation is laid, and it belongs to the track like its alpha and
blend: `setAnimation` resets it.

## A track's playback settings

The speed, the frame-rate override, frame skip and the direction belong to the **track**, not to
the animation on it: they reach every animation on the track, both sides of a crossfade included,
and every one laid on it later.

```ts
import { SsPlaybackDirection, SsPlaybackStyle } from 'react-native-spritestudio'

player.setTrackSpeed(1, 0.5)
player.setTrackFrameRate(1, 24)
player.setTrackFrameSkipEnabled(1, false)
player.setTrackPlaybackDirection(1, SsPlaybackDirection.forward, SsPlaybackStyle.pingPong)
```

Track 0's are the transport: `setSpeedScale` is track 0's `setTrackSpeed`, and so on — either
name sets the same value, and the player keeps it across a reload. The **loop count** is the
animation's, not the track's: laying an animation starts it looping forever, so state it after
laying, and watch the track end. Track 0's is `setLoopCount` (or `setTrackLoopCount(0, …)`), which
the player puts back on every animation track 0 switches to.

```ts
player.setTrackAnimation(2, 'hit_react')
player.setTrackLoopCount(2, 1) // once, then hold the last frame

// each frame
if (player.isTrackFinished(2)) {
  player.fadeTrack(2, 0, 120) // a finished track holds its last frame until you act
}
```

`trackJustLooped(track)` is the per-tick pulse, as `justLooped` is for track 0; both read false
after a tick that did not run. Neither a track above 0 finishing nor looping fires a callback;
only track 0's end is `onAnimationFinished`. While the rest of the stack still moves the pose, the
player keeps ticking after track 0 has finished: a fade, or a source other than track 0's main one
still playing where it is heard, one added to track 0 included. A track that is cleared, finished,
at alpha 0, weighted to 0 or at speed 0 does not keep it ticking.

## Scrubbing a track

Author a control axis as an animation — a head turning from full left to full right, an eyelid
opening — then do not *play* it. **Scrub it** with whatever value you are tracking:

```ts
player.setTrackAnimation(1, 'look_lr')
player.setTrackBlend(1, SsTrackBlend.additive)
player.setTrackSpeed(1, 0) // it does not advance on its own
player.setTrackFrame(1, headYawFrame) // ... you drive it
```

## Events {#events}

Only track 0's main source fires events by default. Every event carries the `source` that fired
it, the same handle `trackMainSource` and `addTrackSource` give out.

* To hear another source, lower its threshold to its weight or below with
  `setSourceEventThreshold`. A threshold belongs to its source: the source `setTrackAnimation` or
  `crossfade` lays on a track above 0 starts at the default again, so lower it again after each change
  of animation.
* **The outgoing side of a crossfade falls silent when the fade begins** — the moment the
  incoming side starts firing. `setTrackOutgoingEventThreshold(track, 0.5)` keeps it firing
  through the first half of the fade. If you count events, this is the setting that changes what
  you count.

## Reading back, and refusals

Every value read returns `null` where there is nothing to report (the state reads `isTrackFinished` and
`trackJustLooped` return `false`) — `trackAlpha(3)` on a player with two
tracks, `trackFadeProgress(0)` with no fade in flight. `trackCount` says how many tracks exist.

A command that did nothing returns `false` (`addTrackSource`, `null`) and says why on the console:
once per call and target, so a state machine repeating it every frame writes one line.

## Two limits {#two-limits}

* **Instance and effect children are not layered.** A part that plays another animation runs its
  own playback, driven from the frame the root composes. Which key drives such a child across a
  crossfade on track 0 is outside motion blending too. One with independent playback moves only
  while track 0 plays: it stops when track 0 finishes, even if an overlay keeps moving the pose.
* A track's **alpha** is its strength. Where several animations share one track, a source's
  *weight* only sets proportions among them — it is not a second volume control.
