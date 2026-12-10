#include "itemspage.h"
#include "speciesdata.h"
#include "spriteeditortab.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QListWidget>
#include <QPushButton>
#include <QTabWidget>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QCompleter>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFormLayout>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QTabBar>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cstring>

namespace {

const int kPriceMax = 9999999;

struct Span {
    int start = -1, end = -1;
    QString val;
    bool ok = false; // exatamente 1 ocorrencia e fora de #if
};
struct Block {
    QString id;
    Span name, price, desc;
    QString nameShown, priceShown, descSym, iconSym, palSym, indent;
    Span eff, par;
    int effCount = 0, parCount = 0, effLineEnd = -1, parLineStart = -1, descLineStart = -1;
    QString effShown, parShown, effIndent, parIndent, descIndent;
    bool insOk = false;
    Span poc, typ;
    int pocCount = 0, typCount = 0, nameLineStart = -1;
    QString pocShown, typShown, nameIndent;
    bool nameOk = false;
    bool hasPlural = false;
    Span bat, fld;
    int batCount = 0, fldCount = 0;
    QString batShown, fldShown;
    Span srt, imp, flg;
    int srtCount = 0, impCount = 0, flgCount = 0;
    QString srtShown, impShown, flgShown;
    Span nct, plr;
    int nctCount = 0, plrCount = 0;
    QString nctShown;
};
struct Rep {
    int s;
    int e;
    QString t;
};

QRegularExpression RX(const char *p, QRegularExpression::PatternOptions o = QRegularExpression::NoPatternOption) {
    return QRegularExpression(QString::fromLatin1(p), o);
}

int countRe(const QString &s, const char *pat) {
    const QRegularExpression re = RX(pat);
    int n = 0;
    QRegularExpressionMatchIterator it = re.globalMatch(s);
    while (it.hasNext()) { it.next(); ++n; }
    return n;
}

bool readText(const QString &path, QString *out) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    *out = QString::fromUtf8(f.readAll());
    return true;
}

QString trimEnd(QString s) {
    while (s.endsWith(QLatin1Char('\n')) || s.endsWith(QLatin1Char('\r'))) s.chop(1);
    return s;
}

// aspas soltas viram \" ; pares "barra + caractere" ficam como estao
QString escQuotes(const QString &s) {
    QString o;
    for (int i = 0; i < s.size(); ++i) {
        const ushort c = s.at(i).unicode();
        if (c == '\\' && i + 1 < s.size()) {
            o += s.at(i);
            o += s.at(++i);
        } else if (c == '"') {
            o += QStringLiteral("\\\"");
        } else {
            o += s.at(i);
        }
    }
    return o;
}

bool chAt(const QString &t, int i, char c) {
    return i >= 0 && i < t.size() && t.at(i).unicode() == static_cast<ushort>(c);
}

// i aponta para '{'; devolve o indice do '}' que fecha (ignora strings e comentarios)
int matchBrace(const QString &t, int open) {
    int depth = 0;
    for (int i = open; i < t.size(); ++i) {
        const ushort c = t.at(i).unicode();
        if (c == '"') {
            ++i;
            while (i < t.size() && t.at(i).unicode() != '"') {
                if (t.at(i).unicode() == '\\') ++i;
                ++i;
            }
        } else if (c == '/' && chAt(t, i + 1, '/')) {
            while (i < t.size() && t.at(i).unicode() != '\n') ++i;
        } else if (c == '/' && chAt(t, i + 1, '*')) {
            const int e = t.indexOf(QStringLiteral("*/"), i + 2);
            if (e < 0) return -1;
            i = e + 1;
        } else if (c == '{') {
            ++depth;
        } else if (c == '}') {
            if (--depth == 0) return i;
        }
    }
    return -1;
}

// i = logo depois do '(' ; le "..." "..." ate o ')' que fecha
bool parseLiterals(const QString &t, int i, int *endOut, QString *valOut) {
    QString val;
    while (i < t.size()) {
        const ushort c = t.at(i).unicode();
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { ++i; continue; }
        if (c == '"') {
            int j = i + 1;
            while (j < t.size() && t.at(j).unicode() != '"') {
                if (t.at(j).unicode() == '\\') ++j;
                ++j;
            }
            if (j >= t.size()) return false;
            val += t.mid(i + 1, j - i - 1);
            i = j + 1;
            continue;
        }
        if (c == ')') { *endOut = i + 1; *valOut = val; return true; }
        if (c == '/' && chAt(t, i + 1, '/')) {
            while (i < t.size() && t.at(i).unicode() != '\n') ++i;
            continue;
        }
        if (c == '/' && chAt(t, i + 1, '*')) {
            const int e = t.indexOf(QStringLiteral("*/"), i + 2);
            if (e < 0) return false;
            i = e + 2;
            continue;
        }
        return false;
    }
    return false;
}

// profundidade de #if no bloco b ate a posicao pos
int ppDepth(const QString &b, int pos) {
    int d = 0, i = 0;
    while (i < pos) {
        int nl = b.indexOf(QLatin1Char('\n'), i);
        if (nl < 0 || nl > pos) nl = pos;
        const QString ln = b.mid(i, nl - i).trimmed();
        if (ln.startsWith(QLatin1Char('#'))) {
            const QString w = ln.mid(1).trimmed();
            if (w.startsWith(QLatin1String("if"))) ++d;
            else if (w.startsWith(QLatin1String("endif"))) --d;
        }
        i = nl + 1;
    }
    return d;
}

QString lineValue(const QString &b, const QString &key) {
    const QRegularExpression re(QStringLiteral("\\.") + key + QStringLiteral("\\s*=\\s*([^\\n]*)"));
    const QRegularExpressionMatch m = re.match(b);
    if (!m.hasMatch()) return QString();
    QString v = m.captured(1).trimmed();
    const int c = v.indexOf(QStringLiteral("//"));
    if (c >= 0) v = v.left(c).trimmed();
    if (v.endsWith(QLatin1Char(','))) v.chop(1);
    return v.trimmed();
}

