#pragma once
#include <stdint.h>
int jit_store_stub(uint32_t op, uint64_t jitbase, uint32_t *c, int64_t back);
