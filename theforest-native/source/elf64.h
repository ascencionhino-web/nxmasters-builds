/* Estructuras ELF64 minimas (propias, para no depender de <elf.h>: compila igual en la Switch y en la PC). */
#pragma once
#include <stdint.h>

typedef struct {
    unsigned char e_ident[16];
    uint16_t e_type, e_machine;
    uint32_t e_version;
    uint64_t e_entry, e_phoff, e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize, e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx;
} E64_Ehdr;

typedef struct {
    uint32_t p_type, p_flags;
    uint64_t p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
} E64_Phdr;

typedef struct { int64_t d_tag; uint64_t d_val; } E64_Dyn;

typedef struct {
    uint32_t st_name;
    uint8_t st_info, st_other;
    uint16_t st_shndx;
    uint64_t st_value, st_size;
} E64_Sym;

typedef struct { uint64_t r_offset, r_info; int64_t r_addend; } E64_Rela;

#define E64_PT_LOAD 1
#define E64_PT_DYNAMIC 2
#define E64_PF_X 1
#define E64_PF_W 2
#define E64_PF_R 4

#define E64_DT_NULL 0
#define E64_DT_PLTRELSZ 2
#define E64_DT_HASH 4
#define E64_DT_STRTAB 5
#define E64_DT_SYMTAB 6
#define E64_DT_RELA 7
#define E64_DT_RELASZ 8
#define E64_DT_STRSZ 10
#define E64_DT_JMPREL 23
#define E64_DT_INIT_ARRAY 25
#define E64_DT_FINI_ARRAY 26
#define E64_DT_INIT_ARRAYSZ 27
#define E64_DT_FINI_ARRAYSZ 28
#define E64_DT_RELRSZ 35
#define E64_DT_RELR 36
#define E64_DT_GNU_HASH 0x6ffffef5
#define E64_DT_VERSYM 0x6ffffff0
#define E64_DT_VERNEED 0x6ffffffe
#define E64_DT_ANDROID_REL 0x6000000f     /* formato empaquetado APS2: no soportado */
#define E64_DT_ANDROID_RELA 0x60000011
#define E64_DT_ANDROID_RELR 0x6fffe000    /* RELR de Android (igual a DT_RELR) */
#define E64_DT_ANDROID_RELRSZ 0x6fffe001

#define E64_R_AARCH64_NONE 0
#define E64_R_AARCH64_ABS64 257
#define E64_R_AARCH64_GLOB_DAT 1025
#define E64_R_AARCH64_JUMP_SLOT 1026
#define E64_R_AARCH64_RELATIVE 1027
#define E64_R_AARCH64_TLS_DTPMOD64 1028
#define E64_R_AARCH64_TLS_DTPREL64 1029
#define E64_R_AARCH64_TLS_TPREL64 1030
#define E64_R_AARCH64_TLSDESC 1031
#ifndef E64_PT_TLS
#define E64_PT_TLS 7
#endif

#define E64_STB_WEAK 2
