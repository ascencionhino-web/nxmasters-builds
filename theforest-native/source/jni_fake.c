#include <stdio.h>
#include "jni_fake.h"
#include <stdlib.h>
#include <string.h>
#include "log.h"
#include <string.h>
#include <switch.h>

static const char *k_names[] = {
#include "jni_names.inc"
};
#define NNAMES ((int)(sizeof k_names / sizeof k_names[0]))
#define IDX_GETVERSION 4
#define JNI_OK_ 0
#define JNI_VERSION_1_6_ 0x00010006

static void *g_env_tab[NNAMES];     /* JNINativeInterface */
static void *g_env_ptr = g_env_tab; /* JNIEnv  = puntero a la tabla */
static void *g_vm_tab[8];           /* JNIInvokeInterface */
static void *g_vm_ptr = g_vm_tab;   /* JavaVM  = puntero a la tabla */

static int fn_get_version(void *env) { (void)env; return JNI_VERSION_1_6_; }

/* Lo minimo que pide JNI_OnLoad (probado en el emulador de la PC): clases/ids falsos que no son NULL y RegisterNatives
   guarda las funciones GAME_* del juego para llamarlas despues. */
typedef struct { char name[64]; char sig[64]; void *fn; } NatFn;
static NatFn g_nat[64];
static int g_nnat;
static uintptr_t g_fake = 0x1000;
static void *fake_id(const char *what, const char *a, const char *b) {
    g_fake += 16;
    plog("jni: %s %s %s", what, a ? a : "", b ? b : "");
    return (void *)g_fake;
}
static void *fn_find_class(void *e, const char *n) { (void)e; return fake_id("FindClass", n, NULL); }
typedef struct { char name[64]; char sig[96]; unsigned calls; } MRec;
/* El juego pide el mismo metodo miles de veces (ANDROID_StorePhrase): un solo MRec por nombre+firma, y solo se
   anota la primera vez. */
static MRec *g_mids[512];
static int g_nmids;
static Mutex g_mid_mtx;
static void *new_mid(const char *what, const char *n, const char *sg) {
    mutexLock(&g_mid_mtx);
    for (int i = 0; i < g_nmids; i++)
        if (!strcmp(g_mids[i]->name, n ? n : "?") && !strcmp(g_mids[i]->sig, sg ? sg : "?")) { MRec *r = g_mids[i]; mutexUnlock(&g_mid_mtx); return r; }
    MRec *m = calloc(1, sizeof *m);
    if (g_nmids < 512) g_mids[g_nmids++] = m;
    mutexUnlock(&g_mid_mtx);
    snprintf(m->name, sizeof m->name, "%s", n ? n : "?"); snprintf(m->sig, sizeof m->sig, "%s", sg ? sg : "?");
    plog("jni: %s %s %s", what, m->name, m->sig);
    return m;
}
static void *fn_get_method_id(void *e, void *c, const char *n, const char *sg) { (void)e; (void)c; return new_mid("GetMethodID", n, sg); }
static void *fn_get_static_method_id(void *e, void *c, const char *n, const char *sg) { (void)e; (void)c; return new_mid("GetStaticMethodID", n, sg); }

/* ---- objetos falsos: cadenas y arreglos (lo demas son numeros que no se usan) ---- */
#define T_STR 0x53545231u
#define T_ARR 0x41525231u
typedef struct { unsigned tag; size_t len; char *s; } JStr;
typedef struct { unsigned tag; size_t len, esz; unsigned char *d; } JArr;
static JStr *mkstr(const char *s) { JStr *j = calloc(1, sizeof *j); j->tag = T_STR; j->len = strlen(s); j->s = strdup(s); return j; }
static int is_str(void *o) { return o && (uintptr_t)o > 0x100000 && ((JStr *)o)->tag == T_STR; }
static int is_arr(void *o) { return o && (uintptr_t)o > 0x100000 && ((JArr *)o)->tag == T_ARR; }
static JArr *mkarr(size_t n, size_t esz) { JArr *a = calloc(1, sizeof *a); a->tag = T_ARR; a->len = n; a->esz = esz; a->d = calloc(n ? n : 1, esz); return a; }

