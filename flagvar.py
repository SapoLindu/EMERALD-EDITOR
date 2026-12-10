import os, re, sys, glob, shutil, subprocess, tempfile

class Fatal(Exception):
    pass

class Nome(Exception):
    pass

CFG = {
    'flag': dict(arq='flags.h', tag='FLAGS', pre='FLAG_', slot='FLAG_EDITOR_', sz='EDITOR_FLAGS', guard='GUARD_CONSTANTS_FLAGS_H'),
    'var': dict(arq='vars.h', tag='VARS', pre='VAR_', slot='VAR_EDITOR_', sz='EDITOR_VARS', guard='GUARD_CONSTANTS_VARS_H'),
}

def ler(p):
    with open(p, encoding='utf-8', errors='surrogateescape', newline='') as f:
        return f.read()

def gravar(p, s):
    with open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='') as f:
        f.write(s)

def caminho(root, c):
    p = os.path.join(root, 'include', 'constants', c['arq'])
    if not os.path.isfile(p):
        raise Fatal('nao achei ' + p)
    return p

def backup(p):
    n = 1
    tmp = tempfile.gettempdir()
    while os.path.exists(os.path.join(tmp, 'flagvar_backup%d_%s' % (n, os.path.basename(p)))):
        n += 1
    b = os.path.join(tmp, 'flagvar_backup%d_%s' % (n, os.path.basename(p)))
    shutil.copy(p, b)
    return b

def achar_bloco(t, c):
    a = t.find('// === EDITOR %s BEGIN' % c['tag'])
    if a < 0:
        return None
    m = '// === EDITOR %s END ===' % c['tag']
    b = t.find(m, a)
    if b < 0:
        raise Fatal('bloco do editor sem a linha END; nada foi gravado')
    return a, b + len(m)

def avaliar(e):
    e = re.sub(r'(?<=[0-9A-Fa-f])[uUlL]+(?![A-Za-z0-9_])', '', e.strip())
    if not re.fullmatch(r'[0-9a-fA-FxX+\-*/%()<>&|~^ \t]+', e):
        return None
    try:
        return int(eval(e.replace('/', '//'), {'__builtins__': {}}, {}))
    except Exception:
        return None

def valores(root, c, extras=()):
    inc = os.path.join(root, 'include')
    if shutil.which('cpp'):
        cmd = ['cpp']
    elif shutil.which('gcc'):
        cmd = ['gcc', '-E']
    else:
        raise Fatal('preciso do cpp/gcc para calcular os numeros')
    cmd += ['-P', '-x', 'c', '-I', inc, '-']
    h = ler(os.path.join(inc, 'constants', c['arq']))
    nomes = set(re.findall(r'^[ \t]*#[ \t]*define[ \t]+(%s\w*)' % c['pre'], h, re.M)) | set(extras)
    src = '#define NM_(x) #x\n'
    for f in sorted(glob.glob(os.path.join(inc, 'constants', '*.h'))):
        if os.path.basename(f) == c['arq']:
            continue
        if re.search(r'#\s*define\s+(MAX_TRAINERS_COUNT|REMATCH_ROSE)\b', ler(f)):
            src += '#include "constants/%s"\n' % os.path.basename(f)
    src += '#include "constants/%s"\n' % c['arq']
    for n in sorted(nomes):
        src += '#ifdef %s\nZZMARK NM_(%s) %s\n#endif\n' % (n, n, n)
    r = subprocess.run(cmd, input=src, capture_output=True, text=True, timeout=90, cwd=root)
    out = {}
    for l in r.stdout.splitlines():
        m = re.match(r'ZZMARK "(\w+)" (.*)$', l)
        if m:
            v = avaliar(m.group(2))
            if v is not None:
                out[m.group(1)] = v
    if not out:
        raise Fatal('nao consegui calcular os valores com o cpp: ' + r.stderr.strip()[:300])
    return out

