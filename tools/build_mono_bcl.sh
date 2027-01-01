#!/bin/sh
# Build the open-source Mono 4.8 (unity-5.6-mbe) BCL assemblies required by The Forest
# and copy them into build/mono-bcl/ and android/app/src/main/assets/mono_bcl/.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SRC=$ROOT/third_party/mono
DST=$ROOT/build/mono-bcl
ASSETS=$ROOT/android/app/src/main/assets/mono_bcl

if [ ! -f "$SRC/configure" ]; then
  (cd "$SRC" && NOCONFIGURE=1 ./autogen.sh)
fi

mkdir -p "$DST" "$ASSETS"
# El build de la BCL escribe archivos de respuesta en mcs/build/deps; si ese
# directorio no existe, gensources.sh falla y make entra en bucle infinito
# (regenerando el .inc que nunca puede crear). Crearlo de antemano lo evita.
mkdir -p "$SRC/mcs/build/deps"
# configure genera mcs/build/common/Consts.cs desde Consts.cs.in, pero el runtime
# corre configure fuera del arbol, asi que aqui no existe. Es la unica .in de la
# BCL y solo sustituye la version de Mono (4.8.0).
if [ ! -f "$SRC/mcs/build/common/Consts.cs" ]; then
  sed 's/@MONO_VERSION@/4.8.0/g' "$SRC/mcs/build/common/Consts.cs.in" > "$SRC/mcs/build/common/Consts.cs"
fi

# System.Xml.Linq arrastra System.Runtime.Serialization, que a su vez necesita
# System.ServiceModel.Internals, SMDiagnostics y System.Data. Se agregan todos
# (su cierre de dependencias ya queda cubierto por la lista). El orden lo
# resuelve el bucle multi-pasada de abajo.
ASSEMBLIES="corlib System System.XML Mono.Security System.Configuration System.Core System.Security System.Transactions Mono.Data.Tds System.EnterpriseServices System.Numerics System.ServiceModel.Internals SMDiagnostics System.Data System.Runtime.Serialization System.Xml.Linq Mono.Posix"
DLLS="mscorlib.dll System.dll System.Xml.dll Mono.Security.dll System.Configuration.dll System.Core.dll System.Security.dll System.Transactions.dll Mono.Data.Tds.dll System.EnterpriseServices.dll System.Numerics.dll System.ServiceModel.Internals.dll SMDiagnostics.dll System.Data.dll System.Runtime.Serialization.dll System.Xml.Linq.dll Mono.Posix.dll"

# Algunos ensamblados se referencian entre si (p.ej. System.Core necesita
# Mono.Posix). En vez de fijar el orden exacto, compilamos en varias pasadas:
# cada pasada construye lo que pueda; las dependencias se resuelven en la
# siguiente. Robusto ante cualquier orden de dependencias.
MK="PROFILE=net_4_x RUNTIME=mono MCS=mcs BOOTSTRAP_MCS=mcs INTERNAL_GMCS=mcs RESGEN=true CIL_STRINGREPLACER=true STRING_REPLACER=true NO_SIGN_ASSEMBLY=yes"
remaining="$ASSEMBLIES"
for pass in 1 2 3 4 5 6; do
  failed=""
  for dir in $remaining; do
    if make -C "$SRC/mcs/class/$dir" $MK; then :; else failed="$failed $dir"; fi
  done
  remaining="$failed"
  [ -z "$remaining" ] && break
  echo "== BCL pasada $pass, reintentar:$remaining"
done
if [ -n "$remaining" ]; then echo "ERROR: estos ensamblados de la BCL no compilaron:$remaining" >&2; exit 1; fi

for dll in $DLLS; do
  cp "$SRC/mcs/class/lib/net_4_x/$dll" "$DST/$dll"
  cp "$SRC/mcs/class/lib/net_4_x/$dll" "$ASSETS/$dll"
done

ls -lh "$ASSETS"
