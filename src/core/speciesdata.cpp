#include <QPair>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include "speciesdata.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QMap>
#include <QPainter>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QVector>

namespace {

QRegularExpression rx(const char *p) { return QRegularExpression(QString::fromLatin1(p)); }

const char *const kStatKeys[6] = {"baseHP", "baseAttack", "baseDefense", "baseSpeed", "baseSpAttack", "baseSpDefense"};

QString readText(const QString &path, bool *exists = nullptr, bool *crlf = nullptr) {
    QFile f(path);
    const bool ok = f.open(QIODevice::ReadOnly);
    if (exists) *exists = ok;
    if (!ok) return QString();
    const QByteArray raw = f.readAll();
    if (crlf) *crlf = raw.contains("\r\n");
    QString t = QString::fromUtf8(raw);
    t.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    return t;
}

void stripComment(QString &line) {
    const int c = line.indexOf(QLatin1String("//"));
    if (c >= 0) line.truncate(c);
}

// enum { PREFIX_A = n, PREFIX_B, ... }: valores como o C calcularia (numero, alias conhecido ou +1)
QMap<QString, int> parseEnum(const QString &text, const QRegularExpression &startRe, const QString &prefix) {
    QMap<QString, int> out;
    const QRegularExpression itemRe(QString::fromLatin1("^(") + prefix
                                    + QString::fromLatin1("\\w+)\\s*(?:=\\s*([^,]+?))?\\s*,?\\s*$"));
    bool in = false;
    int next = 0;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        stripComment(line);
        if (!in) {
            if (startRe.match(line).hasMatch()) in = true;
            continue;
        }
        if (line.contains(QLatin1String("};"))) break;
        const QRegularExpressionMatch m = itemRe.match(line.trimmed());
        if (!m.hasMatch()) continue;
        const QString v = m.captured(2).trimmed();
        if (!v.isEmpty()) {
            bool ok = false;
            const int n = v.toInt(&ok, 0);
            if (ok) next = n;
            else if (out.contains(v)) next = out.value(v);
        }
        out.insert(m.captured(1), next);
        next++;
    }
    return out;
}

QMap<QString, QStringList> parseGfx(const QString &text) {
    static const QRegularExpression re = rx(R"RX(\b(g\w+)\[\]\s*=\s*INC\w+\(\s*"([^"]+)")RX");
    QMap<QString, QStringList> out;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QRegularExpressionMatch m = re.match(line);
        if (m.hasMatch()) out[m.captured(1)] << m.captured(2);
    }
    return out;
}

QVector<QRgb> readJasc(const QString &path) {
    QVector<QRgb> t;
    const QString text = readText(path);
    const QStringList L = text.split(QLatin1Char('\n'));
    if (L.size() < 4 || L.at(0).trimmed() != QLatin1String("JASC-PAL")) return t;
    bool ok = false;
    const int n = L.at(2).trimmed().toInt(&ok);
    if (!ok) return t;
    static const QRegularExpression ws = rx(R"RX(\s+)RX");
    for (int i = 0; i < n && 3 + i < L.size(); ++i) {
        const QStringList p = L.at(3 + i).trimmed().split(ws);
        if (p.size() < 3) break;
        t.append(qRgb(p.at(0).toInt(), p.at(1).toInt(), p.at(2).toInt()));
    }
    return t;
}

} // namespace

namespace SpeciesData {

QStringList typeConstants(const QString &projectDir) {
    QStringList out;
    const QString text = readText(projectDir + QStringLiteral("/include/constants/pokemon.h"));
    static const QRegularExpression startRe = rx(R"RX(^\s*TYPE_NONE\b)RX");
    static const QRegularExpression itemRe = rx(R"RX(^\s*(TYPE_\w+)\b)RX");
    bool in = false;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        stripComment(line);
        if (!in) {
            if (startRe.match(line).hasMatch()) in = true;
            else continue;
        }
        if (line.contains(QLatin1String("NUMBER_OF_MON_TYPES"))) break;
        const QRegularExpressionMatch m = itemRe.match(line);
        if (m.hasMatch() && !out.contains(m.captured(1))) out << m.captured(1);
    }
    if (out.size() < 2) {
        out.clear();
        const char *fb[] = {"NONE", "NORMAL", "FIGHTING", "FLYING", "POISON", "GROUND", "ROCK", "BUG", "GHOST", "STEEL",
                            "MYSTERY", "FIRE", "WATER", "GRASS", "ELECTRIC", "PSYCHIC", "ICE", "DRAGON", "DARK", "FAIRY", "STELLAR"};
        for (const char *t : fb) out << QStringLiteral("TYPE_") + QString::fromLatin1(t);
    }
    return out;
}

QStringList enumConstants(const QString &projectDir, const QString &relFile, const QString &prefix) {
    QStringList out;
    QSet<QString> seenNames;
    const QString text = readText(projectDir + QLatin1Char('/') + relFile);
    const QRegularExpression re(QString::fromLatin1("^\\s*(") + QRegularExpression::escape(prefix) + QString::fromLatin1("[A-Z0-9_]+)\\s*(?:=|,)"));
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        stripComment(line);
        const QRegularExpressionMatch m = re.match(line);
        if (m.hasMatch() && !seenNames.contains(m.captured(1))) {
            seenNames.insert(m.captured(1));
            out << m.captured(1);
        }
    }
    return out;
}

// ---- etapa 3a: leitura de .evolutions ----
static int evoParenDelta(QString l) {
    const int c = l.indexOf(QLatin1String("//"));
    if (c >= 0) l.truncate(c);
    return l.count(QLatin1Char('(')) - l.count(QLatin1Char(')'));
}

static QStringList evoSplitTop(const QString &s) {
    QStringList out;
    int depth = 0, from = 0;
    for (int i = 0; i < s.size(); i++) {
        const QChar c = s.at(i);
        if (c == QLatin1Char('(') || c == QLatin1Char('{')) depth++;
        else if (c == QLatin1Char(')') || c == QLatin1Char('}')) depth--;
        else if (c == QLatin1Char(',') && depth == 0) {
            out << s.mid(from, i - from).trimmed();
            from = i + 1;
        }
    }
    const QString last = s.mid(from).trimmed();
    if (!last.isEmpty()) out << last;
    return out;
}

static bool evoParseEntry(const QString &text, const QString &guard, EvoEntry *out) {
    const QStringList p = evoSplitTop(text);
    if (p.size() < 3 || p.size() > 4) return false;
    if (!p.at(0).startsWith(QLatin1String("EVO_"))) return false;
    out->method = p.at(0);
    out->param = p.at(1);
    out->species = p.at(2);
    out->guard = guard;
    if (p.size() == 4) {
        const QString c = p.at(3);
        if (!c.startsWith(QLatin1String("CONDITIONS("))) return false;
        const int a = c.indexOf(QLatin1Char('('));
        const int b = c.lastIndexOf(QLatin1Char(')'));
        if (b <= a) return false;
        const QStringList cl = evoSplitTop(c.mid(a + 1, b - a - 1));
        for (const QString &one : cl) {
            if (!one.startsWith(QLatin1Char('{')) || !one.endsWith(QLatin1Char('}'))) return false;
            const QStringList q = evoSplitTop(one.mid(1, one.size() - 2));
            if (q.isEmpty() || !q.at(0).startsWith(QLatin1String("IF_"))) return false;
            EvoCondition ec;
            ec.type = q.at(0);
            for (int i = 1; i < q.size(); i++) ec.args << q.at(i);
            out->conds << ec;
        }
    }
    return true;
}

static void parseEvolutions(const QString &rawText, int count, bool open, SpeciesInfo *e) {
    e->evos.clear();
    e->evoNote.clear();
    e->evoRaw = rawText;
    if (count == 0) return;
    if (count > 1) {
        e->evoNote = QString::fromUtf8(".evolutions aparece %1 vezes neste bloco.").arg(count);
        return;
    }
    if (open) {
        e->evoNote = QString::fromUtf8("o bloco .evolutions não fechou.");
        return;
    }
    QStringList kept;
    for (QString l : rawText.split(QLatin1Char('\n'))) {
        if (l.trimmed().startsWith(QLatin1Char('#'))) { kept << l.trimmed(); continue; }
        const int c = l.indexOf(QLatin1String("//"));
        if (c >= 0) l.truncate(c);
        kept << l;
    }
    const QString body = kept.join(QLatin1Char('\n'));
    const int s = body.indexOf(QLatin1String("EVOLUTION("));
    if (s < 0) {
        e->evoNote = QString::fromUtf8("não achei EVOLUTION( no bloco.");
        return;
    }
    const QStringList lines = body.mid(s + 10).split(QLatin1Char('\n'));
    QStringList guards;
    int brace = 0;
    bool done = false, bad = false;
    QString cur, startGuard;
    for (const QString &ln : lines) {
        const QString t = ln.trimmed();
        if (t.startsWith(QLatin1Char('#'))) {
            if (brace > 0) { bad = true; break; }
            const QString d = t.mid(1).trimmed();
            if (d.startsWith(QLatin1String("ifndef"))) guards << QString::fromUtf8("não definido: ") + d.mid(6).trimmed();
            else if (d.startsWith(QLatin1String("ifdef"))) guards << QString::fromUtf8("definido: ") + d.mid(5).trimmed();
            else if (d.startsWith(QLatin1String("if"))) guards << d.mid(2).trimmed();
            else if (d.startsWith(QLatin1String("elif"))) { if (!guards.isEmpty()) guards.last() = d.mid(4).trimmed(); }
            else if (d.startsWith(QLatin1String("else"))) { if (!guards.isEmpty()) guards.last() = QString::fromUtf8("senão de: ") + guards.last(); }
            else if (d.startsWith(QLatin1String("endif"))) { if (!guards.isEmpty()) guards.removeLast(); }
            else bad = true;
            if (bad) break;
            continue;
        }
        for (const QChar c : ln) {
            if (brace == 0) {
                if (c == QLatin1Char('{')) {
                    brace = 1;
                    cur.clear();
                    startGuard = guards.join(QString::fromUtf8(" e "));
                } else if (c == QLatin1Char(')')) {
                    done = true;
                    break;
                } else if (c == QLatin1Char(',') || c.isSpace()) {
                    // separadores entre entradas
                } else {
                    bad = true;
                    break;
                }
            } else {
                if (c == QLatin1Char('{')) {
                    brace++;
                } else if (c == QLatin1Char('}')) {
                    if (--brace == 0) {
                        EvoEntry en;
                        if (!evoParseEntry(cur.trimmed(), startGuard, &en)) { bad = true; break; }
                        e->evos << en;
                        continue;
                    }
                }
                cur += c;
            }
        }
        if (bad || done) break;
        if (brace > 0) cur += QLatin1Char(' ');
    }
    if (bad || brace != 0 || !done) {
        e->evos.clear();
        e->evoNote = QString::fromUtf8("formato fora do padrão (#if dentro de uma entrada, macro desconhecida ou texto solto).");
    }
}

// ---- etapa 3b: #if/#endif crus entre as entradas de .evolutions ----
static void evoAttachDirectives(SpeciesInfo *e) {
    e->evoTail.clear();
    e->evoTrailComma = false;
    for (EvoEntry &en : e->evos) en.pre.clear();
    if (!e->evoNote.isEmpty() || e->evos.isEmpty()) return;
    QStringList kept;
    const QStringList rawLines = e->evoRaw.split(QLatin1Char('\n'));
    for (QString l : rawLines) {
        if (l.trimmed().startsWith(QLatin1Char('#'))) { kept << l.trimmed(); continue; }
        const int c = l.indexOf(QLatin1String("//"));
        if (c >= 0) l.truncate(c);
        kept << l;
    }
    const QString body = kept.join(QLatin1Char('\n'));
    const int s = body.indexOf(QLatin1String("EVOLUTION("));
    if (s < 0) return;
    QStringList pending;
    int brace = 0, idx = 0;
    bool comma = false, done = false;
    const QStringList lines = body.mid(s + 10).split(QLatin1Char('\n'));
    for (const QString &ln : lines) {
        const QString t = ln.trimmed();
        if (brace == 0 && t.startsWith(QLatin1Char('#'))) { pending << t; continue; }
        for (const QChar c : ln) {
            if (brace == 0) {
                if (c == QLatin1Char('{')) {
                    brace = 1;
                    comma = false;
                    if (idx < e->evos.size()) e->evos[idx].pre = pending;
                    pending.clear();
                } else if (c == QLatin1Char(')')) {
                    done = true;
                    break;
                } else if (c == QLatin1Char(',') && idx > 0) {
                    comma = true;
                }
            } else if (c == QLatin1Char('{')) {
                brace++;
            } else if (c == QLatin1Char('}')) {
                if (--brace == 0) idx++;
            }
        }
        if (done) break;
    }
    e->evoTail = pending;
    e->evoTrailComma = comma;
}

// ---- etapa 3c-1: tabelas de mudanca de forma ----
static void parseFormTableBody(const QStringList &rawLines, FormTable *t) {
    QStringList guards;
    QString cur, curGuard;
    int depth = 0;
    bool sawTerm = false, bad = false, done = false;
    for (const QString &ln0 : rawLines) {
        QString ln = ln0;
        const QString t0 = ln.trimmed();
        if (t0.startsWith(QLatin1Char('#'))) {
            if (depth >= 2) { bad = true; break; }
            const QString d = t0.mid(1).trimmed();
            if (d.startsWith(QLatin1String("ifndef"))) guards << QString::fromUtf8("não definido: ") + d.mid(6).trimmed();
            else if (d.startsWith(QLatin1String("ifdef"))) guards << QString::fromUtf8("definido: ") + d.mid(5).trimmed();
            else if (d.startsWith(QLatin1String("if"))) guards << d.mid(2).trimmed();
            else if (d.startsWith(QLatin1String("elif"))) { if (!guards.isEmpty()) guards.last() = d.mid(4).trimmed(); }
            else if (d.startsWith(QLatin1String("else"))) { if (!guards.isEmpty()) guards.last() = QString::fromUtf8("senão de: ") + guards.last(); }
            else if (d.startsWith(QLatin1String("endif"))) { if (!guards.isEmpty()) guards.removeLast(); }
            else { bad = true; break; }
            continue;
        }
        stripComment(ln);
        for (const QChar c : ln) {
            if (depth == 0) {
                if (c == QLatin1Char('{')) depth = 1;
            } else if (depth == 1) {
                if (c == QLatin1Char('{')) {
                    depth = 2;
                    cur.clear();
                    curGuard = guards.join(QString::fromUtf8(" e "));
                } else if (c == QLatin1Char('}')) {
                    done = true;
                    break;
                } else if (c == QLatin1Char(',') || c.isSpace()) {
                    // separadores
                } else {
                    bad = true;
                    break;
                }
            } else {
                if (c == QLatin1Char('{')) {
                    depth++;
                    cur += c;
                } else if (c == QLatin1Char('}')) {
                    if (--depth == 1) {
                        const QStringList p = evoSplitTop(cur.trimmed());
                        if (p.isEmpty() || !p.at(0).startsWith(QLatin1String("FORM_CHANGE_"))) { bad = true; break; }
                        if (p.at(0) == QLatin1String("FORM_CHANGE_TERMINATOR")) {
                            sawTerm = true;
                        } else {
                            if (sawTerm || p.size() < 2 || p.size() > 6) { bad = true; break; }
                            FormEntry fe;
                            fe.method = p.at(0);
                            fe.species = p.at(1);
                            for (int k = 2; k < p.size(); k++) fe.params << p.at(k);
                            fe.guard = curGuard;
                            t->entries << fe;
                        }
                    } else {
                        cur += c;
                    }
                } else {
                    cur += c;
                }
            }
        }
        if (bad || done) break;
        if (depth >= 2) cur += QLatin1Char(' ');
    }
    if (bad || !done || !sawTerm) {
        t->entries.clear();
        t->note = QString::fromUtf8("formato fora do padrão (macro, #if dentro de uma entrada, texto solto ou sem FORM_CHANGE_TERMINATOR).");
    }
}

// ---- etapa 3c-2: diretivas, comentarios e gravacao das tabelas de forma ----
static void formAttachExtras(FormTable *t, const QStringList &raw) {
    t->tail.clear();
    t->postTail.clear();
    t->termComment.clear();
    t->lockNote.clear();
    for (FormEntry &fe : t->entries) {
        fe.pre.clear();
        fe.comment.clear();
    }
    if (!t->note.isEmpty()) return;
    int o = -1;
    for (int i = 0; i < raw.size(); i++) {
        if (raw.at(i).trimmed().startsWith(QLatin1Char('#'))) continue;
        QString s = raw.at(i);
        stripComment(s);
        if (s.contains(QLatin1Char('{'))) { o = i; break; }
    }
    if (o < 0) { t->lockNote = QString::fromUtf8("não achei a abertura {."); return; }
    {
        QString s = raw.at(o);
        stripComment(s);
        const int b = s.indexOf(QLatin1Char('{'));
        if (!s.mid(b + 1).trimmed().isEmpty()) { t->lockNote = QString::fromUtf8("a abertura { não está sozinha na linha."); return; }
        if (o > 0 && !s.left(b).trimmed().isEmpty()) { t->lockNote = QString::fromUtf8("a abertura { está misturada com outro texto."); return; }
    }
    QStringList pending, openPre;
    QString cur;
    int depth = 1, idx = 0;
    bool closed = false;
    for (int i = o + 1; i < raw.size() && !closed; i++) {
        const QString ln = raw.at(i);
        const QString tt = ln.trimmed();
        if (depth == 1 && tt.startsWith(QLatin1Char('#'))) { pending << tt; continue; }
        if (tt.startsWith(QLatin1String("//")) || tt.contains(QLatin1String("/*"))) {
            t->lockNote = QString::fromUtf8("tem comentário solto dentro da tabela (edite no .h).");
            return;
        }
        QString s = ln, cmt;
        const int ci = s.indexOf(QLatin1String("//"));
        if (ci >= 0) { cmt = s.mid(ci + 2).trimmed(); s.truncate(ci); }
        QList<int> closedIdx;
        for (int k = 0; k < s.size(); k++) {
            const QChar c = s.at(k);
            if (depth == 1) {
                if (c == QLatin1Char('{')) {
                    depth = 2;
                    openPre = pending;
                    pending.clear();
                    cur.clear();
                } else if (c == QLatin1Char('}')) {
                    if (!closedIdx.isEmpty() || !s.left(k).trimmed().isEmpty() || s.mid(k).trimmed() != QLatin1String("};")) {
                        t->lockNote = QString::fromUtf8("o fechamento }; não está sozinho na linha.");
                        return;
                    }
                    closed = true;
                    break;
                }
            } else if (c == QLatin1Char('{')) {
                depth++;
                cur += c;
            } else if (c == QLatin1Char('}')) {
                if (--depth == 1) {
                    const QStringList p = evoSplitTop(cur.trimmed());
                    if (!p.isEmpty() && p.at(0) == QLatin1String("FORM_CHANGE_TERMINATOR")) {
                        t->tail = openPre;
                        closedIdx << -1;
                    } else {
                        if (idx < t->entries.size()) t->entries[idx].pre = openPre;
                        closedIdx << idx;
                        idx++;
                    }
                } else {
                    cur += c;
                }
            } else {
                cur += c;
            }
        }
        if (closed) break;
        if (!cmt.isEmpty()) {
            if (closedIdx.size() != 1) {
                t->lockNote = QString::fromUtf8("tem comentário em linha com várias entradas ou dentro de uma entrada.");
                return;
            }
            const int q = closedIdx.at(0);
            if (q < 0) t->termComment = cmt;
            else if (q < t->entries.size()) t->entries[q].comment = cmt;
        }
        if (depth >= 2) cur += QLatin1Char(' ');
    }
    if (!closed || idx != t->entries.size()) {
        t->lockNote = QString::fromUtf8("não consegui casar as entradas com o texto da tabela.");
        return;
    }
    t->postTail = pending;
}