QList<Block> parseItems(const QString &t) {
    QList<Block> out;
    int pos = t.indexOf(QStringLiteral("gItemsInfo["));
    if (pos < 0) pos = 0;
    const QRegularExpression head = RX(R"RX(\[(ITEM_[A-Za-z0-9_]+)\]\s*=\s*\{)RX");
    while (true) {
        const QRegularExpressionMatch m = head.match(t, pos);
        if (!m.hasMatch()) break;
        const int ms = m.capturedStart();
        const int open = m.capturedEnd() - 1;
        const int close = matchBrace(t, open);
        if (close < 0) break;
        pos = close + 1;
        const int ls = t.lastIndexOf(QLatin1Char('\n'), ms);
        if (t.mid(ls + 1, ms - ls - 1).contains(QStringLiteral("//"))) continue;

        Block bl;
        bl.id = m.captured(1);
        const int bs = open + 1;
        const QString b = t.mid(bs, close - bs);
        bl.hasPlural = b.contains(QStringLiteral(".pluralName"));

        { // nome
            const QRegularExpressionMatch f = RX(R"RX(\.name\s*=\s*(?:ITEM_NAME|_)\(\s*"((?:[^"\\]|\\.)*)"\s*\))RX").match(b);
            if (f.hasMatch() && countRe(b, R"RX(\.name\s*=)RX") == 1) {
                bl.name.start = bs + f.capturedStart(1);
                bl.name.end = bs + f.capturedEnd(1);
                bl.name.val = f.captured(1);
                bl.name.ok = ppDepth(b, f.capturedStart()) == 0;
            }
            bl.nameShown = lineValue(b, QStringLiteral("name"));
        }
        { // preco
            const QRegularExpressionMatch f = RX(R"RX(\.price\s*=\s*(\d+)\s*,)RX").match(b);
            if (f.hasMatch() && countRe(b, R"RX(\.price\s*=)RX") == 1) {
                bl.price.start = bs + f.capturedStart(1);
                bl.price.end = bs + f.capturedEnd(1);
                bl.price.val = f.captured(1);
                bl.price.ok = ppDepth(b, f.capturedStart()) == 0 && f.captured(1).size() <= 7;
            }
            bl.priceShown = lineValue(b, QStringLiteral("price"));
        }
        { // descricao
            const QRegularExpressionMatch f = RX(R"RX(\.description\s*=\s*)RX").match(b);
            if (f.hasMatch() && countRe(b, R"RX(\.description\s*=)RX") == 1) {
                const int after = f.capturedEnd();
                const QString kw = QStringLiteral("COMPOUND_STRING(");
                if (b.mid(after, kw.size()) == kw) {
                    int endPos = 0;
                    QString val;
                    if (parseLiterals(b, after + kw.size(), &endPos, &val)) {
                        bl.desc.start = bs + after;
                        bl.desc.end = bs + endPos;
                        bl.desc.val = trimEnd(val.replace(QStringLiteral("\\n"), QStringLiteral("\n")));
                        bl.desc.ok = ppDepth(b, f.capturedStart()) == 0;
                    }
                } else {
                    const QRegularExpressionMatch s = RX(R"RX(^(\w+))RX").match(b.mid(after, 80));
                    if (s.hasMatch()) bl.descSym = s.captured(1);
                }
                const int dl = b.lastIndexOf(QLatin1Char('\n'), f.capturedStart());
                int k = dl + 1;
                QString lead;
                while (k < b.size() && (b.at(k) == QLatin1Char(' ') || b.at(k) == QLatin1Char('\t'))) lead += b.at(k++);
                bl.indent = lead + QStringLiteral("    ");
            }
        }
        { // bolsa, tipo de uso e ponto de insercao
            auto lead2 = [&b](int ls) {
                QString w;
                int k = ls;
                while (k < b.size() && (b.at(k) == QLatin1Char(' ') || b.at(k) == QLatin1Char('\t'))) w += b.at(k++);
                return w;
            };
            auto shown2 = [&b](const QString &re) {
                const QRegularExpressionMatch m = QRegularExpression(re).match(b);
                return m.hasMatch() ? m.captured(1).trimmed() : QString();
            };
            bl.pocCount = countRe(b, R"RX(\.pocket\s*=)RX");
            bl.typCount = countRe(b, R"RX(\.type\s*=)RX");
            bl.pocShown = shown2(QStringLiteral(R"RX(\.pocket\s*=\s*([^\n]*))RX"));
            bl.typShown = shown2(QStringLiteral(R"RX(\.type\s*=\s*([^\n]*))RX"));
            const QRegularExpressionMatch fk = RX(R"RX(\.pocket\s*=\s*([A-Za-z0-9_]+)\s*,)RX").match(b);
            if (fk.hasMatch() && bl.pocCount == 1) {
                bl.poc.start = bs + fk.capturedStart(1);
                bl.poc.end = bs + fk.capturedEnd(1);
                bl.poc.val = fk.captured(1);
                bl.poc.ok = ppDepth(b, fk.capturedStart()) == 0;
            }
            const QRegularExpressionMatch ft = RX(R"RX(\.type\s*=\s*([A-Za-z0-9_]+)\s*,)RX").match(b);
            if (ft.hasMatch() && bl.typCount == 1) {
                bl.typ.start = bs + ft.capturedStart(1);
                bl.typ.end = bs + ft.capturedEnd(1);
                bl.typ.val = ft.captured(1);
                bl.typ.ok = ppDepth(b, ft.capturedStart()) == 0;
            }
            const QRegularExpressionMatch fn = RX(R"RX(\.name\s*=)RX").match(b);
            if (fn.hasMatch() && countRe(b, R"RX(\.name\s*=)RX") == 1) {
                const int ls = b.lastIndexOf(QLatin1Char('\n'), fn.capturedStart()) + 1;
                bl.nameLineStart = bs + ls;
                bl.nameIndent = lead2(ls);
                bl.nameOk = ppDepth(b, ls) == 0 && b.mid(ls, fn.capturedStart() - ls).trimmed().isEmpty();
            }
        }
        { // battleUsage e fieldUseFunc
            auto grab = [&](const char *anyPat, const char *shownPat, const char *symPat, Span &sp, int &cnt, QString &shown) {
                cnt = countRe(b, anyPat);
                const QRegularExpressionMatch ms = RX(shownPat).match(b);
                shown = ms.hasMatch() ? ms.captured(1).trimmed() : QString();
                const QRegularExpressionMatch fm = RX(symPat).match(b);
                if (fm.hasMatch() && cnt == 1) {
                    sp.start = bs + fm.capturedStart(1);
                    sp.end = bs + fm.capturedEnd(1);
                    sp.val = fm.captured(1);
                    sp.ok = ppDepth(b, fm.capturedStart()) == 0;
                }
            };
            grab(R"RX(\.battleUsage\s*=)RX", R"RX(\.battleUsage\s*=\s*([^\n]*))RX", R"RX(\.battleUsage\s*=\s*([A-Za-z0-9_]+)\s*,)RX", bl.bat, bl.batCount, bl.batShown);
            grab(R"RX(\.fieldUseFunc\s*=)RX", R"RX(\.fieldUseFunc\s*=\s*([^\n]*))RX", R"RX(\.fieldUseFunc\s*=\s*([A-Za-z0-9_]+)\s*,)RX", bl.fld, bl.fldCount, bl.fldShown);
        }
        { // sortType, importance e flingPower
            auto grab2 = [&](const char *anyPat, const char *shownPat, const char *symPat, Span &sp, int &cnt, QString &shown) {
                cnt = countRe(b, anyPat);
                const QRegularExpressionMatch ms = RX(shownPat).match(b);
                shown = ms.hasMatch() ? ms.captured(1).trimmed() : QString();
                if (shown.endsWith(QLatin1Char(','))) shown.chop(1);
                const QRegularExpressionMatch fm = RX(symPat).match(b);
                if (fm.hasMatch() && cnt == 1) {
                    sp.start = bs + fm.capturedStart(1);
                    sp.end = bs + fm.capturedEnd(1);
                    sp.val = fm.captured(1);
                    sp.ok = ppDepth(b, fm.capturedStart()) == 0;
                }
            };
            grab2(R"RX(\.sortType\s*=)RX", R"RX(\.sortType\s*=\s*([^\n]*))RX", R"RX(\.sortType\s*=\s*([A-Za-z0-9_]+)\s*,)RX", bl.srt, bl.srtCount, bl.srtShown);
            grab2(R"RX(\.importance\s*=)RX", R"RX(\.importance\s*=\s*([^\n]*))RX", R"RX(\.importance\s*=\s*([A-Za-z0-9_]+)\s*,)RX", bl.imp, bl.impCount, bl.impShown);
            grab2(R"RX(\.flingPower\s*=)RX", R"RX(\.flingPower\s*=\s*([^\n]*))RX", R"RX(\.flingPower\s*=\s*(\d+)\s*,)RX", bl.flg, bl.flgCount, bl.flgShown);
        }
        { // notConsumed e pluralName
            bl.nctCount = countRe(b, R"RX(\.notConsumed\s*=)RX");
            {
                const QRegularExpressionMatch ms = RX(R"RX(\.notConsumed\s*=\s*([^\n]*))RX").match(b);
                bl.nctShown = ms.hasMatch() ? ms.captured(1).trimmed() : QString();
                if (bl.nctShown.endsWith(QLatin1Char(','))) bl.nctShown.chop(1);
            }
            const QRegularExpressionMatch fnc = RX(R"RX(\.notConsumed\s*=\s*([A-Za-z0-9_]+)\s*,)RX").match(b);
            if (fnc.hasMatch() && bl.nctCount == 1) {
                bl.nct.start = bs + fnc.capturedStart(1);
                bl.nct.end = bs + fnc.capturedEnd(1);
                bl.nct.val = fnc.captured(1);
                bl.nct.ok = ppDepth(b, fnc.capturedStart()) == 0;
            }
            bl.plrCount = countRe(b, R"RX(\.pluralName\s*=)RX");
            const QRegularExpressionMatch fpl = RX(R"RX(\.pluralName\s*=\s*(?:ITEM_PLURAL_NAME|ITEM_NAME|_)\(\s*"((?:[^"\\]|\\.)*)"\s*\))RX").match(b);
            if (fpl.hasMatch() && bl.plrCount == 1) {
                bl.plr.start = bs + fpl.capturedStart(1);
                bl.plr.end = bs + fpl.capturedEnd(1);
                bl.plr.val = fpl.captured(1);
                bl.plr.ok = ppDepth(b, fpl.capturedStart()) == 0;
            }
        }
        { // efeito ao segurar e parametro
            auto lead = [&b](int ls) {
                QString w;
                int k = ls;
                while (k < b.size() && (b.at(k) == QLatin1Char(' ') || b.at(k) == QLatin1Char('\t'))) w += b.at(k++);
                return w;
            };
            bl.effCount = countRe(b, R"RX(\.holdEffect\s*=)RX");
            bl.parCount = countRe(b, R"RX(\.holdEffectParam\s*=)RX");
            bl.effShown = lineValue(b, QStringLiteral("holdEffect"));
            bl.parShown = lineValue(b, QStringLiteral("holdEffectParam"));
            const QRegularExpressionMatch fe = RX(R"RX(\.holdEffect\s*=\s*(HOLD_EFFECT_[A-Za-z0-9_]+)\s*,)RX").match(b);
            if (fe.hasMatch() && bl.effCount == 1) {
                bl.eff.start = bs + fe.capturedStart(1);
                bl.eff.end = bs + fe.capturedEnd(1);
                bl.eff.val = fe.captured(1);
                bl.eff.ok = ppDepth(b, fe.capturedStart()) == 0;
                const int ls = b.lastIndexOf(QLatin1Char('\n'), fe.capturedStart()) + 1;
                const int nl = b.indexOf(QLatin1Char('\n'), fe.capturedStart());
                bl.effLineEnd = nl < 0 ? -1 : bs + nl + 1;
                bl.effIndent = lead(ls);
            }
            const QRegularExpressionMatch fp = RX(R"RX(\.holdEffectParam\s*=\s*([^,\n]+?)\s*,)RX").match(b);
            if (fp.hasMatch() && bl.parCount == 1) {
                const QString pv = fp.captured(1);
                bl.par.start = bs + fp.capturedStart(1);
                bl.par.end = bs + fp.capturedEnd(1);
                bl.par.val = pv;
                bl.par.ok = ppDepth(b, fp.capturedStart()) == 0
                            && !pv.contains(QStringLiteral("//")) && !pv.contains(QStringLiteral("/*"))
                            && pv.count(QLatin1Char('(')) == pv.count(QLatin1Char(')'));
                const int ls = b.lastIndexOf(QLatin1Char('\n'), fp.capturedStart()) + 1;
                bl.parLineStart = bs + ls;
                bl.parIndent = lead(ls);
            }
            const QRegularExpressionMatch fd = RX(R"RX(\.description\s*=)RX").match(b);
            if (fd.hasMatch() && countRe(b, R"RX(\.description\s*=)RX") == 1) {
                const int ls = b.lastIndexOf(QLatin1Char('\n'), fd.capturedStart()) + 1;
                bl.descLineStart = bs + ls;
                bl.descIndent = lead(ls);
                bl.insOk = ppDepth(b, ls) == 0 && b.mid(ls, fd.capturedStart() - ls).trimmed().isEmpty();
            }
        }
        { // icone
            const QRegularExpressionMatch a = RX(R"RX(\.iconPic\s*=\s*(\w+))RX").match(b);
            if (a.hasMatch()) bl.iconSym = a.captured(1);
            const QRegularExpressionMatch p = RX(R"RX(\.iconPalette\s*=\s*(\w+))RX").match(b);
            if (p.hasMatch()) bl.palSym = p.captured(1);
        }
        out.append(bl);
    }
    return out;
}

#define NOPAR "não usa parâmetro (deixe vazio)"

struct HoldInfo { const char *sym, *pt, *cat, *help; };

// Tabela editavel: sym (sem HOLD_EFFECT_), nome em portugues, categoria, "o que faz|o que colocar no parametro".
// Efeito que nao estiver aqui aparece na aba Outros com o nome da constante.
static const HoldInfo kHoldInfo[] = {
    {"NONE", "Sem efeito", "Outros", "Item sem efeito ao segurar.|" NOPAR},

    // Status / Cura
    {"RESTORE_HP", "Curar HP (valor fixo)", "Status/Cura", "Cura HP quando o HP fica baixo. Uso único.|HP restaurado (ex.: 10)"},
    {"RESTORE_PCT_HP", "Curar HP (porcentagem)", "Status/Cura", "Cura uma porcentagem do HP máximo. Uso único.|provável: % do HP máximo (ex.: 25)"},
    {"CURE_PAR", "Remover paralisia", "Status/Cura", "Cura paralisia. Uso único.|" NOPAR},
    {"CURE_SLP", "Remover sono", "Status/Cura", "Cura sono. Uso único.|" NOPAR},
    {"CURE_PSN", "Remover veneno", "Status/Cura", "Cura veneno. Uso único.|" NOPAR},
    {"CURE_BRN", "Remover queimadura", "Status/Cura", "Cura queimadura. Uso único.|" NOPAR},
    {"CURE_FRZ", "Remover congelamento", "Status/Cura", "Cura congelamento. Uso único.|" NOPAR},
    {"RESTORE_PP", "Restaurar PP", "Status/Cura", "Restaura PP de um golpe. Uso único.|provável: PP restaurado (ex.: 10)"},
    {"CURE_CONFUSION", "Remover confusão", "Status/Cura", "Cura confusão. Uso único.|" NOPAR},
    {"CURE_STATUS", "Remover qualquer status", "Status/Cura", "Cura qualquer status. Uso único.|" NOPAR},
    {"WHITE_HERB", "Restaurar stat negativo", "Status/Cura", "Restaura stats que caíram. Uso único.|" NOPAR},
    {"MENTAL_HERB", "Remover paixão (infatuation)", "Status/Cura", "Cura infatuation e efeitos mentais. Uso único.|" NOPAR},
    {"LEFTOVERS", "Restaurar vida a cada turno", "Status/Cura", "Restaura HP no fim de cada turno.|" NOPAR},
    {"SHELL_BELL", "Curar ao atacar", "Status/Cura", "Cura uma parte do dano causado.|" NOPAR},
    {"BLACK_SLUDGE", "Black Sludge", "Itens especiais", "Cura Pokémon Poison; machuca os outros.|" NOPAR},
    {"STICKY_BARB", "Sticky Barb", "Itens especiais", "Machuca quem segura e gruda em quem atacar.|" NOPAR},
    {"BIG_ROOT", "Big Root", "Itens especiais", "Aumenta HP recuperado por golpes de absorção.|" NOPAR},

    // Berries
    {"CONFUSE_FLAVOR", "Curar, mas pode confundir (nature)", "Berries", "Cura e pode confundir conforme a nature. Uso único.|provável: HP restaurado ou fração (o stat/sabor vem de outro campo, não confirmei)"},
    {"ENIGMA_BERRY", "Enigma Berry", "Berries", "Berry especial do jogo (usa dados do save).|" NOPAR},
    {"RESIST_BERRY", "Berry de resistência a tipo", "Berries", "Reduz dano super efetivo de um tipo. Uso único.|" NOPAR},
    {"MICLE_BERRY", "Micle Berry", "Berries", "Aumenta a precisão do próximo golpe com HP baixo.|" NOPAR},
    {"CUSTAP_BERRY", "Custap Berry", "Berries", "Age primeiro com HP baixo.|" NOPAR},
    {"JABOCA_BERRY", "Jaboca Berry", "Berries", "Devolve dano de golpe físico.|" NOPAR},
    {"ROWAP_BERRY", "Rowap Berry", "Berries", "Devolve dano de golpe especial.|" NOPAR},
    {"KEE_BERRY", "Kee Berry", "Berries", "Sobe Defesa ao receber golpe físico.|" NOPAR},
    {"MARANGA_BERRY", "Maranga Berry", "Berries", "Sobe Sp. Def ao receber golpe especial.|" NOPAR},

    // Boost de stats
    {"ATTACK_UP", "Boost de Ataque (HP baixo)", "Boost de stats", "Sobe Ataque quando o HP fica baixo. Uso único.|provável: fração do HP que ativa (ex.: 4 = 1/4)"},
    {"DEFENSE_UP", "Boost de Defesa (HP baixo)", "Boost de stats", "Sobe Defesa quando o HP fica baixo. Uso único.|provável: fração do HP que ativa (ex.: 4 = 1/4)"},
    {"SPEED_UP", "Boost de Velocidade (HP baixo)", "Boost de stats", "Sobe Velocidade quando o HP fica baixo. Uso único.|provável: fração do HP que ativa (ex.: 4 = 1/4)"},
    {"SP_ATTACK_UP", "Boost de Sp. Atk (HP baixo)", "Boost de stats", "Sobe Sp. Atk quando o HP fica baixo. Uso único.|provável: fração do HP que ativa (ex.: 4 = 1/4)"},
    {"SP_DEFENSE_UP", "Boost de Sp. Def (HP baixo)", "Boost de stats", "Sobe Sp. Def quando o HP fica baixo. Uso único.|provável: fração do HP que ativa (ex.: 4 = 1/4)"},
    {"CRITICAL_UP", "Boost de chance de crítico (HP baixo)", "Boost de stats", "Sobe a chance de crítico com HP baixo. Uso único.|provável: fração do HP que ativa (ex.: 4 = 1/4)"},
    {"RANDOM_STAT_UP", "Boost de stat aleatório (HP baixo)", "Boost de stats", "Sobe um stat aleatório com HP baixo. Uso único.|provável: fração do HP que ativa (ex.: 4 = 1/4)"},
    {"EVASION_UP", "Boost de evasão (HP baixo)", "Boost de stats", "Sobe evasão com HP baixo. Uso único.|provável: fração do HP que ativa (ex.: 4 = 1/4)"},
    {"CHOICE_SCARF", "Choice Scarf", "Boost de stats", "Velocidade x1.5, mas trava o golpe.|" NOPAR},

    // Ataque
    {"CHOICE_BAND", "Choice Band", "Ataque", "Ataque x1.5, mas trava o golpe.|" NOPAR},
    {"CHOICE_SPECS", "Choice Specs", "Ataque", "Sp. Atk x1.5, mas trava o golpe.|" NOPAR},
    {"FLINCH", "Chance de flinch no inimigo", "Ataque", "Chance de o alvo recuar (King's Rock).|chance de flinch em % (ex.: 10). Confirmado no código."},
    {"TYPE_POWER", "Boost de golpes de um tipo", "Ataque", "Aumenta o dano de golpes de um tipo.|provável: % de bônus (ex.: 20); o tipo deve vir de outro campo do item (não confirmei)"},
    {"SCOPE_LENS", "Scope Lens", "Ataque", "Aumenta a chance de crítico.|" NOPAR},
    {"WIDE_LENS", "Wide Lens", "Ataque", "Aumenta a precisão dos golpes.|provável: % de bônus (ex.: 10)"},
    {"ZOOM_LENS", "Zoom Lens", "Ataque", "Aumenta a precisão se o dono agir depois.|" NOPAR},
    {"EXPERT_BELT", "Expert Belt", "Ataque", "Aumenta o dano de golpes super efetivos.|" NOPAR},
    {"LIFE_ORB", "Life Orb", "Ataque", "Aumenta o dano, mas tira HP a cada ataque.|" NOPAR},
    {"METRONOME", "Metronome", "Ataque", "Aumenta o dano ao repetir o mesmo golpe.|" NOPAR},
    {"MUSCLE_BAND", "Muscle Band", "Ataque", "Aumenta o dano de golpes físicos.|provável: % de bônus (ex.: 10)"},
    {"WISE_GLASSES", "Wise Glasses", "Ataque", "Aumenta o dano de golpes especiais.|provável: % de bônus (ex.: 10)"},
    {"QUICK_CLAW", "Chance de agir primeiro", "Ataque", "Chance de agir primeiro no turno.|provável: chance em % (ex.: 20)"},
    {"POWER_HERB", "Power Herb", "Ataque", "Pula o turno de carga de um golpe. Uso único.|" NOPAR},
    {"GEMS", "Gemas", "Ataque", "Aumenta o dano de um golpe de um tipo. Uso único.|provável: % de bônus (ex.: 30)"},
    {"GRIP_CLAW", "Grip Claw", "Ataque", "Prende por mais turnos.|" NOPAR},

    // Defesa
    {"ASSAULT_VEST", "Assault Vest", "Defesa", "Sp. Def x1.5, mas só permite golpes de ataque.|" NOPAR},
    {"EVIOLITE", "Eviolite", "Defesa", "Defesas x1.5 se o dono ainda pode evoluir.|" NOPAR},
    {"ROCKY_HELMET", "Rocky Helmet", "Defesa", "Machuca quem atacar com contato.|" NOPAR},
    {"FOCUS_BAND", "Pode endurecer o hit (Focus Band)", "Defesa", "Chance de sobreviver com 1 HP.|provável: chance em % (ex.: 10)"},
    {"FOCUS_SASH", "Focus Sash", "Defesa", "Sobrevive com 1 HP se estava com HP cheio. Uso único.|" NOPAR},
    {"SAFETY_GOGGLES", "Safety Goggles", "Defesa", "Imune a pó e clima.|" NOPAR},
    {"AIR_BALLOON", "Air Balloon", "Defesa", "Imune a golpes de terra até ser atingido.|" NOPAR},
    {"WEAKNESS_POLICY", "Weakness Policy", "Defesa", "Sobe Atk e Sp. Atk ao levar golpe super efetivo. Uso único.|" NOPAR},
    {"HEAVY_DUTY_BOOTS", "Heavy-Duty Boots", "Defesa", "Ignora perigos de entrada (hazards).|" NOPAR},
    {"COVERT_CLOAK", "Covert Cloak", "Defesa", "Ignora efeitos secundários dos golpes.|" NOPAR},
    {"CLEAR_AMULET", "Clear Amulet", "Defesa", "Impede redução de stats pelo inimigo.|" NOPAR},
    {"ABILITY_SHIELD", "Ability Shield", "Defesa", "Protege a habilidade de ser trocada.|" NOPAR},
    {"PROTECTIVE_PADS", "Protective Pads", "Defesa", "Contato não ativa efeitos no alvo.|" NOPAR},
    {"UTILITY_UMBRELLA", "Utility Umbrella", "Defesa", "Ignora efeitos de sol e chuva.|" NOPAR},

    // Espécie
    {"LIGHT_BALL", "Light Ball (espécie)", "Espécie", "Boost para uma espécie específica.|" NOPAR},
    {"DEEP_SEA_TOOTH", "Deep Sea Tooth (espécie)", "Espécie", "Boost de Sp. Atk para uma espécie.|" NOPAR},
    {"DEEP_SEA_SCALE", "Deep Sea Scale (espécie)", "Espécie", "Boost de Sp. Def para uma espécie.|" NOPAR},
    {"LUCKY_PUNCH", "Lucky Punch (espécie)", "Espécie", "Boost de crítico para uma espécie.|" NOPAR},
    {"LEEK", "Leek (espécie)", "Espécie", "Boost de crítico para uma espécie.|" NOPAR},
    {"METAL_POWDER", "Metal Powder (espécie)", "Espécie", "Boost de Defesa para uma espécie.|" NOPAR},
    {"THICK_CLUB", "Thick Club (espécie)", "Espécie", "Boost de Ataque para uma espécie.|" NOPAR},
    {"SOUL_DEW", "Soul Dew (espécie)", "Espécie", "Boost para uma espécie específica.|" NOPAR},
    {"ADAMANT_ORB", "Adamant Orb (espécie)", "Espécie", "Boost de golpes de tipo para uma espécie.|" NOPAR},
    {"LUSTROUS_ORB", "Lustrous Orb (espécie)", "Espécie", "Boost de golpes de tipo para uma espécie.|" NOPAR},
    {"GRISEOUS_ORB", "Griseous Orb (espécie)", "Espécie", "Boost de golpes de tipo para uma espécie.|" NOPAR},
    {"MEMORY", "Memory (Silvally)", "Espécie", "Muda o tipo do Silvally.|provável: tipo (constante)"},
    {"DRIVE", "Drive (Genesect)", "Espécie", "Muda o golpe Techno Blast.|provável: tipo (constante)"},
    {"OGERPON_MASK", "Máscara do Ogerpon", "Espécie", "Máscara do Ogerpon.|" NOPAR},

    // Batalha / Mundo
    {"MACHO_BRACE", "Macho Brace", "Batalha/Mundo", "Dobra EVs ganhos e reduz a Velocidade.|" NOPAR},
    {"EXP_SHARE", "Exp. Share", "Batalha/Mundo", "Divide a experiência com quem segura.|" NOPAR},
    {"FRIENDSHIP_UP", "Boost de friendship", "Batalha/Mundo", "Aumenta a amizade ganha.|" NOPAR},
    {"DOUBLE_PRIZE", "2x dinheiro em batalhas", "Batalha/Mundo", "Dobra o dinheiro ganho em batalha.|" NOPAR},
    {"REPEL", "Repelente para wild", "Batalha/Mundo", "Afasta Pokémon selvagens.|" NOPAR},
    {"CAN_ALWAYS_RUN", "Fugir de qualquer wild", "Batalha/Mundo", "Sempre consegue fugir de batalha selvagem.|" NOPAR},
    {"PREVENT_EVOLVE", "Previne evolução", "Batalha/Mundo", "Impede a evolução (Everstone).|" NOPAR},
    {"LUCKY_EGG", "Boost de ganho de EXP", "Batalha/Mundo", "Aumenta a experiência ganha.|" NOPAR},
    {"DESTINY_KNOT", "Destiny Knot", "Batalha/Mundo", "Espalha a paixão para o inimigo.|" NOPAR},
    {"RING_TARGET", "Ring Target", "Batalha/Mundo", "Remove imunidades de tipo do dono.|" NOPAR},
    {"BINDING_BAND", "Binding Band", "Batalha/Mundo", "Golpes de prender causam mais dano.|" NOPAR},
    {"EJECT_BUTTON", "Eject Button", "Batalha/Mundo", "Troca o dono ao ser atingido. Uso único.|" NOPAR},
    {"EJECT_PACK", "Eject Pack", "Batalha/Mundo", "Troca o dono ao ter stat reduzido. Uso único.|" NOPAR},
    {"RED_CARD", "Red Card", "Batalha/Mundo", "Força o atacante a trocar. Uso único.|" NOPAR},
    {"LAGGING_TAIL", "Lagging Tail", "Batalha/Mundo", "Faz o dono agir por último.|" NOPAR},
    {"IRON_BALL", "Iron Ball", "Batalha/Mundo", "Reduz a Velocidade e deixa o dono vulnerável a Ground.|" NOPAR},
    {"MIRROR_HERB", "Mirror Herb", "Batalha/Mundo", "Copia boosts de stat do inimigo. Uso único.|" NOPAR},
    {"BOOSTER_ENERGY", "Booster Energy", "Batalha/Mundo", "Ativa Protosynthesis/Quark Drive. Uso único.|" NOPAR},
    {"ABSORB_BULB", "Absorb Bulb", "Batalha/Mundo", "Sobe Sp. Atk ao ser atingido por Water. Uso único.|" NOPAR},
    {"CELL_BATTERY", "Cell Battery", "Batalha/Mundo", "Sobe Ataque ao ser atingido por Electric. Uso único.|" NOPAR},
    {"LUMINOUS_MOSS", "Luminous Moss", "Batalha/Mundo", "Sobe Sp. Def ao ser atingido por Water. Uso único.|" NOPAR},
    {"SNOWBALL", "Snowball", "Batalha/Mundo", "Sobe Ataque ao ser atingido por Ice. Uso único.|" NOPAR},
    {"ROOM_SERVICE", "Room Service", "Batalha/Mundo", "Reduz Velocidade com Trick Room. Uso único.|" NOPAR},
    {"BLUNDER_POLICY", "Blunder Policy", "Batalha/Mundo", "Sobe Velocidade ao errar um golpe. Uso único.|" NOPAR},
    {"TERRAIN_SEED", "Terrain Seed", "Batalha/Mundo", "Sobe uma defesa com o terreno. Uso único.|provável: terreno (constante HOLD_EFFECT_PARAM_*_TERRAIN)"},
    {"ADRENALINE_ORB", "Adrenaline Orb", "Batalha/Mundo", "Sobe Velocidade ao ser intimidado. Uso único.|" NOPAR},
    {"SHED_SHELL", "Shed Shell", "Batalha/Mundo", "Permite trocar mesmo preso.|" NOPAR},
    {"QUICK_POWDER", "Quick Powder (espécie)", "Espécie", "Boost de Velocidade para uma espécie.|" NOPAR},
    {"THROAT_SPRAY", "Throat Spray", "Ataque", "Sobe Sp. Atk após golpe de som. Uso único.|" NOPAR},
    {"LOADED_DICE", "Loaded Dice", "Ataque", "Golpes de vários hits acertam mais vezes.|" NOPAR},
    {"PUNCHING_GLOVE", "Punching Glove", "Ataque", "Aumenta golpes de soco e evita contato.|" NOPAR},

    // Itens especiais
    {"FLAME_ORB", "Flame Orb", "Itens especiais", "Queima o dono no fim do turno.|" NOPAR},
    {"TOXIC_ORB", "Toxic Orb", "Itens especiais", "Envenena gravemente o dono no fim do turno.|" NOPAR},
    {"DAMP_ROCK", "Damp Rock", "Itens especiais", "Chuva dura mais turnos.|" NOPAR},
    {"HEAT_ROCK", "Heat Rock", "Itens especiais", "Sol dura mais turnos.|" NOPAR},
    {"ICY_ROCK", "Icy Rock", "Itens especiais", "Neve/granizo dura mais turnos.|" NOPAR},
    {"SMOOTH_ROCK", "Smooth Rock", "Itens especiais", "Tempestade de areia dura mais turnos.|" NOPAR},
    {"LIGHT_CLAY", "Light Clay", "Itens especiais", "Telas (Reflect, Light Screen) duram mais.|" NOPAR},
    {"PLATE", "Plate", "Itens especiais", "Aumenta golpes de um tipo (Arceus).|provável: tipo (constante)"},
    {"MEGA_STONE", "Mega Stone", "Itens especiais", "Permite a Mega Evolução.|" NOPAR},
    {"PRIMAL_ORB", "Primal Orb", "Itens especiais", "Permite a Primal Reversion.|" NOPAR},
    {"Z_CRYSTAL", "Z-Crystal", "Itens especiais", "Permite o golpe Z.|" NOPAR},
    {"TERRAIN_EXTENDER", "Terrain Extender", "Itens especiais", "Terrenos duram mais turnos.|" NOPAR},
    {"BERSERK_GENE", "Berserk Gene", "Itens especiais", "Sobe muito o Ataque e confunde. Uso único.|" NOPAR},
};
#undef NOPAR

static const HoldInfo *holdInfoFor(const QString &full) {
    const QString s = full.startsWith(QLatin1String("HOLD_EFFECT_")) ? full.mid(12) : full;
    const QByteArray b = s.toLatin1();
    for (const HoldInfo &hi : kHoldInfo)
        if (b == hi.sym) return &hi;
    return nullptr;
}

struct SymName { const char *sym, *pt, *help; };

static const SymName kPockets[] = {
    {"POCKET_ITEMS", "Itens", ""},
    {"POCKET_POKE_BALLS", "Poké Balls", ""},
    {"POCKET_TM_HM", "TMs/HMs", ""},
    {"POCKET_BERRIES", "Berries", ""},
    {"POCKET_KEY_ITEMS", "Itens-chave", ""},
};

static const SymName kUseTypes[] = {
    {"ITEM_USE_BAG_MENU", "Menu da bolsa", "Sem callback de saída: o item fica no menu da bolsa (comentário do código). Ex.: Poké Ball."},
    {"ITEM_USE_PARTY_MENU", "Menu do time (escolhe Pokémon)", "Abre o menu do time para escolher o Pokémon (pelo nome). Ex.: Oran Berry."},
    {"ITEM_USE_FIELD", "Uso direto no campo", "Uso direto no mapa, sem escolher Pokémon (pelo nome). Ex.: Mach Bike."},
    {"ITEM_USE_MAIL", "Carta (mail)", "Item de carta (pelo nome)."},
    {"ITEM_USE_PBLOCK_CASE", "Pokéblock Case", "Abre o Pokéblock Case (pelo nome)."},
    {"ITEM_USE_PARTY_MENU_MOVES", "Menu do time, escolhe golpe", "Menu do time seguido de escolha de golpe (pelo nome)."},
    {"ITEM_USE_BATTLER", "Em batalha: escolhe Pokémon", "Escolhe sozinho em Singles; em Doubles deixa escolher no menu do time (comentário do código)."},
};

static const SymName *symNameFor(const SymName *tbl, int n, const QString &sym) {
    const QByteArray b = sym.toLatin1();
    for (int i = 0; i < n; ++i)
        if (b == tbl[i].sym) return &tbl[i];
    return nullptr;
}
#define SYMNAME(tbl, s) symNameFor(tbl, int(sizeof(tbl) / sizeof(tbl[0])), s)

static QStringList parseSymList(const QString &t, const QString &prefix, const QString &skip) {
    QStringList r;
    const QRegularExpression re(QString(R"RX(^\s*()RX") + prefix + QString(R"RX([A-Za-z0-9_]+)\s*(?:=[^,\n]*)?,)RX"),
                                QRegularExpression::MultilineOption);
    QRegularExpressionMatchIterator it = re.globalMatch(t);
    while (it.hasNext()) {
        const QString s = it.next().captured(1);
        if (s != skip && !r.contains(s)) r.append(s);
    }
    return r;
}

static QString symShort(const QString &sym, const char *prefix) {
    return sym.startsWith(QLatin1String(prefix)) ? sym.mid(int(qstrlen(prefix))) : sym;
}

static QString pocketDisplay(const QString &s) {
    const SymName *sn = SYMNAME(kPockets, s);
    if (!sn) return symShort(s, "POCKET_");
    return QString::fromUtf8(sn->pt) + QStringLiteral("  [") + symShort(s, "POCKET_") + QStringLiteral("]");
}

static QString typeDisplay(const QString &s) {
    const SymName *sn = SYMNAME(kUseTypes, s);
    if (!sn) return symShort(s, "ITEM_USE_");
    return QString::fromUtf8(sn->pt) + QStringLiteral("  [") + symShort(s, "ITEM_USE_") + QStringLiteral("]");
}

static QString typeHelpText(const QString &s) {
    if (s.isEmpty()) return QString();
    const SymName *sn = SYMNAME(kUseTypes, s);
    if (sn) return QString::fromUtf8(sn->help);
    if (s.startsWith(QLatin1String("ITEM_USE_"))) return QString::fromUtf8("Tipo novo do projeto (sem descrição na tabela do editor).");
    return QString::fromUtf8("Valor fora da lista de tipos do projeto (macro ou expressão). Só troque se souber o que faz.");
}

static void setComboSym(QComboBox *cb, const QString &sym, bool isType) {
    if (sym.isEmpty()) {
        cb->setCurrentIndex(-1);
        return;
    }
    int ix = cb->findData(sym);
    if (ix < 0) {
        cb->addItem(isType ? typeDisplay(sym) : pocketDisplay(sym), sym);
        ix = cb->count() - 1;
    }
    cb->setCurrentIndex(ix);
}

static QStringList parseFuncList(const QString &t, const QString &prefix) {
    QStringList r;
    const QRegularExpression re(QString(R"RX(\b()RX") + prefix + QString(R"RX([A-Za-z0-9_]+)\s*\()RX"));
    QRegularExpressionMatchIterator it = re.globalMatch(t);
    while (it.hasNext()) {
        const QString s = it.next().captured(1);
        if (!r.contains(s)) r.append(s);
    }
    return r;
}

static QString battleDisplay(const QString &s) { return symShort(s, "EFFECT_ITEM_"); }
static QString fieldDisplay(const QString &s) { return symShort(s, "ItemUseOutOfBattle_"); }

static void setComboGen(QComboBox *cb, const QString &sym, QString (*disp)(const QString &)) {
    if (sym.isEmpty()) {
        cb->setCurrentIndex(-1);
        return;
    }
    int ix = cb->findData(sym);
    if (ix < 0) {
        cb->addItem(disp(sym), sym);
        ix = cb->count() - 1;
    }
    cb->setCurrentIndex(ix);
}

static QString sortDisplay(const QString &s) { return symShort(s, "ITEM_TYPE_"); }
static bool isTrueSym(const QString &s) { return s == QLatin1String("TRUE") || s == QLatin1String("1"); }
static bool isBoolSym(const QString &s) { return isTrueSym(s) || s == QLatin1String("FALSE") || s == QLatin1String("0"); }
static QString plainDisplay(const QString &s) { return s; }

static QString holdShortName(const QString &full) {
    return full.startsWith(QLatin1String("HOLD_EFFECT_")) ? full.mid(12) : full;
}

static QString holdDisplayName(const QString &full) {
    const HoldInfo *hi = holdInfoFor(full);
    if (!hi) return holdShortName(full);
    return QString::fromUtf8(hi->pt) + QStringLiteral("  [") + holdShortName(full) + QStringLiteral("]");
}

static QString holdParamHint(const QString &full) {
    if (full.isEmpty()) return QString::fromUtf8("escolha um efeito primeiro");
    const HoldInfo *hi = holdInfoFor(full);
    if (!hi) return QString::fromUtf8("número ou constante (depende do efeito)");
    const QString h = QString::fromUtf8(hi->help);
    const int p = h.indexOf(QLatin1Char('|'));
    return p < 0 ? QString() : h.mid(p + 1);
}

// "ITEM_X = param; ITEM_Y = param" (ate 4) por efeito, lido do items.h
static QMap<QString, QString> parseHoldExamples(const QString &t) {
    QMap<QString, QStringList> tmp;
    const QRegularExpression re(R"RX(\[(ITEM_[A-Za-z0-9_]+)\]\s*=\s*\{(.*?)\n    \},)RX", QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpression reEff(R"RX(\.holdEffect\s*=\s*(HOLD_EFFECT_[A-Za-z0-9_]+))RX");
    const QRegularExpression rePar(R"RX(\.holdEffectParam\s*=\s*([^,\n]+?)\s*,)RX");
    QRegularExpressionMatchIterator it = re.globalMatch(t);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QString body = m.captured(2);
        const QRegularExpressionMatch e = reEff.match(body);
        if (!e.hasMatch()) continue;
        QStringList &lst = tmp[e.captured(1)];
        if (lst.size() >= 4) continue;
        const QRegularExpressionMatch p = rePar.match(body);
        QString s = m.captured(1).mid(5);
        if (p.hasMatch()) s += QStringLiteral(" = ") + p.captured(1);
        lst.append(s);
    }
    QMap<QString, QString> out;
    for (auto i = tmp.constBegin(); i != tmp.constEnd(); ++i) out.insert(i.key(), i.value().join(QStringLiteral("; ")));
    return out;
}

static QString pickHoldEffect(QWidget *parent, const QStringList &all, const QString &current,
                              const QMap<QString, QString> &examples) {
    QDialog dlg(parent);
    dlg.setWindowTitle(QString::fromUtf8("Escolher efeito ao segurar"));
    dlg.resize(900, 560);
    auto *root = new QVBoxLayout(&dlg);
    auto *search = new QLineEdit;
    search->setClearButtonEnabled(true);
    search->setPlaceholderText(QString::fromUtf8("Buscar por nome ou constante (ex.: crítico, RESTORE, orb)"));
    root->addWidget(search);
    auto *body = new QHBoxLayout;
    root->addLayout(body, 1);
    auto *tabs = new QTabWidget;
    auto *help = new QTextBrowser;
    help->setMinimumWidth(320);
    body->addWidget(tabs, 3);
    body->addWidget(help, 2);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    root->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    QStringList titles;
    QList<QListWidget *> lists;
    auto addTab = [&](const QString &title) {
        auto *l = new QListWidget;
        lists.append(l);
        titles.append(title);
        tabs->addTab(l, title);
        return l;
    };
    QListWidget *allL = addTab(QStringLiteral("Todos"));
    QMap<QString, QListWidget *> byCat;
    const char *cats[] = {"Status/Cura", "Berries", "Boost de stats", "Ataque", "Defesa",
                          "Espécie", "Batalha/Mundo", "Itens especiais", "Outros"};
    for (const char *c : cats) {
        const QString cs = QString::fromUtf8(c);
        byCat.insert(cs, addTab(cs));
    }
    QListWidget *outros = byCat.value(QStringLiteral("Outros"));
    for (const QString &full : all) {
        const HoldInfo *hi = holdInfoFor(full);
        const QString cat = hi ? QString::fromUtf8(hi->cat) : QStringLiteral("Outros");
        const QString label = holdDisplayName(full);
        QListWidget *targets[2] = {allL, byCat.value(cat, outros)};
        for (QListWidget *l : targets) {
            auto *item = new QListWidgetItem(label, l);
            item->setData(Qt::UserRole, full);
        }
    }

    auto cur = [&]() -> QListWidgetItem * {
        QListWidget *l = lists.value(tabs->currentIndex());
        return l ? l->currentItem() : nullptr;
    };
    auto refilter = [&]() {
        const QString q = search->text().trimmed();
        for (int i = 0; i < lists.size(); ++i) {
            int vis = 0;
            QListWidget *l = lists.at(i);
            for (int r = 0; r < l->count(); ++r) {
                QListWidgetItem *it = l->item(r);
                const bool ok = q.isEmpty() || it->text().contains(q, Qt::CaseInsensitive);
                it->setHidden(!ok);
                if (ok) ++vis;
            }
            tabs->setTabText(i, titles.at(i) + QStringLiteral(" (") + QString::number(vis) + QStringLiteral(")"));
        }
    };
    auto showHelp = [&]() {
        QListWidgetItem *it = cur();
        if (!it) {
            help->setHtml(QString::fromUtf8("<p>Selecione um efeito na lista.</p>"));
            return;
        }
        const QString full = it->data(Qt::UserRole).toString();
        const HoldInfo *hi = holdInfoFor(full);
        QString what, par;
        if (hi) {
            const QString h = QString::fromUtf8(hi->help);
            const int p = h.indexOf(QLatin1Char('|'));
            what = p < 0 ? h : h.left(p);
            par = p < 0 ? QString() : h.mid(p + 1);
        } else {
            what = QString::fromUtf8("Ainda sem descrição na tabela do editor.");
            par = QString::fromUtf8("depende do efeito");
        }
        const QString ex = examples.value(full);
        QString html = QStringLiteral("<h3>%1</h3><p><code>%2</code></p>").arg(holdDisplayName(full).toHtmlEscaped(), full.toHtmlEscaped());
        html += QStringLiteral("<p><b>O que faz:</b> %1</p>").arg(what.toHtmlEscaped());
        html += QStringLiteral("<p><b>Parâmetro:</b> %1</p>").arg(par.toHtmlEscaped());
        html += QStringLiteral("<p><b>Usado em (seu items.h):</b> %1</p>")
                    .arg(ex.isEmpty() ? QString::fromUtf8("nenhum item encontrado").toHtmlEscaped() : ex.toHtmlEscaped());
        html += QString::fromUtf8("<p><i>Os textos de ajuda são rascunho; confie na linha \"Usado em\".</i></p>");
        help->setHtml(html);
    };

    QObject::connect(search, &QLineEdit::textChanged, &dlg, [&](const QString &) { refilter(); });
    QObject::connect(tabs, &QTabWidget::currentChanged, &dlg, [&](int) { showHelp(); });
    for (QListWidget *l : lists) {
        QObject::connect(l, &QListWidget::currentItemChanged, &dlg, [&](QListWidgetItem *, QListWidgetItem *) { showHelp(); });
        QObject::connect(l, &QListWidget::itemDoubleClicked, &dlg, &QDialog::accept);
    }

    for (int r = 0; r < allL->count(); ++r) {
        if (allL->item(r)->data(Qt::UserRole).toString() == current) {
            allL->setCurrentRow(r);
            break;
        }
    }
    refilter();
    showHelp();
    search->setFocus();

    if (dlg.exec() != QDialog::Accepted) return QString();
    QListWidgetItem *it = cur();
    if (!it || it->isHidden()) return QString();
    return it->data(Qt::UserRole).toString();
}

QStringList parseHoldEffects(const QString &t) {
    QStringList r;
    const QRegularExpression re = RX(R"RX(^\s*(HOLD_EFFECT_[A-Za-z0-9_]+)\s*(?:=[^,\n]*)?,)RX", QRegularExpression::MultilineOption);
    QRegularExpressionMatchIterator it = re.globalMatch(t);
    while (it.hasNext()) {
        const QString s = it.next().captured(1);
        if (!r.contains(s)) r.append(s);
    }
    return r;
}

QMap<QString, QString> parseSharedDescs(const QString &t) {
    QMap<QString, QString> r;
    const QRegularExpression re = RX(R"RX(static\s+const\s+u8\s+(\w+)\[\]\s*=\s*_\()RX");
    QRegularExpressionMatchIterator it = re.globalMatch(t);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        int endPos = 0;
        QString val;
        if (parseLiterals(t, m.capturedEnd(), &endPos, &val))
            r.insert(m.captured(1), trimEnd(val.replace(QStringLiteral("\\n"), QStringLiteral("\n"))));
    }
    return r;
}

QMap<QString, QString> parseIncgfx(const QString &t) {
    QMap<QString, QString> r;
    const QRegularExpression re = RX(R"RX(const\s+u(?:32|16)\s+(g\w+)\[\]\s*=\s*INCGFX_U(?:32|16)\(\s*"([^"]+)")RX");
    QRegularExpressionMatchIterator it = re.globalMatch(t);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        r.insert(m.captured(1), m.captured(2));
    }
    return r;
}

QString descCode(const QString &desc, const QString &indent, const QString &eol) {
    QString d = desc;
    d.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    d = trimEnd(d);
    const QStringList lines = d.split(QLatin1Char('\n'));
    QString out = QStringLiteral("COMPOUND_STRING(") + eol;
    for (int i = 0; i < lines.size(); ++i) {
        const bool last = i + 1 == lines.size();
        out += indent + QLatin1Char('"') + escQuotes(lines.at(i));
        if (!last) out += QStringLiteral("\\n");
        out += QLatin1Char('"');
        if (!last) out += eol;
    }
    out += QLatin1Char(')');
    return out;
}

} // namespace

// ============================================================================

ItemsPage::ItemsPage(QWidget *parent) : QWidget(parent) {
    // ---- lista lateral ----
    searchEdit = new QLineEdit;
    searchEdit->setPlaceholderText(QString::fromUtf8("Pesquisar (nome, ID, número)…"));
    searchEdit->setClearButtonEnabled(true);
    list = new QListWidget;
    list->setUniformItemSizes(true);
    auto *left = new QWidget(this);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    newBtn = new QPushButton(QString::fromUtf8("+ Novo item"));
    leftLayout->addWidget(newBtn);
    leftLayout->addWidget(searchEdit);
    leftLayout->addWidget(list, 1);
    left->setMinimumWidth(180);
    left->setMaximumWidth(420);

    // ---- topo ----
    backBtn = new QPushButton(QString::fromUtf8("← Início"));
    reloadBtn = new QPushButton(QStringLiteral("Recarregar"));
    titleLabel = new QLabel;
    QFont tf = titleLabel->font();
    tf.setPointSize(13);
    tf.setBold(true);
    titleLabel->setFont(tf);
    titleLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *top = new QHBoxLayout;
    top->addWidget(backBtn);
    top->addWidget(titleLabel, 1);
    top->addWidget(reloadBtn);

    // ---- coluna esquerda do painel: dados ----
    auto *dataBox = new QGroupBox(QString::fromUtf8("Item"));
    auto *form = new QFormLayout(dataBox);
    idLabel = new QLabel;
    idLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    nameEdit = new QLineEdit;
    nameEdit->setMaximumWidth(320);
    priceSpin = new QSpinBox;
    priceSpin->setRange(0, kPriceMax);
    priceSpin->setMaximumWidth(160);
    holdCombo = new QComboBox;
    holdCombo->setEditable(true);
    holdCombo->setInsertPolicy(QComboBox::NoInsert);
    holdCombo->setMaxVisibleItems(20);
    holdCombo->setMaximumWidth(320);
    if (holdCombo->completer()) {
        holdCombo->completer()->setFilterMode(Qt::MatchContains);
        holdCombo->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        holdCombo->completer()->setCompletionMode(QCompleter::PopupCompletion);
    }
    paramEdit = new QLineEdit;
    paramEdit->setMaximumWidth(320);
    paramEdit->setPlaceholderText(QString::fromUtf8("número ou constante (ex.: 10, EXP_100)"));
    descEdit = new QPlainTextEdit;
    descEdit->setTabChangesFocus(true);
    descEdit->setMinimumHeight(110);
    descInfo = new QLabel;
    noteLabel = new QLabel;
    noteLabel->setWordWrap(true);
    noteLabel->setStyleSheet(QStringLiteral("color:#a60;"));
    form->addRow(QString::fromUtf8("ID:"), idLabel);
    form->addRow(QString::fromUtf8("Nome:"), nameEdit);
    form->addRow(QString::fromUtf8("Preço:"), priceSpin);
    holdLabel = new QLabel;
    holdBtn = new QPushButton(QString::fromUtf8("Escolher..."));
    auto *holdRow = new QWidget;
    auto *holdRowLay = new QHBoxLayout(holdRow);
    holdRowLay->setContentsMargins(0, 0, 0, 0);
    holdRowLay->addWidget(holdLabel, 1);
    holdRowLay->addWidget(holdBtn);
    holdRow->setMaximumWidth(460);
    holdCombo->setParent(holdRow);
    holdCombo->hide();
    holdLabel->setText(QString::fromUtf8("—"));
    pocketCombo = new QComboBox;
    pocketCombo->setMaximumWidth(460);
    typeCombo = new QComboBox;
    typeCombo->setMaximumWidth(460);
    typeHelp = new QLabel;
    typeHelp->setWordWrap(true);
    typeHelp->setStyleSheet(QStringLiteral("color:#666;"));
    form->addRow(QString::fromUtf8("Bolsa:"), pocketCombo);
    form->addRow(QString::fromUtf8("Tipo de uso:"), typeCombo);
    form->addRow(QString(), typeHelp);
    battleCombo = new QComboBox;
    battleCombo->setMaximumWidth(460);
    fieldCombo = new QComboBox;
    fieldCombo->setMaximumWidth(460);
    form->addRow(QString::fromUtf8("Uso em batalha:"), battleCombo);
    form->addRow(QString::fromUtf8("Função no campo:"), fieldCombo);
    sortCombo = new QComboBox;
    sortCombo->setMaximumWidth(460);
    impCombo = new QComboBox;
    impCombo->setMaximumWidth(160);
    flingEdit = new QLineEdit;
    flingEdit->setMaximumWidth(160);
    flingEdit->setPlaceholderText(QStringLiteral("0-255"));
    form->addRow(QString::fromUtf8("Ordenação na bolsa:"), sortCombo);
    form->addRow(QString::fromUtf8("Importância:"), impCombo);
    form->addRow(QString::fromUtf8("Poder de Arremesso (Fling):"), flingEdit);
    plEdit = new QLineEdit;
    plEdit->setMaximumWidth(320);
    notCheck = new QCheckBox(QString::fromUtf8("O item não é gasto ao usar"));
    form->addRow(QString::fromUtf8("Nome no plural:"), plEdit);
    form->addRow(QString::fromUtf8("Consumo:"), notCheck);
    form->addRow(QString::fromUtf8("Efeito ao segurar:"), holdRow);
    form->addRow(QString::fromUtf8("Parâmetro:"), paramEdit);
    {
        auto *holdHint = new QLabel(QString::fromUtf8("O efeito vale quando o Pokémon segura o item. O parâmetro depende do efeito (ex.: Oran Berry = RESTORE_HP com 10: restaura 10 de HP). Aceita número ou constante."));
        holdHint->setWordWrap(true);
        holdHint->setStyleSheet(QStringLiteral("color:#666;"));
        form->addRow(QString(), holdHint);
    }
    form->addRow(QString::fromUtf8("Descrição:"), descEdit);
    form->addRow(QString(), descInfo);
    form->addRow(noteLabel);

    // ---- coluna direita do painel: icone ----
    auto *iconBox = new QGroupBox(QString::fromUtf8("Ícone"));
    auto *iv = new QVBoxLayout(iconBox);
    iconLabel = new QLabel;
    iconLabel->setAlignment(Qt::AlignCenter);
    iconLabel->setMinimumSize(220, 220);
    iconLabel->setStyleSheet(QStringLiteral("background:#c8c8c8; border:1px solid #888;"));
    iconInfo = new QLabel;
    iconInfo->setWordWrap(true);
    iconInfo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    importBtn = new QPushButton(QString::fromUtf8("Importar…"));
    exportBtn = new QPushButton(QString::fromUtf8("Exportar…"));
    editBtn = new QPushButton(QString::fromUtf8("Editar…"));
    auto *iconBtns = new QHBoxLayout;
    iconBtns->addWidget(importBtn);
    iconBtns->addWidget(exportBtn);
    iconBtns->addWidget(editBtn);
    iv->addWidget(iconLabel, 0, Qt::AlignHCenter);
    iv->addWidget(iconInfo);
    iv->addLayout(iconBtns);
    iv->addStretch(1);

    // ---- painel ----
    statusLabel = new QLabel;
    statusLabel->setWordWrap(true);
    revertBtn = new QPushButton(QString::fromUtf8("Reverter este item"));
    saveBtn = new QPushButton(QString::fromUtf8("Salvar tudo"));
    auto *barRow = new QHBoxLayout;
    barRow->addStretch(1);
    barRow->addWidget(revertBtn);
    barRow->addWidget(saveBtn);

    auto *right = new QWidget;
    auto *rl = new QVBoxLayout(right);
    auto *cols = new QHBoxLayout;
    cols->addWidget(dataBox, 3);
    cols->addWidget(iconBox, 2);
    rl->addLayout(cols, 1);
    rl->addWidget(statusLabel);
    rl->addLayout(barRow);

    // ---- splitter lista | painel, com recolher e posicao lembrada ----
    auto *split = new QSplitter(Qt::Horizontal);
    split->setChildrenCollapsible(false);
    split->addWidget(left);
    split->addWidget(right);
    split->setCollapsible(0, true);
    split->setCollapsible(1, false);
    split->setStretchFactor(0, 0);
    split->setStretchFactor(1, 1);
    {
        QSettings st;
        const QByteArray sv = st.value(QStringLiteral("itemsPage/splitter")).toByteArray();
        if (sv.isEmpty() || !split->restoreState(sv)) split->setSizes(QList<int>() << 300 << 900);
    }
    auto *tog = new QToolButton;
    tog->setAutoRaise(true);
    tog->setToolTip(QString::fromUtf8("Mostrar/ocultar a lista de itens"));
    auto upd = [split, tog]() {
        tog->setText(split->sizes().value(0) == 0 ? QString::fromUtf8("▶ Lista") : QString::fromUtf8("◀ Lista"));
    };
    connect(tog, &QToolButton::clicked, split, [split, upd]() {
        QList<int> s = split->sizes();
        const int total = s.value(0) + s.value(1);
        if (s.value(0) == 0) {
            const int w = qMax(220, split->property("lastListW").toInt());
            s = QList<int>() << w << qMax(0, total - w);
        } else {
            split->setProperty("lastListW", s.value(0));
            s = QList<int>() << 0 << total;
        }
        split->setSizes(s);
        upd();
        QSettings().setValue(QStringLiteral("itemsPage/splitter"), split->saveState());
    });
    connect(split, &QSplitter::splitterMoved, split, [split, upd](int, int) {
        upd();
        QSettings().setValue(QStringLiteral("itemsPage/splitter"), split->saveState());
    });
    upd();
    top->insertWidget(0, tog);
    titleLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    titleLabel->setMinimumWidth(40);

    auto *mainTab = new QWidget;
    auto *mv = new QVBoxLayout(mainTab);
    mv->addLayout(top);
    mv->addWidget(split, 1);

    // ---- abas: "Itens" fixa + uma aba por icone aberto no editor ----
    tabs = new QTabWidget;
    tabs->setDocumentMode(true);
    tabs->setTabsClosable(true);
    tabs->addTab(mainTab, QString::fromUtf8("Itens"));
    tabs->tabBar()->setTabButton(0, QTabBar::RightSide, nullptr);
    tabs->tabBar()->setTabButton(0, QTabBar::LeftSide, nullptr);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(tabs);
    connect(tabs, &QTabWidget::tabCloseRequested, this, [this](int i) {
        if (i <= 0) return;
        auto *ed = qobject_cast<SpriteEditorTab *>(tabs->widget(i));
        if (!ed) return;
        tabs->setCurrentIndex(i);
        if (!ed->maybeClose()) return;
        tabs->removeTab(tabs->indexOf(ed));
        ed->deleteLater();
    });

    // ---- ligacoes ----
    connect(backBtn, &QPushButton::clicked, this, &ItemsPage::backClicked);
    connect(reloadBtn, &QPushButton::clicked, this, [this]() {
        if (!confirmLeave()) return;
        pending.clear();
        pendingIcons.clear();
        closeEditorTabs();
        reloadAll();
    });
    connect(saveBtn, &QPushButton::clicked, this, [this]() { saveAll(); });
    connect(newBtn, &QPushButton::clicked, this, [this]() { createNewItem(); });
    connect(revertBtn, &QPushButton::clicked, this, [this]() { revertCurrent(); });
    connect(searchEdit, &QLineEdit::textChanged, this, [this]() { refreshList(); });
    connect(list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *cur, QListWidgetItem *) {
        if (!cur) return;
        const QString nid = cur->data(Qt::UserRole).toString();
        if (nid == currentId) return;
        showItem(nid);
    });
    connect(nameEdit, &QLineEdit::textChanged, this, [this](const QString &) { onEdited(); });
    connect(priceSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) { onEdited(); });
    connect(descEdit, &QPlainTextEdit::textChanged, this, [this]() { onEdited(); });
    connect(holdCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { onEdited(); });
    connect(holdCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        const QString s = holdCombo->currentData().toString();
        holdLabel->setText(s.isEmpty() ? QString::fromUtf8("—") : holdDisplayName(s));
        paramEdit->setPlaceholderText(holdParamHint(s));
    });
    connect(pocketCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { onEdited(); });
    connect(battleCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { onEdited(); });
    connect(fieldCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { onEdited(); });
    connect(sortCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { onEdited(); });
    connect(impCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { onEdited(); });
    connect(flingEdit, &QLineEdit::textChanged, this, [this](const QString &) { onEdited(); });
    connect(plEdit, &QLineEdit::textChanged, this, [this](const QString &) { onEdited(); });
    connect(notCheck, &QCheckBox::toggled, this, [this](bool) { onEdited(); });
    connect(typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        typeHelp->setText(typeHelpText(typeCombo->currentData().toString()));
        onEdited();
    });
    connect(holdBtn, &QPushButton::clicked, this, [this]() {
        QString txt;
        readText(projectDir + QStringLiteral("/src/data/items.h"), &txt);
        const QString r = pickHoldEffect(this, holdList, holdCombo->currentData().toString(), parseHoldExamples(txt));
        if (r.isEmpty()) return;
        const int ix = holdCombo->findData(r);
        if (ix >= 0) holdCombo->setCurrentIndex(ix);
    });
    connect(paramEdit, &QLineEdit::textChanged, this, [this](const QString &) { onEdited(); });
    connect(importBtn, &QPushButton::clicked, this, [this]() { importIcon(); });
    connect(exportBtn, &QPushButton::clicked, this, [this]() { exportIcon(); });
    connect(editBtn, &QPushButton::clicked, this, [this]() { openEditor(); });

    clearDetails();
}

