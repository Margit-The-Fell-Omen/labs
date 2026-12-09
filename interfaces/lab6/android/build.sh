#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
SDK="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"
if [[ -z "$SDK" || ! -d "$SDK" ]]; then
    echo "Set ANDROID_HOME (or ANDROID_SDK_ROOT) to an Android SDK path." >&2
    exit 1
fi
if ! command -v javac >/dev/null 2>&1; then
    echo "javac not found in PATH (use a JDK, e.g. nix shell nixpkgs#jdk17)." >&2
    exit 1
fi
if ! command -v zip >/dev/null 2>&1; then
    echo "zip not found in PATH." >&2
    exit 1
fi

BUILD_TOOLS="${ANDROID_BUILD_TOOLS:-}"
if [[ -z "$BUILD_TOOLS" ]]; then
    BUILD_TOOLS="$(find -L "$SDK/build-tools" -mindepth 1 -maxdepth 1 -type d | sort -V | tail -1)"
fi
PLATFORM_DIR="$(find -L "$SDK/platforms" -mindepth 1 -maxdepth 1 -type d | sort -V | tail -1)"
ANDROID_JAR="$PLATFORM_DIR/android.jar"
[[ -f "$ANDROID_JAR" ]] || { echo "android.jar not found under $SDK/platforms" >&2; exit 1; }

OUT="$ROOT/build"
rm -rf "$OUT"
mkdir -p "$OUT/classes" "$OUT/dex"

"$BUILD_TOOLS/aapt2" compile --dir "$ROOT/res" -o "$OUT/res.zip"
"$BUILD_TOOLS/aapt2" link \
    -o "$OUT/unsigned.apk" \
    -I "$ANDROID_JAR" \
    --manifest "$ROOT/AndroidManifest.xml" \
    --min-sdk-version 23 \
    --target-sdk-version 35 \
    --version-code 4 \
    --version-name "1.3" \
    "$OUT/res.zip"

find "$ROOT/src" -name '*.java' > "$OUT/sources.txt"
javac --release 8 -Xlint:-options -d "$OUT/classes" \
    -classpath "$ANDROID_JAR" @"$OUT/sources.txt"
jar cf "$OUT/classes.jar" -C "$OUT/classes" .
"$BUILD_TOOLS/d8" --lib "$ANDROID_JAR" --min-api 23 \
    --output "$OUT/dex" "$OUT/classes.jar"
(cd "$OUT/dex" && zip -q -u ../unsigned.apk classes.dex)

"$BUILD_TOOLS/zipalign" -f -p 4 "$OUT/unsigned.apk" "$OUT/aligned.apk"

KEYSTORE="$ROOT/debug.keystore"
if [[ ! -f "$KEYSTORE" ]]; then
    keytool -genkeypair \
        -keystore "$KEYSTORE" \
        -storepass android \
        -keypass android \
        -alias androiddebugkey \
        -keyalg RSA \
        -keysize 2048 \
        -validity 10000 \
        -dname "CN=Android Debug,O=Android,C=US" \
        >/dev/null 2>&1
fi

"$BUILD_TOOLS/apksigner" sign \
    --ks "$KEYSTORE" \
    --ks-key-alias androiddebugkey \
    --ks-pass pass:android \
    --key-pass pass:android \
    --out "$ROOT/lab6-central.apk" \
    "$OUT/aligned.apk"

"$BUILD_TOOLS/apksigner" verify --print-certs "$ROOT/lab6-central.apk" | head -5
echo "APK: $ROOT/lab6-central.apk"
