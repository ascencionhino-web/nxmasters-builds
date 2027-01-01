"""Ejecuta en la PC (emulador ARM64 unicorn) las funciones de arranque del juego (init_array y JNI_OnLoad opcional),
con los imports hechos en Python. Sirve para encontrar el siguiente fallo SIN gastar pruebas en la consola.
  host_test libpayback3.so /tmp/img_stubs.bin stubs > salida.txt   (todos los imports como stubs)
  python3 emu_init.py /tmp/img_stubs.bin salida.txt /tmp/stubs.txt [tpidr0]
"""
import struct, sys, re
from unicorn import *
from unicorn.arm64_const import *

img = open(sys.argv[1], 'rb').read(); info = open(sys.argv[2]).read()
names = {int(l.split(' ', 1)[0]): l.split(' ', 1)[1].strip() for l in open(sys.argv[3])}
TPIDR0 = len(sys.argv) > 4 and sys.argv[4] == 'tpidr0'      # simular la Switch sin el arreglo (TPIDR_EL0 = 0)
base = int(re.search(r'base de la prueba: (\d+)', info).group(1))
init_array = int(re.search(r'init_array=0x([0-9a-f]+)', info).group(1), 16)
init_n = int(re.search(r'init_n=(\d+)', info).group(1))
stub_off = int(re.search(r'stub_off=0x([0-9a-f]+)', info).group(1), 16)
STUBS = base + stub_off
mu = Uc(UC_ARCH_ARM64, UC_MODE_ARM)
size = (len(img) + 0xfff) & ~0xfff
mu.mem_map(base, size); mu.mem_write(base, img)
HEAP, HEAPSZ = 0x100000000, 512 << 20; mu.mem_map(HEAP, HEAPSZ)
STACK, STACKSZ = 0x200000000, 8 << 20; mu.mem_map(STACK, STACKSZ)
TLS = 0x300000000; mu.mem_map(TLS, 0x10000)
mu.mem_write(TLS + 0x1000 + 5 * 8, struct.pack('<Q', 0x2b992ddfa2326947))
mu.reg_write(UC_ARM64_REG_CPACR_EL1, 3 << 20)
mu.reg_write(UC_ARM64_REG_TPIDR_EL0, 0 if TPIDR0 else TLS + 0x1000)
heap_ptr = [HEAP]; blocks = {}
def alloc(n, al=16):
    p = (heap_ptr[0] + al - 1) & ~(al - 1); heap_ptr[0] = p + max(n, 1); blocks[p] = n; return p
def rd(a, n): return bytes(mu.mem_read(a, n))
def cstr(a):
    out = b''
    while True:
        c = rd(a, 64); i = c.find(0)
        if i >= 0: return (out + c[:i]).decode('latin1')
        out += c; a += 64