void ItemsPage::setStatus(const QString &msg, bool warning) {
    statusLabel->setStyleSheet(warning ? QStringLiteral("color:#c33;") : QString());
    statusLabel->setText(msg);
}

void ItemsPage::loadProject(const QString &dir) {
    if (loaded && dir == projectDir) return;
    projectDir = dir;
    pending.clear();
    pendingIcons.clear();
    currentId.clear();
    closeEditorTabs();
    reloadAll();
}

void ItemsPage::closeEditorTabs() {
    while (tabs->count() > 1) {
        QWidget *w = tabs->widget(1);
        tabs->removeTab(1);
        w->deleteLater();
    }
}

bool ItemsPage::isDirty() const {
    return !pending.isEmpty() || !pendingIcons.isEmpty();
}

void ItemsPage::updateDirtyUi() {
    const bool d = isDirty();
    saveBtn->setEnabled(d);
    const auto f = items.constFind(currentId);
    bool curMod = pending.contains(currentId);
    if (f != items.constEnd() && !f->iconRel.isEmpty() && pendingIcons.contains(f->iconRel)) curMod = true;
    revertBtn->setEnabled(curMod);
    tabs->setTabText(0, d ? QString::fromUtf8("Itens *") : QString::fromUtf8("Itens"));
}

bool ItemsPage::parseProject(QString *err) {
    QString txt;
    if (!readText(projectDir + QStringLiteral("/src/data/items.h"), &txt)) {
        *err = QString::fromUtf8("Não achei src/data/items.h em %1").arg(projectDir);
        return false;
    }
    const QList<Block> blocks = parseItems(txt);
    if (blocks.isEmpty()) {
        *err = QString::fromUtf8("Nenhum item ([ITEM_...] = {) encontrado em src/data/items.h.");
        return false;
    }
    QString consts, gfx, glob;
    readText(projectDir + QStringLiteral("/include/constants/items.h"), &consts);
    readText(projectDir + QStringLiteral("/src/data/graphics/items.h"), &gfx);
    readText(projectDir + QStringLiteral("/include/constants/global.h"), &glob);
    {
        QString holdTxt;
        readText(projectDir + QStringLiteral("/include/constants/hold_effects.h"), &holdTxt);
        holdList = parseHoldEffects(holdTxt);
        QString pocTxt, useTxt;
        readText(projectDir + QStringLiteral("/include/constants/item.h"), &pocTxt);
        readText(projectDir + QStringLiteral("/include/constants/items.h"), &useTxt);
        pocketList = parseSymList(pocTxt, QStringLiteral("POCKET_"), QStringLiteral("POCKET_DUMMY"));
        typeList = parseSymList(useTxt, QStringLiteral("ITEM_USE_"), QString());
        QString fuTxt;
        readText(projectDir + QStringLiteral("/include/item_use.h"), &fuTxt);
        battleList = parseSymList(useTxt, QStringLiteral("EFFECT_ITEM_"), QString());
        fieldList = parseFuncList(fuTxt, QStringLiteral("ItemUseOutOfBattle_"));
        QString srtTxt;
        readText(projectDir + QStringLiteral("/include/item.h"), &srtTxt);
        sortList = parseSymList(srtTxt, QStringLiteral("ITEM_TYPE_"), QString());
    }

    QMap<QString, int> nums;
    {
        const QRegularExpression re = RX(R"RX(^\s*(ITEM_[A-Za-z0-9_]+)\s*=\s*(\d+)\s*,)RX", QRegularExpression::MultilineOption);
        QRegularExpressionMatchIterator it = re.globalMatch(consts);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            if (!nums.contains(m.captured(1))) nums.insert(m.captured(1), m.captured(2).toInt());
        }
    }
    const QMap<QString, QString> shared = parseSharedDescs(txt);
    const QMap<QString, QString> gmap = parseIncgfx(gfx);
    nameMax = 20;
    {
        const QRegularExpressionMatch m = RX(R"RX(#define\s+ITEM_NAME_LENGTH\s+(\d+))RX").match(glob);
        if (m.hasMatch()) nameMax = m.captured(1).toInt();
    }

    items.clear();
    sortedIds.clear();
    iconUsers.clear();
    int order = 0;
    for (const Block &bl : blocks) {
        if (items.contains(bl.id)) {
            Item &d = items[bl.id];
            d.dup = true;
            d.nameEd = d.priceEd = d.descEd = d.holdEd = false;
            d.pocketEd = d.typeEd = false;
            d.battleEd = d.fieldEd = false;
            d.sortEd = d.impEd = d.flingEd = false;
            d.notEd = d.plEd = false;
            continue;
        }
        Item it;
        it.id = bl.id;
        it.num = nums.value(bl.id, -1);
        it.order = order++;
        it.nameEd = bl.name.ok;
        it.name = bl.name.ok ? bl.name.val : bl.nameShown;
        it.priceEd = bl.price.ok;
        it.price = bl.price.ok ? bl.price.val.toLongLong() : 0;
        it.priceText = bl.priceShown;
        if (bl.desc.ok) {
            it.descEd = true;
            it.desc = bl.desc.val;
        } else if (!bl.descSym.isEmpty()) {
            it.descSym = bl.descSym;
            it.desc = shared.value(bl.descSym);
        }
        it.hasPlural = bl.hasPlural;
        it.holdEffect = bl.effCount == 0 ? QStringLiteral("HOLD_EFFECT_NONE") : (bl.eff.ok ? bl.eff.val : bl.effShown);
        it.holdParam = bl.parCount == 0 ? QString() : (bl.par.ok ? bl.par.val : bl.parShown);
        {
            const bool effOk = bl.effCount == 0 || (bl.effCount == 1 && bl.eff.ok);
            const bool parOk = bl.parCount == 0 || (bl.parCount == 1 && bl.par.ok);
            bool anchorOk = true;
            if (bl.effCount == 1 && bl.parCount == 0) anchorOk = bl.effLineEnd >= 0;
            else if (bl.effCount == 0 && bl.parCount == 0) anchorOk = bl.insOk;
            it.holdEd = effOk && parOk && anchorOk;
        it.pocket = bl.pocCount == 0 ? QString() : (bl.poc.ok ? bl.poc.val : bl.pocShown);
        it.itemType = bl.typCount == 0 ? QString() : (bl.typ.ok ? bl.typ.val : bl.typShown);
        it.pocketEd = (bl.pocCount == 0 && bl.nameOk) || (bl.pocCount == 1 && bl.poc.ok);
        it.typeEd = (bl.typCount == 0 && bl.nameOk) || (bl.typCount == 1 && bl.typ.ok);
        it.battleUse = bl.batCount == 0 ? QString() : (bl.bat.ok ? bl.bat.val : bl.batShown);
        it.fieldUse = bl.fldCount == 0 ? QString() : (bl.fld.ok ? bl.fld.val : bl.fldShown);
        it.battleEd = (bl.batCount == 0 && bl.nameOk) || (bl.batCount == 1 && bl.bat.ok);
        it.fieldEd = (bl.fldCount == 0 && bl.nameOk) || (bl.fldCount == 1 && bl.fld.ok);
        it.sortType = bl.srtCount == 0 ? QString() : (bl.srt.ok ? bl.srt.val : bl.srtShown);
        it.impText = bl.impCount == 0 ? QString() : (bl.imp.ok ? bl.imp.val : bl.impShown);
        it.flingText = bl.flgCount == 0 ? QString() : (bl.flg.ok ? bl.flg.val : bl.flgShown);
        it.sortEd = (bl.srtCount == 0 && bl.nameOk) || (bl.srtCount == 1 && bl.srt.ok);
        it.impEd = (bl.impCount == 0 && bl.nameOk) || (bl.impCount == 1 && bl.imp.ok);
        it.flingEd = (bl.flgCount == 0 && bl.nameOk) || (bl.flgCount == 1 && bl.flg.ok);
        it.notText = bl.nctCount == 0 ? QString() : (bl.nct.ok ? bl.nct.val : bl.nctShown);
        it.notEd = (bl.nctCount == 0 && bl.nameOk) || (bl.nctCount == 1 && bl.nct.ok && isBoolSym(bl.nct.val));
        it.plText = bl.plr.ok ? bl.plr.val : QString();
        it.plEd = bl.plrCount == 1 && bl.plr.ok && !bl.plr.val.contains(QLatin1Char('\\'));
        }
        it.iconRel = gmap.value(bl.iconSym);
        it.palRel = gmap.value(bl.palSym);
        if (!it.iconRel.isEmpty()) iconUsers[it.iconRel].append(it.id);
        items.insert(it.id, it);
    }
    sortedIds = items.keys();
    std::sort(sortedIds.begin(), sortedIds.end(), [this](const QString &a, const QString &b) {
        const Item &x = items[a];
        const Item &y = items[b];
        const int nx = x.num < 0 ? INT_MAX : x.num;
        const int ny = y.num < 0 ? INT_MAX : y.num;
        if (nx != ny) return nx < ny;
        return x.order < y.order;
    });
    return true;
}

