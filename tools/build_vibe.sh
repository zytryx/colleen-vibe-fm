#!/bin/bash
# Builds COLLEEN, runs the SDK's checker, puts colleen.zip and colleen.wasm into dist/. For Linux or WSL.
#   bash tools/build_vibe.sh        (once before: tools/get_vibe.sh)
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
SDK=$HERE/vendor/vibe-sdk
[ -d "$SDK/sdk" ] || SDK=$HERE/../vendor/vibe-sdk
B=~/vibe-build
rm -rf "$B/work" && mkdir -p "$B/work"
cp -r "$SDK/sdk" "$SDK/tools" "$B/work/"
cp -r "$HERE/colleen" "$B/work/colleen"
cd "$B/work"
# linked without debug data: it holds the paths of the machine it was built on
cat > zig-strip <<END
#!/bin/sh
[ "\$1" = wasm-ld ] && shift && exec "$B/zig/zig" wasm-ld --strip-debug "\$@"
exec "$B/zig/zig" "\$@"
END
chmod +x zig-strip
ZIG="$B/work/zig-strip" sh tools/build.sh colleen
"$B/node/bin/node" tools/vibe-check.mjs build/colleen.wasm
mkdir -p "$HERE/dist"
cp build/colleen.zip build/colleen.wasm "$HERE/dist/"
sha256sum build/colleen.zip build/colleen.wasm