X = lambda i: mu.reg_read(UC_ARM64_REG_X0 + i) if i < 29 else None
keys = {}; nextkey = [0]; log = []
class Stop(Exception): pass
def imp(name):
    x0, x1, x2 = X(0), X(1), X(2)
    if name in ('malloc',): return alloc(x0)
    if name == 'calloc': p = alloc(x0 * x1); return p
    if name == 'posix_memalign': p = alloc(x2, max(x1, 16)); mu.mem_write(x0, struct.pack('<Q', p)); return 0
    if name == 'realloc':
        p = alloc(x1)
        if x0: mu.mem_write(p, rd(x0, min(blocks.get(x0, 0), x1)))
        return p
    if name == 'free': return 0
    if name == 'memset': mu.mem_write(x0, bytes([x1 & 255]) * x2); return x0
    if name in ('memcpy', 'memmove'): mu.mem_write(x0, rd(x1, x2) if x2 else b''); return x0
    if name == 'memcmp': a, b = rd(x0, x2), rd(x1, x2); return 0 if a == b else (1 if a > b else (1 << 64) - 1)
    if name == 'strlen': return len(cstr(x0))
    if name == 'strcmp': a, b = cstr(x0), cstr(x1); return 0 if a == b else (1 if a > b else (1 << 64) - 1)
    if name == 'strncmp': a, b = cstr(x0)[:x2], cstr(x1)[:x2]; return 0 if a == b else (1 if a > b else (1 << 64) - 1)
    if name in ('strcpy',): s = cstr(x1).encode() + b'\0'; mu.mem_write(x0, s); return x0
    if name == 'strdup': s = cstr(x0).encode() + b'\0'; p = alloc(len(s)); mu.mem_write(p, s); return p
    if name.startswith('pthread_mutex') or name.startswith('pthread_cond') or name.startswith('pthread_rwlock') or name.startswith('pthread_attr'): return 0
    if name == 'pthread_key_create': k = nextkey[0]; nextkey[0] += 1; mu.mem_write(x0, struct.pack('<I', k)); return 0
    if name == 'pthread_getspecific': return keys.get(x0 & 0xffffffff, 0)
    if name == 'pthread_setspecific': keys[x0 & 0xffffffff] = x1; return 0
    if name == 'pthread_self': return 1
    if name in ('__cxa_atexit', '__cxa_finalize', '__cxa_thread_atexit_impl', 'android_set_abort_message', 'setpriority', 'mallopt'): return 0
    if name == 'sysconf': return {39: 4096, 40: 4096, 96: 3, 97: 3}.get(x0, (1 << 64) - 1)
    if name == '__android_log_print': log.append('[log] ' + cstr(x2)); return 0
    if name == '__system_property_get': mu.mem_write(x1, b'\0'); return 0
    if name == 'getauxval': return 0
    if name == 'arc4random': return 4
    if name == 'time': return 1766000000
    if name == 'clock_gettime': mu.mem_write(x1, struct.pack('<qq', 1000, 0)); return 0
    if name == 'gettid': return 1
    if name == 'syscall': return {178: 1, 135: 0}.get(x0, (1 << 64) - 1)
    if name == 'strerror_r': mu.mem_write(x1, b'err\0'); return 0
    if name == 'strncpy': s = cstr(x1).encode()[:x2]; mu.mem_write(x0, s + b'\0' * (x2 - len(s))); return x0
    if name in ('snprintf', 'vsnprintf', 'sprintf', 'vasprintf'): log.append('[%s] %s' % (name, cstr(x2 if name.endswith('snprintf') else x1))); mu.mem_write(x0, b'\0') if 'asprintf' not in name else None; return 0
    if name in ('abort', '__stack_chk_fail', '__assert2', 'exit'): raise Stop('el juego llamo ' + name)
    raise Stop('FALTA IMPLEMENTAR: ' + name)
calls = {}
def on_stub(uc, addr, sz, _):
    i = (addr - STUBS) // 32
    if (addr - STUBS) % 32: return
    name = names.get(i, '?%d' % i); calls[name] = calls.get(name, 0) + 1
    try: r = imp(name)
    except Stop as e: stop_msg[0] = str(e); uc.emu_stop(); return
    uc.reg_write(UC_ARM64_REG_X0, r & ((1 << 64) - 1)); uc.reg_write(UC_ARM64_REG_PC, uc.reg_read(UC_ARM64_REG_LR))
mu.hook_add(UC_HOOK_CODE, on_stub, begin=STUBS, end=STUBS + 32 * len(names))
stop_msg = ['']
RET = HEAP + HEAPSZ - 0x1000   # direccion de vuelta: al llegar aqui la funcion termino
mu.mem_write(RET, b'\x1f\x20\x03\xd5' * 4)
def call(fn, args=()):
    stop_msg[0] = ''
    for i, a in enumerate(args): mu.reg_write(UC_ARM64_REG_X0 + i, a)
    mu.reg_write(UC_ARM64_REG_SP, STACK + STACKSZ - 0x100); mu.reg_write(UC_ARM64_REG_LR, RET)
    try: mu.emu_start(fn, RET, count=200_000_000)
    except UcError as e:
        pc = mu.reg_read(UC_ARM64_REG_PC); lr = mu.reg_read(UC_ARM64_REG_LR)
        return 'EXCEPCION %s pc=+0x%x lr=+0x%x' % (e, pc - base, lr - base)
    if stop_msg[0]: return stop_msg[0] + ' (lr=+0x%x)' % (mu.reg_read(UC_ARM64_REG_LR) - base)
    pc = mu.reg_read(UC_ARM64_REG_PC)
    return 'ok' if pc == RET else 'no termino (pc=+0x%x)' % (pc - base)