bool saveFormTable(const QString &projectDir, const FormTable &oldT, const FormTable &newT, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m;
        return false;
    };
    if (newT.name.isEmpty()) return fail(QString::fromUtf8("tabela de formas sem nome. Nada foi gravado."));
    for (const FormEntry &fe : newT.entries) {
        if (!fe.method.startsWith(QLatin1String("FORM_CHANGE_")) || fe.species.trimmed().isEmpty())
            return fail(QString::fromUtf8("%1: preencha o tipo e a espécie de todas as formas. Nada foi gravado.").arg(newT.name));
        for (const QString &p : fe.params) {
            if (p.trimmed().isEmpty())
                return fail(QString::fromUtf8("%1: parâmetro vazio em %2. Nada foi gravado.").arg(newT.name, fe.method));
        }
    }
    const QString path = projectDir + QStringLiteral("/src/data/pokemon/form_change_tables.h");
    bool exists = false, crlf = false;
    const QString text = readText(path, &exists, &crlf);
    if (!exists) return fail(QString::fromUtf8("Não consegui ler %1.").arg(path));
    QStringList lines = text.split(QLatin1Char('\n'));
    const QRegularExpression headRe(QStringLiteral("^\\s*static\\s+const\\s+struct\\s+FormChange\\s+") + QRegularExpression::escape(newT.name)
                                    + QStringLiteral("\\s*\\[\\]\\s*="));
    int h = -1, cnt = 0;
    for (int i = 0; i < lines.size(); i++) {
        if (headRe.match(lines.at(i)).hasMatch()) {
            if (h < 0) h = i;
            cnt++;
        }
    }
    if (cnt != 1) return fail(QString::fromUtf8("%1: tabela achada %2x em form_change_tables.h (esperado 1). Nada foi gravado.").arg(newT.name).arg(cnt));
    int depth = 0, j = h;
    bool opened = false, found = false;
    QStringList raw;
    for (; j < lines.size(); j++) {
        raw << lines.at(j);
        if (lines.at(j).trimmed().startsWith(QLatin1Char('#'))) continue;
        QString s = lines.at(j);
        stripComment(s);
        for (const QChar c : s) {
            if (c == QLatin1Char('{')) { depth++; opened = true; }
            else if (c == QLatin1Char('}')) depth--;
        }
        if (opened && depth <= 0) { found = true; break; }
    }
    if (!found) return fail(QString::fromUtf8("%1: não achei o fim da tabela. Nada foi gravado.").arg(newT.name));
    FormTable cur;
    cur.name = newT.name;
    cur.raw = raw.join(QLatin1Char('\n'));
    parseFormTableBody(raw, &cur);
    formAttachExtras(&cur, raw);
    if (!cur.note.isEmpty() || !cur.lockNote.isEmpty())
        return fail(QString::fromUtf8("%1: a tabela no .h está fora do padrão (%2). Nada foi gravado.").arg(newT.name, cur.note.isEmpty() ? cur.lockNote : cur.note));
    if (!(cur == oldT))
        return fail(QString::fromUtf8("%1: o arquivo mudou desde que foi lido. Clique em Recarregar. Nada foi gravado.").arg(newT.name));
    int o = -1;
    for (int i = 0; i < raw.size(); i++) {
        if (raw.at(i).trimmed().startsWith(QLatin1Char('#'))) continue;
        QString s = raw.at(i);
        stripComment(s);
        if (s.contains(QLatin1Char('{'))) { o = i; break; }
    }
    if (o < 0) return fail(QString::fromUtf8("%1: não achei a abertura da tabela. Nada foi gravado.").arg(newT.name));
    const int bodyFrom = h + o + 1;
    const int bodyTo = j; // linha do fecho };
    QStringList nb;
    for (const FormEntry &fe : newT.entries) {
        for (const QString &d : fe.pre) nb << d;
        QString l = QStringLiteral("    {") + fe.method.trimmed() + QStringLiteral(", ") + fe.species.trimmed();
        for (const QString &p : fe.params) l += QStringLiteral(", ") + p.trimmed();
        l += QStringLiteral("},");
        if (!fe.comment.isEmpty()) l += QStringLiteral(" // ") + fe.comment;
        nb << l;
    }
    for (const QString &d : newT.tail) nb << d;
    QString term = QStringLiteral("    {FORM_CHANGE_TERMINATOR},");
    if (!newT.termComment.isEmpty()) term += QStringLiteral(" // ") + newT.termComment;
    nb << term;
    for (const QString &d : newT.postTail) nb << d;
    const QStringList oldBody = lines.mid(bodyFrom, bodyTo - bodyFrom);
    if (oldBody == nb) return true;
    for (int k = bodyTo - 1; k >= bodyFrom; k--) lines.removeAt(k);
    for (int k = 0; k < nb.size(); k++) lines.insert(bodyFrom + k, nb.at(k));
    QFile::remove(path + QStringLiteral(".prev"));
    QFile::copy(path, path + QStringLiteral(".prev"));
    QString outText = lines.join(QStringLiteral("\n"));
    if (crlf) outText.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)) return fail(QString::fromUtf8("Não consegui abrir %1 para gravar.").arg(path));
    out.write(outText.toUtf8());
    if (!out.commit()) return fail(QString::fromUtf8("Falha ao gravar %1.").arg(path));
    return true;
}

// ---- etapa 3d-2: criar tabela de formas para especie sem .formChangeTable ----
struct CfFile {
    QString path;
    QStringList lines;
    bool crlf = false;
    bool changed = false;
};

static QString cfCamel(const QString &id) {
    QString s;
    const QStringList parts = id.mid(8).split(QLatin1Char('_'));
    for (const QString &p : parts) {
        if (p.isEmpty()) continue;
        s += p.left(1).toUpper() + p.mid(1).toLower();
    }
    return s;
}

static bool cfFindBlock(const QStringList &lines, const QString &id, int *start, int *end) {
    const QRegularExpression startRe(QStringLiteral("^\\s*\\[") + QRegularExpression::escape(id) + QStringLiteral("\\]\\s*="));
    const QRegularExpression anyStart(QStringLiteral("^\\s*\\[SPECIES_\\w+\\]\\s*="));
    const QRegularExpression endRe(QStringLiteral("^    \\},?\\s*$"));
    int s = -1, n = 0;
    for (int i = 0; i < lines.size(); i++) {
        if (startRe.match(lines.at(i)).hasMatch()) {
            if (s < 0) s = i;
            n++;
        }
    }
    if (n != 1) return false;
    int e = -1;
    for (int i = s + 1; i < lines.size(); i++) {
        if (endRe.match(lines.at(i)).hasMatch()) { e = i; break; }
        if (anyStart.match(lines.at(i)).hasMatch()) break;
    }
    if (e < 0) return false;
    *start = s;
    *end = e;
    return true;
}

// #if abertos (de fora para dentro) na linha upTo; "#else" marca um #else/#elif aberto
static QStringList cfGuardStack(const QStringList &lines, int upTo) {
    QStringList st;
    for (int i = 0; i < upTo && i < lines.size(); i++) {
        const QString t = lines.at(i).trimmed();
        if (!t.startsWith(QLatin1Char('#'))) continue;
        const QString d = t.mid(1).trimmed();
        if (d.startsWith(QLatin1String("if"))) st << t;
        else if (d.startsWith(QLatin1String("endif"))) { if (!st.isEmpty()) st.removeLast(); }
        else if (d.startsWith(QLatin1String("else")) || d.startsWith(QLatin1String("elif"))) { if (!st.isEmpty()) st.last() = QStringLiteral("#else"); }
    }
    return st;
}

// insere um bloco no fim do #if <fam> ... #endif //<fam> do arquivo; sem esse guard, cria um no fim do arquivo
static void cfInsertInFamily(CfFile *f, const QString &fam, const QStringList &block) {
    QStringList ins;
    if (!fam.isEmpty()) {
        const QRegularExpression endRe(QStringLiteral("^\\s*#endif\\s*//\\s*") + QRegularExpression::escape(fam) + QStringLiteral("\\b"));
        int at = -1;
        for (int i = 0; i < f->lines.size(); i++) {
            if (endRe.match(f->lines.at(i)).hasMatch()) at = i;
        }
        if (at >= 0) {
            ins << QString() << block;
            for (int k = 0; k < ins.size(); k++) f->lines.insert(at + k, ins.at(k));
            f->changed = true;
            return;
        }
    }
    int n = f->lines.size();
    while (n > 0 && f->lines.at(n - 1).trimmed().isEmpty()) n--;
    if (n > 0 && f->lines.at(n - 1).trimmed().startsWith(QLatin1String("#endif")) && !f->lines.at(n - 1).contains(QLatin1String("P_FAMILY_"))) n--;
    ins << QString();
    if (!fam.isEmpty()) ins << QStringLiteral("#if ") + fam;
    ins << block;
    if (!fam.isEmpty()) ins << QStringLiteral("#endif //") + fam;
    for (int k = 0; k < ins.size(); k++) f->lines.insert(n + k, ins.at(k));
    f->changed = true;
}

// ---- criar especie nova ----
static QString nsChop(QString s) {
    while (s.endsWith(QLatin1Char('\r'))) s.chop(1);
    return s;
}

static QStringList nsSplit(const QString &t) {
    QStringList l = t.split(QLatin1Char('\n'));
    for (QString &s : l) s = nsChop(s);
    return l;
}

static int nsGuardBalance(const QStringList &l) {
    int b = 0;
    for (const QString &s : l) {
        const QString t = s.trimmed();
        if (t.startsWith(QLatin1String("#if"))) b++;
        else if (t.startsWith(QLatin1String("#endif"))) b--;
    }
    return b;
}

// fim de um campo (ate a virgula no nivel zero de parenteses/chaves); -1 se nao achar
static int nsFieldEnd(const QStringList &l, int i, int limit) {
    int depth = 0;
    for (int j = i; j <= limit && j < l.size(); j++) {
        QString t = l.at(j).trimmed();
        if (t.startsWith(QLatin1Char('#'))) continue;
        const int cm = t.indexOf(QLatin1String("//"));
        if (cm >= 0) t = t.left(cm).trimmed();
        bool inStr = false;
        for (int c = 0; c < t.size(); c++) {
            const QChar ch = t.at(c);
            if (inStr) {
                if (ch == QLatin1Char('\\')) c++;
                else if (ch == QLatin1Char('"')) inStr = false;
                continue;
            }
            if (ch == QLatin1Char('"')) inStr = true;
            else if (ch == QLatin1Char('(') || ch == QLatin1Char('{')) depth++;
            else if (ch == QLatin1Char(')') || ch == QLatin1Char('}')) depth--;
        }
        if (depth <= 0 && t.endsWith(QLatin1Char(','))) return j;
    }
    return -1;
}

static bool nsWrite(const QString &path, const QString &text) {
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(text.toUtf8());
    return f.commit();
}

bool createSpecies(const QString &projectDir, const QString &baseId, const QString &baseFile,
                   const QString &newId, const QString &newName, const QString &destFile, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m + QString::fromUtf8(" Nada foi gravado.");
        return false;
    };
    static const QRegularExpression idRe(QStringLiteral("^SPECIES_[A-Z0-9_]+$"));
    static const QRegularExpression fileRe(QStringLiteral("^src/data/pokemon/species_info/\\w+\\.h$"));
    if (!idRe.match(newId).hasMatch() || newId.size() > 60) return fail(QString::fromUtf8("ID inválido (use SPECIES_ e letras maiúsculas, números e _)."));
    if (newId == baseId) return fail(QString::fromUtf8("O ID novo precisa ser diferente da base."));
    if (newName.trimmed().isEmpty() || newName.contains(QLatin1Char('"')) || newName.contains(QLatin1Char('\\'))) return fail(QString::fromUtf8("Nome inválido."));
    if (!fileRe.match(destFile).hasMatch()) return fail(QString::fromUtf8("Arquivo de destino inválido."));

    const QString root = projectDir + QLatin1Char('/');
    const QString baseCamel = cfCamel(baseId), newCamel = cfCamel(newId);
    if (baseCamel.isEmpty() || newCamel.isEmpty()) return fail(QString::fromUtf8("Não consegui montar o nome dos símbolos."));
    const QString newDir = newId.mid(8).toLower();
    const QString newDirRel = QStringLiteral("graphics/pokemon/") + newDir;
    if (QDir(root + newDirRel).exists()) return fail(QString::fromUtf8("A pasta %1 já existe.").arg(newDirRel));

    auto eolOf = [](bool crlf, const QString &t) { return (crlf || t.contains(QLatin1String("\r\n"))) ? QStringLiteral("\r\n") : QStringLiteral("\n"); };

    // species.h
    bool ex = false, crlfS = false;
    const QString spPath = root + QStringLiteral("include/constants/species.h");
    const QString spText = readText(spPath, &ex, &crlfS);
    if (!ex) return fail(QString::fromUtf8("Não consegui ler species.h."));
    QStringList spl = nsSplit(spText);
    const QRegularExpression existRe(QStringLiteral("\\b") + QRegularExpression::escape(newId) + QStringLiteral("\\b"));
    static const QRegularExpression endRe(QStringLiteral("^(\\s*)SPECIES_CUSTOM_END\\s*,\\s*(//.*)?$"));
    int endIdx = -1, endCnt = 0;
    QString endIndent;
    for (int i = 0; i < spl.size(); i++) {
        if (existRe.match(spl.at(i)).hasMatch()) return fail(QString::fromUtf8("%1 já existe em species.h.").arg(newId));
        const QRegularExpressionMatch m = endRe.match(spl.at(i));
        if (m.hasMatch()) { endIdx = i; endCnt++; endIndent = m.captured(1); }
    }
    if (endCnt != 1) return fail(QString::fromUtf8("Não achei (ou achei mais de um) SPECIES_CUSTOM_END em species.h."));
    spl.insert(endIdx, endIndent + newId + QLatin1Char(','));

    // arquivos de especies
    bool ex2 = false, crlfD = false;
    const QString destPath = root + destFile;
    const QString destText = readText(destPath, &ex2, &crlfD);
    if (!ex2) return fail(QString::fromUtf8("Não consegui ler %1.").arg(destFile));
    QStringList dl = nsSplit(destText);
    if (nsGuardBalance(dl) != 0) return fail(QString::fromUtf8("%1 tem #if/#endif desbalanceados; não dá para anexar no fim.").arg(destFile));
    for (const QString &l : dl) {
        if (l.contains(QLatin1Char('[') + newId + QLatin1Char(']'))) return fail(QString::fromUtf8("%1 já tem um bloco de %2.").arg(destFile, newId));
    }
    QStringList bl;
    if (baseFile == destFile) {
        bl = dl;
    } else {
        bool ex3 = false;
        const QString bt = readText(root + baseFile, &ex3);
        if (!ex3) return fail(QString::fromUtf8("Não consegui ler %1.").arg(baseFile));
        bl = nsSplit(bt);
    }
    int bs = 0, be = 0;
    if (!cfFindBlock(bl, baseId, &bs, &be)) return fail(QString::fromUtf8("%1: não achei o bloco da base.").arg(baseId));
    if (!bl.at(bs).contains(QLatin1Char('[') + baseId + QLatin1Char(']')) || !bl.at(be).trimmed().startsWith(QLatin1Char('}')))
        return fail(QString::fromUtf8("O bloco de %1 tem formato inesperado; escolha outra base.").arg(baseId));

    static const QRegularExpression nameRe(QStringLiteral("^(\\s*\\.speciesName\\s*=\\s*_\\(\\s*)\"((?:[^\"\\\\]|\\\\.)*)\"(\\s*\\)\\s*,.*)$"));
    static const QRegularExpression dexRe(QStringLiteral("^(\\s*\\.natDexNum\\s*=\\s*)[^,]+(,.*)$"));
    static const QRegularExpression dropRe(QStringLiteral("^\\s*\\.(evolutions|formSpeciesIdTable|formChangeTable)\\s*="));
    const QRegularExpression symRe(QStringLiteral("\\b(gMon(?:FrontPic|BackPic|Palette|ShinyPalette|Icon))_") + QRegularExpression::escape(baseCamel) + QStringLiteral("\\b"));
    QStringList nb;
    bool nameDone = false;
    for (int i = bs; i <= be; i++) {
        QString ln = bl.at(i);
        if (i == bs) {
            ln.replace(QLatin1Char('[') + baseId + QLatin1Char(']'), QLatin1Char('[') + newId + QLatin1Char(']'));
            nb << ln;
            continue;
        }
        if (dropRe.match(ln).hasMatch()) {
            const int e2 = nsFieldEnd(bl, i, be - 1);
            if (e2 < 0) return fail(QString::fromUtf8("Não consegui delimitar um campo de %1; escolha outra base.").arg(baseId));
            i = e2;
            continue;
        }
        QRegularExpressionMatch m = nameRe.match(ln);
        if (m.hasMatch()) {
            ln = m.captured(1) + QLatin1Char('"') + newName + QLatin1Char('"') + m.captured(3);
            nameDone = true;
        } else {
            m = dexRe.match(ln);
            if (m.hasMatch()) ln = m.captured(1) + QStringLiteral("NATIONAL_DEX_NONE") + m.captured(2);
        }
        ln.replace(symRe, QStringLiteral("\\1_") + newCamel);
        nb << ln;
    }
    if (!nameDone) return fail(QString::fromUtf8("%1 não tem .speciesName = _(\"...\"); escolha outra base.").arg(baseId));
    if (nsGuardBalance(nb) != 0) return fail(QString::fromUtf8("O bloco de %1 tem #if que atravessam campos removidos; escolha outra base.").arg(baseId));

    // graficos
    bool ex4 = false, crlfG = false;
    const QString gfxPath = root + QStringLiteral("src/data/graphics/pokemon.h");
    const QString gfxText = readText(gfxPath, &ex4, &crlfG);
    if (!ex4) return fail(QString::fromUtf8("Não consegui ler src/data/graphics/pokemon.h."));
    if (gfxText.contains(QLatin1Char('_') + newCamel + QLatin1String("[]"))) return fail(QString::fromUtf8("Já existem gráficos com o nome %1 em pokemon.h.").arg(newCamel));
    const QRegularExpression gRe(QStringLiteral("^\\s*const\\s+\\w+\\s+(gMon(?:FrontPic|BackPic|Palette|ShinyPalette|Icon))_") + QRegularExpression::escape(baseCamel)
                                 + QStringLiteral("\\s*\\[\\s*\\]\\s*=\\s*INC\\w+\\(\\s*\"([^\"]+)\""));
    QMap<QString, QString> gLine, gPath;
    for (const QString &l : nsSplit(gfxText)) {
        const QRegularExpressionMatch m = gRe.match(l);
        if (!m.hasMatch()) continue;
        const QString pre = m.captured(1), path = m.captured(2);
        if (path.contains(QLatin1String("_gba")) || gLine.contains(pre)) continue;
        gLine.insert(pre, l.trimmed());
        gPath.insert(pre, path);
    }
    if (!gLine.contains(QStringLiteral("gMonFrontPic")) || !gLine.contains(QStringLiteral("gMonBackPic")))
        return fail(QString::fromUtf8("Não achei os gráficos de frente e de costas de %1 em pokemon.h.").arg(baseId));
    QStringList newGfx;
    QList<QPair<QString, QString>> copies;   // origem, destino (absolutos)
    QSet<QString> used;
    for (auto it = gLine.constBegin(); it != gLine.constEnd(); ++it) {
        const QString src = gPath.value(it.key());
        const QString fn = src.mid(src.lastIndexOf(QLatin1Char('/')) + 1);
        if (used.contains(fn)) return fail(QString::fromUtf8("Dois gráficos da base têm o mesmo nome de arquivo (%1).").arg(fn));
        used.insert(fn);
        if (!QFile::exists(root + src)) return fail(QString::fromUtf8("O arquivo %1 não existe.").arg(src));
        const QString dstRel = newDirRel + QLatin1Char('/') + fn;
        QString nl = it.value();
        nl.replace(QLatin1Char('_') + baseCamel + QLatin1Char('['), QLatin1Char('_') + newCamel + QLatin1Char('['));
        nl.replace(src, dstRel);
        newGfx << nl;
        copies << qMakePair(root + src, root + dstRel);
    }

    // montar os textos
    QStringList fam = dl;
    while (!fam.isEmpty() && fam.last().trimmed().isEmpty()) fam.removeLast();
    fam << QString();
    fam << nb;
    fam << QString();
    QStringList gl = nsSplit(gfxText);
    while (!gl.isEmpty() && gl.last().trimmed().isEmpty()) gl.removeLast();
    gl << QString();
    gl << QStringLiteral("// editor: nova espécie ") + newId;
    gl << newGfx;
    gl << QString();
    const QString spOut = spl.join(eolOf(crlfS, spText));
    const QString famOut = fam.join(eolOf(crlfD, destText));
    const QString gfxOut = gl.join(eolOf(crlfG, gfxText));

    // copiar graficos
    QDir().mkpath(root + newDirRel);
    for (const auto &c : copies) {
        if (!QFile::copy(c.first, c.second)) {
            QDir(root + newDirRel).removeRecursively();
            return fail(QString::fromUtf8("Não consegui copiar %1.").arg(c.first));
        }
    }
    // gravar com .prev e desfazer se algo falhar
    struct W { QString path, text; };
    const QList<W> ws = { W{spPath, spOut}, W{destPath, famOut}, W{gfxPath, gfxOut} };
    for (const W &w : ws) {
        QFile::remove(w.path + QStringLiteral(".prev"));
        QFile::copy(w.path, w.path + QStringLiteral(".prev"));
    }
    for (int i = 0; i < ws.size(); i++) {
        if (nsWrite(ws.at(i).path, ws.at(i).text)) continue;
        for (int k = 0; k < i; k++) {
            QFile::remove(ws.at(k).path);
            QFile::copy(ws.at(k).path + QStringLiteral(".prev"), ws.at(k).path);
        }
        QDir(root + newDirRel).removeRecursively();
        return fail(QString::fromUtf8("Falha ao gravar %1 (alterações desfeitas).").arg(ws.at(i).path));
    }
    return true;
}

