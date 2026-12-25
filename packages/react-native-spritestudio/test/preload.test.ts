import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest'

import { ssClearCaches, ssImageCache } from '../src/core/caches'
import { ssPreload, ssPreloadedSources, ssUnload } from '../src/player/preload'
import type { SsTextureInfo } from '../src/specs/SsRuntime.nitro'
import { SsInternalPlayer } from './support/fakeInternalPlayer'
import { SsRuntimeModule, definePack, resetFakeRuntime } from './support/fakeRuntime'
import { loadResource, preloadResource, resetFakeSource, unloadResource } from './support/fakeSource'
import { SsTextureRegistry } from './support/fakeTextureRegistry'

vi.mock('../src/runtime', () => import('./support/fakeRuntime'))
vi.mock('../src/core/SsInternalPlayer', () => import('./support/fakeInternalPlayer'))
vi.mock('../src/core/SsTextureRegistry', () => import('./support/fakeTextureRegistry'))
vi.mock('../src/player/source', () => import('./support/fakeSource'))

const PACK = 'ss/overall/Basic.ssab'

/** One atlas carried inside the pack, so warming it needs no fetch. */
const embedded = (name: string): SsTextureInfo => ({
  textureHash: SsRuntimeModule.hashString(name),
  name,
  imagePath: '',
  embeddedLength: 3,
})

beforeEach(() => {
  resetFakeRuntime()
  resetFakeSource()
  SsInternalPlayer.reset()
  SsTextureRegistry.reset()
  definePack(PACK, { animations: ['Idle'], textures: [embedded('common')] })
})

// `preloaded` is a module singleton, so an unbalanced preload would follow the
// next test in as a cache hit it never asked for.
afterEach(() => {
  for (const uri of ssPreloadedSources()) ssUnload(uri)
  ssClearCaches()
})

describe('ssPreload', () => {
  // The texture list is read out of the `.ssab` by a context, which is a player,
  // so warming the atlases means loading one and throwing it away.
  it('keeps the atlases the throwaway player decoded', async () => {
    await ssPreload(PACK)

    expect(ssImageCache.size).toBe(1)
    expect(ssPreloadedSources()).toEqual([PACK])
  })

  it('does the work once however many times it is asked', async () => {
    await ssPreload(PACK)
    await ssPreload({ uri: PACK })

    expect(loadResource).toHaveBeenCalledOnce()
  })

  // Claimed before the first await, so two screens preloading one pack at once
  // do not both run the throwaway player.
  it('runs one throwaway player for two callers at once', async () => {
    await Promise.all([ssPreload(PACK), ssPreload(PACK)])

    expect(loadResource).toHaveBeenCalledOnce()
  })

  it('rolls the claim back when the pack will not load, and rethrows', async () => {
    preloadResource.mockRejectedValueOnce(new Error('no such pack'))

    await expect(ssPreload(PACK)).rejects.toThrow('no such pack')

    expect(ssPreloadedSources()).toEqual([])
    expect(unloadResource).toHaveBeenCalledWith(PACK)
  })

  it('can be retried after that failure', async () => {
    preloadResource.mockRejectedValueOnce(new Error('offline'))
    await expect(ssPreload(PACK)).rejects.toThrow()

    await ssPreload(PACK)

    expect(ssPreloadedSources()).toEqual([PACK])
  })
})

describe('ssUnload', () => {
  it('gives back exactly what the preload retained', async () => {
    await ssPreload(PACK)

    ssUnload(PACK)

    expect(ssImageCache.size).toBe(0)
    expect(ssPreloadedSources()).toEqual([])
    expect(unloadResource).toHaveBeenCalledWith(PACK)
  })

  // Two packs naming one sibling image lease one atlas entry, and each retains it.
  it('leaves an atlas another preloaded pack shares', async () => {
    const OTHER = 'ss/overall/Other.ssab'
    const sibling: SsTextureInfo = { ...embedded('common'), imagePath: 'common.png', embeddedLength: 0 }
    definePack(PACK, { animations: ['Idle'], textures: [sibling] })
    definePack(OTHER, { animations: ['Idle'], textures: [sibling] })
    await ssPreload(PACK)
    await ssPreload(OTHER)
    expect(ssImageCache.size).toBe(1)

    ssUnload(PACK)
    expect(ssImageCache.size).toBe(1)

    ssUnload(OTHER)
    expect(ssImageCache.size).toBe(0)
  })

  // `ssClearCaches` is documented as balancing every preload at once. A record
  // that outlived it made the next preload of the pack a no-op against a cold
  // cache.
  it('forgets every preload when the caches are cleared', async () => {
    await ssPreload(PACK)

    ssClearCaches()
    expect(ssPreloadedSources()).toEqual([])

    await ssPreload(PACK)
    expect(loadResource).toHaveBeenCalledTimes(2)
    expect(ssImageCache.size).toBe(1)
  })

  // A screen that unmounts before its preload is done. What the preload took
  // afterwards had no ssUnload left to give it back.
  it.each(['the pack', 'the atlases'])('leaves nothing held when it comes while %s load', async (stage) => {
    let resume = (): void => {}
    const gate = new Promise<void>((resolve) => { resume = resolve })
    if (stage === 'the pack') preloadResource.mockImplementationOnce(() => gate)
    else {
      const load = loadResource.getMockImplementation()!
      loadResource.mockImplementationOnce(async (source) => {
        await gate
        return load(source)
      })
    }
    const pending = ssPreload(PACK)
    for (let i = 0; i < 5; i++) await Promise.resolve()

    ssUnload(PACK)
    resume()
    await pending

    expect(ssPreloadedSources()).toEqual([])
    expect(ssImageCache.size).toBe(0)
    expect(unloadResource).toHaveBeenCalledOnce()
  })

  it('leaves a preload that starts again meanwhile what it holds', async () => {
    const first = ssPreload(PACK)
    ssUnload(PACK)
    const second = ssPreload(PACK)
    await Promise.all([first, second])

    expect(ssPreloadedSources()).toEqual([PACK])
    expect(ssImageCache.size).toBe(1)
    // Both retained the pack; only the first gives it back.
    expect(preloadResource).toHaveBeenCalledTimes(2)
    expect(unloadResource).toHaveBeenCalledOnce()
  })

  it('is a no-op for a source nothing preloaded', () => {
    ssUnload('ss/never.ssab')
    expect(unloadResource).not.toHaveBeenCalled()
  })
})