/* Lo que devuelven los metodos de Java del juego. Por defecto 0 / false / NULL; algunos con valor. */
static long ret_int(MRec *m) {
    if (!m) return 0;
    /* 0.42: valores sacados del codigo Java del juego (classes2.dex, PaybackActivity), no adivinados:
       - ANDROID_GetLargestScreen: con una sola pantalla Java devuelve 0 (antes 1280 = "otra pantalla de 0x1280").
       - HW_GetTellAFriendSentType: Java devuelve 3 = "no se compartio nada" (shareSentType empieza en 3). Con 0 el
         juego creia en CADA cuadro que se acababa de compartir el juego.
       - GMS_getLastInviteVariant: Java devuelve -1 = "ninguna invitacion" (antes 0 = invitacion aceptada, cada cuadro).
       - getRotationIndex: pantalla horizontal = 1 (ROTATION_90). */
    if (!strcmp(m->name, "ANDROID_GetLargestScreen")) return 0;
    if (!strcmp(m->name, "HW_GetTellAFriendSentType")) return 3;
    if (!strcmp(m->name, "GMS_getLastInviteVariant")) return -1;
    if (!strcmp(m->name, "getRotationIndex")) return 1;
    return 0;
}
static void *ret_obj(MRec *m) {
    if (!m) return NULL;
    if (!strcmp(m->name, "getCacheDir") || !strcmp(m->name, "getFilesDir") || !strcmp(m->name, "getExternalFilesDir"))
        return mkstr("sdmc:/switch/payback3/fs/cache");   /* el "File" falso lleva su ruta como cadena */
    if (!strcmp(m->name, "getAbsolutePath") || !strcmp(m->name, "getPath") || !strcmp(m->name, "getCanonicalPath"))
        return mkstr("sdmc:/switch/payback3/fs/cache");
    if (!strcmp(m->name, "getPackageCodePath")) return mkstr("sdmc:/switch/payback3/base.apk");
    if (!strcmp(m->name, "getPackageName")) return mkstr("net.apex_designs.pb3");
    if (strstr(m->sig, ")L") && !strstr(m->sig, ")Ljava/lang/String;")) return (void *)0x7300;   /* otro objeto: no nulo */
    if (!strcmp(m->name, "ANDROID_getCountryCode")) return mkstr("MX");
    if (!strcmp(m->name, "ANDROID_getLanguage")) return mkstr("es");   /* antes "" */
    if (!strcmp(m->name, "GMS_getLastInviter")) return NULL;          /* Java: null si no hay invitacion */
    if (strstr(m->sig, ")Ljava/lang/String;")) return mkstr("");
    return NULL;
}
/* floats: antes todos devolvian 0.0 -> frecuencia de pantalla 0 Hz, densidad 0 y 0 ppi (el juego escala su interfaz y
   su tiempo con esto). Valores de la pantalla de la Switch Lite: 1280x720, 60 Hz, 5.5" ~ 267 ppi, densidad 240/160. */
static float ret_flt(MRec *m) {
    if (!m) return 0.0f;
    if (!strcmp(m->name, "getRefreshRate")) return 60.0f;
    if (!strcmp(m->name, "ANDROID_getScreenDensity")) return 1.5f;
    if (!strcmp(m->name, "ANDROID_getScreenPPI")) return 267.0f;
    return 0.0f;
}
static void note(MRec *m, const char *kind) {
    if (m && m->calls++ < 3) plog("jni: llamada %s %s %s", kind, m->name, m->sig);
}
/* Call<Tipo>Method / V / A:            (env, obj, mid, ...)
   CallNonvirtual<Tipo>Method / V / A:  (env, obj, clase, mid, ...)
   CallStatic<Tipo>Method / V / A:      (env, clase, mid, ...)  -> mismo lugar que el primero */
/* Primer argumento objeto de una llamada: x3 es el argumento mismo (Call...Method), un jvalue[] (Call...MethodA)
   o un va_list de AArch64 (Call...MethodV: {__stack, __gr_top, __vr_top, __gr_offs, __vr_offs}). */