bool createFormTable(const QString &projectDir, const QString &baseId, const QString &baseFile,
                     const QString &destId, const QString &destFile, const QString &method,
                     const QStringList &params, bool forceTemp, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m + QString::fromUtf8(" Nada foi gravado.");
        return false;
    };
    if (baseId == destId) return fail(QString::fromUtf8("A espécie de destino precisa ser diferente da base."));
    if (!method.startsWith(QLatin1String("FORM_CHANGE_"))) return fail(QString::fromUtf8("Tipo de forma inválido."));
    for (const QString &p : params) {
        if (p.trimmed().isEmpty()) return fail(QString::fromUtf8("Parâmetro vazio."));
    }

    QMap<QString, CfFile> files;
    auto load = [&](const QString &rel) -> CfFile * {
        const QString path = projectDir + QLatin1Char('/') + rel;
        if (!files.contains(path)) {
            bool ex = false, crlf = false;
            const QString text = readText(path, &ex, &crlf);
            if (!ex) return nullptr;
            CfFile f;
            f.path = path;
            f.lines = text.split(QLatin1Char('\n'));
            f.crlf = crlf;
            files.insert(path, f);
        }
        return &files[path];
    };
    CfFile *bf = load(baseFile);
    CfFile *df = load(destFile);
    CfFile *ct = load(QStringLiteral("src/data/pokemon/form_change_tables.h"));
    CfFile *st = load(QStringLiteral("src/data/pokemon/form_species_tables.h"));
    if (!bf || !df || !ct || !st) return fail(QString::fromUtf8("Não consegui ler um dos arquivos (espécies, form_change_tables.h ou form_species_tables.h)."));

    int bs = 0, be = 0, ds = 0, de = 0;
    if (!cfFindBlock(bf->lines, baseId, &bs, &be)) return fail(QString::fromUtf8("%1: não achei o bloco da espécie base.").arg(baseId));
    if (!cfFindBlock(df->lines, destId, &ds, &de)) return fail(QString::fromUtf8("%1: não achei o bloco da espécie de destino.").arg(destId));

    for (int i = bs; i <= be; i++) {
        if (bf->lines.at(i).contains(QLatin1String("formChangeTable")))
            return fail(QString::fromUtf8("%1 já tem .formChangeTable (ou vem de macro).").arg(baseId));
    }
    for (int i = ds; i <= de; i++) {
        if (df->lines.at(i).contains(QLatin1String("formChangeTable")))
            return fail(QString::fromUtf8("%1 já tem .formChangeTable. Use a tabela dela.").arg(destId));
    }

    // lista da familia (.formSpeciesIdTable)
    static const QRegularExpression fsRe(QStringLiteral("^\\s*\\.formSpeciesIdTable\\s*=\\s*(s\\w+FormSpeciesIdTable)\\s*,"));
    auto findList = [&](const QStringList &L, int a, int b, QString *name) -> bool {
        int mentions = 0, matches = 0;
        for (int i = a; i <= b; i++) {
            if (L.at(i).contains(QLatin1String("formSpeciesIdTable"))) mentions++;
            const QRegularExpressionMatch m = fsRe.match(L.at(i));
            if (m.hasMatch()) { matches++; *name = m.captured(1); }
        }
        return mentions == matches;
    };
    QString bName, dName;
    if (!findList(bf->lines, bs, be, &bName)) return fail(QString::fromUtf8("%1: .formSpeciesIdTable fora do padrão.").arg(baseId));
    if (!findList(df->lines, ds, de, &dName)) return fail(QString::fromUtf8("%1: .formSpeciesIdTable fora do padrão.").arg(destId));
    if (!bName.isEmpty() && !dName.isEmpty() && bName != dName)
        return fail(QString::fromUtf8("Base e destino já usam listas de família diferentes (%1 e %2).").arg(bName, dName));
    QString listName = !bName.isEmpty() ? bName : dName;
    const bool newList = listName.isEmpty();

    const QString camel = cfCamel(baseId);
    const QString tableName = QStringLiteral("s") + camel + QStringLiteral("FormChangeTable");
    if (newList) listName = QStringLiteral("s") + camel + QStringLiteral("FormSpeciesIdTable");
    for (const QString &l : ct->lines) {
        if (l.contains(tableName + QStringLiteral("[]"))) return fail(QString::fromUtf8("A tabela %1 já existe em form_change_tables.h.").arg(tableName));
    }
    if (newList) {
        for (const QString &l : st->lines) {
            if (l.contains(listName + QStringLiteral("[]"))) return fail(QString::fromUtf8("A lista %1 já existe em form_species_tables.h.").arg(listName));
        }
    }

    // guards: familia da base e #if proprios do destino
    const QStringList bst = cfGuardStack(bf->lines, bs);
    const QStringList dst = cfGuardStack(df->lines, ds);
    if (bst.contains(QStringLiteral("#else")) || dst.contains(QStringLiteral("#else")))
        return fail(QString::fromUtf8("Uma das espécies está dentro de #else/#elif; faça isso no .h."));
    static const QRegularExpression famRe(QStringLiteral("^#\\s*if\\s+(P_FAMILY_\\w+)\\s*$"));
    QString fam;
    for (const QString &g : bst) {
        const QRegularExpressionMatch m = famRe.match(g);
        if (m.hasMatch()) fam = m.captured(1);
    }
    QStringList dGuards;
    for (const QString &g : dst) {
        if (famRe.match(g).hasMatch() || bst.contains(g)) continue;
        dGuards << g;
    }

    // destino temporario (Mega, Primal, Ultra, Gigantamax) => cria as regras de volta
    bool temp = forceTemp;
    static const QRegularExpression tmpRe(QStringLiteral("^\\s*\\.is(MegaEvolution|PrimalReversion|UltraBurst|Gigantamax)\\s*=\\s*TRUE"));
    for (int i = ds; i <= de; i++) {
        if (tmpRe.match(df->lines.at(i)).hasMatch()) temp = true;
    }

    // 1) tabela de mudancas
    QStringList tbl;
    tbl << QStringLiteral("static const struct FormChange ") + tableName + QStringLiteral("[] =");
    tbl << QStringLiteral("{");
    for (const QString &g : dGuards) tbl << g;
    QString el = QStringLiteral("    {") + method + QStringLiteral(", ") + destId;
    for (const QString &p : params) el += QStringLiteral(", ") + p.trimmed();
    el += QStringLiteral("},");
    tbl << el;
    for (int k = 0; k < dGuards.size(); k++) tbl << QStringLiteral("#endif");
    if (temp) {
        tbl << QStringLiteral("    {FORM_CHANGE_FAINT, ") + baseId + QStringLiteral("},");
        tbl << QStringLiteral("    {FORM_CHANGE_END_BATTLE, ") + baseId + QStringLiteral("},");
    }
    tbl << QStringLiteral("    {FORM_CHANGE_TERMINATOR},");
    tbl << QStringLiteral("};");
    cfInsertInFamily(ct, fam, tbl);

    // 2) lista da familia
    if (newList) {
        QStringList lst;
        lst << QStringLiteral("static const u16 ") + listName + QStringLiteral("[] = {");
        lst << QStringLiteral("    ") + baseId + QStringLiteral(",");
        for (const QString &g : dGuards) lst << g;
        lst << QStringLiteral("    ") + destId + QStringLiteral(",");
        for (int k = 0; k < dGuards.size(); k++) lst << QStringLiteral("#endif");
        lst << QStringLiteral("    FORM_SPECIES_END,");
        lst << QStringLiteral("};");
        cfInsertInFamily(st, fam, lst);
    } else {
        int a = -1;
        for (int i = 0; i < st->lines.size(); i++) {
            if (st->lines.at(i).contains(QStringLiteral("u16 ") + listName + QStringLiteral("[]"))) { a = i; break; }
        }
        if (a < 0) return fail(QString::fromUtf8("Não achei a lista %1 em form_species_tables.h.").arg(listName));
        int endIdx = -1;
        for (int i = a; i < st->lines.size(); i++) {
            if (st->lines.at(i).contains(QLatin1String("FORM_SPECIES_END"))) { endIdx = i; break; }
        }
        if (endIdx < 0) return fail(QString::fromUtf8("Lista %1 sem FORM_SPECIES_END.").arg(listName));
        const QRegularExpression inRe(QStringLiteral("\\b") + QRegularExpression::escape(destId) + QStringLiteral("\\b"));
        bool already = false;
        for (int i = a; i < endIdx; i++) {
            if (inRe.match(st->lines.at(i)).hasMatch()) already = true;
        }
        if (!already) {
            QStringList add;
            for (const QString &g : dGuards) add << g;
            add << QStringLiteral("    ") + destId + QStringLiteral(",");
            for (int k = 0; k < dGuards.size(); k++) add << QStringLiteral("#endif");
            for (int k = 0; k < add.size(); k++) st->lines.insert(endIdx + k, add.at(k));
            st->changed = true;
        }
    }

    // 3) linhas nos blocos das especies (de tras para frente, por causa do mesmo arquivo)
    struct Ins { CfFile *f; int at; QStringList ls; };
    QList<Ins> ins;
    auto indentFor = [](const QStringList &L, int a, int b) -> QString {
        static const QRegularExpression re(QStringLiteral("^(\\s*)\\.levelUpLearnset\\s*="));
        for (int i = a; i <= b; i++) {
            const QRegularExpressionMatch m = re.match(L.at(i));
            if (m.hasMatch()) return m.captured(1);
        }
        return QStringLiteral("        ");
    };
    {
        const QString ind = indentFor(bf->lines, bs, be);
        QStringList ls;
        if (bName.isEmpty()) ls << ind + QStringLiteral(".formSpeciesIdTable = ") + listName + QStringLiteral(",");
        ls << ind + QStringLiteral(".formChangeTable = ") + tableName + QStringLiteral(",");
        ins << Ins{bf, be, ls};
    }
    {
        const QString ind = indentFor(df->lines, ds, de);
        QStringList ls;
        if (dName.isEmpty()) ls << ind + QStringLiteral(".formSpeciesIdTable = ") + listName + QStringLiteral(",");
        ls << ind + QStringLiteral(".formChangeTable = ") + tableName + QStringLiteral(",");
        ins << Ins{df, de, ls};
    }
    std::sort(ins.begin(), ins.end(), [](const Ins &a, const Ins &b) { return a.at > b.at; });
    for (const Ins &x : ins) {
        for (int k = 0; k < x.ls.size(); k++) x.f->lines.insert(x.at + k, x.ls.at(k));
        x.f->changed = true;
    }

    // gravacao: abre tudo antes de confirmar
    QList<QSaveFile *> outs;
    for (auto it = files.begin(); it != files.end(); ++it) {
        CfFile &f = it.value();
        if (!f.changed) continue;
        auto *o = new QSaveFile(f.path);
        outs << o;
        QString outText = f.lines.join(QStringLiteral("\n"));
        if (f.crlf) outText.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));
        if (!o->open(QIODevice::WriteOnly)) {
            qDeleteAll(outs);
            return fail(QString::fromUtf8("Não consegui abrir %1 para gravar.").arg(f.path));
        }
        o->write(outText.toUtf8());
    }
    for (auto it = files.begin(); it != files.end(); ++it) {
        if (!it.value().changed) continue;
        QFile::remove(it.value().path + QStringLiteral(".prev"));
        QFile::copy(it.value().path, it.value().path + QStringLiteral(".prev"));
    }
    for (QSaveFile *o : outs) {
        if (!o->commit()) {
            if (err) *err = QString::fromUtf8("Falha ao gravar %1. Pode ter gravado parte dos arquivos; restaure pelos .prev.").arg(o->fileName());
            qDeleteAll(outs);
            return false;
        }
    }
    qDeleteAll(outs);
    return true;
}

// ---- etapa 4a: Dex Nacional (.natDexNum) ----
// ---- etapa 4b: Dex Regional de Hoenn (somente leitura) ----
static int cfgEval(const QString &name, const QMap<QString, QString> &defs, const QSet<QString> &multi, int depth, bool *unc) {
    const QString n = name.trimmed();
    if (n == QLatin1String("TRUE")) return 1;
    if (n == QLatin1String("FALSE")) return 0;
    bool isNum = false;
    const int num = n.toInt(&isNum);
    if (isNum) return num != 0 ? 1 : 0;
    if (depth > 8 || !defs.contains(n)) { *unc = true; return 0; }
    if (multi.contains(n)) *unc = true;
    return cfgEval(defs.value(n), defs, multi, depth + 1, unc);
}

QMap<QString, int> hoennDexMap(const QString &projectDir, bool *uncertain) {
    QMap<QString, int> out;
    bool unc = false;
    if (uncertain) *uncertain = false;
    bool ok = false;
    const QString text = readText(projectDir + QStringLiteral("/include/constants/pokedex.h"), &ok);
    if (!ok) return out;

    QMap<QString, QString> defs;
    QSet<QString> multi;
    static const QRegularExpression defRe(QStringLiteral("^\\s*#\\s*define\\s+(\\w+)\\s+(\\w+)\\s*(?://.*)?$"));
    const QStringList cfgFiles = QDir(projectDir + QStringLiteral("/include/config")).entryList(QStringList() << QStringLiteral("*.h"), QDir::Files);
    for (const QString &fn : cfgFiles) {
        if (fn == QLatin1String("test.h")) continue;
        bool ok2 = false;
        const QString t2 = readText(projectDir + QStringLiteral("/include/config/") + fn, &ok2);
        if (!ok2) continue;
        const QStringList ls2 = t2.split(QLatin1Char('\n'));
        for (const QString &l : ls2) {
            const QRegularExpressionMatch m = defRe.match(l);
            if (!m.hasMatch()) continue;
            if (defs.contains(m.captured(1))) multi.insert(m.captured(1));
            else defs.insert(m.captured(1), m.captured(2));
        }
    }
    const bool newEvos = cfgEval(QStringLiteral("P_NEW_EVOS_IN_REGIONAL_DEX"), defs, multi, 0, &unc) != 0;

    const QStringList ls = text.split(QLatin1Char('\n'));
    int start = -1;
    for (int i = 0; i < ls.size(); i++) {
        if (ls.at(i).contains(QLatin1String("#define FOREACH_SPECIES_IN_HOENN_DEX_ORDER(F)"))) { start = i; break; }
    }
    if (start < 0) return out;
    static const QRegularExpression fRe(QStringLiteral("\\bF\\((\\w+)\\)"));
    static const QRegularExpression ifRe(QStringLiteral("HOENN_DEX_IF\\(\\s*(\\w+)\\s*,"));
    int n = 0;
    for (int i = start + 1; i < ls.size(); i++) {
        const QString l = ls.at(i);
        const bool cont = l.trimmed().endsWith(QLatin1Char('\\'));
        const QRegularExpressionMatch fm = fRe.match(l);
        if (fm.hasMatch()) {
            bool on = true;
            const QRegularExpressionMatch im = ifRe.match(l);
            if (im.hasMatch()) on = newEvos && cfgEval(im.captured(1), defs, multi, 0, &unc) != 0;
            if (on) out.insert(QStringLiteral("NATIONAL_DEX_") + fm.captured(1), ++n);
        }
        if (!cont) break;
    }
    if (uncertain) *uncertain = unc;
    return out;
}

// ---- etapa 4c: golpes por nivel (src/data/pokemon/level_up_learnsets/gen_9.h) ----
// retorna false se a tabela nao for achada exatamente 1x; lockNote preenchido = fora do padrao (endIdx = -1)
static bool lvlParse(const QStringList &lines, const QString &name, int *h, int *endIdx, LvlTable *t) {
    const QRegularExpression headRe(QStringLiteral("^\\s*static\\s+const\\s+struct\\s+LevelUpMove\\s+") + QRegularExpression::escape(name)
                                    + QStringLiteral("\\s*\\[\\]\\s*=\\s*\\{\\s*$"));
    int hh = -1, cnt = 0;
    for (int i = 0; i < lines.size(); i++) {
        if (headRe.match(lines.at(i)).hasMatch()) {
            if (hh < 0) hh = i;
            cnt++;
        }
    }
    if (cnt != 1) return false;
    t->name = name;
    t->moves.clear();
    t->lockNote.clear();
    *h = hh;
    *endIdx = -1;
    static const QRegularExpression mvRe(QStringLiteral("^LEVEL_UP_MOVE\\(\\s*(\\d+)\\s*,\\s*(MOVE_\\w+)\\s*\\)\\s*,?$"));
    bool sawEnd = false;
    for (int j = hh + 1; j < lines.size(); j++) {
        const QString s = lines.at(j).trimmed();
        if (s == QLatin1String("};")) {
            if (t->lockNote.isEmpty()) *endIdx = j;
            else t->moves.clear();
            return true;
        }
        if (s.isEmpty() || !t->lockNote.isEmpty()) continue;
        if (s == QLatin1String("LEVEL_UP_END") || s == QLatin1String("LEVEL_UP_END,")) { sawEnd = true; continue; }
        const QRegularExpressionMatch m = mvRe.match(s);
        if (!m.hasMatch()) {
            t->lockNote = QString::fromUtf8("linha fora do padrão na tabela (comentário, #if ou macro): %1").arg(s.left(50));
            continue;
        }
        if (sawEnd) { t->lockNote = QString::fromUtf8("há golpes depois do LEVEL_UP_END."); continue; }
        LvlMove mv;
        mv.level = m.captured(1).toInt();
        mv.move = m.captured(2);
        t->moves << mv;
    }
    t->lockNote = QString::fromUtf8("não achei o fim da tabela (};).");
    t->moves.clear();
    return true;
}

