import { onCachesCleared, ssImageCache } from '../core/caches'
import { SpriteStudioPlayer } from './SpriteStudioPlayer'
import {
  preloadResource,
  resolveSourceUri,
  unloadResource,
  type SsSource,
} from './source'

/** What one preload holds so far, so `ssUnload` can give back exactly that. */
interface Claim {
  pack: boolean
  atlases: string[]
}

const preloaded = new Map<string, Claim>()
// `ssClearCaches` gives back every lease this map stands for, so it goes too.
onCachesCleared(() => preloaded.clear())

/**
 * Loads a pack and its atlases ahead of the mount that needs them.
 *
 * Both halves matter and the second is the slower one: parsing the `.ssab`
 * happens in C++ against bytes that never enter the JS heap, while every
 * texture is a PNG decode. A `<SpriteStudioView>` that mounts against a warm
 * cache draws on its first frame instead of showing `placeholder` while the
 * atlas arrives.
 *
 * The way the textures get warmed is by loading a whole player and throwing it
 * away — there is no shorter route, because the texture list is read out of the
 * `.ssab` by a **context**, which is a player. What survives the throwaway is
 * exactly the cache entries, retained so its `dispose` does not evict them.
 *
 * Balanced by `ssUnload`, or by `ssClearCaches` for the lot. Calling it twice
 * for one source is safe and does the work once.
 */
export async function ssPreload(
  source: SsSource,
  options?: { animation?: string }
): Promise<void> {
  const uri = resolveSourceUri(source)
  if (preloaded.has(uri)) return
  // Claimed before the first await, so two screens preloading the same pack at
  // once do not both run the throwaway player.
  const claim: Claim = { pack: false, atlases: [] }
  preloaded.set(uri, claim)
  // `ssUnload` and `ssClearCaches` give back what the claim held when they came;
  // whatever arrives after that is this function's not to keep.
  const isHeld = (): boolean => preloaded.get(uri) === claim

  try {
    await preloadResource(source)
    if (!isHeld()) {
      unloadResource(source)
      return
    }
    claim.pack = true
    const player = new SpriteStudioPlayer()
    try {
      await player.load(source, { animation: options?.animation })
      if (!isHeld()) return
      claim.atlases = player.textureCacheKeys
      for (const key of claim.atlases) ssImageCache.retain(key)
    } finally {
      // The player has done its job. Its leases go back; the retained ones stay.
      player.dispose()
    }
  } catch (error) {
    if (isHeld()) {
      preloaded.delete(uri)
      unloadResource(source)
    }
    throw error
  }
}

/**
 * Gives back what `ssPreload` retained.
 *
 * A pack still mounted somewhere stays loaded — this drops the preload's own
 * lease, not everybody's.
 */
export function ssUnload(source: SsSource): void {
  const uri = resolveSourceUri(source)
  const claim = preloaded.get(uri)
  if (claim == null) return
  preloaded.delete(uri)
  for (const key of claim.atlases) ssImageCache.releaseRetained(key)
  if (claim.pack) unloadResource(source)
}

/** Sources currently held by `ssPreload`. */
export function ssPreloadedSources(): string[] {
  return [...preloaded.keys()]
}