JN = [l.strip().strip('",') for l in open(__file__.rsplit('/', 1)[0] + '/../source/jni_names.inc') if l.startswith('"')]
JNIS = 0x400000000; mu.mem_map(JNIS, 0x10000)
mu.mem_write(JNIS, b'\x1f\x20\x03\xd5' * 0x800)
ENVTAB, VMTAB, ENVP, VMP = JNIS + 0x4000, JNIS + 0x6000, JNIS + 0x7000, JNIS + 0x7100
for i in range(len(JN)): mu.mem_write(ENVTAB + 8 * i, struct.pack('<Q', JNIS + 4 * i))
for i in range(8): mu.mem_write(VMTAB + 8 * i, struct.pack('<Q', JNIS + 0x1000 + 4 * i))
mu.mem_write(ENVP, struct.pack('<Q', ENVTAB)); mu.mem_write(VMP, struct.pack('<Q', VMTAB))
fake = [0x5000]
def jni(name):
    x0, x1, x2, x3 = X(0), X(1), X(2), X(3)
    if name in ('VM#4', 'VM#6', 'VM#7'): mu.mem_write(x1, struct.pack('<Q', ENVP)); return 0
    if name == 'VM#5': return 0
    if name == 'GetVersion': return 0x10006
    if name in ('FindClass', 'GetMethodID', 'GetStaticMethodID', 'GetFieldID', 'GetStaticFieldID'):
        fake[0] += 16; log.append('[jni] %s %s' % (name, cstr(x1 if name == 'FindClass' else x2))); return fake[0]
    if name in ('NewGlobalRef', 'NewWeakGlobalRef', 'NewLocalRef'): return x1
    if name in ('DeleteLocalRef', 'DeleteGlobalRef', 'DeleteWeakGlobalRef', 'ExceptionClear', 'ExceptionDescribe'): return 0
    if name in ('ExceptionCheck', 'ExceptionOccurred'): return 0
    if name == 'RegisterNatives':
        for i in range(x3):
            nm, sig, fn = struct.unpack('<QQQ', rd(x2 + 24 * i, 24)); log.append('[jni] RegisterNatives %s %s -> +0x%x' % (cstr(nm), cstr(sig), fn - base))
        return 0
    raise Stop('FALTA IMPLEMENTAR: JNI::' + name)
def on_jni(uc, addr, sz, _):
    o = addr - JNIS
    name = JN[o // 4] if o < 0x1000 else 'VM#%d' % ((o - 0x1000) // 4)
    calls['JNI::' + name] = calls.get('JNI::' + name, 0) + 1
    try: r = jni(name)
    except Stop as e: stop_msg[0] = str(e); uc.emu_stop(); return
    uc.reg_write(UC_ARM64_REG_X0, r & ((1 << 64) - 1)); uc.reg_write(UC_ARM64_REG_PC, uc.reg_read(UC_ARM64_REG_LR))
mu.hook_add(UC_HOOK_CODE, on_jni, begin=JNIS, end=JNIS + 0x1100)
ok = True
for k in range(init_n):
    f = struct.unpack_from('<Q', img, init_array + 8 * k)[0]
    r = call(f); print('init[%d] +0x%x -> %s' % (k, f - base, r))
    if r != 'ok': ok = False; break
ONLOAD = 0x115a7c
if ok: print('JNI_OnLoad ->', call(base + ONLOAD, (VMP, 0)), 'x0=0x%x' % mu.reg_read(UC_ARM64_REG_X0))
print('imports usados:', ', '.join('%s x%d' % kv for kv in sorted(calls.items())))
for l in log[:60]: print(l)
