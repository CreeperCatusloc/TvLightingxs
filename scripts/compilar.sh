#!/usr/bin/env bash
# Compila, firma y revisa Luces.wgt. Lo corre GitHub Actions (Ubuntu 22.04).
set -euo pipefail
raiz="$(cd "$(dirname "$0")/.." && pwd)"
version="${1:?uso: compilar.sh VERSION}"
export GITHUB_WORKSPACE="$raiz"
export RUNNER_TEMP="${RUNNER_TEMP:-$(mktemp -d)}"
export AIRTIZEN_DEPS_DIR="${AIRTIZEN_DEPS_DIR:-$RUNNER_TEMP/deps}"
export AIRTIZEN_TIZEN_USER_ROOT="$RUNNER_TEMP/tizen-user"
export NACL_SDK_ROOT="$AIRTIZEN_DEPS_DIR/nacl-sdk/pepper_47"
export PNACLPYTHON="$AIRTIZEN_DEPS_DIR/python2/bin/python2.7"
export JOBS="${JOBS:-$(nproc)}"
obra="$RUNNER_TEMP/obra"; web="$RUNNER_TEMP/web"
rm -rf "$obra" "$web" "$raiz/salida"; mkdir -p "$obra" "$raiz/salida"

echo '== Prueba del motor con una luz simulada'
gcc -std=gnu11 -Wall -Wextra "$raiz/tests/prueba_luces.c" "$raiz/native/luces.c" "$raiz/native/efectos.c" -lpthread -lm -o "$obra/prueba"
"$obra/prueba"

echo '== Herramientas de Samsung'
bash "$raiz/scripts/install-nacl-sdk.sh"
bash "$raiz/scripts/build-nacl-io.sh"

echo '== Módulo para la TV'
bin="$NACL_SDK_ROOT/toolchain/linux_pnacl/bin"
opciones=(-O2 -DNDEBUG -Wall -ffunction-sections -fdata-sections -I"$raiz/native" -isystem "$NACL_SDK_ROOT/include" -isystem "$NACL_SDK_ROOT/include/newlib")
"$bin/arm-nacl-clang" -std=gnu99 "${opciones[@]}" -c "$raiz/native/luces.c" -o "$obra/luces.o"
"$bin/arm-nacl-clang" -std=gnu99 "${opciones[@]}" -c "$raiz/native/efectos.c" -o "$obra/efectos.o"
"$bin/arm-nacl-clang++" -std=gnu++11 "${opciones[@]}" -c "$raiz/native/modulo.cc" -o "$obra/modulo.o"
modulo="$obra/luces.nexe"
"$bin/arm-nacl-clang++" "$obra/modulo.o" "$obra/luces.o" "$obra/efectos.o" -o "$modulo" \
  -L"$NACL_SDK_ROOT/lib/clang-newlib_arm/Release" -Wl,--gc-sections \
  -Wl,--undefined=PPP_InitializeModule,--undefined=PPP_GetInterface,--undefined=PPP_ShutdownModule,--undefined=airtizen_nacl_udp_multicast_v1 \
  "$AIRTIZEN_DEPS_DIR/nacl-io-fixed/libnacl_io.a" -lppapi_cpp -lppapi -lpthread -lm
python3 "$raiz/scripts/check-nacl-sockets.py" "$modulo"
"$NACL_SDK_ROOT/tools/ncval" "$modulo"
"$bin/arm-nacl-strip" --strip-debug "$modulo"
"$NACL_SDK_ROOT/tools/ncval" "$modulo"

echo '== Aplicación firmada'
cp -r "$raiz/app" "$web"; mkdir -p "$web/modulo"; cp "$modulo" "$web/modulo/luces.nexe"
printf '{"program":{"arm":{"url":"luces.nexe"}}}\n' > "$web/modulo/luces.nmf"
mkdir -p "$web/licencias"; cp "$raiz/LICENSE" "$web/licencias/Luces.txt"
for f in LICENSE COPYING NOTICE; do cp "$NACL_SDK_ROOT/$f" "$web/licencias/NaCl-$f.txt"; done
sed -i "s/version=\"1\.0\.0\"/version=\"$version\"/" "$web/config.xml"
grep -q "version=\"$version\"" "$web/config.xml"
bash "$raiz/scripts/install-tizen-web-cli.sh"
export TIZEN_STUDIO_ROOT="$AIRTIZEN_TIZEN_USER_ROOT/tizen-studio"
export JAVA_TOOL_OPTIONS="-Duser.home=$AIRTIZEN_TIZEN_USER_ROOT"
export TIZEN_PROFILE_NAME=Luces
bash "$raiz/scripts/build-signed-wgt.sh" "$web" "$raiz/salida"
ls -l "$raiz/salida"
