#!/bin/bash
# Build and pack a download into dist/: platform/package.sh macos|windows|linux|switch|vst3|android
# (the handheld's is `make port`). Everything it makes stays in build/ and dist/.
set -euo pipefail
cd "$(dirname "$0")/.."
T=$1
V=$(sed -n 's/^#define R36_VERSION "\(.*\)"/\1/p' r36.h)
SDL=SDL2-2.32.10
SDL_URL=https://github.com/libsdl-org/SDL/releases/download/release-2.32.10
SISTER=../../decks4all                      # its checked SDL2 copies are used when they are there
ZIG=${ZIG:-python3 -m ziglang}
SRC=$(make -s print-src)
CF="$(make -s print-cflags) -O2 -DNDEBUG -D_REENTRANT"
P=build/pkg/$T
export ZIG_GLOBAL_CACHE_DIR="$PWD/build/zig-cache" ZIG_LOCAL_CACHE_DIR="$PWD/build/zig-cache"
make -s build/gen/fonts_data.h
fetch() {   # url folder sha256 : download once, check, unpack into the folder
    local file="$2/${1##*/}"
    mkdir -p "$2"
    [ -f "$file" ] || curl -fL --retry 3 -o "$file" "$1"
    echo "$3  $file" | shasum -a 256 -c -
    tar xzf "$file" -C "$2"
}
contents() {   # the guide and the licences, into $1
    mkdir -p "$1/licenses"
    cp port/seq4all/CONTROLS.md docs/BUTTONS.txt port/seq4all/CREDITS.txt "$1/"
    cp ../LICENSE "$1/licenses/seq4all-GPL-3.0.txt"
    cp assets/fonts/Barlow-OFL.txt cross/LICENSE-SDL2.txt "$1/licenses/"
    if [ "$T" = windows ]; then cp platform/licenses/mingw-w64.txt "$1/licenses/"; fi
}
rm -rf "$P" && mkdir -p "$P" dist
case $T in
macos)
    lib=libSDL2-2.0.0.dylib
    work=build/sdl-macos
    if [ ! -f "$work/$lib" ]; then
        src=$SISTER/build/mac/$SDL
        [ -f "$src/CMakeLists.txt" ] || { src=build/$SDL; [ -f "$src/CMakeLists.txt" ] || fetch "$SDL_URL/$SDL.tar.gz" build 5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165; }
        cmake -S "$src" -B "$work" '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 -DCMAKE_BUILD_TYPE=Release \
            -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST=OFF -DSDL_TESTS=OFF -DSDL_HIDAPI_LIBUSB=OFF \
            -DSDL_JACK=OFF -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_PIPEWIRE=OFF -DSDL_PULSEAUDIO=OFF
        cmake --build "$work" --target SDL2 -j6
    fi
    # shellcheck disable=SC2086
    clang -arch arm64 -arch x86_64 -mmacosx-version-min=11.0 $CF -I"$work/include-config-release/SDL2" -I"$work/include" -I"$work/include/SDL2" \
        $SRC midi_mac.c "$work/$lib" -Wl,-rpath,@executable_path/../Frameworks -framework CoreMIDI -framework CoreFoundation -lm -o "$P/seq4all"
    for arch in arm64 x86_64; do
        app="$P/$arch/seq4all.app"; c="$app/Contents"
        mkdir -p "$c/MacOS" "$c/Resources" "$c/Frameworks"
        contents "$c/Resources"
        cp platform/icons/seq4all.icns "$c/Resources/"
        sed "s/@VERSION@/$V/" platform/macos/Info.plist > "$c/Info.plist"
        plutil -lint -s "$c/Info.plist"
        lipo "$P/seq4all" -thin $arch -output "$c/MacOS/seq4all"
        lipo "$work/$lib" -thin $arch -output "$c/Frameworks/$lib"
        strip -x "$c/MacOS/seq4all"
        codesign --force -s - "$c/Frameworks/$lib"
        codesign --force -s - "$app"
        codesign --verify --deep --strict "$app"
        sed "s/@VERSION@/$V/" docs/README-macOS.txt > "$P/$arch/README-macOS.txt"
        cp docs/BUTTONS.txt "$P/$arch/"
        name=$([ $arch = arm64 ] && echo AppleSilicon || echo Intel)
        out="dist/seq4all-$V-macOS-$name.zip"
        rm -f "$out" && ditto -c -k --norsrc "$P/$arch" "$out"
        echo "$out"
    done
    ;;
