"""Comprobacion INDEPENDIENTE del cargador (otro codigo, otro lenguaje): relee el .so, calcula el valor que debe tener cada sitio
relocalizado y lo compara con la imagen que dejo host_test.
   python3 crosscheck.py libpayback3.so imagen.bin <base> stubs.txt
"""
import struct, sys
so = open(sys.argv[1], 'rb').read(); img = open(sys.argv[2], 'rb').read(); base = int(sys.argv[3])
stubs = {int(l.split(' ', 1)[0]): l.split(' ', 1)[1].strip() for l in open(sys.argv[4])}
u64 = lambda b, o: struct.unpack_from('<Q', b, o)[0]
phoff, phentsize, phnum = struct.unpack_from('<QxxxxxxxxxxxxxxxxxxHH', so, 32)[0], struct.unpack_from('<H', so, 54)[0], struct.unpack_from('<H', so, 56)[0]
loads, dyn = [], None
for i in range(phnum):
    t, fl, off, va, pa, fs, ms, al = struct.unpack_from('<IIQQQQQQ', so, phoff + i * phentsize)
    if t == 1: loads.append((off, va, fs, ms))
    if t == 2: dyn = va
span = max(va + ms for _, va, _, ms in loads)
stub_off = (span + 0xfff) & ~0xfff
exp = bytearray(len(img))
for off, va, fs, ms in loads: exp[va:va + fs] = so[off:off + fs]
d = {}; o = dyn
while True:
    tag, val = struct.unpack_from('<qQ', exp, o); o += 16
    if tag == 0: break
    d[tag] = val
symtab, strtab = d[6], d[5]
def sym(i):
    n, info, oth, shndx, val, sz = struct.unpack_from('<IBBHQQ', exp, symtab + 24 * i)
    nm = exp[strtab + n: exp.index(0, strtab + n)].decode()
    return nm, info, shndx, val
checked = bad = stubs_ok = 0
sites = {}
# RELR (otra implementacion: expande a la lista de direcciones primero)
relr, relrsz = d[0x6fffe000], d[0x6fffe001]
addrs = []; where = 0
for i in range(relrsz // 8):
    v = u64(exp, relr + 8 * i)
    if v & 1 == 0: addrs.append(v); where = v + 8
    else:
        for k in range(63):
            if (v >> (k + 1)) & 1: addrs.append(where + 8 * k)
        where += 63 * 8
for a in addrs:
    sites[a] = ('rel', (u64(exp, a) + base) & (2**64 - 1))
for tab, sz in ((d[7], d[8]), (d[23], d[2])):
    for i in range(sz // 24):
        off, info, add = struct.unpack_from('<QQq', exp, tab + 24 * i)
        t, s = info & 0xffffffff, info >> 32
        if t == 0: continue
        sites[off] = ('sym', t, s, add)
for off, st in sorted(sites.items()):
    got = u64(img, off); checked += 1
    if st[0] == 'rel':
        ok = got == st[1]
    else:
        _, t, s, add = st
        if t == 1027: ok = got == base + add
        else:
            nm, info, shndx, val = sym(s)
            if shndx != 0: ok = got == (base + val + (add if t == 257 else 0)) % 2**64
            else:
                a = add if t in (257, 1025) else 0
                if got - a == 1: ok = True                        # import real (en la prueba vale 1)
                else:
                    idx, r = divmod(got - a - base - stub_off, 32)
                    ok = r == 0 and stubs.get(idx) == nm; stubs_ok += ok  # stub: debe llevar el nombre correcto
    if not ok:
        bad += 1
        if bad < 10: print('MAL en +0x%x: %r, imagen=0x%x' % (off, st, got))
print('sitios revisados: %d (RELR %d) | mal: %d | stubs con el nombre correcto: %d' % (checked, len(addrs), bad, stubs_ok))
# todo lo demas debe seguir igual que el archivo (ningun byte tocado fuera de los sitios)
diff = sum(1 for i in range(span) if img[i] != exp[i] and not any(s <= i < s + 8 for s in (i & ~7,) if (i & ~7) in sites))
print('bytes cambiados fuera de los sitios de relocacion:', diff)
sys.exit(1 if bad or diff else 0)
