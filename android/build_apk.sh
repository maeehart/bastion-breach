#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

export ANDROID_SDK_ROOT="${ANDROID_SDK_ROOT:-/opt/android-sdk}"
export ANDROID_NDK_ROOT="${ANDROID_NDK_ROOT:-$ANDROID_SDK_ROOT/ndk/28.2.13676358}"
export ANDROID_NDK_HOME="$ANDROID_NDK_ROOT"

./gradlew clean assembleDebug --no-daemon
apk="app/build/outputs/apk/debug/app-debug.apk"
sha256sum "$apk"
printf 'APK: %s\n' "$PWD/$apk"