void ItemsPage::createNewItem() {
    if (projectDir.isEmpty()) {
        setStatus(QString::fromUtf8("Abra um projeto antes de criar um item."), true);
        return;
    }
    if (!confirmLeave()) return;

    auto warn = [this](const QString &msg) {
        QMessageBox::warning(this, QString::fromUtf8("Novo item"), msg);
    };

    const QString constPath = projectDir + QStringLiteral("/include/constants/items.h");
    const QString dataPath = projectDir + QStringLiteral("/src/data/items.h");
    auto readRaw = [](const QString &p, QString *out) {
        QFile f(p);
        if (!f.open(QIODevice::ReadOnly)) return false;
        *out = QString::fromUtf8(f.readAll());
        return true;
    };
    QString ct, dt;
    if (!readRaw(constPath, &ct) || !readRaw(dataPath, &dt)) {
        warn(QString::fromUtf8("Não consegui ler include/constants/items.h ou src/data/items.h."));
        return;
    }
    const QString eolC = ct.contains(QStringLiteral("\r\n")) ? QStringLiteral("\r\n") : QStringLiteral("\n");
    const QString eolD = dt.contains(QStringLiteral("\r\n")) ? QStringLiteral("\r\n") : QStringLiteral("\n");

    QDialog dlg(this);
    dlg.setWindowTitle(QString::fromUtf8("Novo item"));
    auto *fl = new QFormLayout(&dlg);
    auto *nameIn = new QLineEdit;
    nameIn->setMaxLength(19);
    auto *idIn = new QLineEdit(QStringLiteral("ITEM_"));
    fl->addRow(QString::fromUtf8("Nome do item:"), nameIn);
    fl->addRow(QString::fromUtf8("Constante (ID):"), idIn);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    fl->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(nameIn, &QLineEdit::textChanged, &dlg, [idIn](const QString &t) {
        if (idIn->isModified()) return;
        QString s = t.normalized(QString::NormalizationForm_D);
        s.remove(QRegularExpression(QStringLiteral("\\p{M}+")));
        s = s.toUpper();
        s.replace(QRegularExpression(QStringLiteral("[^A-Z0-9]+")), QStringLiteral("_"));
        s.remove(QRegularExpression(QStringLiteral("^_+|_+$")));
        idIn->setText(QStringLiteral("ITEM_") + s);
    });

    QString id, nm;
    while (true) {
        if (dlg.exec() != QDialog::Accepted) return;
        nm = nameIn->text().trimmed();
        id = idIn->text().trimmed().toUpper();
        QString bad;
        if (nm.isEmpty()) {
            bad = QString::fromUtf8("Digite um nome para o item.");
        } else if (nm.contains(QLatin1Char('\\'))) {
            bad = QString::fromUtf8("O nome não pode ter barra invertida.");
        } else if (!QRegularExpression(QStringLiteral(R"RX(^ITEM_[A-Z0-9_]+$)RX")).match(id).hasMatch()) {
            bad = QString::fromUtf8("A constante precisa começar com ITEM_ e ter só letras maiúsculas, números e _.");
        } else if (QRegularExpression(QStringLiteral("\\b") + id + QStringLiteral("\\b")).match(ct).hasMatch()
                   || dt.contains(QStringLiteral("[") + id + QStringLiteral("]"))) {
            bad = QString::fromUtf8("Essa constante já existe no projeto.");
        }
        if (bad.isEmpty()) break;
        warn(bad);
    }

    // posicao do ITEMS_COUNT e proximo ID
    const QRegularExpression endRe(R"RX(^[ \t]*ITEMS_COUNT,[ \t]*\r?$)RX", QRegularExpression::MultilineOption);
    int endPos = -1, endCount = 0;
    {
        QRegularExpressionMatchIterator mi = endRe.globalMatch(ct);
        while (mi.hasNext()) { endPos = mi.next().capturedStart(); ++endCount; }
    }
    if (endCount != 1) {
        warn(QString::fromUtf8("Não achei uma única linha 'ITEMS_COUNT,' em include/constants/items.h. Nada foi gravado."));
        return;
    }
    const QRegularExpression numRe(R"RX(^[ \t]*ITEM_[A-Z0-9_]+[ \t]*=[ \t]*(\d+)[ \t]*,)RX", QRegularExpression::MultilineOption);
    int maxId = -1, lastEnd = -1;
    {
        QRegularExpressionMatchIterator mi = numRe.globalMatch(ct.left(endPos));
        while (mi.hasNext()) {
            const QRegularExpressionMatch m = mi.next();
            maxId = qMax(maxId, m.captured(1).toInt());
            lastEnd = m.capturedEnd();
        }
    }
    const int lineEnd = lastEnd < 0 ? -1 : ct.indexOf(QLatin1Char('\n'), lastEnd);
    if (maxId < 0 || lineEnd < 0 || lineEnd + 1 > endPos) {
        warn(QString::fromUtf8("Não achei o último ITEM_X = número antes de ITEMS_COUNT. Nada foi gravado."));
        return;
    }
    const int newId = maxId + 1;
    if (newId > 0xFFFE) {
        warn(QString::fromUtf8("ID acima do limite de 16 bits. Nada foi gravado."));
        return;
    }
    const QString padded = id.size() < 26 ? id.leftJustified(26) : id + QStringLiteral(" ");
    QString newConst = ct;
    newConst.insert(lineEnd + 1, QStringLiteral("    ") + padded + QStringLiteral("= ") + QString::number(newId) + QStringLiteral(",") + eolC);

    // fim da tabela de itens
    const QString undefTag = QStringLiteral("#undef ITEM_NAME");
    const int undefPos = dt.indexOf(undefTag);
    if (undefPos < 0 || dt.indexOf(undefTag, undefPos + 1) >= 0) {
        warn(QString::fromUtf8("Não achei um único '#undef ITEM_NAME' em src/data/items.h. Nada foi gravado."));
        return;
    }
    const int closePos = dt.lastIndexOf(QStringLiteral("};"), undefPos);
    if (closePos < 0 || !dt.mid(closePos + 2, undefPos - closePos - 2).trimmed().isEmpty()) {
        warn(QString::fromUtf8("Não achei o '};' que fecha a tabela antes de '#undef ITEM_NAME'. Nada foi gravado."));
        return;
    }
    QStringList L;
    L << QStringLiteral("    [") + id + QStringLiteral("] =")
      << QStringLiteral("    {")
      << QStringLiteral("        .name = ITEM_NAME(\"") + escQuotes(nm) + QStringLiteral("\"),")
      << QStringLiteral("        .price = 0,")
      << QStringLiteral("        .description = COMPOUND_STRING(")
      << QStringLiteral("            \"New item.\"),")
      << QStringLiteral("        .pocket = POCKET_ITEMS,")
      << QStringLiteral("        .sortType = ITEM_TYPE_UNCATEGORIZED,")
      << QStringLiteral("        .type = ITEM_USE_BAG_MENU,")
      << QStringLiteral("        .fieldUseFunc = ItemUseOutOfBattle_CannotUse,")
      << QStringLiteral("        .iconPic = gItemIcon_QuestionMark,")
      << QStringLiteral("        .iconPalette = gItemIconPalette_QuestionMark,")
      << QStringLiteral("    },");
    QString newData = dt;
    newData.insert(closePos, eolD + L.join(eolD) + eolD);

    // backups e gravacao (constante primeiro: sem bloco ela e inofensiva)
    auto backup = [](const QString &src, const QString &tag) {
        const QString dst = QDir::tempPath() + QStringLiteral("/") + tag;
        QFile::remove(dst);
        return QFile::copy(src, dst) ? dst : QString();
    };
    const QString b1 = backup(constPath, QStringLiteral("emeraldeditor_constants_items_antes_novoitem.h"));
    const QString b2 = backup(dataPath, QStringLiteral("emeraldeditor_data_items_antes_novoitem.h"));
    if (b1.isEmpty() || b2.isEmpty()) {
        warn(QString::fromUtf8("Não consegui criar os backups em %1. Nada foi gravado.").arg(QDir::tempPath()));
        return;
    }
    auto writeRaw = [](const QString &p, const QString &s) {
        QSaveFile f(p);
        if (!f.open(QIODevice::WriteOnly)) return false;
        f.write(s.toUtf8());
        return f.commit();
    };
    if (!writeRaw(constPath, newConst)) {
        warn(QString::fromUtf8("Falha ao gravar include/constants/items.h. Nada foi alterado."));
        return;
    }
    if (!writeRaw(dataPath, newData)) {
        warn(QString::fromUtf8("A constante foi gravada, mas falhou ao gravar src/data/items.h. Restaure include/constants/items.h com: cp %1 %2").arg(b1, constPath));
        return;
    }

    reloadAll();
    searchEdit->setText(id);
    if (list->count() > 0) list->setCurrentRow(0);
    setStatus(QString::fromUtf8("Item %1 criado (id %2). Backups: %3 e %4").arg(id).arg(newId).arg(b1, b2), false);
}

