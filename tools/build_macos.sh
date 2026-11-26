#!/usr/bin/env bash

set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
[ "$(uname -s)" = Darwin ] || { echo 'This build requires macOS.' >&2; exit 1; }
jar="${1:-${ONYX_MINECRAFT_JAR:-$root/build/research/minecraft-26.2/client.jar}}"
[ -f "$jar" ] || { echo "Minecraft client.jar not found: $jar" >&2; exit 1; }
build="$root/build-release"
extra=()
for dep in imgui vulkan_headers; do
    src="$root/build/_deps/$dep-src"
    [ -d "$src" ] && extra+=("-DFETCHCONTENT_SOURCE_DIR_$(echo "$dep" | tr '[:lower:]' '[:upper:]')=$src")
done
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DONYX_DIAGNOSTICS=OFF \
    -DONYX_MINECRAFT_JAR="$jar" "${extra[@]}"
cmake --build "$build" --target onyx -j "${ONYX_BUILD_JOBS:-6}"
mkdir -p "$root/dist"
artifact="onyx-macos-$(uname -m).dylib"
cp "$build/libonyx.dylib" "$root/dist/$artifact"
(cd "$root/dist" && shasum -a 256 "$artifact" > "$artifact.sha256")
echo "Built $root/dist/$artifact"