windows)
    win=$SISTER/cross/windows/$SDL/x86_64-w64-mingw32
    [ -d "$win" ] || { win=cross/windows/$SDL/x86_64-w64-mingw32; [ -d "$win" ] || fetch "$SDL_URL/SDL2-devel-2.32.10-mingw.tar.gz" cross/windows 83a5d74012311edc3c0d40ea6faecbe57ad692aa033fa5dc273cc937e3938ff2; }
    d="$P/seq4all"
    contents "$d"
    sed "s/@VERSION@/$V/g; s/@COMMAS@/${V/./,},0,0/g" platform/windows/seq4all.rc > "$P/seq4all.rc"
    cp platform/windows/seq4all.manifest platform/icons/seq4all.ico "$P/"
    (cd "$P" && $ZIG rc /fo seq4all.res -- seq4all.rc)
    # shellcheck disable=SC2086
    $ZIG cc -target x86_64-windows-gnu $CF -I"$win/include" -I"$win/include/SDL2" -o "$d/seq4all.exe" $SRC midi_win.c "$P/seq4all.res" \
        -L"$win/lib" -lmingw32 -lSDL2main -Wl,-Bstatic -lSDL2 -Wl,-Bdynamic -Wl,--subsystem,windows -s -lm -lkernel32 -luser32 -lgdi32 -lwinmm \
        -limm32 -lole32 -loleaut32 -lversion -luuid -ladvapi32 -lsetupapi -lshell32
    sed -e "s/@VERSION@/$V/" -e 's/$/\r/' docs/README-Windows.txt > "$d/README-Windows.txt"
    sed -i.bak 's/$/\r/' "$d/BUTTONS.txt" && rm "$d/BUTTONS.txt.bak"
    rm -f "$d"/*.pdb
    out="dist/seq4all-$V-Windows-x64.zip"
    rm -f "$out" && (cd "$P" && zip -qrX "../../../$out" seq4all)
    echo "$out"
    ;;
linux)
    d="$P/seq4all"
    contents "$d"
    # the user's own SDL2 is loaded at run time; this machine only needs its names to link
    s=build/linux-stub && rm -rf $s && mkdir -p $s
    i=0
    for f in $SRC midi.c; do
        i=$((i + 1))
        # shellcheck disable=SC2086
        $ZIG cc -target x86_64-linux-gnu.2.27 $CF -Icross/include -Icross/include/SDL2 -c "$f" -o "$s/$i.o"
    done
    nm -u $s/*.o | sed -n 's/^ *U *_*\(SDL_[A-Za-z0-9_]*\)$/\1/p' | sort -u | sed 's/.*/void &(void) {}/' > $s/stub.c
    $ZIG cc -target x86_64-linux-gnu.2.27 -shared -Wl,-soname,libSDL2-2.0.so.0 -o $s/libSDL2.so $s/stub.c
    $ZIG cc -target x86_64-linux-gnu.2.27 -s -o "$d/seq4all" $s/*.o -L$s -lSDL2 -lm -lpthread
    cp platform/linux/*.sh platform/icons/seq4all.png "$d/"
    sed "s/@VERSION@/$V/" docs/README-Linux.txt > "$d/README-Linux.txt"
    chmod 755 "$d/seq4all" "$d"/*.sh
    out="dist/seq4all-$V-Linux-x86_64.tar.gz"
    COPYFILE_DISABLE=1 tar --uid 0 --gid 0 --no-xattrs -C "$P" -czf "$out" seq4all
    echo "$out"
    ;;
switch)
    # devkitPro's official image. The tree is copied under $HOME: Docker on macOS shares only that
    IMAGE=${DEVKITPRO_SWITCH_IMAGE:-devkitpro/devkita64:latest}
    W=${S4A_SWITCH_WORK:-$HOME/.cache/seq4all-switch}
    mkdir -p "$W/r36"
    rsync -a --delete ../src "$W/"
    rsync -a --delete --exclude /build --exclude /dist --exclude /cross --exclude /shots ./ "$W/r36/"
    mkdir -p "$W/r36/build/gen" && cp build/gen/fonts_data.h "$W/r36/build/gen/"
    contents "$W/r36/build/romfs"
    cp platform/licenses/libnx-ISC.txt platform/licenses/mesa-MIT.txt platform/licenses/newlib.txt "$W/r36/build/romfs/licenses/"
    # -fPIE and -mtp=soft are not optional: without them the .nro dies before main() on the console
    docker run --rm -v "$W:/src" -w /src/r36 -e SRC="$SRC midi_none.c" -e CF="$CF" -e V="$V" "$IMAGE" bash -ec '
        NX=/opt/devkitpro; B=$NX/devkitA64/bin/aarch64-none-elf-; N=build/seq4all
        ARCH="-march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE -ftls-model=local-exec"
        ${B}gcc $ARCH $CF -D__SWITCH__ -D_GNU_SOURCE -ffunction-sections -fdata-sections -isystem $NX/portlibs/switch/include \
            -isystem $NX/portlibs/switch/include/SDL2 -isystem $NX/libnx/include $SRC -specs=$NX/libnx/switch.specs -Wl,--gc-sections \
            -L$NX/portlibs/switch/lib -L$NX/libnx/lib -lSDL2 -lEGL -lGLESv2 -lglapi -ldrm_nouveau -lnx -lstdc++ -lm -o $N.elf
        ${B}readelf -dW $N.elf > build/dynamic.txt; ${B}objdump -d $N.elf > build/code.txt
        if grep -q TEXTREL build/dynamic.txt; then echo "The .nro would write to read-only memory at start"; exit 1; fi
        if grep -qw tpidr_el0 build/code.txt; then echo "The .nro uses the thread register that homebrew does not have"; exit 1; fi
        $NX/tools/bin/nacptool --create seq4all "Kim Schultz" "$V" $N.nacp
        $NX/tools/bin/elf2nro $N.elf $N.nro --icon=platform/icons/switch.jpg --nacp=$N.nacp --romfsdir=build/romfs'
    out="dist/seq4all-$V-Switch.nro"
    cp "$W/r36/build/seq4all.nro" "$out"
    echo "$out"
    ;;
vst3)
    # one zip per system. The engine is a library of its own next to the plug-in: every instance loads a copy of it
    ID=${V//./_}
    ESRC=$(echo "$SRC" | tr ' ' '\n' | grep -vxE 'main\.c|input\.c' | tr '\n' ' ')
    ECF="$CF -DS4A_PLUGIN -fvisibility=hidden -Ivst3"
    PCF="-std=gnu11 -O2 -DNDEBUG -Wall -Wextra -fvisibility=hidden -Ivst3 -Ithird_party -DS4A_PLUGIN_ID=$ID"
    VDEF="-DS4A_PLUGIN_VERSION=\"$V\""
    finish() {   # folder of the system, its name in the zip
        cp docs/README-VST3.txt "$1/README-VST3.txt"
        sed -i.bak "s/@VERSION@/$V/" "$1/README-VST3.txt" && rm "$1/README-VST3.txt.bak"
        cp docs/BUTTONS.txt "$1/"
        mkdir -p "$1/seq4all.vst3/Contents/Resources"
        contents "$1/seq4all.vst3/Contents/Resources"
        cp platform/licenses/vst3-c-api-BSD.txt "$1/seq4all.vst3/Contents/Resources/licenses/"
        rm "$1/seq4all.vst3/Contents/Resources/licenses/LICENSE-SDL2.txt" "$1/seq4all.vst3/Contents/Resources/BUTTONS.txt"
        out="dist/seq4all-$V-VST3-$2.zip"
        rm -f "$out"
        if [ "$2" = macOS ]; then codesign --force -s - "$1/seq4all.vst3"; codesign --verify --deep --strict "$1/seq4all.vst3"; ditto -c -k --norsrc "$1" "$out"
        else (cd "$1" && zip -qrX "../../../../$out" .); fi
        echo "$out"
    }
    if [ "$(uname -s)" = Darwin ]; then
        c="$P/macos/seq4all.vst3/Contents"
        mkdir -p "$c/MacOS" "$c/Frameworks"
        sed "s/@VERSION@/$V/" vst3/Info.plist > "$c/Info.plist"
        plutil -lint -s "$c/Info.plist"
        printf 'BNDL????' > "$c/PkgInfo"
        # shellcheck disable=SC2086
        clang -arch arm64 -arch x86_64 -mmacosx-version-min=11.0 $ECF -dynamiclib -install_name @rpath/seq4all-engine.dylib -o "$c/Frameworks/seq4all-engine.dylib" $ESRC vst3/engine.c -lm
        # shellcheck disable=SC2086
        clang -arch arm64 -arch x86_64 -mmacosx-version-min=11.0 $PCF "$VDEF" -bundle -framework Cocoa -o "$c/MacOS/seq4all" vst3/plugin.c vst3/view_mac.m
        strip -x "$c/MacOS/seq4all" "$c/Frameworks/seq4all-engine.dylib"
        codesign --force -s - "$c/Frameworks/seq4all-engine.dylib"
        finish "$P/macos" macOS
    fi
    d="$P/windows/seq4all.vst3/Contents/x86_64-win"
    mkdir -p "$d"
    # shellcheck disable=SC2086
    $ZIG cc -target x86_64-windows-gnu $ECF -shared -s -o "$d/seq4all-engine.dll" $ESRC vst3/engine.c -lm
    # shellcheck disable=SC2086
    $ZIG cc -target x86_64-windows-gnu $PCF "$VDEF" -shared -s -o "$d/seq4all.vst3" vst3/plugin.c vst3/view_win.c -luser32 -lgdi32 -lkernel32
    rm -f "$d"/*.pdb "$d"/*.lib
    finish "$P/windows" Windows-x64
    # Linux: X11's headers, and an empty libX11 to link with; the DAW has the real one open
    x=${X11_INCLUDE:-/opt/homebrew/include}
    [ -f "$x/X11/Xlib.h" ] || x=/usr/include
    s=build/x11 && rm -rf $s && mkdir -p $s/include && cp -RL "$x/X11" $s/include/
    d="$P/linux/seq4all.vst3/Contents/x86_64-linux"
    mkdir -p "$d"
    # shellcheck disable=SC2086
    $ZIG cc -target x86_64-linux-gnu.2.27 $ECF -fPIC -shared -s -Wl,-Bsymbolic -o "$d/seq4all-engine.so" $ESRC vst3/engine.c -lm -lpthread
    for f in plugin view_x11; do
        # shellcheck disable=SC2086
        $ZIG cc -target x86_64-linux-gnu.2.27 $PCF "$VDEF" -fPIC -I$s/include -c vst3/$f.c -o $s/$f.o
    done
    nm -u $s/view_x11.o | sed -n 's/^ *U *_*\(X[A-Za-z0-9_]*\)$/\1/p' | sort -u | sed 's/.*/void &(void) {}/' > $s/stub.c
    $ZIG cc -target x86_64-linux-gnu.2.27 -shared -Wl,-soname,libX11.so.6 -o $s/libX11.so $s/stub.c
    $ZIG cc -target x86_64-linux-gnu.2.27 -shared -s -Wl,-Bsymbolic -o "$d/seq4all.so" $s/plugin.o $s/view_x11.o -L$s -lX11 -ldl -lpthread
    finish "$P/linux" Linux-x86_64
    ;;
