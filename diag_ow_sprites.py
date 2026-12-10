#!/usr/bin/env python3
"""Diagnostico do visualizador de Sprites OW.

Reproduz, para TODOS os ObjectEventGraphicsInfo do projeto, as mesmas etapas
(e as mesmas regex) que o loadVisual() do owspritepage.cpp usa, e mostra em
qual etapa cada sprite falha.

Uso:  python3 diag_ow_sprites.py /caminho/do/projeto-pokeemerald
Saida: resumo no terminal + diag_ow_sprites.csv na pasta atual.
"""
import csv
import re
import sys
from collections import OrderedDict
from pathlib import Path

if len(sys.argv) < 2:
    print(__doc__)
    sys.exit(1)

root = Path(sys.argv[1]).expanduser()
if not (root / "src").is_dir():
    print("Nao achei %s/src - passe a pasta do projeto do jogo (nao a do editor)." % root)
    sys.exit(1)

# ---- mesmo cache do Qt: .h/.c em src e include que citam pic/pal/table
cache = []
all_text = []
for sub in ("src", "include"):
    for p in (root / sub).rglob("*"):
        if p.suffix not in (".h", ".c"):
            continue
        try:
            t = p.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        all_text.append((p, t))
        if "gObjectEventPic_" in t or "gObjectEventPal_" in t or "sPicTable_" in t:
            cache.append((p, t))


def cache_match(needle, pattern):
    rx = re.compile(pattern)
    for _, t in cache:
        if needle not in t:
            continue
        m = rx.search(t)
        if m:
            return m.group(1)
    return None


def inc_pat(name):
    return r'\b%s\s*\[[^\]]*\]\s*=\s*INC(?:BIN|GFX)_\w+\(\s*"([^"]+)"' % re.escape(name)


PIC_RE = re.compile(r"\b(gObjectEventPic_\w+)")

# ---- le os ObjectEventGraphicsInfo (como o scanner do editor deve ler)
info_re = re.compile(
    r"struct\s+ObjectEventGraphicsInfo\s+(gObjectEventGraphicsInfo_\w+)\s*=\s*\{(.*?)\n\};",
    re.S)


def field(body, name):
    m = re.search(r"\.%s\s*=\s*([^,\n]+)" % name, body)
    return m.group(1).strip() if m else "?"


infos = OrderedDict()
for _, t in all_text:
    for m in info_re.finditer(t):
        b = m.group(2)
        infos[m.group(1)] = dict(
            images=field(b, "images"),
            paletteTag=field(b, "paletteTag"),
            width=field(b, "width"),
            height=field(b, "height"),
        )

print("Projeto: %s" % root)
print("Arquivos no cache: %d | ObjectEventGraphicsInfo lidos: %d\n" % (len(cache), len(infos)))
if not infos:
    print("Nenhum ObjectEventGraphicsInfo encontrado: o formato do projeto e diferente do esperado.")
    sys.exit(2)

rows = []
for name, e in infos.items():
    stage, detail = "OK", ""
    notes = []
    images = e["images"]
    pic_var = None
    png = None

    # 1) images -> gObjectEventPic_X
    if images in ("?", "NULL", ""):
        stage, detail = "1 images vazio/NULL", images
    else:
        d = PIC_RE.search(images)
        if d:
            pic_var = d.group(1)
        else:
            blk = cache_match(
                images,
                r"\b%s\s*\[[^\]]*\]\s*=\s*\{([^;]*?)\};" % re.escape(images))
            if blk is None:
                stage, detail = "2 tabela sPicTable nao achada", images
            else:
                b = PIC_RE.search(blk)
                if b:
                    pic_var = b.group(1)
                else:
                    stage, detail = "3 tabela sem gObjectEventPic_", images

    # 4) gObjectEventPic_X -> caminho .4bpp
    if stage == "OK":
        rel = cache_match(pic_var, inc_pat(pic_var))
        if not rel:
            stage, detail = "4 INCBIN do gObjectEventPic nao achado", pic_var
        else:
            png = root / rel.replace(".4bpp", ".png")
            if not png.exists():
                stage, detail = "5 PNG nao existe no disco", str(png.relative_to(root))

    # paleta (so informativo: o Qt cai na paleta do PNG)
    pal_note = ""
    tag = e["paletteTag"]
    if tag == "?":
        pal_note = "paletteTag ilegivel"
    else:
        pal_var = cache_match(tag, r"\{\s*(\w+)\s*,\s*%s\s*\}" % re.escape(tag))
        if not pal_var:
            pal_note = "tag %s sem entrada {gObjectEventPal_*, TAG}" % tag
        else:
            prel = cache_match(pal_var, inc_pat(pal_var))
            if not prel:
                base = cache_match(pal_var, r"CpuCopy16\(\s*(gObjectEventPal_\w+)\s*,\s*%s\b" % re.escape(pal_var))
                if base:
                    prel = cache_match(base, inc_pat(base))
            if not prel:
                pal_note = "INCBIN de %s nao achado" % pal_var
            else:
                pp = root / prel.replace(".gbapal", ".pal")
                if not pp.exists():
                    pal_note = ".pal nao existe (%s)" % pp.relative_to(root)

    # tamanho do frame
    size_note = ""
    try:
        int(e["width"])
        int(e["height"])
    except ValueError:
        size_note = "width/height nao numericos (%s x %s): vira 1 frame so" % (e["width"], e["height"])

    rows.append([name, stage, detail, pal_note, size_note, images, tag])

# ---- resumo
by_stage = OrderedDict()
for r in rows:
    by_stage.setdefault(r[1], []).append(r)

print("== Falhas que impedem a imagem (etapa -> quantidade) ==")
for st in sorted(by_stage):
    print("  %-45s %d" % (st, len(by_stage[st])))
print()
for st in sorted(by_stage):
    if st == "OK":
        continue
    print("-- %s (ate 12 exemplos)" % st)
    for r in by_stage[st][:12]:
        print("   %-52s %s" % (r[0].replace("gObjectEventGraphicsInfo_", ""), r[2]))
    print()

pal_issues = [r for r in rows if r[3]]
size_issues = [r for r in rows if r[4]]
print("== Avisos (a imagem aparece, mas pode estar errada) ==")
print("  paleta nao resolvida (usa a do PNG): %d" % len(pal_issues))
for r in pal_issues[:8]:
    print("     %-45s %s" % (r[0].replace("gObjectEventGraphicsInfo_", ""), r[3]))
print("  tamanho de frame nao numerico:       %d" % len(size_issues))
for r in size_issues[:8]:
    print("     %-45s %s" % (r[0].replace("gObjectEventGraphicsInfo_", ""), r[4]))

with open("diag_ow_sprites.csv", "w", newline="", encoding="utf-8") as f:
    w = csv.writer(f)
    w.writerow(["info", "etapa", "detalhe", "aviso_paleta", "aviso_tamanho", "images", "paletteTag"])
    w.writerows(rows)
print("\nTabela completa em diag_ow_sprites.csv")