void loadLevelTable(const QString &projectDir, const QString &id, const QString &file, LvlTable *out) {
    *out = LvlTable();
    auto lock = [out](const QString &m) { out->lockNote = m; };
    bool ex = false;
    const QString cfg = readText(projectDir + QStringLiteral("/include/config/pokemon.h"), &ex);
    if (ex) {
        static const QRegularExpression cfgRe(QStringLiteral("^\\s*#\\s*define\\s+P_LVL_UP_LEARNSETS\\s+(\\w+)"), QRegularExpression::MultilineOption);
        const QRegularExpressionMatch cm = cfgRe.match(cfg);
        if (cm.hasMatch() && cm.captured(1) != QLatin1String("GEN_LATEST") && cm.captured(1) != QLatin1String("GEN_9")) {
            lock(QString::fromUtf8("o projeto usa P_LVL_UP_LEARNSETS = %1; o editor só grava o gen_9.h.").arg(cm.captured(1)));
            return;
        }
    }
    ex = false;
    const QString sp = readText(projectDir + QLatin1Char('/') + file, &ex);
    if (!ex) { lock(QString::fromUtf8("não consegui ler %1.").arg(file)); return; }
    const QStringList sl = sp.split(QLatin1Char('\n'));
    int s = 0, e = 0;
    if (!cfFindBlock(sl, id, &s, &e)) { lock(QString::fromUtf8("não achei o bloco da espécie.")); return; }
    static const QRegularExpression ltRe(QStringLiteral("^\\s*\\.levelUpLearnset\\s*=\\s*(s\\w+LevelUpLearnset)\\s*,"));
    QString name;
    int mentions = 0, matches = 0;
    for (int i = s; i <= e; i++) {
        if (sl.at(i).contains(QLatin1String("levelUpLearnset"))) mentions++;
        const QRegularExpressionMatch m = ltRe.match(sl.at(i));
        if (m.hasMatch()) { matches++; name = m.captured(1); }
    }
    if (matches != 1 || mentions != 1) { lock(QString::fromUtf8("a espécie não tem um .levelUpLearnset simples (ou vem de macro).")); return; }
    ex = false;
    const QString gt = readText(projectDir + QStringLiteral("/src/data/pokemon/level_up_learnsets/gen_9.h"), &ex);
    if (!ex) { lock(QString::fromUtf8("não consegui ler level_up_learnsets/gen_9.h.")); return; }
    const QStringList gl = gt.split(QLatin1Char('\n'));
    int h = 0, end = 0;
    LvlTable t;
    if (!lvlParse(gl, name, &h, &end, &t)) {
        out->name = name;
        lock(QString::fromUtf8("a tabela %1 não foi achada (ou aparece mais de uma vez) no gen_9.h.").arg(name));
        return;
    }
    *out = t;
}

bool saveLevelTable(const QString &projectDir, const LvlTable &oldT, const LvlTable &newT, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m + QString::fromUtf8(" Nada foi gravado.");
        return false;
    };
    if (newT.name.isEmpty() || oldT.name != newT.name) return fail(QString::fromUtf8("Tabela de golpes por nível sem nome."));
    for (const LvlMove &m : newT.moves) {
        if (!m.move.startsWith(QLatin1String("MOVE_"))) return fail(QString::fromUtf8("%1: escolha um golpe em todas as linhas.").arg(newT.name));
        if (m.level < 0 || m.level > 100) return fail(QString::fromUtf8("%1: nível fora de 0 a 100.").arg(newT.name));
    }
    const QString path = projectDir + QStringLiteral("/src/data/pokemon/level_up_learnsets/gen_9.h");
    bool exists = false, crlf = false;
    const QString text = readText(path, &exists, &crlf);
    if (!exists) return fail(QString::fromUtf8("Não consegui ler %1.").arg(path));
    QStringList lines = text.split(QLatin1Char('\n'));
    int h = 0, end = 0;
    LvlTable cur;
    if (!lvlParse(lines, newT.name, &h, &end, &cur)) return fail(QString::fromUtf8("%1: tabela não achada (ou repetida) no gen_9.h.").arg(newT.name));
    if (!cur.lockNote.isEmpty() || end < 0) return fail(QString::fromUtf8("%1: a tabela no .h está fora do padrão (%2).").arg(newT.name, cur.lockNote));
    if (!(cur == oldT)) return fail(QString::fromUtf8("%1: o arquivo mudou desde que foi lido. Clique em Recarregar.").arg(newT.name));
    QList<LvlMove> sorted = newT.moves;
    std::stable_sort(sorted.begin(), sorted.end(), [](const LvlMove &a, const LvlMove &b) { return a.level < b.level; });
    QStringList nb;
    for (const LvlMove &m : sorted)
        nb << QStringLiteral("    LEVEL_UP_MOVE(") + QString::number(m.level).rightJustified(2, QLatin1Char(' ')) + QStringLiteral(", ") + m.move + QStringLiteral("),");
    nb << QStringLiteral("    LEVEL_UP_END");
    const QStringList oldBody = lines.mid(h + 1, end - h - 1);
    if (oldBody == nb) return true;
    for (int k = end - 1; k >= h + 1; k--) lines.removeAt(k);
    for (int k = 0; k < nb.size(); k++) lines.insert(h + 1 + k, nb.at(k));
    QFile::remove(path + QStringLiteral(".prev"));
    QFile::copy(path, path + QStringLiteral(".prev"));
    QString outText = lines.join(QStringLiteral("\n"));
    if (crlf) outText.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)) return fail(QString::fromUtf8("Não consegui abrir %1 para gravar.").arg(path));
    out.write(outText.toUtf8());
    if (!out.commit()) return fail(QString::fromUtf8("Falha ao gravar %1.").arg(path));
    return true;
}

// ---- etapa 4d: compatibilidade de TM/Tutor ----
static QString tmCustomPath(const QString &projectDir) {
    return projectDir + QStringLiteral("/tools/learnset_helpers/porymoves_files/custom_editor.json");
}

static bool tmReadCustom(const QString &projectDir, const QString &key, QStringList *out, QString *err) {
    out->clear();
    bool ex = false;
    const QString t = readText(tmCustomPath(projectDir), &ex);
    if (!ex) return true;
    QJsonParseError pe;
    const QJsonDocument d = QJsonDocument::fromJson(t.toUtf8(), &pe);
    if (pe.error != QJsonParseError::NoError || !d.isObject()) {
        if (err) *err = QString::fromUtf8("porymoves_files/custom_editor.json está inválido.");
        return false;
    }
    const QJsonArray a = d.object().value(key).toObject().value(QStringLiteral("TMMoves")).toArray();
    for (const QJsonValue &v : a) out->append(v.toString());
    return true;
}

QStringList tmCandidates(const QString &projectDir) {
    QStringList out;
    bool ok = false;
    const QString t = readText(projectDir + QStringLiteral("/include/constants/tms_hms.h"), &ok);
    if (ok) {
        static const QRegularExpression re(QStringLiteral("\\bF\\((\\w+)\\)"));
        QRegularExpressionMatchIterator it = re.globalMatch(t);
        while (it.hasNext()) out << QStringLiteral("MOVE_") + it.next().captured(1);
    }
    bool ok2 = false;
    const QString tj = readText(projectDir + QStringLiteral("/tools/learnset_helpers/build/all_tutors.json"), &ok2);
    if (ok2) {
        const QJsonArray a = QJsonDocument::fromJson(tj.toUtf8()).array();
        for (const QJsonValue &v : a) out << v.toString();
    }
    bool ok3 = false;
    const QString sj = readText(projectDir + QStringLiteral("/src/data/pokemon/special_movesets.json"), &ok3);
    if (ok3) {
        const QJsonArray a = QJsonDocument::fromJson(sj.toUtf8()).object().value(QStringLiteral("extraTutors")).toArray();
        for (const QJsonValue &v : a) out << v.toString();
    }
    QStringList clean;
    for (const QString &m : out) {
        if (m.startsWith(QLatin1String("MOVE_")) && !clean.contains(m)) clean << m;
    }
    clean.sort();
    return clean;
}

void loadTmTable(const QString &projectDir, const QString &id, const QString &file, TmTable *out) {
    *out = TmTable();
    auto lock = [out](const QString &m) { out->lockNote = m; };
    bool ex = false;
    const QString cfg = readText(projectDir + QStringLiteral("/include/config/pokemon.h"), &ex);
    if (ex) {
        static const QRegularExpression cfgRe(QStringLiteral("^\\s*#\\s*define\\s+P_LEARNSET_HELPER_TEACHABLE\\s+(\\w+)"), QRegularExpression::MultilineOption);
        const QRegularExpressionMatch cm = cfgRe.match(cfg);
        if (cm.hasMatch() && cm.captured(1) != QLatin1String("TRUE") && cm.captured(1) != QLatin1String("1")) {
            lock(QString::fromUtf8("P_LEARNSET_HELPER_TEACHABLE não está TRUE; o editor só mexe na lista gerada pelo script."));
            return;
        }
    }
    ex = false;
    const QString sp = readText(projectDir + QLatin1Char('/') + file, &ex);
    if (!ex) { lock(QString::fromUtf8("não consegui ler %1.").arg(file)); return; }
    const QStringList sl = sp.split(QLatin1Char('\n'));
    int s = 0, e = 0;
    if (!cfFindBlock(sl, id, &s, &e)) { lock(QString::fromUtf8("não achei o bloco da espécie.")); return; }
    static const QRegularExpression tlRe(QStringLiteral("^\\s*\\.teachableLearnset\\s*=\\s*(s\\w+TeachableLearnset)\\s*,"));
    static const QRegularExpression ttRe(QStringLiteral("^\\s*\\.teachingType\\s*=\\s*(\\w+)"));
    QString name, ttype;
    int mentions = 0, matches = 0;
    for (int i = s; i <= e; i++) {
        if (sl.at(i).contains(QLatin1String("teachableLearnset"))) mentions++;
        const QRegularExpressionMatch m = tlRe.match(sl.at(i));
        if (m.hasMatch()) { matches++; name = m.captured(1); }
        const QRegularExpressionMatch m2 = ttRe.match(sl.at(i));
        if (m2.hasMatch()) ttype = m2.captured(1);
    }
    if (matches != 1 || mentions != 1) { lock(QString::fromUtf8("a espécie não tem um .teachableLearnset simples (ou vem de macro).")); return; }
    static const QRegularExpression nameRe(QStringLiteral("^s(\\w+)TeachableLearnset$"));
    const QRegularExpressionMatch nm = nameRe.match(name);
    if (!nm.hasMatch() || nm.captured(1) == QLatin1String("None")) { lock(QString::fromUtf8("esta espécie não tem lista de compatibilidade própria.")); return; }
    out->name = name;
    QString snake = nm.captured(1);
    snake.replace(QRegularExpression(QStringLiteral("(?!^)([A-Z]+)")), QStringLiteral("_\\1"));
    out->key = snake.toUpper();
    if (ttype == QLatin1String("ALL_TEACHABLES")) { lock(QString::fromUtf8("esta espécie ensina todos os TMs e tutores (ALL_TEACHABLES).")); return; }

    ex = false;
    const QString th = readText(projectDir + QStringLiteral("/src/data/pokemon/teachable_learnsets.h"), &ex);
    if (!ex) {
        out->note = QString::fromUtf8("teachable_learnsets.h ainda não foi gerado (rode make).");
    } else {
        const QRegularExpression headRe(QStringLiteral("^\\s*static\\s+const\\s+u16\\s+") + QRegularExpression::escape(name) + QStringLiteral("\\s*\\[\\]\\s*=\\s*\\{"));
        const QStringList tl = th.split(QLatin1Char('\n'));
        int h = -1;
        for (int i = 0; i < tl.size(); i++) {
            if (headRe.match(tl.at(i)).hasMatch()) { h = i; break; }
        }
        if (h < 0) {
            out->note = QString::fromUtf8("a tabela não está no teachable_learnsets.h atual (rode make).");
        } else {
            static const QRegularExpression mvRe(QStringLiteral("MOVE_\\w+"));
            for (int j = h + 1; j < tl.size(); j++) {
                const QString ln = tl.at(j).trimmed();
                if (ln.startsWith(QLatin1String("};"))) break;
                QRegularExpressionMatchIterator it = mvRe.globalMatch(ln);
                while (it.hasNext()) {
                    const QString m = it.next().captured(0);
                    if (m != QLatin1String("MOVE_UNAVAILABLE") && !out->current.contains(m)) out->current << m;
                }
            }
        }
    }
    QString err;
    if (!tmReadCustom(projectDir, out->key, &out->custom, &err)) lock(err);
}

bool saveTmCustom(const QString &projectDir, const QString &key, const QStringList &oldC, const QStringList &newC, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m + QString::fromUtf8(" Nada foi gravado.");
        return false;
    };
    if (key.isEmpty()) return fail(QString::fromUtf8("Compatibilidade sem chave de espécie."));
    QStringList uniq;
    for (const QString &m : newC) {
        if (!m.startsWith(QLatin1String("MOVE_"))) return fail(QString::fromUtf8("%1: golpe inválido (%2).").arg(key, m));
        if (!uniq.contains(m)) uniq << m;
    }
    const QString path = tmCustomPath(projectDir);
    bool ex = false;
    const QString text = readText(path, &ex);
    QJsonObject root;
    if (ex) {
        QJsonParseError pe;
        const QJsonDocument d = QJsonDocument::fromJson(text.toUtf8(), &pe);
        if (pe.error != QJsonParseError::NoError || !d.isObject()) return fail(QString::fromUtf8("custom_editor.json está inválido."));
        root = d.object();
    }
    QStringList curC;
    const QJsonArray ca = root.value(key).toObject().value(QStringLiteral("TMMoves")).toArray();
    for (const QJsonValue &v : ca) curC << v.toString();
    if (curC != oldC) return fail(QString::fromUtf8("%1: o custom_editor.json mudou desde a leitura. Clique em Recarregar.").arg(key));
    if (uniq == oldC) return true;
    if (uniq.isEmpty()) {
        root.remove(key);
    } else {
        QJsonArray tm;
        for (const QString &m : uniq) tm.append(m);
        QJsonObject o;
        o.insert(QStringLiteral("LevelMoves"), QJsonArray());
        o.insert(QStringLiteral("PreEvoMoves"), QJsonArray());
        o.insert(QStringLiteral("TMMoves"), tm);
        o.insert(QStringLiteral("EggMoves"), QJsonArray());
        o.insert(QStringLiteral("TutorMoves"), QJsonArray());
        root.insert(key, o);
    }
    if (ex) {
        QFile::remove(path + QStringLiteral(".prev"));
        QFile::copy(path, path + QStringLiteral(".prev"));
    }
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)) return fail(QString::fromUtf8("Não consegui abrir %1 para gravar.").arg(path));
    out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!out.commit()) return fail(QString::fromUtf8("Falha ao gravar %1.").arg(path));
    // o Makefile so refaz a lista se este arquivo nao existir
    QFile::remove(projectDir + QStringLiteral("/src/data/pokemon/all_learnables.json"));
    return true;
}

// ---- posicao na batalha: .backPicYOffset ----
static bool ofsGbaStyle(const QString &projectDir) {
    bool ex = false;
    const QString cfg = readText(projectDir + QStringLiteral("/include/config/pokemon.h"), &ex);
    if (!ex) return false;
    static const QRegularExpression re(QStringLiteral("^\\s*#\\s*define\\s+P_GBA_STYLE_SPECIES_GFX\\s+(\\w+)"), QRegularExpression::MultilineOption);
    const QRegularExpressionMatch m = re.match(cfg);
    return m.hasMatch() && (m.captured(1) == QLatin1String("TRUE") || m.captured(1) == QLatin1String("1"));
}

static const QRegularExpression &ofsLineRe() {
    static const QRegularExpression re(QStringLiteral("^(\\s*\\.backPicYOffset\\s*=\\s*)(.*?)(\\s*,\\s*(//.*)?)$"));
    return re;
}

static const QRegularExpression &ofsTernRe() {
    static const QRegularExpression re(QStringLiteral("^P_GBA_STYLE_SPECIES_GFX\\s*\\?\\s*(-?\\d+)\\s*:\\s*(-?\\d+)$"));
    return re;
}

static bool ofsParse(const QString &expr, bool gba, int *val, int *branch) {
    const QString x = expr.trimmed();
    bool ok = false;
    const int v = x.toInt(&ok);
    if (ok) { *val = v; *branch = -1; return true; }
    const QRegularExpressionMatch m = ofsTernRe().match(x);
    if (!m.hasMatch()) return false;
    *branch = gba ? 0 : 1;
    *val = m.captured(gba ? 1 : 2).toInt();
    return true;
}

static int ofsFindLine(const QStringList &sl, const QString &id, QString *why) {
    int s = 0, e = 0;
    if (!cfFindBlock(sl, id, &s, &e)) { *why = QString::fromUtf8("não achei o bloco da espécie."); return -1; }
    int hit = -1, n = 0;
    for (int i = s; i <= e; i++) {
        if (sl.at(i).contains(QLatin1String(".backPicYOffset"))) { n++; hit = i; }
    }
    if (n == 0) { *why = QString::fromUtf8("a espécie não define .backPicYOffset no próprio bloco (vem de macro)."); return -1; }
    if (n > 1) { *why = QString::fromUtf8(".backPicYOffset aparece mais de uma vez no bloco."); return -1; }
    return hit;
}

void loadPicOfs(const QString &projectDir, const QString &id, const QString &file, PicOfs *out) {
    *out = PicOfs();
    bool ex = false;
    const QString sp = readText(projectDir + QLatin1Char('/') + file, &ex);
    if (!ex) { out->note = QString::fromUtf8("não consegui ler %1.").arg(file); return; }
    const QStringList sl = sp.split(QLatin1Char('\n'));
    QString why;
    const int hit = ofsFindLine(sl, id, &why);
    if (hit < 0) { out->note = why; return; }
    QString line = sl.at(hit);
    if (line.endsWith(QLatin1Char('\r'))) line.chop(1);
    const QRegularExpressionMatch m = ofsLineRe().match(line);
    if (!m.hasMatch()) { out->text = line.trimmed(); out->note = QString::fromUtf8("linha do .backPicYOffset em formato inesperado."); return; }
    out->text = m.captured(2).trimmed();
    const bool gba = ofsGbaStyle(projectDir);
    int v = 0, br = -1;
    if (!ofsParse(out->text, gba, &v, &br)) {
        out->note = QString::fromUtf8("expressão não suportada: %1").arg(out->text);
        return;
    }
    out->value = v;
    out->branch = br;
    out->editable = true;
    if (br >= 0) {
        out->note = QString::fromUtf8("Valor com ternário (%1). Editando o ramo %2, porque P_GBA_STYLE_SPECIES_GFX = %3; o outro ramo fica como está.")
                        .arg(out->text, br == 0 ? QString::fromUtf8("antes do ':'") : QString::fromUtf8("depois do ':'"),
                             gba ? QStringLiteral("TRUE") : QStringLiteral("FALSE"));
    }
}

bool savePicOfs(const QString &projectDir, const QString &id, const QString &file, const PicOfs &oldO, const PicOfs &newO, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m + QString::fromUtf8(" Nada foi gravado.");
        return false;
    };
    if (!newO.editable || oldO.value == newO.value) return true;
    const QString path = projectDir + QLatin1Char('/') + file;
    bool ex = false, crlf = false;
    const QString text = readText(path, &ex, &crlf);
    if (!ex) return fail(QString::fromUtf8("Não consegui ler %1.").arg(file));
    QStringList sl = text.split(QLatin1Char('\n'));
    QString why;
    const int hit = ofsFindLine(sl, id, &why);
    if (hit < 0) return fail(QString::fromUtf8("%1: %2").arg(id, why));
    QString line = sl.at(hit);
    const bool cr = line.endsWith(QLatin1Char('\r'));
    if (cr) line.chop(1);
    const QRegularExpressionMatch m = ofsLineRe().match(line);
    int v = 0, br = -1;
    if (!m.hasMatch() || !ofsParse(m.captured(2), ofsGbaStyle(projectDir), &v, &br))
        return fail(QString::fromUtf8("%1: .backPicYOffset em formato inesperado.").arg(id));
    if (v != oldO.value || br != oldO.branch)
        return fail(QString::fromUtf8("%1: o .backPicYOffset mudou fora do editor. Clique em Recarregar.").arg(id));
    QString nv;
    if (br < 0) {
        nv = QString::number(newO.value);
    } else {
        const QRegularExpressionMatch tm = ofsTernRe().match(m.captured(2).trimmed());
        const int a = br == 0 ? newO.value : tm.captured(1).toInt();
        const int b = br == 1 ? newO.value : tm.captured(2).toInt();
        nv = QStringLiteral("P_GBA_STYLE_SPECIES_GFX ? %1 : %2").arg(a).arg(b);
    }
    line = m.captured(1) + nv + m.captured(3);
    if (cr) line += QLatin1Char('\r');
    sl[hit] = line;
    const QString outText = sl.join((crlf && !text.contains(QLatin1String("\r\n"))) ? QStringLiteral("\r\n") : QStringLiteral("\n"));
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)) return fail(QString::fromUtf8("Não consegui abrir %1 para gravar.").arg(file));
    out.write(outText.toUtf8());
    if (!out.commit()) return fail(QString::fromUtf8("Falha ao gravar %1.").arg(file));
    return true;
}

// ---- animacao de quadros do sprite de frente ----
static QString faChop(QString s) {
    if (s.endsWith(QLatin1Char('\r'))) s.chop(1);
    return s;
}