void ItemsPage::reloadAll() {
    QString err;
    if (!parseProject(&err)) {
        items.clear();
        sortedIds.clear();
        loaded = false;
        list->clear();
        clearDetails();
        titleLabel->setText(QString::fromUtf8("Itens"));
        setStatus(err, true);
        updateDirtyUi();
        return;
    }
    loaded = true;
    {
        QSignalBlocker hb(holdCombo);
        holdCombo->clear();
        for (const QString &s : holdList)
            holdCombo->addItem(s.startsWith(QLatin1String("HOLD_EFFECT_")) ? s.mid(12) : s, s);
    }
    {
        QSignalBlocker pb(pocketCombo);
        pocketCombo->clear();
        for (const QString &s : pocketList) pocketCombo->addItem(pocketDisplay(s), s);
    }
    {
        QSignalBlocker tb(typeCombo);
        typeCombo->clear();
        for (const QString &s : typeList) typeCombo->addItem(typeDisplay(s), s);
    }
    {
        QSignalBlocker bb(battleCombo);
        battleCombo->clear();
        for (const QString &s : battleList) battleCombo->addItem(battleDisplay(s), s);
    }
    {
        QSignalBlocker fb(fieldCombo);
        fieldCombo->clear();
        for (const QString &s : fieldList) fieldCombo->addItem(fieldDisplay(s), s);
    }
    {
        QSignalBlocker sb(sortCombo);
        sortCombo->clear();
        for (const QString &s : sortList) sortCombo->addItem(sortDisplay(s), s);
    }
    {
        QSignalBlocker ib(impCombo);
        impCombo->clear();
        for (int i = 0; i < 4; ++i) impCombo->addItem(QString::number(i), QString::number(i));
    }
    titleLabel->setText(QString::fromUtf8("Itens (%1)").arg(items.size()));
    refreshList();
    updateDirtyUi();
    setStatus(QString::fromUtf8("%1 itens lidos de src/data/items.h.").arg(items.size()));
}