static void *arg0_obj(void *x3) {
    if (!x3) return NULL;
    if (is_str(x3)) return x3;
    void *p = *(void **)x3;
    if (is_str(p)) return p;
    struct { void *stack; char *gr_top; void *vr_top; int gr_offs, vr_offs; } *va = x3;
    p = (va->gr_offs < 0 && va->gr_offs >= -64) ? *(void **)(va->gr_top + va->gr_offs) : *(void **)va->stack;
    return is_str(p) ? p : NULL;
}
/* Compras dentro de la app. El APK del mod las da por compradas en Java: "coin_unlimited" (monedas infinitas, el
   simbolo de infinito en el menu) y "noads". El juego solo las pregunta (GMS_boughtIAP) cuando GMS_haveIAPsUpdated
   dice que cambiaron; antes siempre decia que no y el juego nunca preguntaba. */
static long iap_int(MRec *m, void *x3) {
    if (!strcmp(m->name, "GMS_haveIAPsUpdated")) { static int once; if (!once) { once = 1; return 1; } return 0; }
    if (!strcmp(m->name, "GMS_boughtIAP")) {
        void *o = arg0_obj(x3);
        const char *id = o ? ((JStr *)o)->s : "?";
        int yes = !strcmp(id, "coin_unlimited") || !strcmp(id, "noads");
        static int n; if (n++ < 24) plog("jni: GMS_boughtIAP(%s) -> %s", id, yes ? "comprado" : "no");
        return yes;
    }
    return ret_int(m);
}
static long  c_int(void *e, void *o, MRec *m, void *x3)          { (void)e; (void)o; note(m, "int"); return m ? iap_int(m, x3) : 0; }
static long  n_int(void *e, void *o, void *c, MRec *m, void *x4) { (void)e; (void)o; (void)c; note(m, "int"); return m ? iap_int(m, x4) : 0; }
static void *c_obj(void *e, void *o, MRec *m)            { (void)e; (void)o; note(m, "obj"); return ret_obj(m); }
static void *n_obj(void *e, void *o, void *c, MRec *m)   { (void)e; (void)o; (void)c; note(m, "obj"); return ret_obj(m); }
static void  c_void(void *e, void *o, MRec *m)           { (void)e; (void)o; note(m, "void"); }
static void  n_void(void *e, void *o, void *c, MRec *m)  { (void)e; (void)o; (void)c; note(m, "void"); }
static float  c_flt(void *e, void *o, MRec *m)           { (void)e; (void)o; note(m, "float"); return ret_flt(m); }
static float  n_flt(void *e, void *o, void *c, MRec *m)  { (void)e; (void)o; (void)c; note(m, "float"); return ret_flt(m); }
static double c_dbl(void *e, void *o, MRec *m)           { (void)e; (void)o; note(m, "double"); return 0.0; }
static double n_dbl(void *e, void *o, void *c, MRec *m)  { (void)e; (void)o; (void)c; note(m, "double"); return 0.0; }