// acha .frontAnimFrames no bloco: j = linha inicial, k = linha final da expressao
static bool faLocate(const QStringList &sl, const QString &id, int *j, int *k, QString *kind, QString *why) {
    int s = 0, e = 0;
    if (!cfFindBlock(sl, id, &s, &e)) { *why = QString::fromUtf8("não achei o bloco da espécie."); return false; }
    int hit = -1, n = 0;
    for (int i = s; i <= e; i++) {
        if (sl.at(i).contains(QLatin1String(".frontAnimFrames"))) { n++; hit = i; }
    }
    if (n == 0) { *why = QString::fromUtf8("a espécie não define .frontAnimFrames no próprio bloco."); return false; }
    if (n > 1) { *why = QString::fromUtf8(".frontAnimFrames aparece mais de uma vez no bloco."); return false; }
    *j = *k = hit;
    const QString l0 = faChop(sl.at(hit));
    static const QRegularExpression singleRe(QStringLiteral("^\\s*\\.frontAnimFrames\\s*=\\s*sAnims_SingleFramePlaceHolder\\s*,\\s*(//.*)?$"));
    static const QRegularExpression twoPhRe(QStringLiteral("^\\s*\\.frontAnimFrames\\s*=\\s*sAnims_TwoFramePlaceHolder\\s*,"));
    static const QRegularExpression tableRe(QStringLiteral("^\\s*\\.frontAnimFrames\\s*=\\s*(sAnims_\\w+)\\s*,"));
    if (singleRe.match(l0).hasMatch()) { *kind = QStringLiteral("single"); return true; }
    if (twoPhRe.match(l0).hasMatch()) { *kind = QStringLiteral("two"); return true; }
    const int p = l0.indexOf(QLatin1String("ANIM_FRAMES("));
    if (p < 0) {
        const QRegularExpressionMatch tm = tableRe.match(l0);
        *kind = QStringLiteral("other");
        *why = tm.hasMatch() ? QString::fromUtf8("usa a tabela própria %1.").arg(tm.captured(1))
                             : QString::fromUtf8("formato de .frontAnimFrames não reconhecido.");
        return true;
    }
    // acha o ')' que fecha o ANIM_FRAMES(
    int depth = 0, end = -1;
    QString body;
    for (int i = hit; i <= e && end < 0; i++) {
        const QString l = faChop(sl.at(i));
        for (int c = (i == hit ? p + 11 : 0); c < l.size(); c++) {
            if (l.at(c) == QLatin1Char('(')) depth++;
            else if (l.at(c) == QLatin1Char(')')) {
                depth--;
                if (depth == 0) { end = i; break; }
            }
        }
        body += l + QLatin1Char('\n');
    }
    if (end < 0) { *kind = QStringLiteral("other"); *why = QString::fromUtf8("ANIM_FRAMES sem fechamento."); return true; }
    *k = end;
    static const QRegularExpression f1Re(QStringLiteral("ANIMCMD_FRAME\\(\\s*1\\s*,"));
    static const QRegularExpression fNRe(QStringLiteral("ANIMCMD_FRAME\\(\\s*([2-9]|\\d\\d)"));
    if (f1Re.match(body).hasMatch()) { *kind = QStringLiteral("two"); return true; }
    if (fNRe.match(body).hasMatch() || body.contains(QLatin1String("#"))) { *kind = QStringLiteral("other"); *why = QString::fromUtf8("ANIM_FRAMES com formato especial."); return true; }
    *kind = QStringLiteral("f0");
    return true;
}

void loadFrontAnim(const QString &projectDir, const QString &id, const QString &file, FrontAnim *out) {
    *out = FrontAnim();
    bool ex = false;
    const QString sp = readText(projectDir + QLatin1Char('/') + file, &ex);
    if (!ex) { out->kind = QStringLiteral("other"); out->note = QString::fromUtf8("não consegui ler %1.").arg(file); return; }
    int j = 0, k = 0;
    QString why;
    if (!faLocate(sp.split(QLatin1Char('\n')), id, &j, &k, &out->kind, &why)) { out->kind = QStringLiteral("other"); }
    out->note = why;
}

bool saveFrontAnim(const QString &projectDir, const QString &id, const QString &file, const FrontAnim &oldA, const FrontAnim &newA, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m + QString::fromUtf8(" Nada foi gravado.");
        return false;
    };
    if (!newA.want2 || oldA.want2) return true;   // so grava a passagem para 2 quadros
    const QString path = projectDir + QLatin1Char('/') + file;
    bool ex = false, crlf = false;
    const QString text = readText(path, &ex, &crlf);
    if (!ex) return fail(QString::fromUtf8("Não consegui ler %1.").arg(file));
    QStringList sl = text.split(QLatin1Char('\n'));
    int j = 0, k = 0;
    QString kind, why;
    if (!faLocate(sl, id, &j, &k, &kind, &why)) return fail(QString::fromUtf8("%1: %2").arg(id, why));
    if (kind != oldA.kind) return fail(QString::fromUtf8("%1: o .frontAnimFrames mudou fora do editor. Clique em Recarregar.").arg(id));
    const bool cr = sl.at(j).endsWith(QLatin1Char('\r'));
    const QString l0 = faChop(sl.at(j));
    const QString indent = l0.left(l0.indexOf(QLatin1Char('.')));
    const QString std1 = QStringLiteral(".frontAnimFrames = ANIM_FRAMES(ANIMCMD_FRAME(0, 30), ANIMCMD_FRAME(1, 30), ANIMCMD_FRAME(0, 1),),");
    if (kind == QLatin1String("single") || (kind == QLatin1String("f0") && j == k)) {
        sl[j] = indent + std1 + (cr ? QStringLiteral("\r") : QString());
    } else if (kind == QLatin1String("f0")) {
        // multilinha: o quadro 1 entra depois do primeiro passo; o resto fica como estava
        static const QRegularExpression firstRe(QStringLiteral("^(\\s*ANIMCMD_FRAME\\(\\s*0\\s*,\\s*\\d+\\s*\\),)\\s*$"));
        const bool cr2 = sl.at(j + 1).endsWith(QLatin1Char('\r'));
        const QRegularExpressionMatch fm = firstRe.match(faChop(sl.at(j + 1)));
        if (k - j < 2 || !fm.hasMatch()) return fail(QString::fromUtf8("%1: ANIM_FRAMES em formato inesperado.").arg(id));
        sl[j + 1] = fm.captured(1) + QStringLiteral(" ANIMCMD_FRAME(1, 30), ANIMCMD_FRAME(0, 1),") + (cr2 ? QStringLiteral("\r") : QString());
    } else {
        return fail(QString::fromUtf8("%1: a animação não está num formato que o editor altera.").arg(id));
    }
    const QString outText = sl.join((crlf && !text.contains(QLatin1String("\r\n"))) ? QStringLiteral("\r\n") : QStringLiteral("\n"));
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)) return fail(QString::fromUtf8("Não consegui abrir %1 para gravar.").arg(file));
    out.write(outText.toUtf8());
    if (!out.commit()) return fail(QString::fromUtf8("Falha ao gravar %1.").arg(file));
    return true;
}

// ---- icone da box ----
static bool icCfgTrue(const QString &projectDir, const QString &name) {
    bool ex = false;
    const QString cfg = readText(projectDir + QStringLiteral("/include/config/pokemon.h"), &ex);
    if (!ex) return false;
    const QRegularExpression re(QStringLiteral("^\\s*#\\s*define\\s+") + name + QStringLiteral("\\s+(\\w+)"), QRegularExpression::MultilineOption);
    const QRegularExpressionMatch m = re.match(cfg);
    return m.hasMatch() && (m.captured(1) == QLatin1String("TRUE") || m.captured(1) == QLatin1String("1"));
}

static const QRegularExpression &icPalLineRe() {
    static const QRegularExpression re(QStringLiteral("^(\\s*\\.iconPalIndex\\s*=\\s*)(.*?)(\\s*,\\s*(//.*)?)$"));
    return re;
}

static const QRegularExpression &icTernRe() {
    static const QRegularExpression re(QStringLiteral("^P_GBA_STYLE_SPECIES_ICONS\\s*\\?\\s*(\\d+)\\s*:\\s*(\\d+)$"));
    return re;
}

static bool icParsePal(const QString &expr, bool gba, int *val, int *branch) {
    const QString x = expr.trimmed();
    bool ok = false;
    const int v = x.toInt(&ok);
    if (ok) { *val = v; *branch = -1; return v >= 0 && v <= 5; }
    const QRegularExpressionMatch m = icTernRe().match(x);
    if (!m.hasMatch()) return false;
    *branch = gba ? 0 : 1;
    *val = m.captured(gba ? 1 : 2).toInt();
    return *val >= 0 && *val <= 5;
}

static int icFind(const QStringList &sl, const QString &id, const QString &key, QString *why) {
    int s = 0, e = 0;
    if (!cfFindBlock(sl, id, &s, &e)) { *why = QString::fromUtf8("não achei o bloco da espécie."); return -1; }
    const QRegularExpression re(QStringLiteral("^\\s*\\.") + key + QStringLiteral("\\s*="));
    int hit = -1, n = 0;
    for (int i = s; i <= e; i++) {
        if (re.match(sl.at(i)).hasMatch()) { n++; hit = i; }
    }
    if (n == 0) { *why = QString::fromUtf8("a espécie não define .%1 no próprio bloco.").arg(key); return -1; }
    if (n > 1) { *why = QString::fromUtf8(".%1 aparece mais de uma vez no bloco.").arg(key); return -1; }
    return hit;
}

void loadIconInfo(const QString &projectDir, const QString &id, const QString &file, IconInfo *out) {
    *out = IconInfo();
    bool ex = false;
    const QString sp = readText(projectDir + QLatin1Char('/') + file, &ex);
    if (!ex) { out->note = QString::fromUtf8("não consegui ler %1.").arg(file); return; }
    const QStringList sl = sp.split(QLatin1Char('\n'));
    const bool gba = icCfgTrue(projectDir, QStringLiteral("P_GBA_STYLE_SPECIES_ICONS"));
    QStringList notes;
    QString why;
    const int si = icFind(sl, id, QStringLiteral("iconSprite"), &why);
    if (si < 0) {
        notes << why;
    } else {
        static const QRegularExpression symRe(QStringLiteral("^\\s*\\.iconSprite\\s*=\\s*(\\w+)\\s*,"));
        const QRegularExpressionMatch m = symRe.match(faChop(sl.at(si)));
        if (!m.hasMatch()) {
            notes << QString::fromUtf8(".iconSprite não é um símbolo simples.");
        } else {
            const QString sym = m.captured(1);
            bool ok = false;
            const QString gfx = readText(projectDir + QStringLiteral("/src/data/graphics/pokemon.h"), &ok);
            const QRegularExpression gre(QStringLiteral("\\b") + QRegularExpression::escape(sym)
                                         + QStringLiteral("\\s*\\[\\s*\\]\\s*=\\s*INC\\w+\\(\\s*\"([^\"]+?)\\.(png|4bpp)\""));
            QStringList cands;
            QRegularExpressionMatchIterator it = gre.globalMatch(gfx);
            while (it.hasNext()) {
                const QString c = it.next().captured(1) + QStringLiteral(".png");
                if (!cands.contains(c)) cands << c;
            }
            QString pick;
            for (const QString &c : cands) {
                if (c.contains(QLatin1String("_gba")) == gba) { pick = c; break; }
            }
            if (pick.isEmpty() && !cands.isEmpty()) pick = cands.first();
            if (pick.isEmpty()) notes << QString::fromUtf8("não achei o PNG de %1 em pokemon.h.").arg(sym);
            else if (!QFile::exists(projectDir + QLatin1Char('/') + pick)) notes << QString::fromUtf8("%1 não existe.").arg(pick);
            else out->png = pick;
        }
    }
    why.clear();
    const int pi = icFind(sl, id, QStringLiteral("iconPalIndex"), &why);
    if (pi < 0) {
        notes << why;
    } else {
        const QRegularExpressionMatch m = icPalLineRe().match(faChop(sl.at(pi)));
        int v = 0, br = -1;
        if (!m.hasMatch() || !icParsePal(m.captured(2), gba, &v, &br)) {
            notes << QString::fromUtf8("iconPalIndex com expressão não suportada.");
        } else {
            out->pal = v;
            out->branch = br;
            out->palEditable = true;
            if (br >= 0)
                notes << QString::fromUtf8("iconPalIndex com ternário: editando o ramo %1 (P_GBA_STYLE_SPECIES_ICONS = %2).")
                             .arg(br == 0 ? QString::fromUtf8("antes do ':'") : QString::fromUtf8("depois do ':'"),
                                  gba ? QStringLiteral("TRUE") : QStringLiteral("FALSE"));
        }
    }
    out->note = notes.join(QLatin1Char(' '));
}

bool saveIconPal(const QString &projectDir, const QString &id, const QString &file, const IconInfo &oldI, const IconInfo &newI, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m + QString::fromUtf8(" Nada foi gravado.");
        return false;
    };
    if (!newI.palEditable || oldI.pal == newI.pal) return true;
    const QString path = projectDir + QLatin1Char('/') + file;
    bool ex = false, crlf = false;
    const QString text = readText(path, &ex, &crlf);
    if (!ex) return fail(QString::fromUtf8("Não consegui ler %1.").arg(file));
    QStringList sl = text.split(QLatin1Char('\n'));
    QString why;
    const int hit = icFind(sl, id, QStringLiteral("iconPalIndex"), &why);
    if (hit < 0) return fail(QString::fromUtf8("%1: %2").arg(id, why));
    const bool cr = sl.at(hit).endsWith(QLatin1Char('\r'));
    const QString line = faChop(sl.at(hit));
    const QRegularExpressionMatch m = icPalLineRe().match(line);
    const bool gba = icCfgTrue(projectDir, QStringLiteral("P_GBA_STYLE_SPECIES_ICONS"));
    int v = 0, br = -1;
    if (!m.hasMatch() || !icParsePal(m.captured(2), gba, &v, &br))
        return fail(QString::fromUtf8("%1: .iconPalIndex em formato inesperado.").arg(id));
    if (v != oldI.pal || br != oldI.branch)
        return fail(QString::fromUtf8("%1: o .iconPalIndex mudou fora do editor. Clique em Recarregar.").arg(id));
    QString nv;
    if (br < 0) {
        nv = QString::number(newI.pal);
    } else {
        const QRegularExpressionMatch tm = icTernRe().match(m.captured(2).trimmed());
        const int a = br == 0 ? newI.pal : tm.captured(1).toInt();
        const int b = br == 1 ? newI.pal : tm.captured(2).toInt();
        nv = QStringLiteral("P_GBA_STYLE_SPECIES_ICONS ? %1 : %2").arg(a).arg(b);
    }
    sl[hit] = m.captured(1) + nv + m.captured(3) + (cr ? QStringLiteral("\r") : QString());
    const QString outText = sl.join((crlf && !text.contains(QLatin1String("\r\n"))) ? QStringLiteral("\r\n") : QStringLiteral("\n"));
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)) return fail(QString::fromUtf8("Não consegui abrir %1 para gravar.").arg(file));
    out.write(outText.toUtf8());
    if (!out.commit()) return fail(QString::fromUtf8("Falha ao gravar %1.").arg(file));
    return true;
}

// ---- Pokedex: categoryName, height, weight, description ----
static QString pdUnescape(const QString &s) {
    QString o;
    for (int i = 0; i < s.size(); i++) {
        const QChar c = s.at(i);
        if (c == QLatin1Char('\\') && i + 1 < s.size()) {
            const QChar n = s.at(i + 1);
            if (n == QLatin1Char('n')) { o += QLatin1Char('\n'); i++; continue; }
            if (n == QLatin1Char('"') || n == QLatin1Char('\\')) { o += n; i++; continue; }
        }
        o += c;
    }
    return o;
}

static QString pdEscape(const QString &s) {
    QString o = s;
    o.replace(QLatin1String("\\"), QLatin1String("\\\\"));
    o.replace(QLatin1String("\""), QLatin1String("\\\""));
    return o;
}

static const QRegularExpression &pdCatRe() {
    static const QRegularExpression re(QStringLiteral("^(\\s*\\.categoryName\\s*=\\s*_\\(\\s*)\"((?:[^\"\\\\]|\\\\.)*)\"(\\s*\\)\\s*,.*)$"));
    return re;
}

static QRegularExpression pdNumRe(const QString &key) {
    return QRegularExpression(QStringLiteral("^(\\s*\\.") + key + QStringLiteral("\\s*=\\s*)(\\d+)(\\s*,.*)$"));
}

// le COMPOUND_STRING( "..." "..." ) a partir da linha j; k = linha do ')' final
static bool pdParseDesc(const QStringList &sl, int j, int *k, QString *text) {
    const QString l0 = faChop(sl.at(j));
    const int p = l0.indexOf(QLatin1String("COMPOUND_STRING("));
    if (p < 0) return false;
    int depth = 1;
    bool inStr = false;
    QString cur, all;
    for (int i = j; i < sl.size() && i - j <= 40; i++) {
        const QString l = faChop(sl.at(i));
        for (int c = (i == j ? p + 16 : 0); c < l.size(); c++) {
            const QChar ch = l.at(c);
            if (inStr) {
                if (ch == QLatin1Char('\\') && c + 1 < l.size()) { cur += ch; cur += l.at(c + 1); c++; continue; }
                if (ch == QLatin1Char('"')) { inStr = false; all += cur; cur.clear(); continue; }
                cur += ch;
                continue;
            }
            if (ch == QLatin1Char('"')) inStr = true;
            else if (ch == QLatin1Char('(')) depth++;
            else if (ch == QLatin1Char(')')) {
                depth--;
                if (depth == 0) { *k = i; *text = pdUnescape(all); return true; }
            } else if (ch == QLatin1Char('/') && c + 1 < l.size() && l.at(c + 1) == QLatin1Char('/')) break;
            else if (!ch.isSpace()) return false;   // macro ou outra coisa no meio
        }
        if (inStr) return false;
    }
    return false;
}

void loadDexText(const QString &projectDir, const QString &id, const QString &file, DexText *out) {
    *out = DexText();
    bool ex = false;
    const QString sp = readText(projectDir + QLatin1Char('/') + file, &ex);
    if (!ex) { out->note = QString::fromUtf8("não consegui ler %1.").arg(file); return; }
    const QStringList sl = sp.split(QLatin1Char('\n'));
    QStringList notes;
    QString why;
    const int ci = icFind(sl, id, QStringLiteral("categoryName"), &why);
    if (ci >= 0) {
        const QRegularExpressionMatch m = pdCatRe().match(faChop(sl.at(ci)));
        if (m.hasMatch()) { out->category = pdUnescape(m.captured(2)); out->catEd = true; }
        else notes << QString::fromUtf8("categoria em formato não suportado.");
    } else notes << why;
    for (int w = 0; w < 2; w++) {
        const QString key = w == 0 ? QStringLiteral("height") : QStringLiteral("weight");
        why.clear();
        const int li = icFind(sl, id, key, &why);
        if (li < 0) { notes << why; continue; }
        const QRegularExpressionMatch m = pdNumRe(key).match(faChop(sl.at(li)));
        if (!m.hasMatch()) { notes << QString::fromUtf8(".%1 não é um número simples.").arg(key); continue; }
        if (w == 0) { out->height = m.captured(2).toInt(); out->hEd = true; }
        else { out->weight = m.captured(2).toInt(); out->wEd = true; }
    }
    why.clear();
    const int di = icFind(sl, id, QStringLiteral("description"), &why);
    if (di >= 0) {
        int k = 0;
        QString t;
        if (pdParseDesc(sl, di, &k, &t)) {
            out->desc = t;
            out->descEd = true;
        } else {
            static const QRegularExpression shRe(QStringLiteral("^\\s*\\.description\\s*=\\s*(\\w+)\\s*,"));
            const QRegularExpressionMatch m = shRe.match(faChop(sl.at(di)));
            notes << (m.hasMatch() ? QString::fromUtf8("a descrição usa o texto compartilhado %1 (somente leitura).").arg(m.captured(1))
                                   : QString::fromUtf8("descrição em formato não suportado."));
        }
    } else notes << why;
    out->note = notes.join(QLatin1Char(' '));
}

