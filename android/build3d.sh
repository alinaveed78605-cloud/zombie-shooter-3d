#!/bin/bash
# Builds android/ZombieShooter3D.apk from ../src/main3d.cpp (run inside WSL)
# Usage: bash build3d.sh            phone build (64-bit and 32-bit ARM)
#        bash build3d.sh emulator   also adds x86_64
set -e
cd "$(dirname "$0")"; HERE=$PWD
TOOLS=${ANDROID_TOOLS:-$HOME/gamedev-tools/android}; NDK=$TOOLS/android-ndk-r27c; BT=$TOOLS/sdk/x1/android-15; JAR=$TOOLS/sdk/x2/android-35/android.jar
RAY=${RAYLIB_SRC:-$HOME/gamedev-tools/raylib-src/src}
export JAVA_HOME=$TOOLS/jroot/usr/lib/jvm/java-17-openjdk-amd64; export PATH=$JAVA_HOME/bin:$PATH
BIN=$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin; GLUE=$NDK/sources/android/native_app_glue; B=$TOOLS/build3d; OUT=ZombieShooter3D.apk
ABIS="arm64-v8a armeabi-v7a"; [ "$1" = "emulator" ] && ABIS="$ABIS x86_64" && OUT=test3d.apk
rm -rf $B/stage $B/classes $B/res; mkdir -p $B/stage/lib $B/assets $B/classes $B/res