/* ---- cadenas ---- */
static void *fn_new_string_utf(void *e, const char *s) { (void)e; return mkstr(s ? s : ""); }
static const char *fn_get_string_utf_chars(void *e, void *o, unsigned char *copy) { (void)e; if (copy) *copy = 0; return is_str(o) ? ((JStr *)o)->s : ""; }
static void fn_release_string_utf_chars(void *e, void *o, const char *c) { (void)e; (void)o; (void)c; }
static int fn_get_string_utf_length(void *e, void *o) { (void)e; return is_str(o) ? (int)((JStr *)o)->len : 0; }
static void fn_get_string_utf_region(void *e, void *o, int st, int n, char *buf) { (void)e; if (is_str(o)) memcpy(buf, ((JStr *)o)->s + st, n); buf[n] = 0; }
/* ---- arreglos ---- */
static int fn_get_array_length(void *e, void *o) { (void)e; return is_arr(o) ? (int)((JArr *)o)->len : 0; }
static void *fn_new_arr1(void *e, int n) { (void)e; return mkarr(n, 1); }
static void *fn_new_arr2(void *e, int n) { (void)e; return mkarr(n, 2); }
static void *fn_new_arr4(void *e, int n) { (void)e; return mkarr(n, 4); }
static void *fn_new_arr8(void *e, int n) { (void)e; return mkarr(n, 8); }
static void *fn_new_obj_arr(void *e, int n, void *c, void *init) { (void)e; (void)c; JArr *a = mkarr(n, 8); for (int i = 0; i < n; i++) ((void **)a->d)[i] = init; return a; }
static void *fn_get_obj_elem(void *e, void *o, int i) { (void)e; return is_arr(o) && i >= 0 && (size_t)i < ((JArr *)o)->len ? ((void **)((JArr *)o)->d)[i] : NULL; }
static void fn_set_obj_elem(void *e, void *o, int i, void *v) { (void)e; if (is_arr(o) && i >= 0 && (size_t)i < ((JArr *)o)->len) ((void **)((JArr *)o)->d)[i] = v; }
static void *fn_get_elems(void *e, void *o, unsigned char *copy) { (void)e; if (copy) *copy = 0; return is_arr(o) ? ((JArr *)o)->d : NULL; }
static void fn_release_elems(void *e, void *o, void *p, int mode) { (void)e; (void)o; (void)p; (void)mode; }
static void fn_get_region(void *e, void *o, int st, int n, void *buf) { (void)e; if (is_arr(o)) { JArr *a = o; memcpy(buf, a->d + st * a->esz, n * a->esz); } }
static void fn_set_region(void *e, void *o, int st, int n, const void *buf) { (void)e; if (is_arr(o)) { JArr *a = o; memcpy(a->d + st * a->esz, buf, n * a->esz); } }
/* ---- varios ---- */
static void *fn_get_object_class(void *e, void *o) { (void)e; (void)o; return (void *)0x7100; }
static void *fn_new_object(void *e, void *c, void *m) { (void)e; (void)c; (void)m; return (void *)0x7200; }
static int fn_false(void *e) { (void)e; return 0; }
static void *fn_null(void *e) { (void)e; return NULL; }
static int fn_get_java_vm(void *e, void **out);
static long fn_field_int(void *e, void *o, void *f) { (void)e; (void)o; (void)f; return 0; }
static float fn_field_flt(void *e, void *o, void *f) { (void)e; (void)o; (void)f; return 0; }
static double fn_field_dbl(void *e, void *o, void *f) { (void)e; (void)o; (void)f; return 0; }
static void fn_set_field(void *e, void *o, void *f, long v) { (void)e; (void)o; (void)f; (void)v; }
static void *fn_get_field_id(void *e, void *c, const char *n, const char *sg) { (void)e; (void)c; return fake_id("GetFieldID", n, sg); }
static void *fn_ref(void *e, void *o) { (void)e; return o; }
static void fn_nop(void *e, void *o) { (void)e; (void)o; }
static int fn_zero(void *e) { (void)e; return 0; }
typedef struct { const char *name, *sig; void *fn; } JNINativeMethod_;
static int fn_register_natives(void *e, void *c, const JNINativeMethod_ *m, int n) {
    (void)e; (void)c;
    for (int i = 0; i < n; i++) {
        if (g_nnat < 64) {
            NatFn *f = &g_nat[g_nnat++];
            snprintf(f->name, sizeof f->name, "%s", m[i].name); snprintf(f->sig, sizeof f->sig, "%s", m[i].sig); f->fn = m[i].fn;
        }
    }
    plog("jni: RegisterNatives %d funciones", n);
    return 0;
}
void *jni_native(const char *name) {
    for (int i = 0; i < g_nnat; i++) if (!strcmp(g_nat[i].name, name)) return g_nat[i].fn;
    return NULL;
}
static int idx_of(const char *n);
static void trace_install(void);
static void set_fn(const char *n, void *f);
static int fn_get_java_vm(void *e, void **out) { (void)e; *out = jni_vm(); return 0; }
/* Asigna las funciones genericas por el patron del nombre (Call*Method*, Get*Field, *Array*...). */
static void install_generic(void) {
    for (int i = 0; i < NNAMES; i++) {
        const char *n = k_names[i];
        char t[32];
        int nonv = !strncmp(n, "CallNonvirtual", 14), stat = !strncmp(n, "CallStatic", 10);
        const char *rest = nonv ? n + 14 : stat ? n + 10 : !strncmp(n, "Call", 4) ? n + 4 : NULL;
        if (rest) {
            const char *mm = strstr(rest, "Method");
            if (!mm) continue;
            snprintf(t, sizeof t, "%.*s", (int)(mm - rest), rest);
            void *f;
            if (!strcmp(t, "Void")) f = nonv ? (void *)n_void : (void *)c_void;
            else if (!strcmp(t, "Object")) f = nonv ? (void *)n_obj : (void *)c_obj;
            else if (!strcmp(t, "Float")) f = nonv ? (void *)n_flt : (void *)c_flt;
            else if (!strcmp(t, "Double")) f = nonv ? (void *)n_dbl : (void *)c_dbl;
            else f = nonv ? (void *)n_int : (void *)c_int;
            g_env_tab[i] = f;
            continue;
        }
        if (!strncmp(n, "Get", 3) && strstr(n, "Field") && !strstr(n, "FieldID")) {
            g_env_tab[i] = strstr(n, "Float") ? (void *)fn_field_flt : strstr(n, "Double") ? (void *)fn_field_dbl : (void *)fn_field_int;
            continue;
        }
        if (!strncmp(n, "Set", 3) && strstr(n, "Field")) { g_env_tab[i] = (void *)fn_set_field; continue; }
        if (!strncmp(n, "New", 3) && strstr(n, "Array") && strcmp(n, "NewObjectArray")) {
            g_env_tab[i] = (strstr(n, "Boolean") || strstr(n, "Byte")) ? (void *)fn_new_arr1 :
                           (strstr(n, "Char") || strstr(n, "Short")) ? (void *)fn_new_arr2 :
                           (strstr(n, "Long") || strstr(n, "Double")) ? (void *)fn_new_arr8 : (void *)fn_new_arr4;
            continue;
        }
        if (strstr(n, "ArrayElements")) { g_env_tab[i] = !strncmp(n, "Get", 3) ? (void *)fn_get_elems : (void *)fn_release_elems; continue; }
        if (strstr(n, "ArrayRegion")) { g_env_tab[i] = !strncmp(n, "Get", 3) ? (void *)fn_get_region : (void *)fn_set_region; continue; }
    }
    set_fn("NewObjectArray", (void *)fn_new_obj_arr);
    set_fn("GetObjectArrayElement", (void *)fn_get_obj_elem);
    set_fn("SetObjectArrayElement", (void *)fn_set_obj_elem);
    set_fn("GetArrayLength", (void *)fn_get_array_length);
    set_fn("GetPrimitiveArrayCritical", (void *)fn_get_elems);
    set_fn("ReleasePrimitiveArrayCritical", (void *)fn_release_elems);
    set_fn("NewStringUTF", (void *)fn_new_string_utf);
    set_fn("GetStringUTFChars", (void *)fn_get_string_utf_chars);
    set_fn("ReleaseStringUTFChars", (void *)fn_release_string_utf_chars);
    set_fn("GetStringUTFLength", (void *)fn_get_string_utf_length);
    set_fn("GetStringLength", (void *)fn_get_string_utf_length);
    set_fn("GetStringUTFRegion", (void *)fn_get_string_utf_region);
    set_fn("GetObjectClass", (void *)fn_get_object_class);
    set_fn("NewObject", (void *)fn_new_object);
    set_fn("NewObjectV", (void *)fn_new_object);
    set_fn("NewObjectA", (void *)fn_new_object);
    set_fn("AllocObject", (void *)fn_new_object);
    set_fn("IsSameObject", (void *)fn_false);
    set_fn("IsInstanceOf", (void *)fn_false);
    set_fn("EnsureLocalCapacity", (void *)fn_false);
    set_fn("PushLocalFrame", (void *)fn_false);
    set_fn("PopLocalFrame", (void *)fn_null);
    set_fn("MonitorEnter", (void *)fn_false);
    set_fn("MonitorExit", (void *)fn_false);
    set_fn("GetJavaVM", (void *)fn_get_java_vm);
    set_fn("GetSuperclass", (void *)fn_get_object_class);
    set_fn("Throw", (void *)fn_false);
    set_fn("ThrowNew", (void *)fn_false);
    set_fn("UnregisterNatives", (void *)fn_false);
}
static int idx_of(const char *n) {
    for (int i = 0; i < NNAMES; i++) if (!strcmp(k_names[i], n)) return i;
    return -1;
}
static void set_fn(const char *n, void *f) { int i = idx_of(n); if (i >= 0) g_env_tab[i] = f; }
static int vm_get_env(void *vm, void **penv, int ver) { (void)vm; (void)ver; *penv = &g_env_ptr; return JNI_OK_; }
static int vm_attach(void *vm, void **penv, void *args) { (void)vm; (void)args; *penv = &g_env_ptr; return JNI_OK_; }
static int vm_detach(void *vm) { (void)vm; return JNI_OK_; }