bool saveDexText(const QString &projectDir, const QString &id, const QString &file, const DexText &oldD, const DexText &newD, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m + QString::fromUtf8(" Nada foi gravado.");
        return false;
    };
    if (oldD == newD) return true;
    const QString path = projectDir + QLatin1Char('/') + file;
    bool ex = false, crlf = false;
    const QString text = readText(path, &ex, &crlf);
    if (!ex) return fail(QString::fromUtf8("Não consegui ler %1.").arg(file));
    QStringList sl = text.split(QLatin1Char('\n'));
    auto crOf = [&sl](int i) { return sl.at(i).endsWith(QLatin1Char('\r')) ? QStringLiteral("\r") : QString(); };
    const QString changed = QString::fromUtf8("%1: a Pokédex mudou fora do editor. Clique em Recarregar.").arg(id);
    QString why;
    if (newD.catEd && newD.category != oldD.category) {
        const int ci = icFind(sl, id, QStringLiteral("categoryName"), &why);
        if (ci < 0) return fail(id + QStringLiteral(": ") + why);
        const QRegularExpressionMatch m = pdCatRe().match(faChop(sl.at(ci)));
        if (!m.hasMatch()) return fail(QString::fromUtf8("%1: categoria em formato inesperado.").arg(id));
        if (pdUnescape(m.captured(2)) != oldD.category) return fail(changed);
        sl[ci] = m.captured(1) + QLatin1Char('"') + pdEscape(newD.category) + QLatin1Char('"') + m.captured(3) + crOf(ci);
    }
    for (int w = 0; w < 2; w++) {
        const bool ed = w == 0 ? newD.hEd : newD.wEd;
        const int ov = w == 0 ? oldD.height : oldD.weight;
        const int nv = w == 0 ? newD.height : newD.weight;
        if (!ed || ov == nv) continue;
        const QString key = w == 0 ? QStringLiteral("height") : QStringLiteral("weight");
        const int li = icFind(sl, id, key, &why);
        if (li < 0) return fail(id + QStringLiteral(": ") + why);
        const QRegularExpressionMatch m = pdNumRe(key).match(faChop(sl.at(li)));
        if (!m.hasMatch()) return fail(QString::fromUtf8("%1: .%2 em formato inesperado.").arg(id, key));
        if (m.captured(2).toInt() != ov) return fail(changed);
        sl[li] = m.captured(1) + QString::number(nv) + m.captured(3) + crOf(li);
    }
    if (newD.descEd && newD.desc != oldD.desc) {
        const int di = icFind(sl, id, QStringLiteral("description"), &why);
        if (di < 0) return fail(id + QStringLiteral(": ") + why);
        int k = 0;
        QString t;
        if (!pdParseDesc(sl, di, &k, &t)) return fail(QString::fromUtf8("%1: descrição em formato inesperado.").arg(id));
        if (t != oldD.desc) return fail(changed);
        const QString l0 = faChop(sl.at(di));
        const QString indent = l0.left(l0.indexOf(QLatin1Char('.')));
        const QString cr = crOf(di);
        QStringList nl;
        if (newD.desc.isEmpty()) {
            nl << indent + QStringLiteral(".description = COMPOUND_STRING(\"\"),") + cr;
        } else {
            nl << indent + QStringLiteral(".description = COMPOUND_STRING(") + cr;
            const QStringList parts = newD.desc.split(QLatin1Char('\n'));
            for (int i = 0; i < parts.size(); i++) {
                const bool last = i == parts.size() - 1;
                nl << indent + QStringLiteral("    \"") + pdEscape(parts.at(i)) + (last ? QStringLiteral("\"),") : QStringLiteral("\\n\"")) + cr;
            }
        }
        sl = sl.mid(0, di) + nl + sl.mid(k + 1);
    }
    const QString outText = sl.join((crlf && !text.contains(QLatin1String("\r\n"))) ? QStringLiteral("\r\n") : QStringLiteral("\n"));
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)) return fail(QString::fromUtf8("Não consegui abrir %1 para gravar.").arg(file));
    out.write(outText.toUtf8());
    if (!out.commit()) return fail(QString::fromUtf8("Falha ao gravar %1.").arg(file));
    return true;
}

QMap<QString, int> natDexMap(const QString &projectDir) {
    QMap<QString, int> m;
    bool ok = false;
    const QString text = readText(projectDir + QStringLiteral("/include/constants/pokedex.h"), &ok);
    if (!ok) return m;
    const QStringList ls = text.split(QLatin1Char('\n'));
    int i = 0;
    for (; i < ls.size(); i++) {
        if (ls.at(i).contains(QLatin1String("enum NationalDexOrder"))) break;
    }
    if (i >= ls.size()) return m;
    i++;
    int idx = 0;
    static const QRegularExpression tokRe(QStringLiteral("^(NATIONAL_DEX_\\w+)\\s*(?:=\\s*(\\d+))?$"));
    for (; i < ls.size(); i++) {
        QString s = ls.at(i);
        const int c = s.indexOf(QLatin1String("//"));
        if (c >= 0) s.truncate(c);
        s = s.trimmed();
        if (s.startsWith(QLatin1Char('}'))) break;
        if (s.isEmpty() || s.startsWith(QLatin1Char('#')) || s == QLatin1String("{")) continue;
        const QStringList toks = s.split(QLatin1Char(','));
        for (const QString &t0 : toks) {
            const QRegularExpressionMatch mm = tokRe.match(t0.trimmed());
            if (!mm.hasMatch()) continue;
            if (!mm.captured(2).isEmpty()) idx = mm.captured(2).toInt();
            m.insert(mm.captured(1), idx++);
        }
    }
    return m;
}

bool saveDexNum(const QString &projectDir, const QString &id, const QString &file,
                const QString &oldSym, const QString &newSym, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m + QString::fromUtf8(" Nada foi gravado.");
        return false;
    };
    if (!natDexMap(projectDir).contains(newSym))
        return fail(QString::fromUtf8("%1: a constante %2 não existe em NationalDexOrder.").arg(id, newSym));
    const QString path = projectDir + QLatin1Char('/') + file;
    bool exists = false, crlf = false;
    const QString text = readText(path, &exists, &crlf);
    if (!exists) return fail(QString::fromUtf8("Não consegui ler %1.").arg(path));
    QStringList lines = text.split(QLatin1Char('\n'));
    int s = 0, e = 0;
    if (!cfFindBlock(lines, id, &s, &e)) return fail(QString::fromUtf8("%1: não achei o bloco da espécie.").arg(id));
    static const QRegularExpression re(QStringLiteral("^(\\s*\\.natDexNum\\s*=\\s*)(NATIONAL_DEX_\\w+)(\\s*,.*)$"));
    int found = -1, count = 0;
    for (int i = s; i <= e; i++) {
        if (re.match(lines.at(i)).hasMatch()) { found = i; count++; }
    }
    if (count != 1) return fail(QString::fromUtf8("%1: .natDexNum achado %2x (esperado 1, como constante).").arg(id).arg(count));
    const QRegularExpressionMatch m = re.match(lines.at(found));
    if (m.captured(2) == newSym) return true;
    if (m.captured(2) != oldSym)
        return fail(QString::fromUtf8("%1: o .natDexNum no arquivo mudou desde a leitura (%2). Clique em Recarregar.").arg(id, m.captured(2)));
    lines[found] = m.captured(1) + newSym + m.captured(3);
    QFile::remove(path + QStringLiteral(".prev"));
    QFile::copy(path, path + QStringLiteral(".prev"));
    QString outText = lines.join(QStringLiteral("\n"));
    if (crlf) outText.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)) return fail(QString::fromUtf8("Não consegui abrir %1 para gravar.").arg(path));
    out.write(outText.toUtf8());
    if (!out.commit()) return fail(QString::fromUtf8("Falha ao gravar %1.").arg(path));
    return true;
}

QMap<QString, FormTable> loadFormTables(const QString &projectDir) {
    QMap<QString, FormTable> out;
    const QStringList lines = readText(projectDir + QStringLiteral("/src/data/pokemon/form_change_tables.h")).split(QLatin1Char('\n'));
    static const QRegularExpression headRe = rx(R"RX(^\s*static\s+const\s+struct\s+FormChange\s+(\w+)\s*\[\]\s*=)RX");
    int i = 0;
    while (i < lines.size()) {
        const QRegularExpressionMatch m = headRe.match(lines.at(i));
        if (!m.hasMatch()) { i++; continue; }
        FormTable t;
        t.name = m.captured(1);
        int depth = 0, j = i;
        bool opened = false;
        QStringList raw;
        for (; j < lines.size(); j++) {
            const QString &l = lines.at(j);
            raw << l;
            if (l.trimmed().startsWith(QLatin1Char('#'))) continue;
            QString s = l;
            stripComment(s);
            for (const QChar c : s) {
                if (c == QLatin1Char('{')) { depth++; opened = true; }
                else if (c == QLatin1Char('}')) depth--;
            }
            if (opened && depth <= 0) break;
        }
        t.raw = raw.join(QLatin1Char('\n'));
        parseFormTableBody(raw, &t);
        formAttachExtras(&t, raw);
        out.insert(t.name, t);
        i = j + 1;
    }
    return out;
}

