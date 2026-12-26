#!/bin/bash
# Usage: [PROGRAM_LIST=FILE] tools/package-portmaster.sh BUILD_DIR OUTPUT_DIR
# Writes the port folder and sunshine.zip. PROGRAM_LIST replaces the packaged programs.list.
set -euo pipefail

if [ $# -ne 2 ]; then
    echo "usage: [PROGRAM_LIST=FILE] $0 BUILD_DIR OUTPUT_DIR" >&2
    exit 2
fi
if [ -n "${PROGRAM_LIST:-}" ] && ! head -1 "$PROGRAM_LIST" | grep -qx '# starlet program list 1'; then
    echo "PROGRAM_LIST is not a program list: $PROGRAM_LIST" >&2
    exit 1
fi
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(cd "$1" && pwd)
mkdir -p "$2"
out=$(cd "$2" && pwd)
if grep -q '^SMS_DEV_TOOLS:BOOL=ON' "$build/CMakeCache.txt"; then
    echo "$build has SMS_DEV_TOOLS on: development hooks never ship" >&2
    exit 1
fi
strip=$(sed -n 's/^CMAKE_STRIP:FILEPATH=//p' "$build/CMakeCache.txt")
port="$out/sunshine"

for binary in sunshine sunshine-setup; do
    [ -f "$build/$binary" ] || { echo "missing $build/$binary; build the sunshine and sunshine-setup targets" >&2; exit 1; }
done
# The images are captures of the game and stay out of the repository.
for image in screenshot.jpg cover.jpg; do
    [ -f "$root/packaging/ports/sunshine/$image" ] || { echo "missing packaging/ports/sunshine/$image (640x480 JPEG from a device capture)" >&2; exit 1; }
done

rm -rf "${port:?}" "${out:?}/sunshine.zip"
cp -R "$root/packaging/ports/sunshine" "$port"
# PortMaster ships scripts without the executable bit.
chmod 644 "$port/Super Mario Sunshine.sh" "$port/sunshine/sunshine-prepare"
# Crash reports in log.txt need the symbol table.
"$strip" --strip-debug -o "$port/sunshine/sunshine.aarch64" "$build/sunshine"
"$strip" -o "$port/sunshine/sunshine-setup" "$build/sunshine-setup"
cp "$root/tools/assets/GMSE01-gamedata.sha1" "$port/sunshine/sunshine-gamedata.sha1"
sed -n 's/^extern const char sunshine_port_version\[\] = "\(.*\)";$/\1/p' "$build/sunshine_version.cpp" > "$port/sunshine/VERSION"
[ -s "$port/sunshine/VERSION" ] || { echo "no version in $build/sunshine_version.cpp" >&2; exit 1; }
[ -z "${PROGRAM_LIST:-}" ] || cp "$PROGRAM_LIST" "$port/sunshine/programs.list"
mkdir "$port/sunshine/gamefiles" "$port/sunshine/licenses"
cp "$root/tools/assets/gamefiles-README.txt" "$port/sunshine/gamefiles/README.txt"
cp "$root/LICENSE" "$port/sunshine/licenses/LICENSE.sunshine.txt"
cp "$root/third_party/sms/LICENSE" "$port/sunshine/licenses/LICENSE.sms-english.txt"
cp "$root/third_party/sms-pc-port/LICENSE" "$port/sunshine/licenses/LICENSE.sms-pc-port.txt"
starlet=$(sed -n 's/^SMS_STARLET_DIR:PATH=//p' "$build/CMakeCache.txt")
[ -f "$starlet/LICENSE" ] || { echo "no Starlet LICENSE in $starlet" >&2; exit 1; }
cp "$starlet/LICENSE" "$port/sunshine/licenses/LICENSE.starlet.txt"
cp "$starlet/third_party/zstd/LICENSE" "$port/sunshine/licenses/LICENSE.zstd.txt"
cp "$root/third_party/sbc-port-overlay/LICENSE" "$port/sunshine/licenses/LICENSE.sbc-port-overlay.txt"
cp "$root/third_party/sbc-port-overlay/vendor/spleen/LICENSE" "$port/sunshine/licenses/LICENSE.spleen.txt"

# PortMaster's zips keep the launcher at the root and the catalogue files in the port folder.
stage=$(mktemp -d)
trap 'rm -rf "${stage:?}"' EXIT
cp "$port/Super Mario Sunshine.sh" "$stage/"
cp -R "$port/sunshine" "$stage/sunshine"
cp "$port/port.json" "$port/gameinfo.xml" "$port/screenshot.jpg" "$port/cover.jpg" "$stage/sunshine/"
cp "$port/README.md" "$stage/sunshine/sunshine.md"
(cd "$stage" && COPYFILE_DISABLE=1 zip -qrX9 "$out/sunshine.zip" "Super Mario Sunshine.sh" sunshine)
echo "$port"
echo "$out/sunshine.zip"
