#pragma once
/* Direccion de la funcion/dato que reemplaza a `name` (libc de Android -> newlib o adaptador), o NULL si no esta implementado. */
void *imports_resolve(const char *name);
int imports_count(void);
