#!/usr/bin/env bash
# Download ICU4C 78.3 and build lean -O2 -fno-exceptions -flto=thin static libraries
# plus host data tools (icupkg, derb, genrb, genccode) for Android and/or iOS.
#
# Usage:
#   bash scripts/fetch-icu4c.sh OUT_DIR [targets...]
# Targets: host android-arm64 android-x86_64 ios-sim ios-device (default: host)
set -euo pipefail
if [[ $# -lt 1 ]]; then
  echo 'Usage: bash scripts/fetch-icu4c.sh OUT_DIR [host|android-arm64|android-x86_64|ios-sim|ios-device ...]' >&2
  exit 2
fi
out=$(mkdir -p "$1" && cd "$1" && pwd)
shift
targets=("$@")
if [[ ${#targets[@]} -eq 0 ]]; then targets=(host); fi

ICU_VER=78.3
ICU_TAG="release-${ICU_VER}"
ICU_TGZ="icu4c-${ICU_VER}-sources.tgz"
ICU_URL="https://github.com/unicode-org/icu/releases/download/${ICU_TAG}/${ICU_TGZ}"
JOBS=$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)
LEAN_DEFS="-DUCONFIG_NO_BREAK_ITERATION=1 -DUCONFIG_NO_COLLATION=1 -DUCONFIG_NO_TRANSLITERATION=1 -DUCONFIG_NO_REGULAR_EXPRESSIONS=1 -DUCONFIG_NO_LEGACY_CONVERSION=1 -DUCONFIG_NO_IDNA=1 -DUCONFIG_NO_SERVICE=1"

src="$out/icu/source"
if [[ ! -d "$src" ]]; then
  echo "Downloading ICU4C ${ICU_VER}..."
  curl -fL --retry 3 "$ICU_URL" -o "$out/$ICU_TGZ"
  tar -xzf "$out/$ICU_TGZ" -C "$out"
  rm -f "$out/$ICU_TGZ"
fi

build_host() {
  local b="$out/build-host"
  if [[ -x "$b/bin/icupkg" && -x "$b/bin/genrb" && -x "$b/bin/derb" && -x "$b/bin/genccode" ]]; then
    return
  fi
  mkdir -p "$b"
  (cd "$b" && "$src/configure" --disable-tests --disable-samples --disable-extras --disable-layoutex --with-data-packaging=static >/dev/null
   make -j"$JOBS" >/dev/null)
}

build_android() {
  local abi=$1 triple=$2
  : "${ANDROID_NDK_BIN:?Set ANDROID_NDK_BIN to the Android NDK LLVM bin directory}"
  build_host
  local b="$out/build-android-$abi" p="$out/android/$abi"
  mkdir -p "$b/lib" "$p/lib"
  local flags="-O2 -fPIC -flto=thin -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables -fvisibility=hidden $LEAN_DEFS"
  (cd "$b" && CC="$ANDROID_NDK_BIN/${triple}24-clang" CXX="$ANDROID_NDK_BIN/${triple}24-clang++" \
    AR="$ANDROID_NDK_BIN/llvm-ar" RANLIB="$ANDROID_NDK_BIN/llvm-ranlib" \
    CFLAGS="$flags" CXXFLAGS="$flags -fno-exceptions" \
    "$src/configure" --host="$triple" --with-cross-build="$out/build-host" \
      --prefix="$p" --enable-static --disable-shared --disable-extras --disable-icuio \
      --disable-layoutex --disable-tests --disable-samples --disable-tools --with-data-packaging=static >/dev/null
   make -j"$JOBS" -C common >/dev/null
   make -j"$JOBS" -C i18n >/dev/null
   cp lib/libicuuc.a lib/libicui18n.a "$p/lib/")
}

build_ios() {
  local sdk=$1 min_flag=$2 name=$3
  build_host
  local sdk_path cc cxx b="$out/build-$name" p="$out/$name"
  sdk_path=$(xcrun --sdk "$sdk" --show-sdk-path)
  cc=$(xcrun --sdk "$sdk" -f clang)
  cxx=$(xcrun --sdk "$sdk" -f clang++)
  mkdir -p "$b/lib" "$p/lib"
  local flags="-arch arm64 -isysroot $sdk_path $min_flag -O2 -flto=thin -fvisibility=hidden $LEAN_DEFS"
  (cd "$b" && CC="$cc" CXX="$cxx" CFLAGS="$flags" CXXFLAGS="$flags -fno-exceptions" \
    "$src/configure" --host=aarch64-apple-darwin --with-cross-build="$out/build-host" \
      --prefix="$p" --enable-static --disable-shared --disable-extras --disable-icuio \
      --disable-layoutex --disable-tests --disable-samples --disable-tools --with-data-packaging=static >/dev/null
   make -j"$JOBS" -C common >/dev/null
   make -j"$JOBS" -C i18n >/dev/null
   cp lib/libicuuc.a lib/libicui18n.a "$p/lib/")
}

for target in "${targets[@]}"; do
  case "$target" in
    host) build_host ;;
    android-arm64) build_android arm64-v8a aarch64-linux-android ;;
    android-x86_64) build_android x86_64 x86_64-linux-android ;;
    ios-sim) build_ios iphonesimulator -mios-simulator-version-min=15.1 ios-sim ;;
    ios-device) build_ios iphoneos -miphoneos-version-min=15.1 ios-device ;;
    *) echo "Unknown target: $target" >&2; exit 2 ;;
  esac
done
echo "ICU4C ${ICU_VER} ready under $out"
