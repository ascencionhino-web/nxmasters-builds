#pragma once
#include "loader.h"
/* JavaVM / JNIEnv falsos. jni_prepare() crea las 237 funciones JNI como stubs (hay que llamarlo ANTES de so_activate):
   las que el juego use y no esten implementadas saldran en el log con su nombre. */
int jni_prepare(SoImage *so);
void *jni_vm(void);
void *jni_env(void);
/* Funcion GAME_* registrada por el juego en JNI_OnLoad (NULL si no). */
void *jni_native(const char *name);