QList<SpeciesInfo> loadAll(const QString &projectDir, QStringList *warnings) {
    auto warn = [warnings](const QString &m) { if (warnings) *warnings << m; };
    QList<SpeciesInfo> raw;

    static const QRegularExpression spStart = rx(R"RX(^\s*enum\b.*\bSpecies\b)RX");
    static const QRegularExpression dexStart = rx(R"RX(^\s*enum\s+NationalDexOrder\b)RX");
    bool ok = false;
    const QMap<QString, int> idx = parseEnum(readText(projectDir + QStringLiteral("/include/constants/species.h"), &ok),
                                             spStart, QStringLiteral("SPECIES_"));
    if (!ok) warn(QString::fromUtf8("Não consegui ler include/constants/species.h: índices indisponíveis."));
    const QMap<QString, int> dexMap = parseEnum(readText(projectDir + QStringLiteral("/include/constants/pokedex.h"), &ok),
                                                dexStart, QStringLiteral("NATIONAL_DEX_"));
    if (!ok) warn(QString::fromUtf8("Não consegui ler include/constants/pokedex.h: ordem da Pokédex indisponível."));
    const QMap<QString, QStringList> gfx = parseGfx(readText(projectDir + QStringLiteral("/src/data/graphics/pokemon.h"), &ok));
    if (!ok) warn(QString::fromUtf8("Não consegui ler src/data/graphics/pokemon.h: sprites indisponíveis."));

    bool gba = false;
    {
        static const QRegularExpression re = rx(R"RX(^\s*#define\s+P_GBA_STYLE_SPECIES_GFX\s+(\w+))RX");
        const QStringList cl = readText(projectDir + QStringLiteral("/include/config/pokemon.h")).split(QLatin1Char('\n'));
        for (const QString &l : cl) {
            const QRegularExpressionMatch m = re.match(l);
            if (m.hasMatch()) { gba = m.captured(1) == QLatin1String("TRUE"); break; }
        }
    }
    auto pick = [&](const QString &sym) -> QString {
        const QStringList l = gfx.value(sym);
        if (l.isEmpty()) return QString();
        return (gba && l.size() > 1) ? l.at(1) : l.first();
    };

    static const QRegularExpression startRe = rx(R"RX(^\s*\[(SPECIES_\w+)\]\s*=)RX");
    static const QRegularExpression endRe = rx(R"RX(^    \},?\s*$)RX");
    static const QRegularExpression fieldRe = rx(R"RX(^\s*\.(\w+)\s*=\s*(.*?)\s*,\s*(?://.*)?$)RX");
    static const QRegularExpression digitsRe = rx(R"RX(^\d+$)RX");
    static const QRegularExpression typesRe = rx(R"RX(^MON_TYPES\(\s*(TYPE_\w+)\s*(?:,\s*(TYPE_\w+)\s*)?\)$)RX");
    static const QRegularExpression nameRe = rx(R"RX(^_\("((?:[^"\\]|\\.)*)"\)$)RX");

    QDir dir(projectDir + QStringLiteral("/src/data/pokemon/species_info"));
    QStringList filters;
    filters << QStringLiteral("gen_*_families.h");
    const QStringList names = dir.entryList(filters, QDir::Files, QDir::Name);
    if (names.isEmpty()) warn(QString::fromUtf8("Nenhum gen_*_families.h em src/data/pokemon/species_info."));

    for (const QString &fn : names) {
        const QString rel = QStringLiteral("src/data/pokemon/species_info/") + fn;
        const QStringList lines = readText(projectDir + QLatin1Char('/') + rel).split(QLatin1Char('\n'));

        bool in = false;
        SpeciesInfo e;
        QMap<QString, int> tot, num;
        int typesTot = 0;
        bool typesMatch = false;
        QString dexSym, frontSym, backSym;
        QString evoText;
        int evoDepth = 0, evoCount = 0;
        bool evoOpen = false;

        auto finish = [&]() {
            for (int i = 0; i < SpeciesInfo::NSTATS; i++) {
                const QString k = QString::fromLatin1(kStatKeys[i]);
                e.stat[i].editable = (tot.value(k) == 1 && num.value(k) == 1);
            }
            e.catchRate.editable = (tot.value(QStringLiteral("catchRate")) == 1 && num.value(QStringLiteral("catchRate")) == 1);
            e.expYield.editable = (tot.value(QStringLiteral("expYield")) == 1 && num.value(QStringLiteral("expYield")) == 1);
            {
                static const QStringList nk = QStringList() << QStringLiteral("evYield_HP") << QStringLiteral("evYield_Attack") << QStringLiteral("evYield_Defense") << QStringLiteral("evYield_SpAttack") << QStringLiteral("evYield_SpDefense") << QStringLiteral("evYield_Speed") << QStringLiteral("eggCycles") << QStringLiteral("friendship");
                for (const QString &k : nk) {
                    SpeciesField f;
                    f.text = e.extra.value(k);
                    const int t = tot.value(k), n = num.value(k);
                    if (t == 1 && n == 1) {
                        f.editable = true;
                        f.value = f.text.toInt();
                    } else if (t == 0 && k.startsWith(QLatin1String("evYield_"))) {
                        f.editable = true;
                        f.value = 0;
                    }
                    e.nx.insert(k, f);
                }
            }
            {
                static const QRegularExpression growthRe = rx(R"RX(^GROWTH_\w+$)RX");
                static const QRegularExpression eggRe = rx(R"RX(^MON_EGG_GROUPS\(\s*(EGG_GROUP_\w+)\s*(?:,\s*(EGG_GROUP_\w+)\s*)?\)$)RX");
                static const QRegularExpression genRe = rx(R"RX(^(?:MON_MALE|MON_FEMALE|MON_GENDERLESS|PERCENT_FEMALE\(\s*[0-9]+(?:\.[0-9]+)?\s*\))$)RX");
                SpeciesChoice gr, g1, g2, gd;
                gr.value = e.extra.value(QStringLiteral("growthRate"));
                gr.editable = tot.value(QStringLiteral("growthRate")) == 1 && growthRe.match(gr.value).hasMatch();
                const QRegularExpressionMatch em = eggRe.match(e.extra.value(QStringLiteral("eggGroups")));
                if (tot.value(QStringLiteral("eggGroups")) == 1 && em.hasMatch()) {
                    g1.value = em.captured(1);
                    g2.value = em.captured(2).isEmpty() ? em.captured(1) : em.captured(2);
                    g1.editable = true;
                    g2.editable = true;
                }
                gd.value = e.extra.value(QStringLiteral("genderRatio"));
                gd.editable = tot.value(QStringLiteral("genderRatio")) == 1 && genRe.match(gd.value).hasMatch();
                e.cx.insert(QStringLiteral("growthRate"), gr);
                e.cx.insert(QStringLiteral("eggGroup1"), g1);
                e.cx.insert(QStringLiteral("eggGroup2"), g2);
                e.cx.insert(QStringLiteral("genderRatio"), gd);
            }
            {
                static const QRegularExpression itemRe = rx(R"RX(^ITEM_\w+$)RX");
                static const QRegularExpression abRe = rx(R"RX(^\{\s*(ABILITY_\w+)\s*,\s*(ABILITY_\w+)\s*(?:,\s*(ABILITY_\w+)\s*)?\}$)RX");
                const QStringList ik = QStringList() << QStringLiteral("itemCommon") << QStringLiteral("itemRare");
                for (const QString &k : ik) {
                    SpeciesChoice c;
                    const int t = tot.value(k);
                    const QString v = e.extra.value(k);
                    if (t == 1 && itemRe.match(v).hasMatch()) {
                        c.value = v;
                        c.editable = true;
                    } else if (t == 0) {
                        c.value = QStringLiteral("ITEM_NONE");
                        c.editable = true;
                    } else {
                        c.value = v;
                    }
                    e.cx.insert(k, c);
                }
                SpeciesChoice a1, a2, a3;
                const QRegularExpressionMatch am = abRe.match(e.extra.value(QStringLiteral("abilities")));
                if (tot.value(QStringLiteral("abilities")) == 1 && am.hasMatch()) {
                    a1.value = am.captured(1);
                    a2.value = am.captured(2);
                    a3.value = am.captured(3).isEmpty() ? QStringLiteral("ABILITY_NONE") : am.captured(3);
                    a1.editable = true;
                    a2.editable = true;
                    a3.editable = true;
                }
                e.cx.insert(QStringLiteral("ability1"), a1);
                e.cx.insert(QStringLiteral("ability2"), a2);
                e.cx.insert(QStringLiteral("hiddenAbility"), a3);
            }
            e.typesEditable = (typesTot == 1 && typesMatch);
            parseEvolutions(evoText, evoCount, evoOpen, &e);
            evoAttachDirectives(&e);
            e.index = idx.value(e.id, -1);
            e.dex = dexSym.isEmpty() ? -1 : dexMap.value(dexSym, -1);
            e.dexSym = dexSym;
            e.frontPng = pick(frontSym);
            e.backPng = pick(backSym);
            const QString fsuf = frontSym.startsWith(QLatin1String("gMonFrontPic_")) ? frontSym.mid(13) : QString();
            if (!fsuf.isEmpty()) {
                e.palNormal = pick(QStringLiteral("gMonPalette_") + fsuf);
                e.palShiny = pick(QStringLiteral("gMonShinyPalette_") + fsuf);
            }
            const QString base = e.frontPng.contains(QLatin1Char('/')) ? e.frontPng.left(e.frontPng.lastIndexOf(QLatin1Char('/'))) : QString();
            if (e.palNormal.isEmpty() && !base.isEmpty()) e.palNormal = base + QStringLiteral("/normal.pal");
            if (e.palShiny.isEmpty() && !base.isEmpty()) e.palShiny = base + QStringLiteral("/shiny.pal");
            raw.append(e);
        };

        for (const QString &line : lines) {
            if (startRe.match(line).hasMatch()) {
                if (in) warn(QString::fromUtf8("%1: bloco de %2 sem fechamento reconhecido; ignorado.").arg(rel, e.id));
                const QRegularExpressionMatch m = startRe.match(line);
                // Espécies definidas por macro numa linha só (ex.: [SPECIES_UNOWN_B] = UNOWN_MISC_INFO(...),
                // Arceus, Silvally, Alcremie, Vivillon...) não têm bloco { ... } para editar: pula em silêncio.
                {
                    const QString rest = line.mid(m.capturedEnd(0)).trimmed();
                    if (!rest.isEmpty() && !rest.startsWith(QLatin1Char('{'))) {
                        in = false;
                        continue;
                    }
                }
                in = true;
                e = SpeciesInfo();
                e.id = m.captured(1);
                e.file = rel;
                tot.clear();
                num.clear();
                typesTot = 0;
                typesMatch = false;
                dexSym.clear();
                frontSym.clear();
                backSym.clear();
                evoText.clear();
                evoDepth = 0;
                evoCount = 0;
                evoOpen = false;
                continue;
            }
            if (!in) continue;
            if (endRe.match(line).hasMatch()) {
                finish();
                in = false;
                continue;
            }
            // etapa 3a: bloco .evolutions (varias linhas)
            if (evoOpen) {
                evoText += QLatin1Char('\n');
                evoText += line;
                evoDepth += evoParenDelta(line);
                if (evoDepth <= 0) evoOpen = false;
                continue;
            }
            {
                static const QRegularExpression evoStartRe = rx(R"RX(^\s*\.evolutions\s*=)RX");
                if (evoStartRe.match(line).hasMatch()) {
                    evoCount++;
                    evoText = line;
                    evoDepth = evoParenDelta(line);
                    evoOpen = evoDepth > 0;
                    continue;
                }
            }
            const QRegularExpressionMatch fm = fieldRe.match(line);
            if (!fm.hasMatch()) continue;
            const QString key = fm.captured(1);
            const QString val = fm.captured(2);
            {
                static const QStringList extraKeys = QStringList() << QStringLiteral("evYield_HP") << QStringLiteral("evYield_Attack") << QStringLiteral("evYield_Defense") << QStringLiteral("evYield_SpAttack") << QStringLiteral("evYield_SpDefense") << QStringLiteral("evYield_Speed") << QStringLiteral("itemCommon") << QStringLiteral("itemRare") << QStringLiteral("genderRatio") << QStringLiteral("eggCycles") << QStringLiteral("friendship") << QStringLiteral("growthRate") << QStringLiteral("eggGroups") << QStringLiteral("abilities") << QStringLiteral("safariZoneFleeRate");
                if (extraKeys.contains(key) && !e.extra.contains(key)) e.extra.insert(key, val);
                if (extraKeys.contains(key)) {
                    tot[key]++;
                    if (digitsRe.match(val).hasMatch()) num[key]++;
                }
            }

            int si = -1;
            for (int i = 0; i < SpeciesInfo::NSTATS; i++)
                if (key == QLatin1String(kStatKeys[i])) si = i;
            const bool isCatch = key == QLatin1String("catchRate");
            const bool isExp = key == QLatin1String("expYield");
            if (si >= 0 || isCatch || isExp) {
                SpeciesField &f = si >= 0 ? e.stat[si] : (isCatch ? e.catchRate : e.expYield);
                const bool isNum = digitsRe.match(val).hasMatch();
                tot[key]++;
                if (isNum) num[key]++;
                if (tot.value(key) == 1) {
                    f.text = val;
                    f.value = isNum ? val.toInt() : 0;
                }
            } else if (key == QLatin1String("types")) {
                typesTot++;
                if (typesTot == 1) {
                    const QRegularExpressionMatch tm = typesRe.match(val);
                    if (tm.hasMatch()) {
                        typesMatch = true;
                        e.type1 = tm.captured(1);
                        e.type2 = tm.captured(2).isEmpty() ? QStringLiteral("TYPE_NONE") : tm.captured(2);
                    }
                }
            } else if (key == QLatin1String("speciesName")) {
                const QRegularExpressionMatch nm = nameRe.match(val);
                e.name = nm.hasMatch() ? nm.captured(1) : val;
            } else if (key == QLatin1String("natDexNum")) {
                if (val.startsWith(QLatin1String("NATIONAL_DEX_"))) dexSym = val;
            } else if (key == QLatin1String("frontPic")) {
                if (val.startsWith(QLatin1String("gMonFrontPic_"))) frontSym = val;
            } else if (key == QLatin1String("backPic")) {
                if (val.startsWith(QLatin1String("gMonBackPic_"))) backSym = val;
            }
        }
        if (in) warn(QString::fromUtf8("%1: o último bloco (%2) não fechou; ignorado.").arg(rel, e.id));
    }

    // ids repetidos (por #if/#else): fica so o primeiro, travado
    QMap<QString, int> cnt;
    for (const SpeciesInfo &e : raw) cnt[e.id]++;
    QList<SpeciesInfo> out;
    QSet<QString> seen;
    for (SpeciesInfo e : raw) {
        if (seen.contains(e.id)) continue;
        seen.insert(e.id);
        if (cnt.value(e.id) > 1) {
            e.locked = true;
            e.lockedReason = QString::fromUtf8("%1 aparece %2 vezes nos .h (por #if/#else): edite direto no .h.").arg(e.id).arg(cnt.value(e.id));
            for (int i = 0; i < SpeciesInfo::NSTATS; i++) e.stat[i].editable = false;
            e.catchRate.editable = false;
            e.expYield.editable = false;
            for (auto nxi = e.nx.begin(); nxi != e.nx.end(); ++nxi) nxi->editable = false;
            for (auto cxi = e.cx.begin(); cxi != e.cx.end(); ++cxi) cxi->editable = false;
            e.typesEditable = false;
        }
        if (e.name.isEmpty()) e.name = e.id.mid(8);
        out.append(e);
    }
    if (out.isEmpty()) warn(QString::fromUtf8("Nenhuma espécie encontrada."));
    return out;
}

bool save(const QString &projectDir, const SpeciesInfo &e, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m;
        return false;
    };
    if (e.locked) return fail(e.lockedReason);
    const QString path = projectDir + QLatin1Char('/') + e.file;
    bool exists = false, crlf = false;
    const QString text = readText(path, &exists, &crlf);
    if (!exists) return fail(QString::fromUtf8("Não consegui ler %1.").arg(path));
    QStringList lines = text.split(QLatin1Char('\n'));

    const QRegularExpression startRe(QString::fromLatin1("^\\s*\\[") + QRegularExpression::escape(e.id) + QString::fromLatin1("\\]\\s*="));
    static const QRegularExpression anyStart = rx(R"RX(^\s*\[SPECIES_\w+\]\s*=)RX");
    static const QRegularExpression endRe = rx(R"RX(^    \},?\s*$)RX");
    int start = -1, nStart = 0;
    for (int i = 0; i < lines.size(); i++) {
        if (startRe.match(lines.at(i)).hasMatch()) {
            if (start < 0) start = i;
            nStart++;
        }
    }
    if (nStart != 1) return fail(QString::fromUtf8("%1: bloco achado %2x em %3 (esperado 1). Nada foi gravado.").arg(e.id).arg(nStart).arg(e.file));
    int end = -1;
    for (int i = start + 1; i < lines.size(); i++) {
        if (endRe.match(lines.at(i)).hasMatch()) { end = i; break; }
        if (anyStart.match(lines.at(i)).hasMatch()) break;
    }
    if (end < 0) return fail(QString::fromUtf8("%1: não achei o fim do bloco. Nada foi gravado.").arg(e.id));

    QStringList errors;
    bool changed = false;
    auto numField = [&](const QString &key, const SpeciesField &f) {
        if (!f.editable) return;
        const QRegularExpression re(QString::fromLatin1("^(\\s*\\.") + key + QString::fromLatin1("\\s*=\\s*)(\\d+)(\\s*,.*)$"));
        int found = -1, count = 0;
        for (int i = start; i <= end; i++) {
            if (re.match(lines.at(i)).hasMatch()) { found = i; count++; }
        }
        if (count != 1) {
            errors << QString::fromUtf8("[%1] achada %2x (esperado 1)").arg(key).arg(count);
            return;
        }
        const QRegularExpressionMatch m = re.match(lines.at(found));
        if (m.captured(2).toInt() == f.value) return;
        lines[found] = m.captured(1) + QString::number(f.value) + m.captured(3);
        changed = true;
    };
    for (int i = 0; i < SpeciesInfo::NSTATS; i++) numField(QString::fromLatin1(kStatKeys[i]), e.stat[i]);
    numField(QStringLiteral("catchRate"), e.catchRate);
    numField(QStringLiteral("expYield"), e.expYield);

    // etapa 2b: numericos extras (EVs, eggCycles, friendship)
    for (auto nit = e.nx.constBegin(); nit != e.nx.constEnd(); ++nit) {
        const QString key = nit.key();
        const SpeciesField &f = nit.value();
        if (!f.editable) continue;
        const QRegularExpression nre(QString::fromLatin1("^(\\s*\\.") + key + QString::fromLatin1("\\s*=\\s*)(\\d+)(\\s*,.*)$"));
        int found = -1, count = 0;
        for (int i = start; i <= end; i++) {
            if (nre.match(lines.at(i)).hasMatch()) { found = i; count++; }
        }
        if (count == 1) {
            const QRegularExpressionMatch m = nre.match(lines.at(found));
            if (m.captured(2).toInt() != f.value) {
                lines[found] = m.captured(1) + QString::number(f.value) + m.captured(3);
                changed = true;
            }
        } else if (count == 0 && key.startsWith(QLatin1String("evYield_"))) {
            if (f.value == 0) continue;
            static const QRegularExpression evRe = rx(R"RX(^(\s*)\.evYield_\w+\s*=)RX");
            static const QRegularExpression expRe = rx(R"RX(^(\s*)\.expYield\s*=)RX");
            int at = -1;
            QString indent = QStringLiteral("        ");
            for (int i = start; i <= end; i++) {
                const QRegularExpressionMatch m2 = evRe.match(lines.at(i));
                if (m2.hasMatch()) { at = i; indent = m2.captured(1); }
            }
            if (at < 0) {
                for (int i = start; i <= end; i++) {
                    const QRegularExpressionMatch m3 = expRe.match(lines.at(i));
                    if (m3.hasMatch()) { at = i; indent = m3.captured(1); break; }
                }
            }
            if (at < 0) {
                errors << QString::fromUtf8("[%1] sem onde inserir").arg(key);
                continue;
            }
            lines.insert(at + 1, indent + QStringLiteral(".") + key + QStringLiteral(" = ") + QString::number(f.value) + QStringLiteral(","));
            end++;
            changed = true;
        } else {
            errors << QString::fromUtf8("[%1] achada %2x (esperado 1)").arg(key).arg(count);
        }
    }

    // etapa 2c: growthRate, genderRatio e eggGroups
    auto setValue = [&](const QString &key, const QString &newVal) {
        const QRegularExpression vre(QString::fromLatin1("^(\\s*\\.") + key + QString::fromLatin1("\\s*=\\s*)(.*?)(\\s*,\\s*(?://.*)?)$"));
        int found = -1, count = 0;
        for (int i = start; i <= end; i++) {
            if (vre.match(lines.at(i)).hasMatch()) { found = i; count++; }
        }
        if (count != 1) {
            errors << QString::fromUtf8("[%1] achada %2x (esperado 1)").arg(key).arg(count);
            return;
        }
        const QRegularExpressionMatch vm = vre.match(lines.at(found));
        if (vm.captured(2).trimmed() == newVal) return;
        lines[found] = vm.captured(1) + newVal + vm.captured(3);
        changed = true;
    };
    if (e.cx.value(QStringLiteral("growthRate")).editable)
        setValue(QStringLiteral("growthRate"), e.cx.value(QStringLiteral("growthRate")).value);
    if (e.cx.value(QStringLiteral("genderRatio")).editable)
        setValue(QStringLiteral("genderRatio"), e.cx.value(QStringLiteral("genderRatio")).value);
    if (e.cx.value(QStringLiteral("eggGroup1")).editable && e.cx.value(QStringLiteral("eggGroup2")).editable) {
        static const QRegularExpression ere = rx(R"RX(^(\s*\.eggGroups\s*=\s*)MON_EGG_GROUPS\(\s*(EGG_GROUP_\w+)\s*(?:,\s*(EGG_GROUP_\w+)\s*)?\)(\s*,.*)$)RX");
        int found = -1, count = 0;
        for (int i = start; i <= end; i++) {
            if (ere.match(lines.at(i)).hasMatch()) { found = i; count++; }
        }
        if (count != 1) {
            errors << QString::fromUtf8("[eggGroups] achada %1x (esperado 1)").arg(count);
        } else {
            const QRegularExpressionMatch em = ere.match(lines.at(found));
            const QString n1 = e.cx.value(QStringLiteral("eggGroup1")).value;
            const QString n2 = e.cx.value(QStringLiteral("eggGroup2")).value;
            const QString o1 = em.captured(2);
            const QString o2 = em.captured(3).isEmpty() ? o1 : em.captured(3);
            if (n1 != o1 || n2 != o2) {
                lines[found] = em.captured(1) + QStringLiteral("MON_EGG_GROUPS(") + n1 + QStringLiteral(", ") + n2 + QStringLiteral(")") + em.captured(4);
                changed = true;
            }
        }
    }

    // etapa 2d: itens e habilidades
    {
        const QStringList ikeys = QStringList() << QStringLiteral("itemCommon") << QStringLiteral("itemRare");
        for (const QString &key : ikeys) {
            const SpeciesChoice c = e.cx.value(key);
            if (!c.editable) continue;
            const QRegularExpression ire(QString::fromLatin1("^(\\s*\\.") + key + QString::fromLatin1("\\s*=\\s*)(ITEM_\\w+)(\\s*,.*)$"));
            int found = -1, count = 0;
            for (int i = start; i <= end; i++) {
                if (ire.match(lines.at(i)).hasMatch()) { found = i; count++; }
            }
            if (count == 1) {
                const QRegularExpressionMatch im = ire.match(lines.at(found));
                if (im.captured(2) != c.value) {
                    lines[found] = im.captured(1) + c.value + im.captured(3);
                    changed = true;
                }
            } else if (count == 0) {
                if (c.value == QLatin1String("ITEM_NONE")) continue;
                static const QRegularExpression evRe2 = rx(R"RX(^(\s*)\.evYield_\w+\s*=)RX");
                static const QRegularExpression cmRe2 = rx(R"RX(^(\s*)\.itemCommon\s*=)RX");
                static const QRegularExpression expRe2 = rx(R"RX(^(\s*)\.expYield\s*=)RX");
                int at = -1;
                QString indent = QStringLiteral("        ");
                if (key == QLatin1String("itemRare")) {
                    for (int i = start; i <= end; i++) {
                        const QRegularExpressionMatch m1 = cmRe2.match(lines.at(i));
                        if (m1.hasMatch()) { at = i; indent = m1.captured(1); break; }
                    }
                }
                if (at < 0) {
                    for (int i = start; i <= end; i++) {
                        const QRegularExpressionMatch m2 = evRe2.match(lines.at(i));
                        if (m2.hasMatch()) { at = i; indent = m2.captured(1); }
                    }
                }
                if (at < 0) {
                    for (int i = start; i <= end; i++) {
                        const QRegularExpressionMatch m3 = expRe2.match(lines.at(i));
                        if (m3.hasMatch()) { at = i; indent = m3.captured(1); break; }
                    }
                }
                if (at < 0) {
                    errors << QString::fromUtf8("[%1] sem onde inserir").arg(key);
                    continue;
                }
                lines.insert(at + 1, indent + QStringLiteral(".") + key + QStringLiteral(" = ") + c.value + QStringLiteral(","));
                end++;
                changed = true;
            } else {
                errors << QString::fromUtf8("[%1] achada %2x (esperado 1)").arg(key).arg(count);
            }
        }
        const SpeciesChoice b1 = e.cx.value(QStringLiteral("ability1"));
        const SpeciesChoice b2 = e.cx.value(QStringLiteral("ability2"));
        const SpeciesChoice b3 = e.cx.value(QStringLiteral("hiddenAbility"));
        if (b1.editable && b2.editable && b3.editable) {
            static const QRegularExpression abre = rx(R"RX(^(\s*\.abilities\s*=\s*)\{([^}]*)\}(\s*,.*)$)RX");
            int found = -1, count = 0;
            for (int i = start; i <= end; i++) {
                if (abre.match(lines.at(i)).hasMatch()) { found = i; count++; }
            }
            if (count != 1) {
                errors << QString::fromUtf8("[abilities] achada %1x (esperado 1)").arg(count);
            } else {
                const QRegularExpressionMatch am = abre.match(lines.at(found));
                const QStringList old = am.captured(2).split(QLatin1Char(','));
                const QString o1 = old.size() > 0 ? old.at(0).trimmed() : QString();
                const QString o2 = old.size() > 1 ? old.at(1).trimmed() : QString();
                const QString o3 = old.size() > 2 ? old.at(2).trimmed() : QStringLiteral("ABILITY_NONE");
                if (o1 != b1.value || o2 != b2.value || o3 != b3.value) {
                    lines[found] = am.captured(1) + QStringLiteral("{ ") + b1.value + QStringLiteral(", ") + b2.value
                                   + QStringLiteral(", ") + b3.value + QStringLiteral(" }") + am.captured(3);
                    changed = true;
                }
            }
        }
    }

    if (e.typesEditable) {
        static const QRegularExpression tre = rx(R"RX(^(\s*\.types\s*=\s*MON_TYPES\()([^)]*)(\)\s*,.*)$)RX");
        int found = -1, count = 0;
        for (int i = start; i <= end; i++) {
            if (tre.match(lines.at(i)).hasMatch()) { found = i; count++; }
        }
        if (count != 1) {
            errors << QString::fromUtf8("[.types] achada %1x (esperado 1)").arg(count);
        } else {
            const QRegularExpressionMatch m = tre.match(lines.at(found));
            const bool one = e.type2.isEmpty() || e.type2 == QLatin1String("TYPE_NONE");
            const QString nt = one ? e.type1 : e.type1 + QStringLiteral(", ") + e.type2;
            if (m.captured(2).trimmed() != nt) {
                lines[found] = m.captured(1) + nt + m.captured(3);
                changed = true;
            }
        }
    }
    if (!errors.isEmpty())
        return fail(QString::fromUtf8("%1: não achei no .h: %2. Nada foi gravado.").arg(e.id, errors.join(QStringLiteral("; "))));
    // etapa 3b: evolucoes (regrava o bloco .evolutions inteiro quando mudou)
    if (e.evoNote.isEmpty()) {
        static const QRegularExpression evStartRe = rx(R"RX(^\s*\.evolutions\s*=)RX");
        int evA = -1, evB = -1, evCnt = 0;
        for (int i = start; i <= end; i++) {
            if (evStartRe.match(lines.at(i)).hasMatch()) {
                if (evA < 0) evA = i;
                evCnt++;
            }
        }
        if (evCnt > 1)
            return fail(QString::fromUtf8("%1: .evolutions aparece %2x (esperado no máximo 1). Nada foi gravado.").arg(e.id).arg(evCnt));
        SpeciesInfo oldInfo;
        if (evCnt == 1) {
            int depth = 0;
            evB = evA;
            for (int i = evA; i <= end; i++) {
                depth += evoParenDelta(lines.at(i));
                evB = i;
                if (depth <= 0) break;
            }
            QStringList seg;
            for (int i = evA; i <= evB; i++) seg << lines.at(i);
            const QString segText = seg.join(QLatin1Char('\n'));
            oldInfo.evoRaw = segText;
            parseEvolutions(segText, 1, false, &oldInfo);
            evoAttachDirectives(&oldInfo);
            if (!oldInfo.evoNote.isEmpty())
                return fail(QString::fromUtf8("%1: o bloco .evolutions no .h está fora do padrão (%2). Nada foi gravado.").arg(e.id, oldInfo.evoNote));
        }
        const bool same = (evCnt == 1) ? (oldInfo.evos == e.evos && oldInfo.evoTail == e.evoTail) : e.evos.isEmpty();
        if (!same) {
            for (const EvoEntry &en : e.evos) {
                if (en.method.trimmed().isEmpty() || en.species.trimmed().isEmpty())
                    return fail(QString::fromUtf8("%1: preencha método e espécie de todas as evoluções. Nada foi gravado.").arg(e.id));
                for (const EvoCondition &c : en.conds) {
                    if (c.type.trimmed().isEmpty())
                        return fail(QString::fromUtf8("%1: condição sem tipo. Nada foi gravado.").arg(e.id));
                    for (const QString &x : c.args) {
                        if (x.trimmed().isEmpty())
                            return fail(QString::fromUtf8("%1: condição %2 com argumento vazio. Nada foi gravado.").arg(e.id, c.type));
                    }
                }
            }
            QString indent = QStringLiteral("        ");
            if (evCnt == 1) {
                const QString l0 = lines.at(evA);
                int k = 0;
                while (k < l0.size() && l0.at(k).isSpace()) k++;
                indent = l0.left(k);
            }
            const QString ind2 = indent + QStringLiteral("    ");
            auto evoOne = [](const EvoEntry &en) -> QString {
                const QString param = en.param.trimmed().isEmpty() ? QStringLiteral("0") : en.param.trimmed();
                QString s = QStringLiteral("{") + en.method.trimmed() + QStringLiteral(", ") + param + QStringLiteral(", ") + en.species.trimmed();
                if (!en.conds.isEmpty()) {
                    QStringList cs;
                    for (const EvoCondition &c : en.conds) {
                        QString one = QStringLiteral("{") + c.type.trimmed();
                        for (const QString &x : c.args) one += QStringLiteral(", ") + x.trimmed();
                        one += QStringLiteral("}");
                        cs << one;
                    }
                    s += QStringLiteral(", CONDITIONS(") + cs.join(QStringLiteral(", ")) + QStringLiteral(")");
                }
                return s + QStringLiteral("}");
            };
            QStringList nl;
            if (!e.evos.isEmpty()) {
                nl << indent + QStringLiteral(".evolutions = EVOLUTION(");
                for (int i = 0; i < e.evos.size(); i++) {
                    const EvoEntry &en = e.evos.at(i);
                    for (const QString &d : en.pre) nl << d;
                    QString t = ind2 + evoOne(en);
                    if (i + 1 < e.evos.size() || e.evoTrailComma) t += QLatin1Char(',');
                    nl << t;
                }
                for (const QString &d : e.evoTail) nl << d;
                nl << indent + QStringLiteral("),");
            }
            if (evCnt == 1) {
                for (int k = evB; k >= evA; k--) lines.removeAt(k);
                for (int k = 0; k < nl.size(); k++) lines.insert(evA + k, nl.at(k));
                end += nl.size() - (evB - evA + 1);
            } else if (!nl.isEmpty()) {
                for (int k = 0; k < nl.size(); k++) lines.insert(end + k, nl.at(k));
                end += nl.size();
            }
            changed = true;
        }
    }
    if (!changed) return true;

    QFile::remove(path + QStringLiteral(".prev"));
    QFile::copy(path, path + QStringLiteral(".prev"));
    QString outText = lines.join(QStringLiteral("\n"));
    if (crlf) outText.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly)) return fail(QString::fromUtf8("Não consegui abrir %1 para gravar.").arg(path));
    out.write(outText.toUtf8());
    if (!out.commit()) return fail(QString::fromUtf8("Falha ao gravar %1.").arg(path));
    return true;
}

