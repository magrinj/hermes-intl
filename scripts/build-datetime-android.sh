#!/usr/bin/env bash
# Build one ABI of the optional date-range library from matching ICU4C 78.3 inputs.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
if [[ $# != 5 ]]; then
  echo 'Usage: bash scripts/build-datetime-android.sh CONFIG.json|--full ABI ICU_SOURCE ICU_STATIC_LIB_DIR ARTIFACTS_DIR' >&2
  exit 2
fi
config=$1 abi=$2 source=$3 libs=$4 out=$5
case "$abi" in
  x86_64) triple=x86_64-linux-android ;;
  arm64-v8a) triple=aarch64-linux-android ;;
  x86) triple=i686-linux-android ;;
  armeabi-v7a) triple=armv7a-linux-androideabi ;;
  *) echo "Unsupported ABI: $abi" >&2; exit 2 ;;
esac
: "${ANDROID_NDK_BIN:?Set to the bin directory of the Android NDK LLVM toolchain}"
data="$source/data/in/icudt78l.dat"
mkdir -p "$out/$abi"
scratch=$(mktemp -d "$out/$abi/.datetime-XXXXXX")
trap 'rm -rf "$scratch"' EXIT
node "$root/bench/filter-icu4c-data.mjs" "$config" "$data" "$scratch/icudt78l.dat"
"${GENCCODE:-genccode}" -a gcc -e icudt78 -f icu_data -d "$scratch" "$scratch/icudt78l.dat"
# Do not interpose ICU data or functions used by other native modules.
printf '{ global: hi_datetime_range_utc; hi_datetime_range_format; hi_dtf_new; hi_dtf_free; hi_dtf_format; hi_dtf_canonical_timezone; hi_dtf_default_timezone; hi_dtf_is_valid_calendar; hi_dtf_is_valid_numbering_system; local: *; };\n' > "$scratch/exports.map"
soname=libhermes_intl_datetime.so
extra_flags=()
if [[ -n "${ICU_LTO:-}" ]]; then extra_flags+=("$ICU_LTO"); fi
if [[ -n "${ICU_DEFS:-}" ]]; then read -r -a defs <<< "$ICU_DEFS"; extra_flags+=("${defs[@]}"); fi
"$ANDROID_NDK_BIN/${triple}24-clang++" -shared -fPIC -fvisibility=hidden -std=c++17 "${ICU_OPT:--O3}" \
  -fno-exceptions -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections \
  -Wl,--gc-sections,--icf=safe,--pack-dyn-relocs=android \
  ${extra_flags[@]+"${extra_flags[@]}"} -DHERMES_INTL_DATETIME_SHARED -static-libstdc++ -I"$source/common" -I"$source/i18n" \
  "$root/bench/datetime-range-icu4c.cpp" "$scratch/icu_data.S" \
  "$libs/libicui18n.a" "$libs/libicuuc.a" -Wl,--version-script,"$scratch/exports.map" \
  -Wl,-soname,"$soname" -Wl,-z,max-page-size=16384 -ldl -lm -o "$scratch/$soname"
"$ANDROID_NDK_BIN/llvm-strip" "$scratch/$soname"
mv "$scratch/$soname" "$out/$abi/$soname"
