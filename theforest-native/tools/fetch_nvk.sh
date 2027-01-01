#!/bin/sh
# NVK (Mesa Vulkan para Switch) = la misma libvulkan.a que usan FH2 y Ocarina: release publica nvk-6 de
# ascencionhino-web/fh2-nvk (compilada de danfromtico/mesa-switch). Sale en payback3/gen/libvulkan-nx.a, con los
# munmap/syscall/writev de Mesa debilitados (como el Makefile de Ocarina).
set -e
cd "$(dirname "$0")/.."
TAG="${1:-nvk-6}"
URL="https://github.com/ascencionhino-web/fh2-nvk/releases/download/$TAG/mesa-sdk.tar.zst"
mkdir -p gen/nvk && cd gen/nvk
curl -sSfL -o mesa-sdk.tar.zst "$URL"
curl -sSfL -o mesa-sdk.tar.zst.sha256 "$URL.sha256"
echo "$(cut -d' ' -f1 mesa-sdk.tar.zst.sha256)  mesa-sdk.tar.zst" | sha256sum -c -
zstd -dq mesa-sdk.tar.zst -o mesa-sdk.tar && tar xf mesa-sdk.tar
LIB=$(find . -name libvulkan.a | head -1)
P="${DEVKITPRO:-/opt/devkitpro}/devkitA64/bin/aarch64-none-elf-"
cp "$LIB" ../libvulkan-nx.a
${P}ar x "$LIB" vulkan-dispatch.o
${P}objcopy --weaken-symbol=munmap --weaken-symbol=syscall --weaken-symbol=writev vulkan-dispatch.o
${P}ar r ../libvulkan-nx.a vulkan-dispatch.o
${P}nm --defined-only ../libvulkan-nx.a 2>/dev/null | grep -q ' T vkGetInstanceProcAddr$' && echo "NVK listo: $(du -h ../libvulkan-nx.a | cut -f1)"