android)
    # The tools (NDK r27d, SDK 35, JDK 17, SDL2's source) are decks4all's: platform/android/prepare.sh there downloads them.
    # Android updates an installed app only from the same key, so keep $ANDROID_KEYSTORE.
    A=$(cd "${ANDROID_TOOLS:-$SISTER/build/android}" && pwd)
    KEY=${ANDROID_KEYSTORE:-$A/debug.jks}
    [ -f "$KEY" ] || { echo "no signing key: $KEY"; exit 1; }
    # Android installs only what is not older, and the number after the dot has two digits: 0.11, 0.12, 0.20, 0.21
    IFS=. read -r major minor patch <<< "$V"
    minor=$(printf '%-2s' "$minor" | tr ' ' 0)
    W=$PWD/$P
    mkdir -p "$W/apk/assets" "$W/res/drawable" "$W/java" "$W/classes" "$W/tmp"
    export TMPDIR="$W/tmp" JAVA_HOME="$A/amazon-corretto-17.jdk/Contents/Home"
    export PATH="$JAVA_HOME/bin:$A/android-15:$PATH"
    jar="$A/android-35/android.jar"
    bin="$A/android-ndk-r27d/toolchains/llvm/prebuilt/darwin-x86_64/bin"
    for abi in ${ABIS:-arm64-v8a x86_64}; do
        sdl=build/sdl-android-$abi
        if [ ! -f "$sdl/libSDL2.so" ]; then
            cmake -S "$A/$SDL" -B "$sdl" -DCMAKE_TOOLCHAIN_FILE="$A/android-ndk-r27d/build/cmake/android.toolchain.cmake" -DANDROID_ABI="$abi" \
                -DANDROID_PLATFORM=android-26 -DCMAKE_BUILD_TYPE=Release -DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON -DSDL_STATIC=OFF -DSDL_TEST=OFF \
                -DCMAKE_POLICY_VERSION_MINIMUM=3.5
            cmake --build "$sdl" --target SDL2 -j6
        fi
        cpu=$([ "$abi" = arm64-v8a ] && echo aarch64 || echo x86_64)
        mkdir -p "$W/apk/lib/$abi"
        # shellcheck disable=SC2086
        "$bin/$cpu-linux-android26-clang" $CF -fPIC -shared -Wl,--no-undefined -Wl,-z,max-page-size=16384 -Wl,-soname,libmain.so \
            -I"$sdl/include-config-release/SDL2" -I"$sdl/include" -I"$sdl/include/SDL2" -o "$W/apk/lib/$abi/libmain.so" $SRC midi_android.c -L"$sdl" -lSDL2 -llog -landroid -lm
        cp "$sdl/libSDL2.so" "$W/apk/lib/$abi/"
        "$bin/llvm-strip" --strip-unneeded "$W/apk/lib/$abi/"*.so
    done
    contents "$W/apk/assets"
    cp -R platform/android/res/. "$W/res/"
    cp platform/icons/android-foreground.png "$W/res/drawable/icon_foreground.png"
    find "$W" -name '.*' -type f -delete
    aapt2 compile --dir "$W/res" -o "$W/res.zip"
    aapt2 link -I "$jar" --manifest platform/android/AndroidManifest.xml --version-code $((major * 10000 + 10#$minor * 100 + ${patch:-0})) --version-name "$V" -o "$W/base.apk" "$W/res.zip"
    cp "$A/$SDL/android-project/app/src/main/java/org/libsdl/app/"*.java "$W/java/"
    # Android 14 wants to be told whether other apps may send to a receiver
    sed -i.bak 's/mContext.registerReceiver(mUsbBroadcast, filter);/if (android.os.Build.VERSION.SDK_INT >= 33) mContext.registerReceiver(mUsbBroadcast, filter, android.content.Context.RECEIVER_NOT_EXPORTED); else mContext.registerReceiver(mUsbBroadcast, filter);/' "$W/java/HIDDeviceManager.java"
    grep -q RECEIVER_NOT_EXPORTED "$W/java/HIDDeviceManager.java"
    javac -nowarn -encoding UTF-8 --release 8 -classpath "$jar" -d "$W/classes" "$W/java/"*.java platform/android/*.java
    jar cf "$W/app.jar" -C "$W/classes" .
    d8 --min-api 26 --lib "$jar" --output "$W/apk" "$W/app.jar"
    (cd "$W/apk" && zip -qrX ../base.apk classes.dex lib assets)
    zipalign -P 16 -f 4 "$W/base.apk" "$W/aligned.apk"
    out="dist/seq4all-$V-Android.apk"
    apksigner sign --ks "$KEY" --ks-pass "pass:${ANDROID_KEYSTORE_PASS:-android}" --out "$out" "$W/aligned.apk"
    rm -f "$out.idsig"
    apksigner verify --print-certs "$out" | head -3
    zipalign -P 16 -c 4 "$out"
    echo "$out"
    ;;
*) echo "usage: $0 macos|windows|linux|switch|vst3|android"; exit 2 ;;
esac
