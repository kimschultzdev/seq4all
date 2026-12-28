#!/bin/bash
# the test synth, into build/testsynth.apk
set -euo pipefail
cd "$(dirname "$0")/../../.."
A=$(cd "${ANDROID_TOOLS:-../../decks4all/build/android}" && pwd)
export JAVA_HOME="$A/amazon-corretto-17.jdk/Contents/Home"
export PATH="$JAVA_HOME/bin:$A/android-15:$PATH"
W=build/testsynth; rm -rf $W; mkdir -p $W/classes $W/dex
aapt2 compile --dir platform/android/tests/res -o $W/res.zip
aapt2 link -I "$A/android-35/android.jar" --manifest platform/android/tests/AndroidManifest.xml --version-code 1 --version-name 1 -o $W/base.apk $W/res.zip
javac -nowarn -encoding UTF-8 --release 8 -classpath "$A/android-35/android.jar" -d $W/classes platform/android/tests/*.java 2>&1 | grep -v "^warning\|^Note\|^[0-9] warning" || true
jar cf $W/app.jar -C $W/classes .
d8 --min-api 26 --lib "$A/android-35/android.jar" --output $W/dex $W/app.jar
(cd $W/dex && zip -qX ../base.apk classes.dex)
zipalign -f 4 $W/base.apk $W/aligned.apk
apksigner sign --ks "${ANDROID_KEYSTORE:-$A/debug.jks}" --ks-pass pass:android --out build/testsynth.apk $W/aligned.apk
rm -f build/testsynth.apk.idsig
ls -l build/testsynth.apk
