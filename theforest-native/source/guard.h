#pragma once
#include <stdint.h>
/* Algo que el juego llamo y no se puede continuar (import sin implementar, abort, assert...): se registra y se vuelve al menu. */
void guard_fail(const char *why) __attribute__((noreturn));
