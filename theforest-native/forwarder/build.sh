#!/bin/sh
# Arma lo que el instalador del forwarder lleva dentro: el cargador (nx-hbloader) como NSO, su main.npdm
# (4 nucleos, todos los svc) y el icono. Sale en payback3/gen/fwd_embed.c, que compila el Makefile principal.
set -e
cd "$(dirname "$0")"
make -C hbl
T="${DEVKITPRO:-/opt/devkitpro}/tools/bin"
"$T/elf2nso" hbl/hbl.elf hbl/main.nso
"$T/npdmtool" hbl/hbl.json hbl/main.npdm
printf '\0' > hbl/vacio.bin
mkdir -p ../gen
python3 make-embed.py ../gen/fwd_embed.c \
    wine_nx_hbl_main hbl/main.nso \
    wine_nx_hbl_npdm hbl/main.npdm \
    wine_nx_game_forwarder_main hbl/vacio.bin \
    payback_forwarder_icon ../icon.jpg