def calcular_inicio(root, c, kind):
    if kind == 'flag':
        v = valores(root, c)
        salvos = [x for x in v.values() if 0 <= x < 0x4000]
        if not salvos:
            raise Fatal('nenhuma flag salva encontrada')
        return ((max(salvos) + 1) + 7) // 8 * 8
    v = valores(root, c, ['VARS_END'])
    fim = v.get('VARS_END')
    salvos = [x for n, x in v.items() if n.startswith('VAR_') and 0x4000 <= x < 0x8000]
    if fim is None or not salvos:
        raise Fatal('nao consegui achar VARS_END / vars salvas')
    return max(fim, max(salvos)) + 1

def montar(c, start, num, aliases):
    L = ['// === EDITOR %s BEGIN (gerado pelo editor; nao edite a mao) ===' % c['tag'],
         '#define %s_START 0x%X' % (c['sz'], start),
         '#define %s_NUM %d' % (c['sz'], num)]
    for i in range(1, num + 1):
        L.append('#define %s%04d (%s_START + %d)' % (c['slot'], i, c['sz'], i - 1))
    if c['tag'] == 'FLAGS':
        L += ['#undef FLAGS_COUNT', '#define FLAGS_COUNT (EDITOR_FLAGS_START + EDITOR_FLAGS_NUM)']
    else:
        L += ['#undef VARS_END', '#define VARS_END (EDITOR_VARS_START + EDITOR_VARS_NUM - 1)']
    for nome, slot in aliases:
        L.append('#define %s %s' % (nome, slot))
    L.append('// === EDITOR %s END ===' % c['tag'])
    return '\n'.join(L)

def checar_save(root):
    gcc = shutil.which('arm-none-eabi-gcc')
    if not gcc:
        return None
    codigo = ('#include "global.h"\n#include "save.h"\n'
              '_Static_assert(sizeof(struct SaveBlock1) <= ((SECTOR_ID_SAVEBLOCK1_END - SECTOR_ID_SAVEBLOCK1_START + 1) * SECTOR_DATA_SIZE), "SAVEBLOCK1_ESTOUROU");\n')
    with tempfile.TemporaryDirectory() as tmp:
        f = os.path.join(tmp, 'chk.c')
        gravar(f, codigo)
        cmd = [gcc, '-fsyntax-only', '-mthumb', '-mcpu=arm7tdmi', '-DMODERN=1', '-I', os.path.join(root, 'include')]
        if os.path.isdir(os.path.join(root, 'gflib')):
            cmd += ['-I', os.path.join(root, 'gflib')]
        try:
            r = subprocess.run(cmd + [f], capture_output=True, text=True, timeout=120, cwd=root)
        except Exception:
            return None
    if 'SAVEBLOCK1_ESTOUROU' in r.stderr:
        return False
    return True if r.returncode == 0 else None

def cmd_criar(root, kind, n):
    c = CFG[kind]
    path = caminho(root, c)
    raw = ler(path)
    crlf = '\r\n' in raw
    t = raw.replace('\r\n', '\n')
    pos = achar_bloco(t, c)
    if pos:
        bl = t[pos[0]:pos[1]]
        ms = re.search(r'#define %s_START[ \t]+(\S+)' % c['sz'], bl)
        mn = re.search(r'#define %s_NUM[ \t]+(\d+)' % c['sz'], bl)
        if not (ms and mn):
            raise Fatal('bloco do editor ilegivel; nada foi gravado')
        start, num = int(ms.group(1), 0), int(mn.group(1))
        aliases = re.findall(r'^#define[ \t]+([A-Za-z_]\w*)[ \t]+(%s\d+)[ \t]*$' % c['slot'], bl, re.M)
    else:
        start, num, aliases = calcular_inicio(root, c, kind), 0, []
    if n < 1 or num + n > 9999:
        raise Fatal('quantidade invalida (maximo 9999 no total)')
    novo = montar(c, start, num + n, aliases)
    if pos:
        t2 = t[:pos[0]] + novo + t[pos[1]:]
    else:
        g = t.rfind('#endif // %s' % c['guard'])
        if g < 0:
            g = t.rfind('#endif')
        if g < 0:
            raise Fatal('nao achei o #endif final do header')
        t2 = t[:g].rstrip('\n') + '\n\n' + novo + '\n\n' + t[g:]
    if crlf:
        t2 = t2.replace('\n', '\r\n')
    bk = backup(path)
    gravar(path, t2)
    ok = checar_save(root)
    if ok is False:
        gravar(path, raw)
        raise Fatal('o SaveBlock1 nao cabe com %d %s a mais; nada foi alterado. Crie menos.' % (n, kind))
    custo = (n + 7) // 8 if kind == 'flag' else n * 2
    print('Criadas %d (total do editor: %d, a partir de 0x%X). Custo no save: ~%d bytes.' % (n, num + n, start, custo))
    print('Limite do SaveBlock1 verificado: OK.' if ok else 'Nao consegui verificar o limite do SaveBlock1: rode make e teste com um save NOVO.')
    print('Backup: ' + bk)