# phone pictures are smaller copies of the Windows ones; made again when something changed
EXT=$RAY/external; [ $B/phone_pictures -nt ../tools/phone_pictures.cpp ] || g++ -O2 -std=c++17 -pthread -I$EXT ../tools/phone_pictures.cpp -o $B/phone_pictures
if [ ! -f data3d/anims.bin ] || [ -n "$(find ../windows/data3d -newer data3d/anims.bin -print -quit)" ]; then mkdir -p data3d; rm -f data3d/*; $B/phone_pictures ../windows/data3d data3d; touch data3d/anims.bin; fi
rm -rf $B/assets; mkdir -p $B/assets/data3d; cp data3d/* $B/assets/data3d/; cp ../windows/CREDITS.txt $B/assets/
for f in title.ttf ui.ttf muzzle_01.png muzzle_03.png muzzle_05.png rifle0.wav rifle1.wav rifle2.wav shotgun.wav blast.wav hit.wav head.wav empty.wav step.wav hurt.wav pickup.wav wave.wav reload.wav swap.wav jet.wav music.wav; do cp ../windows/data/$f $B/assets/; done; cp ../windows/data/*.ogg ../windows/data/*.mp3 $B/assets/
[ -n "$GAME_ARGS" ] && echo "$GAME_ARGS" > $B/assets/args.txt
# raylib asks Android for the old graphics version (the 3D game needs 3) and fixes the window size once (the game can turn the screen)
if [ ! -d $B/ray ] || [ fit_window.c -nt $B/ray/patched ]; then rm -rf $B/ray $B/obj; cp -r $RAY $B/ray; F=$B/ray/platforms/rcore_android.c
  python3 - $F fit_window.c <<'EOF'
import sys,re
s=open(sys.argv[1]).read()
def r(p,n):
    global s; s,k=re.subn(p,n,s); assert k==1,(p,k)
r(r'EGL_CONTEXT_CLIENT_VERSION, 2,','EGL_CONTEXT_CLIENT_VERSION, 3,')
r(r'\n    ANativeWindow_setBuffersGeometry\(platform\.app->window, CORE\.Window\.render\.width, CORE\.Window\.render\.height, displayFormat\);','\n    ANativeWindow_setBuffersGeometry(platform.app->window, 0, 0, displayFormat);')
r(r'CORE\.Window\.render\.width \+ CORE\.Window\.renderOffset\.x,\s*CORE\.Window\.render\.height \+ CORE\.Window\.renderOffset\.y,\s*displayFormat\);','0, 0, displayFormat);')
open(sys.argv[1],'w').write(s+open(sys.argv[2]).read())
EOF
  touch $B/ray/patched; fi; RAY=$B/ray

HIDE="-ffile-prefix-map=$RAY=raylib -ffile-prefix-map=$NDK=ndk -ffile-prefix-map=$HERE=android" # no folder names of this PC inside the app
for ABI in $ABIS; do
  case $ABI in arm64-v8a) T=aarch64-linux-android24;; armeabi-v7a) T=armv7a-linux-androideabi24;; x86_64) T=x86_64-linux-android24;; esac
  O=$B/obj/$ABI; mkdir -p $O $B/stage/lib/$ABI
  if [ ! -f $O/libraylib.a ]; then
    for m in rcore rshapes rtextures rtext rmodels raudio; do $BIN/$T-clang -c $RAY/$m.c -o $O/$m.o -O2 -fPIC $HIDE -std=gnu99 -w -DPLATFORM_ANDROID -DGRAPHICS_API_OPENGL_ES3 -DSUPPORT_FILEFORMAT_JPG=1 -I$RAY -I$GLUE & done; wait
    $BIN/$T-clang -c $GLUE/android_native_app_glue.c -o $O/glue.o -O2 -fPIC $HIDE -w
    $BIN/llvm-ar rcs $O/libraylib.a $O/{rcore,rshapes,rtextures,rtext,rmodels,raudio,glue}.o
  fi
  $BIN/$T-clang++ -shared -o $B/stage/lib/$ABI/libmain.so ../src/main3d.cpp -O2 -std=c++17 -fPIC $HIDE -Wall -Wno-misleading-indentation -Wno-missing-field-initializers -I$B/ray -I$GLUE $O/libraylib.a \
    -static-libstdc++ -Wl,--wrap=fopen -u ANativeActivity_onCreate -Wl,-z,max-page-size=16384 -Wl,--no-undefined -Wl,-s -llog -landroid -lEGL -lGLESv3 -lOpenSLES -lm
  echo "compiled $ABI"
done

javac -nowarn -source 8 -target 8 -bootclasspath $JAR -d $B/classes $(find java -name '*.java') 2>&1 | grep -v -E "^(warning|Note|[0-9]+ warning)" || true
$BT/d8 --release --min-api 24 --lib $JAR --output $B/stage $(find $B/classes -name '*.class')
$BT/aapt2 compile --dir res3d -o $B/res/res.zip
$BT/aapt2 link -o $B/base.apk -I $JAR --manifest AndroidManifest3d.xml -A $B/assets -0 wav -0 ttf $B/res/res.zip
python3 - $B/base.apk $B/stage <<'EOF'
import sys,os,zipfile
z=zipfile.ZipFile(sys.argv[1],'a',zipfile.ZIP_DEFLATED); s=sys.argv[2]
for d,_,fs in os.walk(s):
    for f in fs: p=os.path.join(d,f); z.write(p,os.path.relpath(p,s))
z.close()
EOF
# password: from KEYSTORE_PASS or the private file signing.pass (6 characters or more)
PASS=${KEYSTORE_PASS:-$(cat signing.pass 2>/dev/null || true)}; [ -n "$PASS" ] || { echo "set KEYSTORE_PASS or create android/signing.pass"; exit 1; }
# personal signing key: keep this file, updates must be signed with the same key
[ -f signing.keystore ] || keytool -genkeypair -keystore signing.keystore -storepass "$PASS" -keypass "$PASS" -alias game -keyalg RSA -keysize 2048 -validity 20000 -dname "CN=Zombie Shooter"
rm -f $B/aligned.apk; $BT/zipalign -p 4 $B/base.apk $B/aligned.apk
$BT/apksigner sign --ks signing.keystore --ks-pass "pass:$PASS" --out $OUT $B/aligned.apk; rm -f $OUT.idsig
$BT/apksigner verify --verbose $OUT | head -4
echo "built android/$OUT ($(du -h $OUT | cut -f1))"