QString ItemsPage::listText(const Item &it) const {
    const QString n = it.num >= 0 ? QStringLiteral("%1").arg(it.num, 4, 10, QLatin1Char('0')) : QStringLiteral("----");
    const auto pe = pending.constFind(it.id);
    const bool hasEdit = pe != pending.constEnd();
    const QString nm = hasEdit ? pe->name : it.name;
    const bool mod = hasEdit || (!it.iconRel.isEmpty() && pendingIcons.contains(it.iconRel));
    return QStringLiteral("%1%2  %3  (%4)").arg(mod ? QStringLiteral("* ") : QString(), n, nm, it.id.mid(5));
}

void ItemsPage::refreshList() {
    const QString q = searchEdit->text().trimmed().toLower();
    QListWidgetItem *sel = nullptr;
    {
        QSignalBlocker blk(list);
        list->clear();
        for (const QString &id : sortedIds) {
            const auto f = items.constFind(id);
            if (f == items.constEnd()) continue;
            const QString text = listText(f.value());
            if (!q.isEmpty() && !text.toLower().contains(q) && !id.toLower().contains(q)) continue;
            auto *w = new QListWidgetItem(text);
            w->setData(Qt::UserRole, id);
            w->setToolTip(id);
            list->addItem(w);
            if (id == currentId) sel = w;
        }
        if (sel) {
            list->setCurrentItem(sel);
            list->scrollToItem(sel);
        }
    }
    if (!sel) {
        if (list->count() > 0) list->setCurrentRow(0);
        else clearDetails();
    }
}

void ItemsPage::markListItem(const QString &id) {
    for (int i = 0; i < list->count(); ++i) {
        QListWidgetItem *w = list->item(i);
        if (w->data(Qt::UserRole).toString() != id) continue;
        const auto f = items.constFind(id);
        if (f != items.constEnd()) w->setText(listText(f.value()));
        break;
    }
}

void ItemsPage::clearDetails() {
    currentId.clear();
    loading = true;
    nameEdit->clear();
    nameEdit->setReadOnly(true);
    priceSpin->setRange(0, kPriceMax);
    priceSpin->setSpecialValueText(QString());
    priceSpin->setValue(0);
    priceSpin->setReadOnly(true);
    descEdit->clear();
    descEdit->setReadOnly(true);
    holdCombo->setCurrentIndex(-1);
    holdCombo->setEnabled(false);
    holdBtn->setEnabled(false);
    pocketCombo->setCurrentIndex(-1);
    pocketCombo->setEnabled(false);
    typeCombo->setCurrentIndex(-1);
    typeCombo->setEnabled(false);
    typeHelp->clear();
    battleCombo->setCurrentIndex(-1);
    battleCombo->setEnabled(false);
    fieldCombo->setCurrentIndex(-1);
    fieldCombo->setEnabled(false);
    sortCombo->setCurrentIndex(-1);
    sortCombo->setEnabled(false);
    impCombo->setCurrentIndex(-1);
    impCombo->setEnabled(false);
    {
        QSignalBlocker flc(flingEdit);
        flingEdit->clear();
    }
    flingEdit->setEnabled(false);
    {
        QSignalBlocker ncb(notCheck);
        notCheck->setChecked(false);
    }
    notCheck->setEnabled(false);
    {
        QSignalBlocker plb(plEdit);
        plEdit->clear();
    }
    plEdit->setEnabled(false);
    holdLabel->setText(QString::fromUtf8("—"));
    paramEdit->clear();
    paramEdit->setReadOnly(true);
    idLabel->clear();
    descInfo->clear();
    noteLabel->clear();
    iconLabel->clear();
    iconInfo->clear();
    importBtn->setEnabled(false);
    exportBtn->setEnabled(false);
    editBtn->setEnabled(false);
    loading = false;
    updateDirtyUi();
}

void ItemsPage::updateDescInfo() {
    const int n = descEdit->toPlainText().count(QLatin1Char('\n')) + 1;
    descInfo->setText(QString::fromUtf8("%1 linha(s)").arg(n));
}

