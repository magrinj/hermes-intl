#!/usr/bin/env bash
# Build an iOS slice (iphonesimulator or iphoneos) of the optional date-time library
# from matching ICU4C 78.3 inputs and package it into HermesIntlDatetime.xcframework.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
if [[ $# != 5 ]]; then
  echo 'Usage: bash scripts/build-datetime-ios.sh CONFIG.json|--full iphonesimulator|iphoneos ICU_SOURCE ICU_STATIC_LIB_DIR ARTIFACTS_DIR' >&2
  exit 2
fi
config=$1 sdk=$2 source=$3 libs=$4 out=$5
case "$sdk" in
  iphonesimulator) min_flag="-mios-simulator-version-min=15.1"; plist_platform="iPhoneSimulator" ;;
  iphoneos) min_flag="-miphoneos-version-min=15.1"; plist_platform="iPhoneOS" ;;
  *) echo "Unsupported iOS SDK: $sdk (expected iphonesimulator or iphoneos)" >&2; exit 2 ;;
esac
sdk_path=$(xcrun --sdk "$sdk" --show-sdk-path)
cxx=$(xcrun --sdk "$sdk" -f clang++)
data="$source/data/in/icudt78l.dat"
fw_dir="$out/ios/$sdk/HermesIntlDatetime.framework"
rm -rf "$fw_dir"
mkdir -p "$fw_dir"
scratch=$(mktemp -d "$out/ios/$sdk/.datetime-XXXXXX")
trap 'rm -rf "$scratch"' EXIT
node "$root/bench/filter-icu4c-data.mjs" "$config" "$data" "$scratch/icudt78l.dat"
"${GENCCODE:-genccode}" -a gcc-darwin -e icudt78 -f icu_data -d "$scratch" "$scratch/icudt78l.dat"
# Do not interpose ICU data or functions used by other native modules.
cat > "$scratch/exports.txt" <<'EOF'
_hi_datetime_range_utc
_hi_datetime_range_format
_hi_dtf_new
_hi_dtf_free
_hi_dtf_format
_hi_dtf_canonical_timezone
_hi_dtf_default_timezone
_hi_dtf_is_valid_calendar
_hi_dtf_is_valid_numbering_system
EOF
extra_flags=()
if [[ -n "${ICU_LTO:-}" ]]; then extra_flags+=("$ICU_LTO"); fi
if [[ -n "${ICU_DEFS:-}" ]]; then read -r -a defs <<< "$ICU_DEFS"; extra_flags+=("${defs[@]}"); fi
"$cxx" -dynamiclib -arch arm64 -isysroot "$sdk_path" "$min_flag" \
  -fvisibility=hidden -std=c++17 "${ICU_OPT:--O2}" -fno-exceptions \
  -Wl,-dead_strip -Wl,-exported_symbols_list,"$scratch/exports.txt" \
  ${extra_flags[@]+"${extra_flags[@]}"} -DHERMES_INTL_DATETIME_SHARED \
  -I"$source/common" -I"$source/i18n" \
  "$root/bench/datetime-range-icu4c.cpp" "$scratch/icu_data.S" \
  "$libs/libicui18n.a" "$libs/libicuuc.a" \
  -install_name "@rpath/HermesIntlDatetime.framework/HermesIntlDatetime" \
  -o "$fw_dir/HermesIntlDatetime"
strip -x "$fw_dir/HermesIntlDatetime"
cat > "$fw_dir/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>CFBundleExecutable</key><string>HermesIntlDatetime</string>
  <key>CFBundleIdentifier</key><string>org.hermesintl.HermesIntlDatetime</string>
  <key>CFBundleName</key><string>HermesIntlDatetime</string>
  <key>CFBundlePackageType</key><string>FMWK</string>
  <key>CFBundleShortVersionString</key><string>1.0</string>
  <key>CFBundleVersion</key><string>1</string>
  <key>MinimumOSVersion</key><string>15.1</string>
  <key>CFBundleSupportedPlatforms</key><array><string>${plist_platform}</string></array>
</dict></plist>
EOF
# Package all built slices present under $out/ios/*/HermesIntlDatetime.framework into an xcframework.
xcfw_args=()
for slice in "$out"/ios/*/HermesIntlDatetime.framework; do
  if [[ -d "$slice" ]]; then xcfw_args+=(-framework "$slice"); fi
done
rm -rf "$out/HermesIntlDatetime.xcframework"
xcodebuild -create-xcframework "${xcfw_args[@]}" -output "$out/HermesIntlDatetime.xcframework" >/dev/null