int jni_prepare(SoImage *so) {
    for (int i = 0; i < NNAMES; i++) {
        char lab[96];
        snprintf(lab, sizeof lab, "JNI::%s", k_names[i]);
        uint64_t a = so_stub_new(so, lab);
        if (!a) { plog("jni: no caben mas stubs (%d)", i); return -1; }
        g_env_tab[i] = (void *)(uintptr_t)a;
    }
    g_env_tab[IDX_GETVERSION] = (void *)fn_get_version;
    install_generic();
    set_fn("FindClass", (void *)fn_find_class);
    set_fn("GetMethodID", (void *)fn_get_method_id);
    set_fn("GetStaticMethodID", (void *)fn_get_static_method_id);
    set_fn("GetFieldID", (void *)fn_get_field_id);
    set_fn("GetStaticFieldID", (void *)fn_get_field_id);
    set_fn("NewGlobalRef", (void *)fn_ref);
    set_fn("NewLocalRef", (void *)fn_ref);
    set_fn("NewWeakGlobalRef", (void *)fn_ref);
    set_fn("DeleteLocalRef", (void *)fn_nop);
    set_fn("DeleteGlobalRef", (void *)fn_nop);
    set_fn("DeleteWeakGlobalRef", (void *)fn_nop);
    set_fn("ExceptionClear", (void *)fn_zero);
    set_fn("ExceptionDescribe", (void *)fn_zero);
    set_fn("ExceptionCheck", (void *)fn_zero);
    set_fn("ExceptionOccurred", (void *)fn_zero);
    set_fn("RegisterNatives", (void *)fn_register_natives);
    trace_install();
    /* reserved0-2, DestroyJavaVM, AttachCurrentThread, DetachCurrentThread, GetEnv, AttachCurrentThreadAsDaemon */
    for (int i = 0; i < 8; i++) {
        char lab[64];
        snprintf(lab, sizeof lab, "JavaVM::#%d", i);
        g_vm_tab[i] = (void *)(uintptr_t)so_stub_new(so, lab);
    }
    g_vm_tab[4] = (void *)vm_attach;
    g_vm_tab[5] = (void *)vm_detach;
    g_vm_tab[6] = (void *)vm_get_env;
    g_vm_tab[7] = (void *)vm_attach;
    return 0;
}
/* Rastreo: cada funcion JNI pasa por un trampolin (jni_trace.s) que anota sus 3 primeras llamadas. */
void *g_jni_real[237];
extern void *jtr_table[237];
static unsigned g_jni_hits[237];
void jni_trace_hit(unsigned i) {
    if (i < 237 && g_jni_hits[i]++ < 3) plog("jni> %s", k_names[i]);
}
static void trace_install(void) {
    for (int i = 0; i < NNAMES && i < 237; i++) { g_jni_real[i] = g_env_tab[i]; g_env_tab[i] = jtr_table[i]; }
}
void *jni_vm(void) { return &g_vm_ptr; }
void *jni_env(void) { return &g_env_ptr; }
