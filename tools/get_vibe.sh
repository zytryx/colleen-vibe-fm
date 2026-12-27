#!/bin/bash
# What the build needs, once: the VIBE FM SDK into vendor/vibe-sdk, Zig 0.13.0 and Node.js into ~/vibe-build. For Linux or WSL (x86-64).
#   bash tools/get_vibe.sh
set -eo pipefail
HERE=$(cd "$(dirname "$0")/.." && pwd)
SDK_COMMIT=bf4b58f8d85a8ead9baae9d456412a438deaa630
mkdir -p ~/vibe-build
cd ~/vibe-build
if [ ! -x zig/zig ]; then
  read -r url sum < <(curl -fsSL https://ziglang.org/download/index.json | python3 -c 'import json,sys; d=json.load(sys.stdin)["0.13.0"]["x86_64-linux"]; print(d["tarball"], d["shasum"])')
  curl -fsSL "$url" -o zig.tar.xz
  echo "$sum  zig.tar.xz" | sha256sum -c
  mkdir -p zig && tar -xJf zig.tar.xz -C zig --strip-components=1 && rm zig.tar.xz
fi
if [ ! -x node/bin/node ]; then
  base=https://nodejs.org/dist/latest-v24.x
  line=$(curl -fsSL $base/SHASUMS256.txt | grep 'linux-x64.tar.xz$')
  f=${line##* }
  curl -fsSL "$base/$f" -o "$f"
  echo "$line" | sha256sum -c
  mkdir -p node && tar -xJf "$f" -C node --strip-components=1 && rm "$f"
fi
if [ ! -d "$HERE/vendor/vibe-sdk/sdk" ]; then
  mkdir -p "$HERE/vendor/vibe-sdk"
  git -C "$HERE/vendor/vibe-sdk" init -q
  git -C "$HERE/vendor/vibe-sdk" fetch -q --depth 1 https://github.com/Vibe-FM-SDK/vibe-fm-sdk.git "$SDK_COMMIT"
  git -C "$HERE/vendor/vibe-sdk" checkout -q FETCH_HEAD
fi
zig/zig version; node/bin/node --version
