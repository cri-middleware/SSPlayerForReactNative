#!/bin/bash
#
# Install the pinned SpriteStudio-SDK release into the npm package's native/
# directory.
#
# THIS IS THE NORMAL PATH. It needs no Rust toolchain and no submodule — just
# curl and unzip — which is what lets someone who has never touched the SDK
# build the package. scripts/build-runtime.sh is the other
# path: building the Brain from the submodule while working on it.
#
# The STATIC archive: the iOS podspec vendors the xcframework's `.a` slices and
# the Android CMake links libssruntime.a into the Nitro module's own .so.
#
# The npm tarball carries none of the libraries, only native/VERSION and
# native/SHA256SUMS written here: an app's first `pod install` and Gradle run
# fetch this same archive from the same release and check it against them.
#
# Usage: scripts/download-sdk.sh [--force]
#   --force  re-install even when the pinned version is already installed
set -e

BASEDIR=$(dirname "$0")
SCRIPTDIR=$(cd "$BASEDIR" && pwd -P)
ROOTDIR=$(cd "$BASEDIR/.." && pwd -P)
APP=$(basename "$0")

TARGET_DIR="${ROOTDIR}/packages/react-native-spritestudio/native"
VERSION_FILE="${SCRIPTDIR}/SDK_VERSION.txt"
CURRENT_VERSION_FILE="${TARGET_DIR}/VERSION"
# Downloaded zips are cached here (gitignored) so a re-run that needs the same
# version reuses them instead of re-downloading tens of MB.
CACHE_DIR="${SCRIPTDIR}/.sdk-cache"

FORCE=""
for item in "$@"; do
    case "$item" in
        --force|-force|force) FORCE=1 ;;
        -h|--help|help)
            echo "Usage: ${APP} [--force]"
            echo "  --force  re-install even when the pinned version is already installed"
            exit 0
            ;;
        *) echo "${APP}: unknown argument '${item}'" >&2; exit 2 ;;
    esac
done

if [ ! -f "$VERSION_FILE" ]; then
    echo "${APP}: missing ${VERSION_FILE}" >&2
    exit 1
fi
TARGET_VERSION=$(tr -d ' \r\n' < "$VERSION_FILE")

# A local build leaves no VERSION, so the check below finds nothing and
# reinstalls rather than keeping it.
if [ -z "$FORCE" ] && [ -f "$CURRENT_VERSION_FILE" ]; then
    CURRENT_VERSION=$(tr -d ' \r\n' < "$CURRENT_VERSION_FILE")
    if [ "$CURRENT_VERSION" = "$TARGET_VERSION" ]; then
        echo "SDK $TARGET_VERSION is already up to date. Skipping download."
        exit 0
    fi
fi

BASE_URL="https://github.com/cri-middleware/SpriteStudio-SDK/releases/download/${TARGET_VERSION}"
ASSET="spritestudio-sdk-static-libs.zip"
# Keep the release asset's own name so it matches the SHA256SUMS entry directly.
ZIP_FILE="${CACHE_DIR}/${ASSET}"
SUMS_FILE="${CACHE_DIR}/SHA256SUMS"

echo "Target SDK Version: ${TARGET_VERSION}"
mkdir -p "$CACHE_DIR"

sha256_of() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$1" | awk '{print $1}'
    else
        shasum -a 256 "$1" | awk '{print $1}'
    fi
}

# Fetch the checksum manifest (small): it both verifies integrity and decides
# whether an already-cached zip can be reused without re-downloading.
echo "Downloading checksum manifest: ${BASE_URL}/SHA256SUMS"
curl -fL -o "$SUMS_FILE" "${BASE_URL}/SHA256SUMS"
EXPECTED=$(awk -v n="$ASSET" '$2 == n {print $1}' "$SUMS_FILE")
if [ -z "$EXPECTED" ]; then
    echo "ERROR: no checksum entry for ${ASSET} in SHA256SUMS" >&2
    exit 1
fi

# Reuse the cached zip when it already matches the manifest; otherwise download.
if [ -f "$ZIP_FILE" ] && [ "$(sha256_of "$ZIP_FILE")" = "$EXPECTED" ]; then
    echo "Reusing cached ${ASSET}"
else
    echo "Downloading SDK: ${BASE_URL}/${ASSET}"
    curl -fL -o "$ZIP_FILE" "${BASE_URL}/${ASSET}"
    if [ "$(sha256_of "$ZIP_FILE")" != "$EXPECTED" ]; then
        echo "ERROR: checksum mismatch for ${ASSET}" >&2
        rm -f "$ZIP_FILE"
        exit 1
    fi
fi
echo "Checksum OK: ${ASSET}"

# The release archive is a flat tree shared by every Player: libs/<platform>/
# for all seven platforms, include/, bindings/, the notices. Extract only what
# this package links — the iOS and Android slices, the C-API header and the two
# notices — which is the layout the podspec and the Android CMake read, the one
# build-runtime.sh writes, and the one an app's build unpacks the libraries into.
# A pattern that matches nothing makes unzip exit non-zero, so a layout change
# stops here.
echo "Extracting SDK..."
rm -rf "$TARGET_DIR"
mkdir -p "$TARGET_DIR"
unzip -q -o "$ZIP_FILE" \
    'libs/ios/*' 'libs/android/*' include/ssruntime.h \
    LICENSE.md THIRD-PARTY-LICENSES.ssruntime.md \
    -d "$TARGET_DIR"

# The pinned tag: the skip check above compares against it, and the podspec and
# build.gradle report it as the SDK version.
echo "$TARGET_VERSION" > "$CURRENT_VERSION_FILE"
# A release asset is a release build by construction; prepack reads this.
echo "release" > "${TARGET_DIR}/BUILD_MODE"
# What the podspec and build.gradle check the archive against when they fetch it
# for an app: the tarball carries this file and not the libraries.
printf '%s  %s\n' "$EXPECTED" "$ASSET" > "${TARGET_DIR}/SHA256SUMS"

echo "Done."
