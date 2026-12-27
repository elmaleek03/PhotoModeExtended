#!/usr/bin/env bash
# Builds the PengVIn version and tests it against the real game executable. Needs g++ 13, zlib1g-dev.
#   GAME=/path/game_scarlett_master.exe VISE=/path/to/VISE linux/build.sh
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); root=$(dirname "$here")
: "${GAME:?Set GAME to game_scarlett_master.exe}" "${VISE:?Set VISE to a VISE source checkout}"
# Built and tested outside the project: tests write settings and photos, and Windows drives are slow.
out=${OUT:-$HOME/.cache/photo-mode-extended-build}; mkdir -p "$out"; rm -rf "$out"/part-*; mkdir -p "$out"/part-{main,photo2,photo4,menu}
flags=(-std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-attributes -Wno-format-truncation -I"$VISE/sdk/include")
so=libphoto_mode_extended.so
( g++ "${flags[@]}" -fPIC -shared -fvisibility=hidden "$root/native_photo.cpp" "$here/pengvin_host.cpp" -o "$out/$so" \
    -static-libstdc++ -static-libgcc -Wl,--version-script="$here/exports.map" -Wl,-z,defs -Wl,-z,noexecstack -Wl,--exclude-libs,ALL -l:libz.a -lpthread -s ) & a=$!
g++ "${flags[@]}" -Wno-unused-function "$root/native-test.cpp" -o "$out/native-test" -lz -ldl -lpthread & b=$!
( g++ "${flags[@]}" "$root/hires-test.cpp" -o "$out/hires-test" -lpthread ) & c=$!
wait $a; wait $b; wait $c
cp "$GAME" "$out/game.exe.new" && mv "$out/game.exe.new" "$out/game.exe"
pids=()
for part in main photo2 photo4 menu; do
  cp "$out/$so" "$out/part-$part/"
  arg=$part; [ $part = main ] && arg=
  ( cd "$out/part-$part" && mkdir -p native-build && "$out/native-test" "$out/game.exe" "./$so" $arg >out.txt 2>&1 ) & pids+=($!)
done
"$out/hires-test" >"$out/hires.txt" 2>&1 & pids+=($!)
bad=0; for p in "${pids[@]}"; do wait "$p" || bad=1; done
if [ $bad = 1 ]; then for f in "$out"/part-*/out.txt "$out/hires.txt"; do tail -n 1 "$f" | grep -q "passed\.$" || { echo "== $f"; tail -n 25 "$f"; }; done; echo FAILED; exit 1; fi
tail -qn 1 "$out"/part-*/out.txt "$out/hires.txt"; grep -hE "error|soft|[24]x:" "$out"/part-photo*/out.txt || true
pack=$out/package/photo-mode-extended; rm -rf "$out/package"; mkdir -p "$pack"
cp "$out/$so" "$here/mod.toml" "$here/README.md" "$pack/"; cp "$VISE/LICENSE" "$pack/VISE-LICENSE"; cp "$here/PENGVIN-MOD-LICENSE" "$here/ZLIB-LICENSE" "$pack/"
tar -C "$out/package" --owner=0 --group=0 -czf "$root/PhotoModeExtended-PengVIn-0.9.3.tar.gz" photo-mode-extended
echo "PhotoModeExtended-PengVIn-0.9.3.tar.gz made"
