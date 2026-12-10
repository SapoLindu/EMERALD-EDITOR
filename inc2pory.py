import os, re, sys, glob, shutil, subprocess, tempfile

LABEL = re.compile(r'^(\w+)(::?)$')
FIM = {'end', 'return', 'goto', 'gotostd', 'returnram', 'endram', 'step_end', 'pokemartlistend'}
NAO = {'switch', 'case', 'if', 'elif', 'else', 'while', 'do', 'break', 'continue', 'map_script',
       'map_script_2', 'step_end', 'raw', 'text', 'movement', 'script', 'mapscripts', 'mart', 'const'}

class Falha(Exception):
    pass

def ler(p):
    with open(p, encoding='utf-8') as f:
        return f.read()

def gravar(p, s):
    with open(p, 'w', encoding='utf-8', newline='\n') as f:
        f.write(s)

def limpa(l):
    q, i = False, 0
    while i < len(l):
        c = l[i]
        if c == '\\' and q:
            i += 2
            continue
        if c == '"':
            q = not q
        elif c == '@' and not q:
            return l[:i].strip()
        i += 1
    return l.strip()

def raiz(p):
    d = os.path.dirname(os.path.abspath(p))
    while d != os.path.dirname(d):
        if os.path.isdir(os.path.join(d, 'tools', 'poryscript')):
            return d
        d = os.path.dirname(d)
    raise Falha('nao achei tools/poryscript')

def poryscript(root, texto, extra):
    tp = os.path.join(root, 'tools', 'poryscript')
    with tempfile.TemporaryDirectory() as tmp:
        i, o = os.path.join(tmp, 'in.pory'), os.path.join(tmp, 'out.inc')
        gravar(i, texto)
        args = [os.path.join(tp, 'poryscript'), '-i', i, '-o', o,
                '-cc', os.path.join(tp, 'command_config.json'),
                '-fc', os.path.join(tp, 'font_config.json'), '-lm=false'] + extra
        r = subprocess.run(args, cwd=root, capture_output=True, text=True, timeout=15)
        if r.returncode != 0:
            return False, (r.stdout + r.stderr).strip()
        return True, ler(o)

def norm(t):
    b, cur = {}, None
    for l in t.splitlines():
        s = limpa(l)
        if not s or s.startswith('#') or s.startswith('.align'):
            continue
        m = LABEL.match(s)
        if m:
            cur = m.group(1)
            b[cur] = [m.group(2)]
        elif cur is None:
            continue
        elif s.startswith('.string'):
            v = s[s.find('"') + 1:s.rfind('"')]
            if isinstance(b[cur][-1], tuple):
                b[cur][-1] = ('S', b[cur][-1][1] + v)
            else:
                b[cur].append(('S', v))
        else:
            b[cur].append(re.sub(r'\s*,\s*', ', ', re.sub(r'\s+', ' ', s)))
    return b

def separar(src):
    blocos, inicio = [], []
    for l in src.splitlines():
        s = limpa(l)
        if re.match(r'(\.(if|else|endif|include|macro|set|equ)|#)', s):
            raise Falha('arquivo usa diretiva: ' + s)
        m = LABEL.match(s)
        if m:
            antes = inicio
            if blocos:
                antes, ls = [], blocos[-1]['linhas']
                while ls and (not limpa(ls[-1]) or limpa(ls[-1]).startswith('.align')):
                    antes.insert(0, ls.pop())
            blocos.append({'nome': m.group(1), 'esc': 'global' if m.group(2) == '::' else 'local',
                           'antes': antes, 'rotulo': l, 'linhas': []})
        elif blocos:
            blocos[-1]['linhas'].append(l)
        elif s:
            raise Falha('conteudo antes do primeiro label')
        else:
            inicio.append(l)
    return blocos

def codigo(b):
    return [x for x in (limpa(l) for l in b['linhas']) if x]

def tipo(b, movs):
    c = codigo(b)
    if not c or any(limpa(l).startswith('.align') for l in b['antes']):
        return 'raw'
    if all(x.startswith('.string') for x in c) and c[-1].endswith('$"'):
        return 'text'
    if c[-1] == 'step_end' and all(x in movs for x in c[:-1]):
        return 'movement'
    if c[-1] == '.byte 0' and all(re.match(r'map_script\s+\w+,\s*\w+$', x) for x in c[:-1]):
        return 'mapscripts'
    if c[-1].split()[0] in ('end', 'return', 'goto') and all(
            re.match(r'[A-Za-z_]\w*(\s+[^"]*)?$', x) and x.split()[0] not in NAO
            and x.split()[0] not in movs for x in c):
        return 'script'
    return 'raw'

