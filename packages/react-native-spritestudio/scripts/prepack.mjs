// Refuses to build a tarball that would not build on the other side.
//
// `npm pack` is the last place any of this is checkable, and every failure it
// guards against is silent: the tarball is produced, published and installed,
// and the symptom arrives in somebody else's Xcode.
//
// Plain Node rather than the `.js` shim over `.sh` + `.ps1` the root toolchain
// scripts use — there is no platform-specific work here, and a lifecycle hook
// has to run wherever `npm publish` is run.

import { existsSync, readFileSync, readdirSync, statSync } from 'node:fs'
import { createRequire } from 'node:module'
import { dirname, join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'

const pkgDir = resolve(dirname(fileURLToPath(import.meta.url)), '..')
const pkg = JSON.parse(readFileSync(join(pkgDir, 'package.json'), 'utf8'))

const problems = []
const fail = (what, why) => problems.push(`${what}\n    ${why}`)
const has = (...parts) => existsSync(join(pkgDir, ...parts))

// --- 1. the pinned release, gitignored and therefore absent by default -------
//
// The tarball carries no libraries: the podspec and build.gradle fetch the
// archive of the release native/VERSION names and check it against
// native/SHA256SUMS. `download-sdk` writes all three files; a local build leaves
// none, because its Brain comes from a submodule commit that moves and a debug
// one swamps every other cost. So a missing BUILD_MODE is the one problem a
// local Brain reports, and the release build's rehearsal counts on that.
const modeFile = join(pkgDir, 'native', 'BUILD_MODE')
if (!existsSync(modeFile)) {
  fail('native/BUILD_MODE is missing', 'the Brain in native/ was built locally, or was never installed — install the pinned release with `pnpm run download-sdk`')
} else {
  const mode = readFileSync(modeFile, 'utf8').trim()
  if (mode !== 'release') {
    fail(`the Brain is a ${mode} build`, 'run `pnpm run build-runtime build=release`; a debug build ships as a slow player with nothing to say why')
  }
  if (!has('native', 'VERSION')) {
    fail('native/VERSION is missing', 'it names the release an app\'s build fetches — run `pnpm run download-sdk --force`')
  }
  const sumsFile = join(pkgDir, 'native', 'SHA256SUMS')
  if (!existsSync(sumsFile)) {
    fail('native/SHA256SUMS is missing', 'an app\'s build has nothing to check the fetched archive against — run `pnpm run download-sdk --force`')
  } else if (!/^[0-9a-f]{64}  \S+\.zip$/.test(readFileSync(sumsFile, 'utf8').trim())) {
    fail('native/SHA256SUMS is not one `<sha256>  <archive>.zip` line', 'the podspec and build.gradle read it as that — run `pnpm run download-sdk --force`')
  }

  // The config plugin narrows `reactNativeArchitectures` at prebuild, before
  // build.gradle has unpacked anything, so it names the archive's ABIs itself.
  // download-sdk has just unpacked that archive here, which is what to hold the
  // list to.
  const androidDir = join(pkgDir, 'native', 'libs', 'android')
  const { RELEASE_ABIS } = createRequire(import.meta.url)('../plugin/withSpriteStudio.js')
  const installed = existsSync(androidDir)
    ? readdirSync(androidDir).filter((abi) => existsSync(join(androidDir, abi, 'libssruntime.a'))).sort()
    : []
  if (installed.join() !== [...RELEASE_ABIS].sort().join()) {
    fail(`the archive carries Android ABIs [${installed.join(', ')}], the config plugin names [${RELEASE_ABIS.join(', ')}]`,
         'set RELEASE_ABIS in plugin/withSpriteStudio.js to what the archive carries — prebuild narrows reactNativeArchitectures to it')
  }
}

// cpp/ includes it, and the consumer compiles cpp/.
if (!has('native', 'include', 'ssruntime.h')) {
  fail('native/include/ssruntime.h is missing', 'cpp/ includes it; without it the consumer cannot compile')
}

// Back in, the libraries would ride in every install again, and nothing else
// would say so.
if (pkg.files?.some((f) => f === 'native' || f === 'native/libs' || f.startsWith('native/libs/'))) {
  fail('files lists native/libs', 'the podspec and build.gradle fetch the libraries from the pinned release — list the files under native/ one by one')
}

// --- 2. the licences this package promises to carry --------------------------
//
// THIRD_PARTY_NOTICES.md tells an app developer to ship these three with their
// app. `build-runtime` only warns when the crate notices are absent, so without
// this the promise and the tarball disagree.
for (const f of ['LICENSE.md', 'THIRD-PARTY-LICENSES.ssruntime.md']) {
  if (!has('native', f)) {
    fail(`native/${f} is missing`, 'THIRD_PARTY_NOTICES.md names it as a file to redistribute — run the SDK\'s scripts/generate-licenses.sh')
  }
}

// The third is the FlatBuffers licence. It sits beside `include/`, not inside it,
// so it needs a check of its own.
if (!has('third_party', 'flatbuffers', 'LICENSE')) {
  fail('third_party/flatbuffers/LICENSE is missing', 'Apache-2.0 requires the text to travel with the headers — check `files` still lists it, and that the submodule is initialised')
}

// --- 3. the vendored headers, which are a submodule --------------------------
//
// `third_party/flatbuffers` is empty in a checkout that did not init submodules,
// and `cpp/format/ssab.h` includes it, so the miss lands in the consumer's build.
if (!has('third_party', 'flatbuffers', 'include', 'flatbuffers', 'flatbuffers.h')) {
  fail('third_party/flatbuffers/include is empty', 'run `git submodule update --init` before packing')
}

// --- 4. what `files` actually pulls in ---------------------------------------
//
// `files` takes directories recursively, so a build-output directory under
// `android/` would ship whole. Guarded two ways: that entry is named, and the total
// is measured, so another way in is caught as well.
if (pkg.files?.includes('android')) {
  fail('files lists "android" whole', 'it takes the directory recursively, .cxx build output included — list CMakeLists.txt, build.gradle and src instead')
}

const sizeOf = (p) => {
  let total = 0
  const walk = (entry) => {
    const s = statSync(entry)
    if (s.isDirectory()) for (const child of readdirSync(entry)) walk(join(entry, child))
    else total += s.size
  }
  if (existsSync(p)) walk(p)
  return total
}

let bytes = 0
const missing = []
for (const entry of pkg.files ?? []) {
  // Globs are npm's to expand; only the plain paths are measurable here.
  if (entry.includes('*')) continue
  const p = join(pkgDir, entry)
  // `native/` has its own checks above, which say something more useful than
  // "this path is missing" about a Brain that was never installed.
  if (!existsSync(p)) { if (!entry.startsWith('native/')) missing.push(entry) }
  else bytes += sizeOf(p)
}
const mb = bytes / 1024 / 1024

if (missing.length > 0) {
  fail(`files lists ${missing.length} path(s) that do not exist: ${missing.join(', ')}`,
       'npm ignores them silently, so an entry that was renamed reads as one that works')
}

// No binaries ship, so anything past this is something new and unintended
// rather than growth.
const kCeilingMb = 20
if (mb > kCeilingMb) {
  fail(`the pack would be ${mb.toFixed(0)} MB unpacked`, `over the ${kCeilingMb} MB ceiling — something is pulling in build output`)
}

if (problems.length > 0) {
  console.error(`\nprepack: ${problems.length} problem(s) — not packing\n`)
  for (const p of problems) console.error(`  ✗ ${p}\n`)
  process.exit(1)
}

const brain = readFileSync(join(pkgDir, 'native', 'VERSION'), 'utf8').trim()
console.log(`prepack: ok — ${mb.toFixed(1)} MB unpacked, Brain ${brain} (${readFileSync(modeFile, 'utf8').trim()})`)