QPixmap renderSprite(const QString &pngPath, const QString &palPath, int zoom, bool cropTop) {
    QImage img(pngPath);
    if (img.isNull()) return QPixmap();
    if (img.format() == QImage::Format_Indexed8) {
        QVector<QRgb> table;
        if (!palPath.isEmpty()) table = readJasc(palPath);
        if (table.isEmpty()) table = img.colorTable();
        while (table.size() < 256) table.append(qRgb(0, 0, 0));
        table[0] = qRgba(0, 0, 0, 0); // cor 0 = transparente
        img.setColorTable(table);
    }
    img = img.convertToFormat(QImage::Format_ARGB32);
    if (cropTop && img.height() > img.width()) img = img.copy(0, 0, img.width(), img.width());
    if (zoom > 1) img = img.scaled(img.width() * zoom, img.height() * zoom, Qt::IgnoreAspectRatio, Qt::FastTransformation);
    QPixmap pm(img.size());
    {
        QPainter p(&pm);
        const int cell = 8;
        for (int y = 0; y < pm.height(); y += cell)
            for (int x = 0; x < pm.width(); x += cell)
                p.fillRect(x, y, cell, cell, (((x / cell) + (y / cell)) % 2) ? QColor(204, 204, 204) : QColor(244, 244, 244));
        p.drawImage(0, 0, img);
    }
    return pm;
}

static quint32 crc32Of(const QByteArray &d) {
    static quint32 table[256];
    static bool ready = false;
    if (!ready) {
        for (quint32 n = 0; n < 256; n++) {
            quint32 c = n;
            for (int k = 0; k < 8; k++) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[n] = c;
        }
        ready = true;
    }
    quint32 c = 0xFFFFFFFFu;
    for (int i = 0; i < d.size(); i++) c = table[(c ^ static_cast<uchar>(d.at(i))) & 0xFFu] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

static void putU32(QByteArray &a, quint32 v) {
    a.append(static_cast<char>((v >> 24) & 0xFF));
    a.append(static_cast<char>((v >> 16) & 0xFF));
    a.append(static_cast<char>((v >> 8) & 0xFF));
    a.append(static_cast<char>(v & 0xFF));
}

static void pngChunk(QByteArray &out, const char *type, const QByteArray &data) {
    putU32(out, static_cast<quint32>(data.size()));
    QByteArray td(type, 4);
    td.append(data);
    out.append(td);
    putU32(out, crc32Of(td));
}

QImage loadIndexed(const QString &path, QString *err) {
    QImage img(path);
    if (img.isNull()) {
        if (err) *err = QString::fromUtf8("não consegui abrir %1").arg(path);
        return QImage();
    }
    if (img.format() != QImage::Format_Indexed8) {
        if (err) *err = QString::fromUtf8("o PNG não é indexado (precisa de paleta, até 16 cores)");
        return QImage();
    }
    return img;
}

int maxPixelIndex(const QImage &idx) {
    int m = 0;
    for (int y = 0; y < idx.height(); ++y) {
        const uchar *p = idx.constScanLine(y);
        for (int x = 0; x < idx.width(); ++x) m = qMax<int>(m, p[x]);
    }
    return m;
}

QVector<QRgb> loadPalette(const QString &palPath) {
    QVector<QRgb> t = readJasc(palPath);
    if (t.isEmpty()) return t;
    while (t.size() < 16) t.append(qRgb(0, 0, 0));
    if (t.size() > 16) t.resize(16);
    return t;
}

QPixmap renderFrames(const QImage &idx, const QVector<QRgb> &pal, int zoom, int selected, int gap) {
    if (idx.isNull() || idx.width() <= 0) return QPixmap();
    const int fw = idx.width();
    const int n = qMax(1, idx.height() / fw);
    const int cell = fw * zoom;
    QPixmap pm(n * cell + (n - 1) * gap, cell);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    const int check = 8;
    for (int f = 0; f < n; f++) {
        const int ox = f * (cell + gap);
        for (int y = 0; y < cell; y += check)
            for (int x = 0; x < cell; x += check)
                p.fillRect(ox + x, y, qMin(check, cell - x), qMin(check, cell - y),
                           (((x / check) + (y / check)) % 2) ? QColor(204, 204, 204) : QColor(244, 244, 244));
        QImage colored(fw, fw, QImage::Format_ARGB32);
        for (int y = 0; y < fw; y++) {
            const uchar *src = idx.constScanLine(f * fw + y);
            for (int x = 0; x < fw; x++) {
                const int i = src[x];
                colored.setPixel(x, y, i == 0 ? qRgba(0, 0, 0, 0) : (pal.value(i, qRgb(0, 0, 0)) | 0xFF000000u));
            }
        }
        p.drawImage(ox, 0, colored.scaled(cell, cell, Qt::IgnoreAspectRatio, Qt::FastTransformation));
        if (n > 1 && f == selected) {
            QPen pen(QColor(255, 160, 0));
            pen.setWidth(3);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            p.drawRect(ox + 1, 1, cell - 3, cell - 3);
        }
    }
    return pm;
}

QImage loadFootprint(const QString &path, QString *err) {
    QImage img(path);
    if (img.isNull()) {
        if (err) *err = QString::fromUtf8("não consegui abrir %1").arg(path);
        return QImage();
    }
    if (img.format() != QImage::Format_Mono && img.format() != QImage::Format_MonoLSB && img.format() != QImage::Format_Indexed8) {
        if (err) *err = QString::fromUtf8("o PNG não é indexado (precisa de paleta de 2 cores)");
        return QImage();
    }
    if (img.width() != 16 || img.height() != 16) {
        if (err) *err = QString::fromUtf8("tamanho %1×%2; a pegada precisa ser 16×16").arg(img.width()).arg(img.height());
        return QImage();
    }
    QImage out(16, 16, QImage::Format_Indexed8);
    QVector<QRgb> ct = img.colorTable();
    if (ct.size() < 2) { ct.clear(); ct << qRgb(255, 255, 255) << qRgb(98, 98, 98); }
    out.setColorTable(ct);
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) out.setPixel(x, y, img.pixelIndex(x, y));
    if (maxPixelIndex(out) > 1) {
        if (err) *err = QString::fromUtf8("a pegada só pode usar 2 cores (índices 0 e 1)");
        return QImage();
    }
    return out;
}

QString loadFootprintPng(const QString &projectDir, const QString &id, const QString &file, QString *note) {
    auto no = [note](const QString &m) {
        if (note) *note = m;
        return QString();
    };
    bool ex = false;
    const QString sp = readText(projectDir + QLatin1Char('/') + file, &ex);
    if (!ex) return no(QString::fromUtf8("não consegui ler %1.").arg(file));
    const QStringList sl = sp.split(QLatin1Char('\n'));
    int s = 0, e = 0;
    if (!cfFindBlock(sl, id, &s, &e)) return no(QString::fromUtf8("não achei o bloco da espécie."));
    static const QRegularExpression fre(QStringLiteral("^\\s*FOOTPRINT\\(\\s*(\\w+)\\s*\\)"));
    QString name;
    int n = 0;
    for (int i = s; i <= e; i++) {
        const QRegularExpressionMatch m = fre.match(sl.at(i));
        if (m.hasMatch()) { name = m.captured(1); n++; }
    }
    if (n == 0) return no(QString::fromUtf8("a espécie não usa FOOTPRINT(...) no próprio bloco."));
    if (n > 1) return no(QString::fromUtf8("FOOTPRINT(...) aparece mais de uma vez no bloco."));
    bool ok = false;
    const QString gfx = readText(projectDir + QStringLiteral("/src/data/graphics/pokemon.h"), &ok);
    if (!ok) return no(QString::fromUtf8("não consegui ler src/data/graphics/pokemon.h."));
    const bool gba = icCfgTrue(projectDir, QStringLiteral("P_GBA_STYLE_SPECIES_FOOTPRINTS"));
    const QRegularExpression gre(QStringLiteral("\\bgMonFootprint_") + QRegularExpression::escape(name)
                                 + QStringLiteral("\\s*\\[\\s*\\]\\s*=\\s*INC\\w+\\(\\s*\"([^\"]+?)\\.png\""));
    QStringList cands;
    QRegularExpressionMatchIterator it = gre.globalMatch(gfx);
    while (it.hasNext()) {
        const QString c = it.next().captured(1) + QStringLiteral(".png");
        if (!cands.contains(c)) cands << c;
    }
    QString pick;
    for (const QString &c : cands) {
        if (c.contains(QLatin1String("_gba")) == gba) { pick = c; break; }
    }
    if (pick.isEmpty() && !cands.isEmpty()) pick = cands.first();
    if (pick.isEmpty()) return no(QString::fromUtf8("não achei o PNG de gMonFootprint_%1 em pokemon.h.").arg(name));
    if (!QFile::exists(projectDir + QLatin1Char('/') + pick)) return no(QString::fromUtf8("%1 não existe.").arg(pick));
    if (note) note->clear();
    return pick;
}

bool writeFootprintPng(const QString &path, const QImage &idx, const QVector<QRgb> &pal, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m;
        return false;
    };
    if (idx.isNull() || idx.format() != QImage::Format_Indexed8)
        return fail(QString::fromUtf8("imagem não indexada; nada foi gravado."));
    if (idx.width() != 16 || idx.height() != 16)
        return fail(QString::fromUtf8("a pegada precisa ser 16×16 (veio %1×%2); nada foi gravado.").arg(idx.width()).arg(idx.height()));
    if (maxPixelIndex(idx) > 1)
        return fail(QString::fromUtf8("a pegada só pode usar os índices 0 e 1; nada foi gravado."));
    QByteArray raw;
    for (int y = 0; y < 16; y++) {
        raw.append('\0'); // filtro 0
        const uchar *p = idx.constScanLine(y);
        for (int x = 0; x < 16; x += 8) {
            int b = 0;
            for (int k = 0; k < 8; k++) b = (b << 1) | (p[x + k] & 1);
            raw.append(static_cast<char>(b));
        }
    }
    QByteArray z = qCompress(raw, 9);
    z.remove(0, 4);
    QByteArray ihdr;
    putU32(ihdr, 16);
    putU32(ihdr, 16);
    ihdr.append(static_cast<char>(1)); // 1 bit por pixel
    ihdr.append(static_cast<char>(3)); // paleta
    ihdr.append(static_cast<char>(0));
    ihdr.append(static_cast<char>(0));
    ihdr.append(static_cast<char>(0));
    QByteArray plte;
    for (int i = 0; i < 2; i++) {
        const QRgb c = pal.value(i, qRgb(0, 0, 0));
        plte.append(static_cast<char>(qRed(c)));
        plte.append(static_cast<char>(qGreen(c)));
        plte.append(static_cast<char>(qBlue(c)));
    }
    QByteArray out("\x89PNG\r\n\x1a\n", 8);
    pngChunk(out, "IHDR", ihdr);
    pngChunk(out, "PLTE", plte);
    pngChunk(out, "IDAT", z);
    pngChunk(out, "IEND", QByteArray());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return fail(QString::fromUtf8("não consegui abrir %1 para gravar.").arg(path));
    f.write(out);
    if (!f.commit()) return fail(QString::fromUtf8("falha ao gravar %1.").arg(path));
    return true;
}

bool loadFollowerInfo(const QString &projectDir, const QString &id, const QString &file,
                      QString *png, QString *palN, QString *palS, QString *note) {
    png->clear();
    palN->clear();
    palS->clear();
    auto no = [note](const QString &m) {
        if (note) *note = m;
        return false;
    };
    bool ex = false;
    const QString sp = readText(projectDir + QLatin1Char('/') + file, &ex);
    if (!ex) return no(QString::fromUtf8("não consegui ler %1.").arg(file));
    const QStringList sl = sp.split(QLatin1Char('\n'));
    int s = 0, e = 0;
    if (!cfFindBlock(sl, id, &s, &e)) return no(QString::fromUtf8("não achei o bloco da espécie."));
    const QString blk = sl.mid(s, e - s + 1).join(QLatin1Char('\n'));
    static const QRegularExpression ore(QStringLiteral(
        "\\bOVERWORLD\\(\\s*(\\w+)\\s*,\\s*\\w+\\s*,\\s*\\w+\\s*,\\s*\\w+\\s*,\\s*\\w+\\s*(?:,\\s*(\\w+)\\s*,\\s*(\\w+)\\s*)?\\)"));
    QRegularExpressionMatchIterator oi = ore.globalMatch(blk);
    int n = 0;
    QRegularExpressionMatch om;
    while (oi.hasNext()) { om = oi.next(); n++; }
    if (n == 0) return no(QString::fromUtf8("a espécie não usa OVERWORLD(...) no próprio bloco."));
    if (n > 1) return no(QString::fromUtf8("OVERWORLD(...) aparece mais de uma vez no bloco."));
    const QString tableSym = om.captured(1);
    bool ok = false;
    const QString tbl = readText(projectDir + QStringLiteral("/src/data/object_events/object_event_pic_tables_followers.h"), &ok);
    if (!ok) return no(QString::fromUtf8("não consegui ler object_event_pic_tables_followers.h."));
    const QRegularExpression tre(QStringLiteral("\\b") + QRegularExpression::escape(tableSym)
                                 + QStringLiteral("\\s*\\[\\s*\\]\\s*=\\s*\\{([^}]*)\\}"));
    const QRegularExpressionMatch tm = tre.match(tbl);
    if (!tm.hasMatch()) return no(QString::fromUtf8("não achei %1 em object_event_pic_tables_followers.h.").arg(tableSym));
    static const QRegularExpression pre(QStringLiteral("\\b(gObjectEventPic_\\w+)"));
    const QRegularExpressionMatch pm = pre.match(tm.captured(1));
    if (!pm.hasMatch()) return no(QString::fromUtf8("%1 não aponta para um gObjectEventPic_*.").arg(tableSym));
    const QString picSym = pm.captured(1);
    const QString gfx = readText(projectDir + QStringLiteral("/src/data/graphics/pokemon.h"), &ok);
    if (!ok) return no(QString::fromUtf8("não consegui ler src/data/graphics/pokemon.h."));
    const QRegularExpression gre(QStringLiteral("\\b") + QRegularExpression::escape(picSym)
                                 + QStringLiteral("\\s*\\[\\s*\\]\\s*=\\s*INC\\w+\\(\\s*\"([^\"]+?\\.png)\""));
    const QRegularExpressionMatch gm = gre.match(gfx);
    if (!gm.hasMatch()) return no(QString::fromUtf8("não achei o PNG de %1 em pokemon.h.").arg(picSym));
    const QString pick = gm.captured(1);
    if (!QFile::exists(projectDir + QLatin1Char('/') + pick)) return no(QString::fromUtf8("%1 não existe.").arg(pick));
    *png = pick;
    auto palPath = [&](const QString &sym) -> QString {
        if (sym.isEmpty()) return QString();
        const QRegularExpression r(QStringLiteral("\\b") + QRegularExpression::escape(sym)
                                   + QStringLiteral("\\s*\\[\\s*\\]\\s*=\\s*INC\\w+\\(\\s*\"([^\"]+?\\.pal)\""));
        const QRegularExpressionMatch m = r.match(gfx);
        if (!m.hasMatch()) return QString();
        const QString p = m.captured(1);
        return QFile::exists(projectDir + QLatin1Char('/') + p) ? p : QString();
    };
    *palN = palPath(om.captured(2));
    *palS = palPath(om.captured(3));
    if (note) {
        note->clear();
        if (palN->isEmpty())
            *note = QString::fromUtf8("sem paleta própria (OW_PKMN_OBJECTS_SHARE_PALETTES ou paleta não achada): as cores da prévia vêm do PNG.");
    }
    return true;
}

bool writeIndexedPng(const QString &path, const QImage &idx, const QVector<QRgb> &pal, QString *err) {
    if (path.section(QLatin1Char('/'), -1).startsWith(QLatin1String("footprint")))
        return writeFootprintPng(path, idx, pal, err);
    auto fail = [err](const QString &m) {
        if (err) *err = m;
        return false;
    };
    if (idx.isNull() || idx.format() != QImage::Format_Indexed8)
        return fail(QString::fromUtf8("imagem não indexada; nada foi gravado."));
    if (maxPixelIndex(idx) > 15)
        return fail(QString::fromUtf8("a imagem usa índice de cor acima de 15; nada foi gravado."));
    const int w = idx.width(), h = idx.height();
    QByteArray raw;
    raw.reserve(h * (1 + (w + 1) / 2));
    for (int y = 0; y < h; y++) {
        raw.append('\0'); // filtro 0
        const uchar *p = idx.constScanLine(y);
        for (int x = 0; x < w; x += 2) {
            const int hi = p[x] & 15;
            const int lo = (x + 1 < w) ? (p[x + 1] & 15) : 0;
            raw.append(static_cast<char>((hi << 4) | lo));
        }
    }
    QByteArray z = qCompress(raw, 9);
    z.remove(0, 4); // qCompress poe 4 bytes de tamanho na frente; o resto e o fluxo zlib
    QByteArray ihdr;
    putU32(ihdr, static_cast<quint32>(w));
    putU32(ihdr, static_cast<quint32>(h));
    ihdr.append(static_cast<char>(4)); // 4 bits por pixel
    ihdr.append(static_cast<char>(3)); // paleta
    ihdr.append(static_cast<char>(0));
    ihdr.append(static_cast<char>(0));
    ihdr.append(static_cast<char>(0));
    QByteArray plte;
    for (int i = 0; i < 16; i++) {
        const QRgb c = pal.value(i, qRgb(0, 0, 0));
        plte.append(static_cast<char>(qRed(c)));
        plte.append(static_cast<char>(qGreen(c)));
        plte.append(static_cast<char>(qBlue(c)));
    }
    QByteArray out("\x89PNG\r\n\x1a\n", 8);
    pngChunk(out, "IHDR", ihdr);
    pngChunk(out, "PLTE", plte);
    pngChunk(out, "IDAT", z);
    pngChunk(out, "IEND", QByteArray());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return fail(QString::fromUtf8("não consegui abrir %1 para gravar.").arg(path));
    f.write(out);
    if (!f.commit()) return fail(QString::fromUtf8("falha ao gravar %1.").arg(path));
    return true;
}

} // namespace SpeciesData
