/* Lo que la libvulkan.a de NVK pide fuera de ella: zstd (solo para comprimir su cache de shaders en disco; aqui la
   compresion dice "error" y Mesa guarda/lee sin comprimir o no usa cache). crc32 viene de zlib (-lz). */
#include <stddef.h>
size_t ZSTD_compressBound(size_t n) { return n + (n >> 8) + 64; }
size_t ZSTD_compress(void *dst, size_t cap, const void *src, size_t n, int level) { (void)dst; (void)cap; (void)src; (void)n; (void)level; return (size_t)-1; }
size_t ZSTD_decompress(void *dst, size_t cap, const void *src, size_t n) { (void)dst; (void)cap; (void)src; (void)n; return (size_t)-1; }
unsigned ZSTD_isError(size_t c) { return c > (size_t)-120; }
