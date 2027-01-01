import re, sys
names = [l.strip() for l in open(sys.argv[1] if len(sys.argv)>1 else '/tmp/imp.txt') if l.strip()]
PASS = set("""memcpy memset memmove memcmp memchr strlen strcmp strncmp strcpy strncpy strcat strncat strchr strrchr strstr strspn strcspn strpbrk strdup
malloc free calloc realloc atoi atoll strtol strtoll strtoul strtoull strtod strtof strtold
wcslen wcscpy wcscmp wmemcmp wmemchr wcstol wcstoul wcstoll wcstoull wcstod wcstof wcstold swprintf
snprintf sprintf sscanf fscanf fclose fread fseek ftell fseeko ftello fgets fileno rewind vasprintf open_memstream
acosf asinf atanf atan2f cosf sinf tanf expf logf powf fmodf sincosf exp2f log2f log10f log1pf cbrtf ldexpf tanhf coshf asinh sinh cosh sincos pow cos frexp ldexp lroundf llrintf
close read write dup unlink fsync rand srand rand_r qsort time gettimeofday strerror closedir __errno""".split())
COMPAT = set("""fopen fwrite fflush fputc ferror vfprintf fprintf remove rename opendir readdir stat open pread64 mmap posix_memalign
localtime strftime clock_gettime sysconf gettid sched_yield sleep usleep nanosleep exit _exit abort
__android_log_print __android_log_assert android_set_abort_message __assert2 __stack_chk_fail __cxa_atexit __cxa_finalize __cxa_thread_atexit_impl
strerror_r syscall __system_property_get arc4random arc4random_buf arc4random_uniform
pthread_mutex_lock pthread_mutex_unlock pthread_mutex_trylock pthread_mutex_init pthread_mutex_destroy
pthread_mutexattr_init pthread_mutexattr_settype pthread_mutexattr_destroy
pthread_cond_init pthread_cond_destroy pthread_cond_signal pthread_cond_broadcast pthread_cond_wait pthread_cond_timedwait
pthread_condattr_init pthread_condattr_setclock pthread_condattr_destroy
pthread_key_create pthread_key_delete pthread_setspecific pthread_getspecific pthread_once
pthread_create pthread_join pthread_detach pthread_self pthread_equal pthread_setname_np
pthread_attr_init pthread_attr_setstacksize pthread_attr_setdetachstate pthread_attr_destroy
pthread_rwlock_rdlock pthread_rwlock_wrlock pthread_rwlock_unlock sem_init sem_post sem_wait""".split())
ALIAS = {   # nombre -> funcion comun
 'dlopen':'zero','dlsym':'zero','dl_iterate_phdr':'zero','getauxval':'zero','ioctl':'zero','fcntl':'zero',
 'setpriority':'zero','mallopt':'zero','syslog':'zero','openlog':'zero','closelog':'zero',
 'ftruncate':'minus1','truncate':'minus1','pipe':'minus1',
 'getaddrinfo':'minus1','freeaddrinfo':'zero','socket':'minus1','connect':'minus1','send':'minus1','recv':'minus1','setsockopt':'minus1','select':'minus1',
}
DATA = {'stdout':'compat_stdout_var','stderr':'compat_stderr_var','__sF':'compat_sf_buf','__stack_chk_guard':'compat_stack_guard'}
import glob as _g
_src = ''.join(open(f).read() for f in _g.glob('source/*.c'))
AUTO = set(re.findall(r'\bcompat_(\w+)\s*\(', _src))
DATA.update({'SL_IID_ENGINE':'compat_sl_iid_engine', 'SL_IID_PLAY':'compat_sl_iid_play', 'SL_IID_ANDROIDSIMPLEBUFFERQUEUE':'compat_sl_iid_bq', 'SL_IID_ANDROIDCONFIGURATION':'compat_sl_iid_cfg'})
for _n in ('read','write','close','pipe'): PASS.discard(_n); ALIAS.pop(_n, None)
skip = re.compile(r'^(vk|SL_|sl[A-Z]|A[A-Z][A-Za-z]*_|ANative|ALooper|ASensor|AConfiguration)')
out=[]; left=[]; used=set()
for n in names:
    if n in DATA: out.append('DATA(%s, %s)'%(n,DATA[n])); used.add(n)
    elif n in ALIAS: out.append('ALIAS(%s, compat_%s)'%(n,ALIAS[n])); used.add(n)
    elif n in COMPAT or n in AUTO: out.append('COMPAT(%s)'%n); used.add(n)
    elif n.startswith('vk'): out.append('ALIAS(%s, vkt_%s)'%(n,n)); used.add(n)
    elif n in PASS: out.append('PASS(%s)'%n); used.add(n)
    elif skip.match(n) or n.startswith('__android') or n.startswith('android_'): left.append(n)
    else: left.append(n)
hdr='/* GENERADO por tools/gen_imports.py a partir de los imports de libpayback3.so. PASS: funcion de newlib tal cual; COMPAT:\n   adaptador propio (compat.c); ALIAS: funcion comun; DATA: dato. Lo que no esta aqui se vuelve un "stub" que avisa. */\n'
open('source/import_list.inc','w').write(hdr+'\n'.join(out)+'\n')
print(len(names),'imports;',len(out),'resueltos;',len(left),'sin implementar')
vk=[n for n in left if n.startswith('vk')]; sl=[n for n in left if re.match(r'^(SL_|sl)',n)]; an=[n for n in left if re.match(r'^(A[A-Z]|ANative|ALooper)',n)]
rest=[n for n in left if n not in vk+sl+an]
print('vk',len(vk),'| opensl',len(sl),'| android A*',len(an),'| otros',len(rest)); print('otros:',' '.join(rest))
miss=[n for n in PASS|COMPAT if n not in names]; print('en mis listas pero el juego no los importa:',' '.join(sorted(miss)))