def termina(b):
    c = codigo(b)
    return bool(c) and (c[-1].split()[0] in FIM or c[-1] in ('.byte 0', '.2byte 0')
                        or c[-1].startswith('.string'))

def coment(l, recuo=''):
    if not limpa(l) and '@' in l:
        return [recuo + '# ' + l.split('@', 1)[1].strip()]
    return []

def bloco_pory(b, t):
    out = []
    for l in b['antes']:
        out += coment(l)
    out.append('%s(%s) %s {' % (t, b['esc'], b['nome']))
    for l in b['linhas']:
        s = limpa(l)
        if not s:
            out += coment(l, '    ')
        elif t == 'text':
            out.append('    ' + s[s.find('"'):s.rfind('"') + 1])
        elif t == 'movement':
            if s != 'step_end':
                out.append('    ' + s)
        elif t == 'mapscripts':
            if s != '.byte 0':
                tp, alvo = s.split(None, 1)[1].split(',')
                out.append('    %s: %s' % (tp.strip(), alvo.strip()))
        else:
            p = s.split(None, 1)
            out.append('    ' + p[0] + ('(%s)' % p[1] if len(p) > 1 else ''))
    out.append('}')
    return out

def converter(inc):
    root = raiz(inc)
    src = ler(inc)
    movs = set(re.findall(r'^\s*create_movement_action\s+(\w+)', ler(os.path.join(root, 'asm/macros/movement.inc')), re.M))
    blocos = separar(src)
    nomes = [b['nome'] for b in blocos]
    cru = {i for i, b in enumerate(blocos) if tipo(b, movs) == 'raw'}
    for i, b in enumerate(blocos):
        if not termina(b) and i + 1 < len(blocos):
            cru |= {i, i + 1}
    quer = norm(src)
    for _ in range(20):
        linhas, faixas, i = [], [], 0
        while i < len(blocos):
            ini, j = len(linhas) + 1, i + 1
            if i in cru:
                while j < len(blocos) and j in cru:
                    j += 1
                linhas.append('raw `')
                for b in blocos[i:j]:
                    for x in b['antes'] + [b['rotulo']] + b['linhas']:
                        linhas += x.split('\n')
                linhas.append('`')
            else:
                linhas += bloco_pory(blocos[i], tipo(blocos[i], movs))
            faixas.append((ini, len(linhas), set(range(i, j))))
            linhas.append('')
            i = j
        pory = '\n'.join(linhas)
        ok, res = poryscript(root, pory, ['-optimize=false'])
        if not ok:
            m = re.search(r'line (\d+)', res)
            novos = set()
            if m:
                for a, z, idx in faixas:
                    if a <= int(m.group(1)) <= z:
                        novos = idx - cru
            if not novos:
                raise Falha('poryscript: ' + res[:300])
            cru |= novos
            continue
        tem = norm(res)
        ruins = {k for k, n in enumerate(nomes) if quer.get(n) != tem.get(n)}
        if not ruins and set(tem) == set(quer):
            return pory, res, len(cru), len(blocos)
        if not (ruins - cru):
            raise Falha('resultado diferente do original')
        cru |= ruins
    raise Falha('nao estabilizou')

def main(a):
    if a[0] == '--compilar':
        ok, res = poryscript(raiz(a[1]), ler(a[1]), [])
        if not ok:
            raise Falha(res[:600])
        gravar(a[1][:-5] + '.inc', res)
        print('inc atualizado')
    elif a[0] == '--teste':
        ok = raw = total = 0
        erros = []
        for inc in sorted(glob.glob(os.path.join(a[1], 'data/maps/*/scripts.inc'))):
            try:
                _, _, r, t = converter(inc)
                ok, raw, total = ok + 1, raw + r, total + t
            except Exception as e:
                erros.append('%s: %s' % (inc.split('/')[-2], str(e)[:150]))
        print('TESTE: %d mapas convertem, %d nao | %d de %d blocos em raw' % (ok, len(erros), raw, total))
        print('\n'.join(erros[:8]))
    else:
        inc = a[0]
        pory = inc[:-4] + '.pory'
        if os.path.exists(pory):
            raise Falha('o .pory ja existe')
        texto, res, r, t = converter(inc)
        nome = os.path.basename(os.path.dirname(inc))
        n = 1
        tmp = tempfile.gettempdir()
        while os.path.exists(os.path.join(tmp, 'inc2pory_backup%d_%s_scripts.inc' % (n, nome))):
            n += 1
        bk = os.path.join(tmp, 'inc2pory_backup%d_%s_scripts.inc' % (n, nome))
        shutil.copy(inc, bk)
        gravar(pory, texto)
        gravar(inc, res)
        print('convertido (%d de %d em raw), backup %s' % (r, t, bk))

try:
    main(sys.argv[1:])
except Exception as e:
    print(e)
    sys.exit(1)
