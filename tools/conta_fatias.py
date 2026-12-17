#!/usr/bin/env python3
# Conta fatias unicas por camada direto dos metatiles.bin (para conferir a Etapa 3).
# Uso: python3 conta_fatias.py primario/metatiles.bin [secundario/metatiles.bin]
import sys, struct
seen = [set(), set(), set()]; empty = [0, 0, 0]; total = 0
for path in sys.argv[1:]:
    data = open(path, 'rb').read()
    n = len(data) // 24  # 12 tiles x 2 bytes por metatile
    total += n
    for i in range(n):
        t = struct.unpack_from('<12H', data, i * 24)
        for l in range(3):
            sl = t[l*4:(l+1)*4]
            if sl == (0, 0, 0, 0): empty[l] += 1
            else: seen[l].add(sl)
print("metatiles=%d" % total)
for l in range(3):
    print("camada%d unicas=%d vazias=%d" % (l+1, len(seen[l]), empty[l]))
print("total_unicas=%d" % sum(len(s) for s in seen))