def ja_definido(root, nome):
    rx = re.compile(r'^[ \t]*#[ \t]*define[ \t]+%s\b' % re.escape(nome), re.M)
    for f in glob.glob(os.path.join(root, 'include', '**', '*.h'), recursive=True):
        if rx.search(ler(f)):
            return True
    return False

def usados_fora(root, c, ignorar):
    rx = re.compile(r'%s\d+' % c['slot'])
    exts = ('.inc', '.pory', '.s', '.json', '.c', '.h')
    achados = set()
    for base in ('data', 'src', 'include'):
        for dp, _, fs in os.walk(os.path.join(root, base)):
            for fn in fs:
                p = os.path.join(dp, fn)
                if fn.endswith(exts) and os.path.abspath(p) != os.path.abspath(ignorar):
                    achados.update(rx.findall(ler(p)))
    return achados

def cmd_nomear(root, kind, nome):
    c = CFG[kind]
    path = caminho(root, c)
    raw = ler(path)
    crlf = '\r\n' in raw
    t = raw.replace('\r\n', '\n')
    pos = achar_bloco(t, c)
    if not pos:
        raise Fatal('SEM_LIVRES: ainda nao ha %ss do editor; crie primeiro.' % kind)
    if not re.fullmatch(r'%s[A-Za-z0-9_]+' % c['pre'], nome):
        raise Nome('o nome deve comecar com %s e ter so letras, numeros e _.' % c['pre'])
    if nome.startswith(c['pre'] + 'TEMP_'):
        raise Nome('prefixo TEMP e reservado (e zerado a cada mapa).')
    if nome.startswith(c['slot']):
        raise Nome('esse prefixo e reservado para os slots do editor.')
    if nome.endswith('_'):
        raise Nome('complete o nome (nao pode terminar em _).')
    if ja_definido(root, nome):
        raise Nome("'%s' ja existe em include/." % nome)
    bl = t[pos[0]:pos[1]]
    slots = re.findall(r'^#define[ \t]+(%s\d+)[ \t]+\(' % c['slot'], bl, re.M)
    usados = set(re.findall(r'^#define[ \t]+[A-Za-z_]\w*[ \t]+(%s\d+)[ \t]*$' % c['slot'], bl, re.M))
    usados |= usados_fora(root, c, path)
    livres = [s for s in slots if s not in usados]
    if not livres:
        raise Fatal('SEM_LIVRES: todos os slots do editor ja estao em uso; crie mais.')
    m = '// === EDITOR %s END ===' % c['tag']
    fim = pos[1] - len(m)
    t2 = t[:fim] + '#define %s %s\n' % (nome, livres[0]) + t[fim:]
    if crlf:
        t2 = t2.replace('\n', '\r\n')
    backup(path)
    gravar(path, t2)
    print(nome)

def main(a):
    if len(a) == 4 and a[0] == 'criar' and a[2] in CFG:
        cmd_criar(a[1], a[2], int(a[3]))
    elif len(a) == 4 and a[0] == 'nomear' and a[2] in CFG:
        cmd_nomear(a[1], a[2], a[3])
    else:
        raise Fatal('uso: flagvar.py criar|nomear <raiz> flag|var <N|NOME>')

try:
    main(sys.argv[1:])
except Nome as e:
    print('NOME: ' + str(e))
    sys.exit(1)
except Fatal as e:
    print('FATAL: ' + str(e))
    sys.exit(1)
except Exception as e:
    print('FATAL: ' + str(e))
    sys.exit(1)
