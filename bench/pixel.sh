#!/usr/bin/env bash
# One series on a phone: the release APKs of example/ alternated, cooled down before each run.
# Per run: cold start (am start -W), PSS at rest, the Bench button's rows, PSS after it.
#   bench/pixel.sh <out dir> [rounds] [apk...]   (default: example/dist/{hermes-intl,formatjs,fjsnative}.apk)
# Taps are for a 1080x2400 screen (Pixel 8a). ANDROID_SERIAL picks the phone.
set -euo pipefail
out=$1; rounds=${2:-3}; shift $(( $# > 1 ? 2 : 1 ))
dist=$(cd "$(dirname "$0")/../example/dist" && pwd)
apks=("$@"); [ ${#apks[@]} -gt 0 ] || apks=("$dist/hermes-intl.apk" "$dist/formatjs.apk" "$dist/fjsnative.apk")
mkdir -p "$out"
# The bundle id of each build (example/android/app/build.gradle).
pkg() { case $(basename "$1" .apk) in *fjsnative*) echo com.intldemo.fjsnative ;; *formatjs*) echo com.intldemo.formatjs ;; *) echo com.intldemo ;; esac; }
pss() { adb shell dumpsys meminfo "$1" | awk '/TOTAL PSS:/ {print $3; exit}'; }
adb logcat -G 16M
adb shell input keyevent KEYCODE_WAKEUP
for round in $(seq "$rounds"); do
  for apk in "${apks[@]}"; do
    name=$(basename "$apk" .apk); p=$(pkg "$apk")
    adb install -r "$apk" >/dev/null
    until adb shell dumpsys thermalservice | grep -q "Thermal Status: 0"; do sleep 20; done
    adb shell am force-stop "$p"
    adb logcat -c
    start=$(adb shell am start -W -n "$p/com.intldemo.MainActivity" | awk '/TotalTime/ {print $2}')
    sleep 6
    rest=$(pss "$p")
    adb shell input tap 960 728 # Bench
    for _ in $(seq 150); do adb logcat -d -s ReactNativeJS:I | grep -q HERMES_INTL_BENCH && break; sleep 2; done
    sleep 2
    used=$(pss "$p")
    adb logcat -d -s ReactNativeJS:I | grep -o 'HERMES_INTL_BENCH .*' | cut -d' ' -f2- > "$out/$name-$round.json"
    echo "$name $round start=${start}ms pss_rest=${rest}KB pss_used=${used}KB" | tee -a "$out/runs.txt"
    adb shell am force-stop "$p"
  done
done