void ItemsPage::showItem(const QString &id) {
    const auto f = items.constFind(id);
    if (f == items.constEnd()) { clearDetails(); return; }
    const Item &x = f.value();
    currentId = id;
    const auto pe = pending.constFind(id);
    const bool has = pe != pending.constEnd();

    loading = true;
    titleLabel->setText(QString::fromUtf8("Itens (%1) — %2").arg(items.size()).arg(has ? pe->name : x.name));
    idLabel->setText(QString::fromUtf8("%1   (número %2)").arg(x.id).arg(x.num >= 0 ? QString::number(x.num) : QStringLiteral("?")));

    nameEdit->setMaxLength(x.nameEd ? nameMax : 1000);
    nameEdit->setText(has ? pe->name : x.name);
    nameEdit->setReadOnly(!x.nameEd);

    priceSpin->setRange(x.priceEd ? 0 : -1, kPriceMax);
    priceSpin->setSpecialValueText(x.priceEd ? QString() : (x.priceText.isEmpty() ? QString::fromUtf8("—") : x.priceText));
    priceSpin->setValue(x.priceEd ? int(has ? pe->price : x.price) : -1);
    priceSpin->setReadOnly(!x.priceEd);

    {
        const QString effSym = has ? pe->holdEffect : x.holdEffect;
        int ix = holdCombo->findData(effSym);
        if (ix < 0) {
            holdCombo->addItem(effSym.startsWith(QLatin1String("HOLD_EFFECT_")) ? effSym.mid(12) : effSym, effSym);
            ix = holdCombo->count() - 1;
        }
        holdCombo->setCurrentIndex(ix);
        holdCombo->setEnabled(x.holdEd);
        holdBtn->setEnabled(x.holdEd);
        paramEdit->setText(has ? pe->holdParam : x.holdParam);
        paramEdit->setReadOnly(!x.holdEd);
    }
    {
        setComboSym(pocketCombo, has ? pe->pocket : x.pocket, false);
        pocketCombo->setEnabled(x.pocketEd);
        setComboSym(typeCombo, has ? pe->itemType : x.itemType, true);
        typeCombo->setEnabled(x.typeEd);
        setComboGen(battleCombo, has ? pe->battleUse : x.battleUse, battleDisplay);
        battleCombo->setEnabled(x.battleEd);
        setComboGen(fieldCombo, has ? pe->fieldUse : x.fieldUse, fieldDisplay);
        fieldCombo->setEnabled(x.fieldEd);
        setComboGen(sortCombo, has ? pe->sortType : x.sortType, sortDisplay);
        sortCombo->setEnabled(x.sortEd);
        setComboGen(impCombo, has ? pe->impText : x.impText, plainDisplay);
        impCombo->setEnabled(x.impEd);
        {
            QSignalBlocker flb(flingEdit);
            flingEdit->setText(has ? pe->flingText : x.flingText);
        }
        flingEdit->setEnabled(x.flingEd);
        {
            QSignalBlocker ncs(notCheck);
            notCheck->setChecked(isTrueSym(has ? pe->notText : x.notText));
        }
        notCheck->setEnabled(x.notEd);
        {
            QSignalBlocker pls(plEdit);
            plEdit->setText(has ? pe->plText : x.plText);
        }
        plEdit->setEnabled(x.plEd);
        typeHelp->setText(typeHelpText(typeCombo->currentData().toString()));
    }
    descEdit->setPlainText(has ? pe->desc : x.desc);
    descEdit->setReadOnly(!x.descEd);
    updateDescInfo();

    QStringList notes;
    if (x.dup) notes << QString::fromUtf8("ID definido mais de uma vez no items.h: somente leitura.");
    if (!x.dup && !x.nameEd) notes << QString::fromUtf8("Nome não editável aqui (expressão ou dentro de #if).");
    if (!x.dup && !x.priceEd) notes << QString::fromUtf8("Preço não editável aqui (expressão ou dentro de #if): %1").arg(x.priceText);
    if (!x.dup && !x.descEd)
        notes << (x.descSym.isEmpty() ? QString::fromUtf8("Descrição não reconhecida: somente leitura.")
                                      : QString::fromUtf8("Descrição compartilhada (%1): somente leitura.").arg(x.descSym));
    if (!x.dup && !x.holdEd) notes << QString::fromUtf8("Efeito ao segurar/parâmetro não editável aqui (expressão, #if ou repetido): %1 %2").arg(x.holdEffect, x.holdParam);
    if (!x.dup && (!x.pocketEd || !x.typeEd)) notes << QString::fromUtf8("Bolsa/Tipo de uso não editável aqui (expressão, #if, repetido ou sem linha .name): %1 %2").arg(x.pocket, x.itemType);
    if (!x.dup && (!x.battleEd || !x.fieldEd)) notes << QString::fromUtf8("Uso em batalha/Função no campo não editável aqui (expressão, #if, repetido ou sem linha .name): %1 %2").arg(x.battleUse, x.fieldUse);
    if (!x.dup && (!x.sortEd || !x.impEd || !x.flingEd)) notes << QString::fromUtf8("Ordenação/Importância/Arremesso não editável aqui (expressão, #if, repetido ou sem linha .name): %1 | %2 | %3").arg(x.sortType, x.impText, x.flingText);
    if (!x.dup && !x.notEd) notes << QString::fromUtf8("Consumo não editável aqui (valor diferente de TRUE/FALSE, #if, repetido ou sem linha .name): %1").arg(x.notText);
    if (x.hasPlural && !x.plEd) notes << QString::fromUtf8("pluralName não editável aqui (expressão, #if, repetido ou com barra invertida).");
    if (x.hasPlural) notes << QString::fromUtf8("Este item tem pluralName; ele não muda quando você troca o nome.");
    noteLabel->setText(notes.join(QLatin1Char('\n')));
    loading = false;

    renderIcon();
    updateDirtyUi();
}

void ItemsPage::onEdited() {
    if (loading || currentId.isEmpty()) return;
    const auto f = items.constFind(currentId);
    if (f == items.constEnd()) return;
    const Item &x = f.value();
    Edit e;
    e.name = x.nameEd ? nameEdit->text() : x.name;
    e.price = x.priceEd ? qint64(priceSpin->value()) : x.price;
    e.desc = x.descEd ? trimEnd(descEdit->toPlainText()) : x.desc;
    e.holdEffect = x.holdEffect;
    if (x.holdEd && holdCombo->currentIndex() >= 0) e.holdEffect = holdCombo->currentData().toString();
    e.holdParam = x.holdEd ? paramEdit->text().trimmed() : x.holdParam;
    e.pocket = x.pocket;
    if (x.pocketEd && pocketCombo->currentIndex() >= 0) e.pocket = pocketCombo->currentData().toString();
    e.battleUse = x.battleUse;
    if (x.battleEd && battleCombo->currentIndex() >= 0) e.battleUse = battleCombo->currentData().toString();
    e.fieldUse = x.fieldUse;
    if (x.fieldEd && fieldCombo->currentIndex() >= 0) e.fieldUse = fieldCombo->currentData().toString();
    e.sortType = x.sortType;
    if (x.sortEd && sortCombo->currentIndex() >= 0) e.sortType = sortCombo->currentData().toString();
    e.impText = x.impText;
    if (x.impEd && impCombo->currentIndex() >= 0) e.impText = impCombo->currentData().toString();
    e.flingText = x.flingText;
    if (x.flingEd) e.flingText = flingEdit->text().trimmed();
    e.notText = x.notText;
    if (x.notEd && notCheck->isChecked() != isTrueSym(x.notText)) e.notText = notCheck->isChecked() ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
    e.plText = x.plText;
    if (x.plEd) e.plText = plEdit->text();
    e.itemType = x.itemType;
    if (x.typeEd && typeCombo->currentIndex() >= 0) e.itemType = typeCombo->currentData().toString();
    if (e.name == x.name && e.price == x.price && e.desc == x.desc && e.holdEffect == x.holdEffect && e.holdParam == x.holdParam && e.pocket == x.pocket && e.itemType == x.itemType && e.battleUse == x.battleUse && e.fieldUse == x.fieldUse && e.sortType == x.sortType && e.impText == x.impText && e.flingText == x.flingText && e.notText == x.notText && e.plText == x.plText) pending.remove(currentId);
    else pending.insert(currentId, e);
    updateDescInfo();
    markListItem(currentId);
    updateDirtyUi();
}

void ItemsPage::revertCurrent() {
    const auto f = items.constFind(currentId);
    if (f == items.constEnd()) return;
    pending.remove(currentId);
    if (!f->iconRel.isEmpty()) pendingIcons.remove(f->iconRel);
    refreshList();
    showItem(currentId);
    setStatus(QString::fromUtf8("Alterações deste item descartadas."));
}

