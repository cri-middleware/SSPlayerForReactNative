# Sourced by check-mask.sh and check-shader.sh.
#
# host_libskia <react-native-skia dir> <cache dir>
#   Prints the path of the macOS libskia.a from the same release of binaries the
#   installed RN Skia links, downloading it into the cache dir the first time.
#
# RN Skia keeps its binaries out of npm: binaries.json pins a release of its
# GitHub repository and the sha256 of every archive in it, and its podspec and
# Gradle build download from there. This takes the macOS archive the same way,
# honouring the same REACT_NATIVE_SKIA_BINARIES_URL mirror override.

host_libskia() {
  local rnskia="$1" cache="$2"
  local asset=skia-graphite-apple-macos.zip
  local tag sha dir zip base
  tag=$(node -p "require('$rnskia/binaries.json').tag") || return 1
  sha=$(node -p "require('$rnskia/binaries.json').assets['$asset'].sha256") || return 1
  dir="$cache/rnskia/$tag"
  if [ ! -f "$dir/libskia.a" ]; then
    base="${REACT_NATIVE_SKIA_BINARIES_URL:-https://github.com/wcandillon/react-native-skia/releases/download}"
    zip="$cache/rnskia/$tag.zip"
    mkdir -p "$cache/rnskia"
    echo "==> downloading $asset ($tag)" >&2
    curl -fsSL -o "$zip" "$base/$tag/$asset" || { rm -f "$zip"; return 1; }
    if ! echo "$sha  $zip" | shasum -a 256 -c --status; then
      echo "host_libskia: $asset does not match the sha256 in $rnskia/binaries.json" >&2
      rm -f "$zip"
      return 1
    fi
    rm -rf "$dir"
    unzip -q "$zip" -d "$dir" && rm -f "$zip" || return 1
  fi
  echo "$dir/libskia.a"
}
