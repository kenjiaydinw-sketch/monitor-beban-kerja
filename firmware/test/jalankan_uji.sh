#!/usr/bin/env bash
# Kompilasi & jalankan semua uji firmware di komputer (g++).
# Pakai: bash firmware/test/jalankan_uji.sh   (dari folder mana saja)
set -u
cd "$(dirname "$0")"
if ! command -v g++ >/dev/null 2>&1; then
  # Lokasi WinLibs bawaan winget di Windows
  for d in "$LOCALAPPDATA"/Microsoft/WinGet/Packages/BrechtSanders.WinLibs*/mingw64/bin; do
    [ -x "$d/g++.exe" ] && export PATH="$d:$PATH"
  done
fi
command -v g++ >/dev/null || { echo "g++ tidak ditemukan"; exit 1; }
mkdir -p bin
gagal=0
for f in uji_*.cpp; do
  nama="${f%.cpp}"
  if ! g++ -std=c++17 -O2 -Wall -Wextra -Imock -o "bin/$nama.exe" "$f" ${EKSTRA_SUMBER_UJI:-}; then
    echo "[$nama] GAGAL KOMPILASI"; gagal=1; continue
  fi
  "./bin/$nama.exe" > "bin/$nama.log" 2>&1 || gagal=1
  grep -E "^\[|GAGAL" "bin/$nama.log"
done
if [ $gagal -eq 0 ]; then echo "SEMUA UJI LOLOS"; else echo "ADA UJI YANG GAGAL"; fi
exit $gagal
