#!/usr/bin/env bash
# Build Motorola Razr Fold (blanc / XT2651-4 / SM8845 / alor) EDK2 / Project Mu
# UEFI firmware (RELEASE and/or DEBUG) and export Android Boot Header v4 images
# into /home/mahoshojohcg/rzor_fold/edk2/export/. Does NOT flash any device.
set -euo pipefail

EDK2_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MU_DIR="$EDK2_ROOT/Mu-Silicium"
OUT_DIR="${OUT_DIR:-$EDK2_ROOT/export}"
SVG_LOGO="$EDK2_ROOT/assets/renegade_blanc_logo.svg"
BMP_ASSET="$EDK2_ROOT/assets/BootLogo.bmp"
PKG_BMP="$MU_DIR/Platforms/Motorola/blancPkg/Resources/BootLogo.bmp"
MAINLINE_DTB="${MAINLINE_DTB:-/home/mahoshojohcg/rzor_fold/out/alor-motorola-blanc.dtb}"
PKG_DTB="$MU_DIR/Platforms/Motorola/blancPkg/FdtBlob/alor-motorola-blanc.dtb"

# Locate Python venv with edk2-pytool-extensions / stuart
VENV_DIR="${VENV_DIR:-}"
if [ -z "$VENV_DIR" ]; then
  for cand in "$EDK2_ROOT/.venv" "/home/mahoshojohcg/cpday11/edk2/.venv"; do
    if [ -x "$cand/bin/python3" ]; then
      VENV_DIR="$cand"
      break
    fi
  done
fi

if [ -n "$VENV_DIR" ] && [ -x "$VENV_DIR/bin/python3" ]; then
  PYTHON="$VENV_DIR/bin/python3"
  export PATH="$VENV_DIR/bin:$PATH"
else
  PYTHON="$(command -v python3)"
fi

export CLANGPDB_AARCH64_PREFIX="${CLANGPDB_AARCH64_PREFIX:-aarch64-linux-gnu-}"

mkdir -p "$OUT_DIR"

# Re-render BootLogo.bmp from SVG if SVG changed or BMP missing
if [ -f "$SVG_LOGO" ] && { [ ! -f "$BMP_ASSET" ] || [ "$SVG_LOGO" -nt "$BMP_ASSET" ]; }; then
  echo "=== Rendering BootLogo.bmp (680x860 24-bpp) from SVG ==="
  TMP_PNG="$(mktemp --suffix=.png)"
  trap 'rm -f "$TMP_PNG"' EXIT
  rsvg-convert -w 680 -h 860 "$SVG_LOGO" -o "$TMP_PNG"
  "$PYTHON" - "$TMP_PNG" "$BMP_ASSET" <<'PY'
import sys
from PIL import Image
Image.open(sys.argv[1]).convert("RGB").save(sys.argv[2], format="BMP")
PY
  rm -f "$TMP_PNG"
  trap - EXIT
fi
cp -f "$BMP_ASSET" "$PKG_BMP"

# Sync latest mainline alor-motorola-blanc.dtb if present
if [ -f "$MAINLINE_DTB" ]; then
  cp -f "$MAINLINE_DTB" "$PKG_DTB"
fi

# Ensure Build directory exists so stuart_setup doesn't clobber local submodules
mkdir -p "$MU_DIR/Build"

build_target() {
  local target="$1"
  local lower
  lower="$(echo "$target" | tr '[:upper:]' '[:lower:]')"
  echo "=== Building Motorola Razr Fold (blanc) EDK2 [$target] ==="
  (cd "$MU_DIR" && "$PYTHON" build_uefi.py -d blanc -r "$target")

  local fv_dir="$MU_DIR/Build/blancPkg/${target}_CLANGPDB/FV"
  cp -f "$MU_DIR/Mu-blanc.img" "$OUT_DIR/boot_edk2_${lower}.img"
  cp -f "$fv_dir/SILICIUM_UEFI.fd" "$OUT_DIR/SILICIUM_UEFI_${lower}.fd"
  cp -f "$fv_dir/SILICIUM_UEFI.fd-bootshim" "$OUT_DIR/SILICIUM_UEFI_${lower}.fd-bootshim"
}

TARGETS=("$@")
if [ "${#TARGETS[@]}" -eq 0 ]; then
  TARGETS=(RELEASE DEBUG)
fi

for t in "${TARGETS[@]}"; do
  build_target "$t"
done

echo "=== Exported Artifacts ($OUT_DIR) ==="
ls -lh "$OUT_DIR"
(cd "$OUT_DIR" && sha256sum boot_edk2_*.img SILICIUM_UEFI_*.fd)
