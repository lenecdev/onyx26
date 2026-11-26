#!/usr/bin/env bash





set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
build="$root/build-win"
jar="${1:-${ONYX_MINECRAFT_JAR:-$root/build/research/minecraft-26.2/client.jar}}"
[ -f "$jar" ] || { echo "Minecraft client.jar not found: $jar" >&2; exit 1; }
command -v x86_64-w64-mingw32-g++ >/dev/null || { echo "x86_64-w64-mingw32-g++ is not installed" >&2; exit 1; }
if [ -z "${JAVA_HOME:-}" ]; then
  if [ -x /usr/libexec/java_home ]; then JAVA_HOME="$(/usr/libexec/java_home -v 25)"
  else JAVA_HOME="$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")"; fi
fi
[ -f "$JAVA_HOME/include/jni.h" ] || { echo "No JDK at $JAVA_HOME" >&2; exit 1; }


stub="$build/jvm-stub.lib"
mkdir -p "$build"
[ -f "$stub" ] || : > "$stub"
extra=()

for dep in imgui vulkan_headers; do
  src="$root/build/_deps/$dep-src"
  [ -d "$src" ] && extra+=("-DFETCHCONTENT_SOURCE_DIR_$(echo "$dep" | tr '[:lower:]' '[:upper:]')=$src")
done
cmake -S "$root" -B "$build" \
  -DCMAKE_TOOLCHAIN_FILE="$root/cmake/mingw-w64/toolchain.cmake" \
  -DCMAKE_BUILD_TYPE=Release -DONYX_DIAGNOSTICS=OFF \
  -DONYX_MINECRAFT_JAR="$jar" \
  -DJAVA_HOME="$JAVA_HOME" \
  -DJAVA_INCLUDE_PATH="$JAVA_HOME/include" \
  -DJAVA_INCLUDE_PATH2="$root/cmake/mingw-w64/win32" \
  -DJAVA_AWT_INCLUDE_PATH="$JAVA_HOME/include" \
  -DJAVA_JVM_LIBRARY="$stub" -DJAVA_AWT_LIBRARY="$stub" \
  -DJava_JAVAC_EXECUTABLE="$JAVA_HOME/bin/javac" \
  -DJava_JAVA_EXECUTABLE="$JAVA_HOME/bin/java" \
  -DJava_JAR_EXECUTABLE="$JAVA_HOME/bin/jar" \
  -DPython3_EXECUTABLE="$(command -v python3)" \
  "${extra[@]}"
cmake --build "$build" --target onyx -j "$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)"
mkdir -p "$root/dist"
x86_64-w64-mingw32-strip -o "$root/dist/onyx.dll" "$build/libonyx.dll"

if x86_64-w64-mingw32-objdump -p "$root/dist/onyx.dll" | grep "DLL Name" | grep -i -E "libstdc|libgcc|libwinpthread|libssp" ; then
  echo "dist/onyx.dll depends on the MinGW runtime, which Windows does not ship" >&2; exit 1
fi
(cd "$root/dist" && shasum -a 256 onyx.dll > onyx.dll.sha256)
echo "Built $root/dist/onyx.dll"