bool ItemsPage::confirmLeave() {
    for (int i = 1; i < tabs->count(); ++i) {
        if (auto *ed = qobject_cast<SpriteEditorTab *>(tabs->widget(i))) {
            if (ed->isModified()) {
                tabs->setCurrentIndex(i);
                if (!ed->maybeClose()) return false;
            }
        }
    }
    if (!isDirty()) return true;
    const QMessageBox::StandardButton r = QMessageBox::question(
        this, QString::fromUtf8("Itens"),
        QString::fromUtf8("Há alterações de itens não salvas. Salvar agora?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (r == QMessageBox::Save) return saveAll();
    if (r == QMessageBox::Discard) {
        pending.clear();
        pendingIcons.clear();
        refreshList();
        if (!currentId.isEmpty()) showItem(currentId);
        updateDirtyUi();
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- salvar

bool ItemsPage::saveItems(QString *err) {
    if (pending.isEmpty()) return true;
    const QString path = projectDir + QStringLiteral("/src/data/items.h");
    QString txt;
    if (!readText(path, &txt)) { *err = QString::fromUtf8("Não consegui ler %1").arg(path); return false; }
    const QList<Block> blocks = parseItems(txt);
    QMap<QString, int> cnt;
    for (const Block &b : blocks) cnt[b.id]++;
    const QString eol = txt.contains(QStringLiteral("\r\n")) ? QStringLiteral("\r\n") : QStringLiteral("\n");
    const QString stale = QString::fromUtf8(" O items.h mudou desde que foi lido: clique em Recarregar (suas edições não foram gravadas).");

    QList<Rep> reps;
    for (auto pit = pending.constBegin(); pit != pending.constEnd(); ++pit) {
        const QString &id = pit.key();
        const Edit &e = pit.value();
        const auto xf = items.constFind(id);
        if (xf == items.constEnd()) continue;
        const Item &x = xf.value();
        const Block *bp = nullptr;
        for (const Block &b : blocks)
            if (b.id == id) { bp = &b; break; }
        if (!bp || cnt.value(id) != 1) {
            *err = QString::fromUtf8("%1: bloco não encontrado ou repetido.").arg(id) + stale;
            return false;
        }
        if (x.nameEd && e.name != x.name) {
            if (!bp->name.ok || bp->name.val != x.name) { *err = QString::fromUtf8("%1: nome mudou no arquivo.").arg(id) + stale; return false; }
            reps.append(Rep{bp->name.start, bp->name.end, escQuotes(e.name)});
        }
        if (x.priceEd && e.price != x.price) {
            if (!bp->price.ok || bp->price.val.toLongLong() != x.price) { *err = QString::fromUtf8("%1: preço mudou no arquivo.").arg(id) + stale; return false; }
            reps.append(Rep{bp->price.start, bp->price.end, QString::number(e.price)});
        }
        if (x.descEd && e.desc != x.desc) {
            if (!bp->desc.ok || bp->desc.val != x.desc) { *err = QString::fromUtf8("%1: descrição mudou no arquivo.").arg(id) + stale; return false; }
            reps.append(Rep{bp->desc.start, bp->desc.end, descCode(e.desc, bp->indent, eol)});
        }
        if ((x.pocketEd && e.pocket != x.pocket) || (x.typeEd && e.itemType != x.itemType)) {
            const bool pocCh = x.pocketEd && e.pocket != x.pocket;
            const bool typCh = x.typeEd && e.itemType != x.itemType;
            auto badSym = [](const QString &s) {
                return s.isEmpty() || !QRegularExpression(QStringLiteral(R"RX(^[A-Za-z0-9_]+$)RX")).match(s).hasMatch();
            };
            if ((pocCh && badSym(e.pocket)) || (typCh && badSym(e.itemType))) {
                *err = QString::fromUtf8("%1: bolsa/tipo inválido (só letras, números e _). Nada foi gravado.").arg(id);
                return false;
            }
            const bool pocPresent = bp->pocCount == 1;
            const bool typPresent = bp->typCount == 1;
            if ((pocCh && ((pocPresent && (!bp->poc.ok || bp->poc.val != x.pocket)) || (!pocPresent && (bp->pocCount != 0 || !x.pocket.isEmpty()))))
                || (typCh && ((typPresent && (!bp->typ.ok || bp->typ.val != x.itemType)) || (!typPresent && (bp->typCount != 0 || !x.itemType.isEmpty()))))) {
                *err = QString::fromUtf8("%1: bolsa/tipo mudou no arquivo.").arg(id) + stale;
                return false;
            }
            if (pocCh && pocPresent) reps.append(Rep{bp->poc.start, bp->poc.end, e.pocket});
            if (typCh && typPresent) reps.append(Rep{bp->typ.start, bp->typ.end, e.itemType});
            const bool needPoc = pocCh && !pocPresent;
            const bool needTyp = typCh && !typPresent;
            if (needPoc || needTyp) {
                if (!bp->nameOk) {
                    *err = QString::fromUtf8("%1: não achei onde inserir bolsa/tipo no bloco do item.").arg(id) + stale;
                    return false;
                }
                QString ins;
                if (needPoc) ins += bp->nameIndent + QStringLiteral(".pocket = ") + e.pocket + QStringLiteral(",") + eol;
                if (needTyp) ins += bp->nameIndent + QStringLiteral(".type = ") + e.itemType + QStringLiteral(",") + eol;
                reps.append(Rep{bp->nameLineStart, bp->nameLineStart, ins});
            }
        }
        {
            const bool batCh = x.battleEd && e.battleUse != x.battleUse;
            const bool fldCh = x.fieldEd && e.fieldUse != x.fieldUse;
            if (batCh || fldCh) {
                auto badSym = [](const QString &s) {
                    return s.isEmpty() || !QRegularExpression(QStringLiteral(R"RX(^[A-Za-z0-9_]+$)RX")).match(s).hasMatch();
                };
                if ((batCh && badSym(e.battleUse)) || (fldCh && badSym(e.fieldUse))) {
                    *err = QString::fromUtf8("%1: uso em batalha/função no campo inválido (só letras, números e _). Nada foi gravado.").arg(id);
                    return false;
                }
                const bool batPresent = bp->batCount == 1;
                const bool fldPresent = bp->fldCount == 1;
                if ((batCh && ((batPresent && (!bp->bat.ok || bp->bat.val != x.battleUse)) || (!batPresent && (bp->batCount != 0 || !x.battleUse.isEmpty()))))
                    || (fldCh && ((fldPresent && (!bp->fld.ok || bp->fld.val != x.fieldUse)) || (!fldPresent && (bp->fldCount != 0 || !x.fieldUse.isEmpty()))))) {
                    *err = QString::fromUtf8("%1: uso em batalha/função no campo mudou no arquivo.").arg(id) + stale;
                    return false;
                }
                if (batCh && batPresent) reps.append(Rep{bp->bat.start, bp->bat.end, e.battleUse});
                if (fldCh && fldPresent) reps.append(Rep{bp->fld.start, bp->fld.end, e.fieldUse});
                const bool needBat = batCh && !batPresent;
                const bool needFld = fldCh && !fldPresent;
                if (needBat || needFld) {
                    if (!bp->nameOk) {
                        *err = QString::fromUtf8("%1: não achei onde inserir uso em batalha/função no bloco do item.").arg(id) + stale;
                        return false;
                    }
                    QString ins;
                    if (needBat) ins += bp->nameIndent + QStringLiteral(".battleUsage = ") + e.battleUse + QStringLiteral(",") + eol;
                    if (needFld) ins += bp->nameIndent + QStringLiteral(".fieldUseFunc = ") + e.fieldUse + QStringLiteral(",") + eol;
                    reps.append(Rep{bp->nameLineStart, bp->nameLineStart, ins});
                }
            }
        }
        {
            struct F { bool ed; QString cur, orig; const Span *sp; int cnt; const char *name; };
            const F fs[3] = {
                {x.sortEd, e.sortType, x.sortType, &bp->srt, bp->srtCount, "sortType"},
                {x.impEd, e.impText, x.impText, &bp->imp, bp->impCount, "importance"},
                {x.flingEd, e.flingText, x.flingText, &bp->flg, bp->flgCount, "flingPower"},
            };
            QString inserts;
            for (const F &f : fs) {
                if (!f.ed || f.cur == f.orig) continue;
                const QString fname = QString::fromLatin1(f.name);
                const bool isNum = fname == QLatin1String("flingPower");
                const QRegularExpression okRe(isNum ? QStringLiteral(R"RX(^\d{1,3}$)RX") : QStringLiteral(R"RX(^[A-Za-z0-9_]+$)RX"));
                bool bad = f.cur.isEmpty() || !okRe.match(f.cur).hasMatch();
                if (!bad && isNum && f.cur.toInt() > 255) bad = true;
                if (!bad && fname == QLatin1String("importance") && f.cur.at(0).isDigit() && f.cur.toInt() > 3) bad = true;
                if (bad) {
                    *err = QString::fromUtf8("%1: valor inválido em %2 (fling 0-255, importance 0-3 ou símbolo). Nada foi gravado.").arg(id, fname);
                    return false;
                }
                const bool present = f.cnt == 1;
                if ((present && (!f.sp->ok || f.sp->val != f.orig)) || (!present && (f.cnt != 0 || !f.orig.isEmpty()))) {
                    *err = QString::fromUtf8("%1: %2 mudou no arquivo.").arg(id, fname) + stale;
                    return false;
                }
                if (present) reps.append(Rep{f.sp->start, f.sp->end, f.cur});
                else inserts += bp->nameIndent + QStringLiteral(".") + fname + QStringLiteral(" = ") + f.cur + QStringLiteral(",") + eol;
            }
            if (!inserts.isEmpty()) {
                if (!bp->nameOk) {
                    *err = QString::fromUtf8("%1: não achei onde inserir ordenação/importância/arremesso no bloco do item.").arg(id) + stale;
                    return false;
                }
                reps.append(Rep{bp->nameLineStart, bp->nameLineStart, inserts});
            }
        }
        {
            if (x.notEd && e.notText != x.notText) {
                const bool present = bp->nctCount == 1;
                if ((present && (!bp->nct.ok || bp->nct.val != x.notText)) || (!present && (bp->nctCount != 0 || !x.notText.isEmpty()))) {
                    *err = QString::fromUtf8("%1: consumo (notConsumed) mudou no arquivo.").arg(id) + stale;
                    return false;
                }
                if (present) {
                    reps.append(Rep{bp->nct.start, bp->nct.end, e.notText});
                } else {
                    if (!bp->nameOk) {
                        *err = QString::fromUtf8("%1: não achei onde inserir notConsumed no bloco do item.").arg(id) + stale;
                        return false;
                    }
                    reps.append(Rep{bp->nameLineStart, bp->nameLineStart,
                                    bp->nameIndent + QStringLiteral(".notConsumed = ") + e.notText + QStringLiteral(",") + eol});
                }
            }
            if (x.plEd && e.plText != x.plText) {
                if (e.plText.trimmed().isEmpty()) {
                    *err = QString::fromUtf8("%1: o nome no plural não pode ficar vazio. Nada foi gravado.").arg(id);
                    return false;
                }
                if (!bp->plr.ok || bp->plr.val != x.plText) {
                    *err = QString::fromUtf8("%1: pluralName mudou no arquivo.").arg(id) + stale;
                    return false;
                }
                reps.append(Rep{bp->plr.start, bp->plr.end, escQuotes(e.plText)});
            }
        }
        if (x.holdEd && (e.holdEffect != x.holdEffect || e.holdParam != x.holdParam)) {
            const bool effCh = e.holdEffect != x.holdEffect;
            const bool parCh = e.holdParam != x.holdParam;
            const QString np = e.holdParam;
            if (np.contains(QLatin1Char(',')) || np.contains(QLatin1Char(';')) || np.contains(QLatin1Char('"'))
                || np.contains(QLatin1Char('{')) || np.contains(QLatin1Char('}')) || np.contains(QLatin1Char('\n'))
                || np.contains(QStringLiteral("//")) || np.contains(QStringLiteral("/*"))) {
                *err = QString::fromUtf8("%1: parâmetro inválido (sem vírgula, ponto e vírgula, aspas, chaves ou comentário). Nada foi gravado.").arg(id);
                return false;
            }
            const bool effPresent = bp->effCount == 1;
            const bool parPresent = bp->parCount == 1;
            if ((effPresent && (!bp->eff.ok || bp->eff.val != x.holdEffect))
                || (parPresent && (!bp->par.ok || bp->par.val != x.holdParam))
                || (!effPresent && (bp->effCount != 0 || x.holdEffect != QLatin1String("HOLD_EFFECT_NONE")))
                || (!parPresent && (bp->parCount != 0 || !x.holdParam.isEmpty()))) {
                *err = QString::fromUtf8("%1: efeito/parâmetro mudou no arquivo.").arg(id) + stale;
                return false;
            }
            const QString newPar = np.isEmpty() ? QStringLiteral("0") : np;
            if (effCh && effPresent) reps.append(Rep{bp->eff.start, bp->eff.end, e.holdEffect});
            if (parCh && parPresent) reps.append(Rep{bp->par.start, bp->par.end, newPar});
            const bool needEff = effCh && !effPresent;
            const bool needPar = parCh && !parPresent && !np.isEmpty();
            if (needEff || needPar) {
                int at = -1;
                QString ind;
                if (!effPresent && !parPresent) {
                    if (bp->insOk) { at = bp->descLineStart; ind = bp->descIndent; }
                } else if (!effPresent) {
                    at = bp->parLineStart;
                    ind = bp->parIndent;
                } else {
                    at = bp->effLineEnd;
                    ind = bp->effIndent;
                }
                if (at < 0) {
                    *err = QString::fromUtf8("%1: não achei onde inserir o efeito no bloco do item.").arg(id) + stale;
                    return false;
                }
                QString ins;
                if (needEff) ins += ind + QStringLiteral(".holdEffect = ") + e.holdEffect + QStringLiteral(",") + eol;
                if (needPar) ins += ind + QStringLiteral(".holdEffectParam = ") + np + QStringLiteral(",") + eol;
                reps.append(Rep{at, at, ins});
            }
        }
    }
    if (reps.isEmpty()) return true;
    std::sort(reps.begin(), reps.end(), [](const Rep &a, const Rep &b) { return a.s > b.s; });
    for (int i = 0; i + 1 < reps.size(); ++i) {
        if (reps.at(i).s < reps.at(i + 1).e) { *err = QString::fromUtf8("Edições se sobrepõem no arquivo; nada foi gravado."); return false; }
    }
    for (const Rep &r : reps) txt.replace(r.s, r.e - r.s, r.t);

    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) { *err = QString::fromUtf8("Não consegui abrir %1 para gravar.").arg(path); return false; }
    f.write(txt.toUtf8());
    if (!f.commit()) { *err = QString::fromUtf8("Falha ao gravar %1.").arg(path); return false; }
    return true;
}

bool ItemsPage::saveAll() {
    if (!isDirty()) return true;
    const int nText = pending.size();
    const int nIcon = pendingIcons.size();
    QString err;
    if (!saveItems(&err)) {
        setStatus(err, true);
        return false;
    }
    pending.clear();

    bool ok = true;
    QString iconErr;
    const QStringList rels = pendingIcons.keys();
    for (const QString &rel : rels) {
        QString palRel;
        for (const Item &it : items) {
            if (it.iconRel == rel && !it.palRel.isEmpty()) { palRel = it.palRel; break; }
        }
        const QImage img = pendingIcons.value(rel);
        QVector<QRgb> pal;
        if (!palRel.isEmpty()) pal = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + palRel);
        if (pal.isEmpty()) pal = img.colorTable();
        while (pal.size() < 16) pal.append(qRgb(0, 0, 0));
        QString e2;
        if (SpeciesData::writeIndexedPng(projectDir + QLatin1Char('/') + rel, img, pal.mid(0, 16), &e2)) {
            pendingIcons.remove(rel);
        } else {
            ok = false;
            iconErr = QStringLiteral("%1: %2").arg(rel, e2);
        }
    }

    QString perr;
    if (!parseProject(&perr)) setStatus(perr, true);
    refreshList();
    if (items.contains(currentId)) showItem(currentId);
    updateDirtyUi();
    if (ok) setStatus(QString::fromUtf8("Salvo: %1 item(ns) com texto alterado, %2 ícone(s).").arg(nText).arg(nIcon));
    else setStatus(QString::fromUtf8("Texto salvo, mas um ícone falhou: %1").arg(iconErr), true);
    return ok;
}

// ---------------------------------------------------------------- icone

SpriteEditorTab *ItemsPage::editorFor(const QString &rel) const {
    for (int i = 1; i < tabs->count(); ++i) {
        auto *ed = qobject_cast<SpriteEditorTab *>(tabs->widget(i));
        if (ed && ed->relPath() == rel) return ed;
    }
    return nullptr;
}

QImage ItemsPage::loadIcon(QVector<QRgb> *pal, QString *err) const {
    const auto f = items.constFind(currentId);
    if (f == items.constEnd()) { *err = QString::fromUtf8("Nenhum item selecionado."); return QImage(); }
    if (f->iconRel.isEmpty()) { *err = QString::fromUtf8("Não achei o PNG do ícone deste item em src/data/graphics/items.h."); return QImage(); }
    QImage img = pendingIcons.value(f->iconRel);
    if (img.isNull()) img = SpeciesData::loadIndexed(projectDir + QLatin1Char('/') + f->iconRel, err);
    if (img.isNull()) return QImage();
    if (img.format() != QImage::Format_Indexed8) { *err = QString::fromUtf8("O PNG do ícone não veio indexado (Indexed8)."); return QImage(); }
    if (SpeciesData::maxPixelIndex(img) > 15) { *err = QString::fromUtf8("O PNG usa índice de cor acima de 15; ícones têm 16 cores."); return QImage(); }
    QVector<QRgb> p;
    if (!f->palRel.isEmpty()) p = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + f->palRel);
    if (p.isEmpty()) p = img.colorTable();
    while (p.size() < 16) p.append(qRgb(0, 0, 0));
    *pal = p.mid(0, 16);
    return img;
}

void ItemsPage::renderIcon() {
    iconLabel->clear();
    iconInfo->clear();
    const auto f = items.constFind(currentId);
    if (f == items.constEnd()) return;
    QVector<QRgb> pal;
    QString err;
    const QImage img = loadIcon(&pal, &err);
    const bool can = !img.isNull();
    importBtn->setEnabled(can);
    exportBtn->setEnabled(can);
    editBtn->setEnabled(can);
    if (!can) {
        iconLabel->setText(QString::fromUtf8("(sem ícone)"));
        iconInfo->setText(err);
        return;
    }
    QVector<QRgb> ct = pal;
    ct[0] = qRgba(qRed(ct[0]), qGreen(ct[0]), qBlue(ct[0]), 0); // indice 0 = transparente
    QImage d = img;
    d.setColorTable(ct);
    d = d.convertToFormat(QImage::Format_ARGB32);
    const int sc = qMax(1, 192 / qMax(d.width(), d.height()));
    iconLabel->setPixmap(QPixmap::fromImage(d.scaled(d.size() * sc, Qt::IgnoreAspectRatio, Qt::FastTransformation)));

    QString info = QStringLiteral("%1\n%2×%3 px").arg(f->iconRel).arg(img.width()).arg(img.height());
    info += QString::fromUtf8("\nPaleta: ") + (f->palRel.isEmpty() ? QString::fromUtf8("(do próprio PNG)") : f->palRel);
    QStringList others = iconUsers.value(f->iconRel);
    others.removeAll(currentId);
    if (!others.isEmpty()) {
        QStringList shown = others.mid(0, 6);
        info += QString::fromUtf8("\nPNG compartilhado com: %1%2")
                    .arg(shown.join(QStringLiteral(", ")), others.size() > 6 ? QStringLiteral(", …") : QString());
    }
    if (pendingIcons.contains(f->iconRel)) info += QString::fromUtf8("\n(alteração pendente: salve para gravar)");
    iconInfo->setText(info);
}

bool ItemsPage::confirmShared(const QString &rel) {
    QStringList others = iconUsers.value(rel);
    others.removeAll(currentId);
    if (others.isEmpty()) return true;
    const QMessageBox::StandardButton r = QMessageBox::question(
        this, QString::fromUtf8("Ícone compartilhado"),
        QString::fromUtf8("Este PNG também é usado por: %1.\nA mudança vale para todos eles. Continuar?").arg(others.mid(0, 12).join(QStringLiteral(", "))),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    return r == QMessageBox::Yes;
}

void ItemsPage::importIcon() {
    const auto f = items.constFind(currentId);
    if (f == items.constEnd() || f->iconRel.isEmpty()) return;
    const QString rel = f->iconRel;
    if (SpriteEditorTab *ed = editorFor(rel)) {
        tabs->setCurrentWidget(ed);
        setStatus(QString::fromUtf8("Este ícone está aberto numa aba do editor. Salve ou feche a aba antes de importar."), true);
        return;
    }
    QVector<QRgb> pal;
    QString err;
    const QImage cur = loadIcon(&pal, &err);
    if (cur.isNull()) { setStatus(QString::fromUtf8("Importar ícone: %1").arg(err), true); return; }
    if (!confirmShared(rel)) return;
    const QString file = QFileDialog::getOpenFileName(this, QString::fromUtf8("Importar ícone (PNG indexado)"),
                                                      lastDir.isEmpty() ? projectDir : lastDir, QStringLiteral("PNG (*.png)"));
    if (file.isEmpty()) return;
    lastDir = QFileInfo(file).absolutePath();
    const QImage in = SpeciesData::loadIndexed(file, &err);
    if (in.isNull()) { setStatus(QString::fromUtf8("Importar ícone: %1. Nada foi importado.").arg(err), true); return; }
    if (in.format() != QImage::Format_Indexed8) { setStatus(QString::fromUtf8("Importar ícone: o PNG precisa ser indexado. Nada foi importado."), true); return; }
    if (in.size() != cur.size()) {
        setStatus(QString::fromUtf8("Importar ícone: tamanho %1×%2; este ícone tem %3×%4. Nada foi importado.")
                      .arg(in.width()).arg(in.height()).arg(cur.width()).arg(cur.height()), true);
        return;
    }
    const int mi = SpeciesData::maxPixelIndex(in);
    if (mi > 15) {
        setStatus(QString::fromUtf8("Importar ícone: o PNG usa o índice de cor %1; o máximo é 15. Nada foi importado.").arg(mi), true);
        return;
    }
    QImage out = cur;
    for (int y = 0; y < cur.height(); ++y)
        std::memcpy(out.scanLine(y), in.constScanLine(y), static_cast<size_t>(cur.width()));
    pendingIcons.insert(rel, out);
    refreshList();
    renderIcon();
    updateDirtyUi();
    setStatus(QString::fromUtf8("Ícone importado (índices de cor; a paleta do item foi mantida). Clique em Salvar tudo para gravar."));
}

void ItemsPage::exportIcon() {
    const auto f = items.constFind(currentId);
    if (f == items.constEnd()) return;
    QVector<QRgb> pal;
    QString err;
    const QImage img = loadIcon(&pal, &err);
    if (img.isNull()) { setStatus(QString::fromUtf8("Exportar ícone: %1").arg(err), true); return; }
    const QString base = f->id.mid(5).toLower() + QStringLiteral(".png");
    const QString dir = lastDir.isEmpty() ? QDir::homePath() : lastDir;
    const QString path = QFileDialog::getSaveFileName(this, QString::fromUtf8("Exportar ícone"),
                                                      dir + QLatin1Char('/') + base, QStringLiteral("PNG (*.png)"));
    if (path.isEmpty()) return;
    lastDir = QFileInfo(path).absolutePath();
    if (!SpeciesData::writeIndexedPng(path, img, pal, &err)) {
        setStatus(QString::fromUtf8("Exportar ícone: %1").arg(err), true);
        return;
    }
    setStatus(QString::fromUtf8("Ícone exportado: %1").arg(path));
}

void ItemsPage::openEditor() {
    const auto f = items.constFind(currentId);
    if (f == items.constEnd() || f->iconRel.isEmpty()) return;
    const QString rel = f->iconRel;
    if (SpriteEditorTab *ex = editorFor(rel)) { tabs->setCurrentWidget(ex); return; }
    QVector<QRgb> pal;
    QString err;
    const QImage sheet = loadIcon(&pal, &err);
    if (sheet.isNull()) { setStatus(QString::fromUtf8("Editar: %1").arg(err), true); return; }
    if (!confirmShared(rel)) return;
    const QString palRel = f->palRel;
    auto *ed = new SpriteEditorTab(projectDir, rel, sheet, pal, pal, palRel, palRel);
    const QString title = QStringLiteral("%1 · %2").arg(f->name, QString::fromUtf8("ícone"));
    ed->setProperty("baseTitle", title);
    const int idx = tabs->addTab(ed, title);
    tabs->setTabToolTip(idx, rel);
    tabs->setCurrentIndex(idx);
    connect(ed, &SpriteEditorTab::modifiedChanged, this, [this, ed](bool m) {
        const int i = tabs->indexOf(ed);
        if (i > 0) tabs->setTabText(i, ed->property("baseTitle").toString() + (m ? QStringLiteral(" *") : QString()));
    });
    connect(ed, &SpriteEditorTab::saved, this, [this](const QString &r) {
        pendingIcons.remove(r);
        for (int i = 1; i < tabs->count(); ++i)
            if (auto *other = qobject_cast<SpriteEditorTab *>(tabs->widget(i))) other->reloadPalette();
        refreshList();
        renderIcon();
        updateDirtyUi();
        setStatus(QString::fromUtf8("Ícone salvo pelo editor: %1").arg(r));
    });
}
