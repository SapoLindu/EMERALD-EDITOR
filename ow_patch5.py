import os
import sys
from pathlib import Path

cp = Path(os.environ.get("OW_CPP", str(Path.home() / "EMERALD-EDITOR/src/ui/owspritepage.cpp")))
c = cp.read_text(encoding="utf-8")

if "INC(?:BIN|GFX)" in c:
    print("Ja aplicado")
    sys.exit(0)

OLD_INC = r'''\b%1\s*\[[^\]]*\]\s*=\s*INCBIN_\w+\(\s*"([^"]+)"'''
NEW_INC = r'''\b%1\s*\[[^\]]*\]\s*=\s*INC(?:BIN|GFX)_\w+\(\s*"([^"]+)"'''
OLD_PAL = "                QString rel = cacheMatch(palVar, incPat.arg(QRegularExpression::escape(palVar)));\n"
NEW_PAL = OLD_PAL + r'''                if (rel.isEmpty()) {
                    // paleta de runtime (ex.: sPlayerPalette): a base vem de CpuCopy16(gObjectEventPal_X, palVar, ...)
                    const QString baseVar = cacheMatch(palVar,
                        QString::fromUtf8(R"RE(CpuCopy16\(\s*(gObjectEventPal_\w+)\s*,\s*%1\b)RE").arg(QRegularExpression::escape(palVar)));
                    if (!baseVar.isEmpty())
                        rel = cacheMatch(baseVar, incPat.arg(QRegularExpression::escape(baseVar)));
                }
'''

errors = []
for label, anchor in (("regex INCBIN", OLD_INC), ("bloco da paleta", OLD_PAL)):
    n = c.count(anchor)
    if n != 1:
        errors.append("%s: ancora encontrada %dx (esperado 1)" % (label, n))
if errors:
    print("FALHOU, nada foi gravado:")
    for e in errors:
        print("  -", e)
    sys.exit(1)

c = c.replace(OLD_INC, NEW_INC).replace(OLD_PAL, NEW_PAL)
cp.write_text(c, encoding="utf-8")
print("OK: INCGFX_ aceito e paleta de runtime resolvida em owspritepage.cpp")
