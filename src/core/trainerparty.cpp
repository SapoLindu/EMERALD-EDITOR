#include "trainerparty.h"

#include <QDir>
#include <QFile>
#include <QImage>
#include <QRegularExpression>
#include <QVector>
#include <QSet>
#include <QHash>
#include <QFileInfo>
#include <QDirIterator>
#include <algorithm>

namespace {

QString readText(const QString &path, bool *ok) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (ok) *ok = false;
        return QString();
    }
    if (ok) *ok = true;
    QString t = QString::fromUtf8(f.readAll());
    t.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    return t;
}

// Porta de upd_comment: diz se a linha termina dentro de um comentario /* */
bool updComment(const QString &line, bool inc) {
    int pos = 0;
    while (true) {
        if (inc) {
            const int j = line.indexOf(QStringLiteral("*/"), pos);
            if (j < 0) return true;
            inc = false;
            pos = j + 2;
        } else {
            const int j = line.indexOf(QStringLiteral("/*"), pos);
            if (j < 0) return false;
            inc = true;
            pos = j + 2;
        }
    }
}

struct Span {
    QString id;
    int head = 0;
    int end = 0;
};

QList<Span> findSpans(const QStringList &lines) {
    static const QRegularExpression hdr(QStringLiteral("^===\\s*(.+?)\\s*===\\s*$"));
    QList<QPair<QString, int>> heads;
    bool inc = false;
    for (int i = 0; i < lines.size(); i++) {
        if (!inc) {
            const QRegularExpressionMatch m = hdr.match(lines.at(i));
            if (m.hasMatch())
                heads.append(qMakePair(m.captured(1), i));
        }
        inc = updComment(lines.at(i), inc);
    }
    QList<Span> spans;
    for (int k = 0; k < heads.size(); k++) {
        Span s;
        s.id = heads.at(k).first;
        s.head = heads.at(k).second;
        s.end = (k + 1 < heads.size()) ? heads.at(k + 1).second : lines.size();
        spans.append(s);
    }
    return spans;
}

const QRegularExpression &kvRx() {
    static const QRegularExpression rx(QStringLiteral("^([A-Za-z][A-Za-z ]*?)\\s*:\\s*(.*)$"));
    return rx;
}

QMap<QString, int> parseStatsLine(const QString &s) {
    static const QRegularExpression rx(QStringLiteral("^\\s*(\\d+)\\s+([A-Za-z]+)\\s*$"));
    static const QMap<QString, QString> alias = {
        {QStringLiteral("hp"), QStringLiteral("HP")},     {QStringLiteral("atk"), QStringLiteral("Atk")},
        {QStringLiteral("def"), QStringLiteral("Def")},   {QStringLiteral("spa"), QStringLiteral("SpA")},
        {QStringLiteral("spd"), QStringLiteral("SpD")},   {QStringLiteral("spe"), QStringLiteral("Spe")},
        {QStringLiteral("spatk"), QStringLiteral("SpA")}, {QStringLiteral("spdef"), QStringLiteral("SpD")},
        {QStringLiteral("speed"), QStringLiteral("Spe")}};
    QMap<QString, int> d;
    for (const QString &part : s.split(QLatin1Char('/'))) {
        const QRegularExpressionMatch m = rx.match(part);
        if (!m.hasMatch()) continue;
        const QString k = alias.value(m.captured(2).toLower());
        if (!k.isEmpty()) d.insert(k, m.captured(1).toInt());
    }
    return d;
}

PartyMon parseMon(const QStringList &g) {
    static const QRegularExpression genderRx(QStringLiteral("\\s*\\((M|F)\\)\\s*$"));
    static const QRegularExpression nickRx(QStringLiteral("^(.*?)\\s*\\(([^()]+)\\)\\s*$"));
    PartyMon m;
    const QString first = g.first();
    QString left = first;
    const int at = first.indexOf(QStringLiteral(" @ "));
    if (at >= 0) {
        left = first.left(at);
        m.item = first.mid(at + 3).trimmed();
    } else {
        if (left.endsWith(QLatin1Char('@'))) left.chop(1);
        left = left.trimmed();
    }
    const QRegularExpressionMatch gm = genderRx.match(left);
    if (gm.hasMatch()) {
        m.gender = gm.captured(1);
        left = left.left(gm.capturedStart(0));
    }
    left = left.trimmed();
    const QRegularExpressionMatch nm = nickRx.match(left);
    if (nm.hasMatch() && !nm.captured(1).isEmpty()) {
        m.nick = nm.captured(1).trimmed();
        left = nm.captured(2).trimmed();
    }
    m.species = left;
    for (int i = 1; i < g.size(); i++) {
        const QString &s = g.at(i);
        if (s.startsWith(QLatin1Char('-'))) {
            const QString mv = s.mid(1).trimmed();
            if (!mv.isEmpty()) m.moves.append(mv);
            continue;
        }
        const QRegularExpressionMatch km = kvRx().match(s);
        if (km.hasMatch()) {
            const QString k = km.captured(1).toLower();
            const QString v = km.captured(2).trimmed();
            if (k == QLatin1String("level")) m.level = v;
            else if (k == QLatin1String("ability")) m.ability = v;
            else if (k == QLatin1String("ivs")) m.ivs = parseStatsLine(v);
            else if (k == QLatin1String("evs")) m.evs = parseStatsLine(v);
            else if (k == QLatin1String("ball")) m.ball = v;
            else if (k == QLatin1String("happiness")) m.happiness = v;
            else if (k == QLatin1String("shiny")) m.shiny = v;
            else if (k == QLatin1String("dynamax level")) m.dynamax = v;
            else if (k == QLatin1String("gigantamax")) m.gmax = v;
            else if (k == QLatin1String("tera type")) m.tera = v;
            else if (k == QLatin1String("nature")) m.nature = v;
            else m.extra.append(s);
            continue;
        }
        static const QRegularExpression natRx(QStringLiteral("^(\\S+)\\s+Nature$"), QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch nat = natRx.match(s);
        if (nat.hasMatch()) {
            m.nature = nat.captured(1);
            continue;
        }
        m.extra.append(s);
    }
    return m;
}

QString normDifficulty(const QString &v) {
    const QString l = v.trimmed().toLower();
    if (l == QLatin1String("easy")) return QStringLiteral("Easy");
    if (l == QLatin1String("normal") || l == QLatin1String("medium")) return QStringLiteral("Normal");
    if (l == QLatin1String("hard")) return QStringLiteral("Hard");
    return v.trimmed();
}

// Leitura apenas: comentarios e linhas '#' dentro do bloco sao ignorados aqui.
PartyBlock parseBlock(const QStringList &body) {
    PartyBlock b;
    {   // locked/tail: porta de parse_block do Python
        QList<char> kinds;
        bool inc0 = false;
        for (const QString &l : body) {
            const QString s0 = l.trimmed();
            const bool was0 = inc0;
            inc0 = updComment(l, inc0);
            if (was0 || s0.startsWith(QStringLiteral("/*"))) kinds.append('c');
            else if (s0.startsWith(QLatin1Char('#'))) kinds.append('p');
            else if (s0.isEmpty()) kinds.append('b');
            else kinds.append('t');
        }
        int lastT = -1;
        for (int i = 0; i < kinds.size(); i++)
            if (kinds.at(i) == 't') lastT = i;
        for (int i = 0; i <= lastT; i++)
            if (kinds.at(i) == 'c' || kinds.at(i) == 'p') b.locked = true;
        for (int i = lastT + 1; i < body.size(); i++)
            b.tail.append(body.at(i));
    }
    QList<QStringList> groups;
    QStringList cur;
    bool inc = false;
    for (const QString &l : body) {
        const QString s = l.trimmed();
        const bool was = inc;
        inc = updComment(l, inc);
        if (was || s.startsWith(QStringLiteral("/*")) || s.startsWith(QLatin1Char('#')))
            continue;
        if (s.isEmpty()) {
            if (!cur.isEmpty()) groups.append(cur);
            cur.clear();
        } else {
            cur.append(s);
        }
    }
    if (!cur.isEmpty()) groups.append(cur);

    if (!groups.isEmpty() && kvRx().match(groups.first().first()).hasMatch()) {
        for (const QString &s : groups.first()) {
            const QRegularExpressionMatch m = kvRx().match(s);
            if (m.hasMatch())
                b.header.append(qMakePair(m.captured(1).trimmed(), m.captured(2).trimmed()));
            else
                b.header.append(qMakePair(QString(), s));
        }
        groups.removeFirst();
    }
    for (const QStringList &g : groups)
        b.mons.append(parseMon(g));

    for (const auto &kv : b.header) {
        if (kv.first.toLower() == QLatin1String("difficulty"))
            b.difficulty = normDifficulty(kv.second);
    }
    return b;
}

QString pascal(const QString &name) {
    QString out;
    const QStringList parts = name.split(QLatin1Char('_'), Qt::SkipEmptyParts);
    for (const QString &p : parts)
        out += p.left(1).toUpper() + p.mid(1);
    return out;
}

// Procura gTrainerPalette_<Pascal> em src/data/graphics/trainers.h. Devolve "" se a paleta
// estiver no proprio PNG (ou se nao achar).
QString paletteFromHeader(const QString &projectDir, const QString &name) {
    bool ok = false;
    const QString t = readText(projectDir + QStringLiteral("/src/data/graphics/trainers.h"), &ok);
    if (!ok) return QString();
    static const QRegularExpression rx(QStringLiteral(
        "gTrainerPalette_(\\w+)\\s*\\[\\s*\\]\\s*=\\s*INCGFX_U16\\(\\s*\"([^\"]+)\""));
    const QString want = pascal(name);
    QRegularExpressionMatchIterator it = rx.globalMatch(t);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        if (m.captured(1) != want) continue;
        QString inc = m.captured(2);
        if (inc.endsWith(QLatin1String(".png"))) return QString();
        static const QRegularExpression ext(QStringLiteral("\\.(gbapal|pal)(\\.lz)?$"));
        inc.replace(ext, QStringLiteral(".pal"));
        return projectDir + QLatin1Char('/') + inc;
    }
    return QString();
}

bool readPal(const QString &path, QVector<QRgb> *out) {
    bool ok = false;
    const QString t = readText(path, &ok);
    if (!ok) return false;
    const QStringList L = t.split(QLatin1Char('\n'));
    if (L.size() < 3 || L.at(0).trimmed() != QLatin1String("JASC-PAL")) return false;
    const int n = L.at(2).trimmed().toInt();
    for (int i = 0; i < n && 3 + i < L.size(); i++) {
        const QStringList p = L.at(3 + i).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (p.size() < 3) return false;
        out->append(qRgb(p.at(0).toInt(), p.at(1).toInt(), p.at(2).toInt()));
    }
    return !out->isEmpty();
}

} // namespace

QString PartyBlock::get(const QString &key) const {
    for (const auto &kv : header) {
        if (kv.first.compare(key, Qt::CaseInsensitive) == 0)
            return kv.second;
    }
    return QString();
}

const PartyBlock *TrainerEntry::mainBlock() const {
    auto it = blocks.constFind(QStringLiteral("Normal"));
    if (it != blocks.constEnd()) return &it.value();
    if (blocks.isEmpty()) return nullptr;
    return &blocks.constBegin().value();
}

QString TrainerEntry::name() const {
    const PartyBlock *b = mainBlock();
    return b ? b->get(QStringLiteral("Name")) : QString();
}

QString TrainerEntry::className() const {
    const PartyBlock *b = mainBlock();
    return b ? b->get(QStringLiteral("Class")) : QString();
}

QString TrainerEntry::pic() const {
    const PartyBlock *b = mainBlock();
    return b ? b->get(QStringLiteral("Pic")) : QString();
}

namespace TrainerParty {

QList<TrainerEntry> loadAll(const QString &projectDir, QStringList *warnings) {
    QList<TrainerEntry> out;
    QMap<QString, int> index;
    QDir dir(projectDir + QStringLiteral("/src/data"));
    if (!dir.exists()) {
        if (warnings) warnings->append(QStringLiteral("pasta src/data nao encontrada em %1").arg(projectDir));
        return out;
    }
    const QStringList files = dir.entryList(QStringList() << QStringLiteral("*.party"), QDir::Files, QDir::Name);
    for (const QString &fn : files) {
        if (fn == QLatin1String("battle_partners.party")) continue;
        bool ok = false;
        const QString text = readText(dir.filePath(fn), &ok);
        if (!ok) {
            if (warnings) warnings->append(QStringLiteral("nao consegui ler %1").arg(fn));
            continue;
        }
        const QString relFile = QStringLiteral("src/data/") + fn;
        const QStringList lines = text.split(QLatin1Char('\n'));
        const QList<Span> spans = findSpans(lines);
        for (const Span &sp : spans) {
            PartyBlock b = parseBlock(lines.mid(sp.head + 1, sp.end - sp.head - 1));
            b.startLine = sp.head;
            b.endLine = sp.end;
            const int idx = index.value(sp.id, -1);
            if (idx < 0) {
                TrainerEntry e;
                e.id = sp.id;
                e.file = relFile;
                e.blocks.insert(b.difficulty, b);
                out.append(e);
                index.insert(sp.id, out.size() - 1);
            } else if (out.at(idx).file != relFile) {
                if (warnings) warnings->append(QStringLiteral("%1 aparece tambem em %2 (ignorado, vale %3)")
                                                   .arg(sp.id, relFile, out.at(idx).file));
            } else {
                if (out.at(idx).blocks.contains(b.difficulty) && warnings)
                    warnings->append(QStringLiteral("%1 tem dois blocos %2 em %3 (vale o ultimo)")
                                         .arg(sp.id, b.difficulty, relFile));
                out[idx].blocks.insert(b.difficulty, b);
            }
        }
    }
    return out;
}

QString picFileName(const QString &picName) {
    QString n = picName.trimmed().toLower();
    n.replace(QLatin1Char(' '), QLatin1Char('_'));
    static const QRegularExpression bad(QStringLiteral("[^a-z0-9_]"));
    n.remove(bad);
    return n;
}

QPixmap loadPic(const QString &projectDir, const QString &picName, QString *warning, bool keepBackground) {
    const QString name = picFileName(picName);
    if (name.isEmpty()) {
        if (warning) *warning = QStringLiteral("trainer sem campo Pic.");
        return QPixmap();
    }
    const QString png = projectDir + QStringLiteral("/graphics/trainers/front_pics/") + name + QStringLiteral(".png");
    QImage img(png);
    if (img.isNull()) {
        if (warning) *warning = QStringLiteral("sprite '%1.png' nao encontrado em graphics/trainers/front_pics.").arg(name);
        return QPixmap();
    }
    if (img.format() == QImage::Format_Indexed8) {
        QStringList cands;
        const QString fromHeader = paletteFromHeader(projectDir, name);
        if (!fromHeader.isEmpty()) cands << fromHeader;
        cands << projectDir + QStringLiteral("/graphics/trainers/palettes/") + name + QStringLiteral(".pal");
        cands << projectDir + QStringLiteral("/graphics/trainers/front_pics/") + name + QStringLiteral(".pal");
        QVector<QRgb> table;
        for (const QString &c : cands) {
            table.clear();
            if (QFile::exists(c) && readPal(c, &table)) break;
            table.clear();
        }
        if (table.isEmpty())
            table = img.colorTable(); // paleta embutida no PNG
        if (!table.isEmpty()) {
            while (table.size() < 256) table.append(qRgb(0, 0, 0));
            if (!keepBackground)
                table[0] = qRgba(0, 0, 0, 0); // indice 0 = fundo transparente
            img.setColorTable(table);
        }
    }
    return QPixmap::fromImage(img.convertToFormat(QImage::Format_ARGB32));
}

} // namespace TrainerParty


namespace TrainerParty {

QStringList classConstants(const QString &projectDir) {
    static const QRegularExpression tableRx(QStringLiteral("\\[\\s*TRAINER_CLASS_([A-Z0-9_]+)\\s*\\]\\s*="));
    static const QRegularExpression defRx(QStringLiteral("\\bTRAINER_CLASS_([A-Z0-9_]+)\\b"));
    QStringList consts;
    bool ok = false;
    QString t = readText(projectDir + QStringLiteral("/src/battle_main.c"), &ok);
    if (ok) {
        QRegularExpressionMatchIterator it = tableRx.globalMatch(t);
        while (it.hasNext()) consts << it.next().captured(1);
    }
    if (consts.isEmpty()) {
        t = readText(projectDir + QStringLiteral("/include/constants/trainers.h"), &ok);
        if (ok) {
            QRegularExpressionMatchIterator it = defRx.globalMatch(t);
            while (it.hasNext()) consts << it.next().captured(1);
        }
    }
    QStringList out;
    QSet<QString> seen;
    for (const QString &c : consts) {
        if (c == QLatin1String("COUNT") || c.endsWith(QLatin1String("_COUNT")) || seen.contains(c))
            continue;
        seen.insert(c);
        QStringList words = c.split(QLatin1Char('_'), Qt::SkipEmptyParts);
        for (QString &w : words)
            w = w.left(1) + w.mid(1).toLower();
        out << words.join(QLatin1Char(' '));
    }
    return out;
}

QStringList picFiles(const QString &projectDir, const QString &subdir) {
    QDir d(projectDir + QStringLiteral("/graphics/trainers/") + subdir);
    QStringList out;
    const QFileInfoList list = d.entryInfoList(QStringList() << QStringLiteral("*.png"), QDir::Files, QDir::Name);
    for (const QFileInfo &fi : list)
        out << fi.completeBaseName();
    return out;
}

} // namespace TrainerParty


namespace {

bool isExcludedDir(const QString &part) {
    static const QStringList d = {QStringLiteral(".git"), QStringLiteral("build"), QStringLiteral("tools"),
                                  QStringLiteral(".vscode"), QStringLiteral("__pycache__"),
                                  QStringLiteral("node_modules"), QStringLiteral("test"), QStringLiteral("docs")};
    return d.contains(part);
}

bool isAutogen(const QString &rel) { // gerados pelo trainerproc
    return rel == QLatin1String("src/data/trainers.h") || rel == QLatin1String("src/data/trainers_frlg.h")
        || rel == QLatin1String("src/data/debug_trainers.h");
}

const QRegularExpression &badConstRx() {
    static const QRegularExpression rx(QStringLiteral("_(COUNT|START|END|LAST|FIRST|MAX)$"));
    return rx;
}

int depthOf(QString s) {
    static const QRegularExpression strRx(QString::fromLatin1(R"rx("(?:[^"\\]|\\.)*")rx"));
    s.replace(strRx, QStringLiteral("\"\""));
    int d = 0;
    for (const QChar ch : s) {
        if (ch == QLatin1Char('(') || ch == QLatin1Char('{') || ch == QLatin1Char('[')) d++;
        else if (ch == QLatin1Char(')') || ch == QLatin1Char('}') || ch == QLatin1Char(']')) d--;
    }
    return d;
}

// Porta de capture_block: devolve a ultima linha do bloco que comeca em i
int captureBlock(const QStringList &L, int i) {
    int j = i, d = depthOf(L.at(i));
    while (d > 0 && j + 1 < L.size() && j - i < 40) {
        j++;
        d += depthOf(L.at(j));
    }
    if (d > 0) return i;
    if (j == i && L.at(i).trimmed().endsWith(QLatin1Char('=')) && i + 1 < L.size()
        && L.at(i + 1).trimmed().startsWith(QLatin1Char('{'))) {
        j = i + 1;
        d = depthOf(L.at(i + 1));
        while (d > 0 && j + 1 < L.size() && j - i < 40) {
            j++;
            d += depthOf(L.at(j));
        }
        if (d > 0) return i;
    }
    return j;
}

QString classConstName(const QString &name) {
    static const QRegularExpression rx(QStringLiteral("[^A-Za-z0-9]+"));
    QString s = name.trimmed();
    s.replace(rx, QStringLiteral("_"));
    while (s.startsWith(QLatin1Char('_'))) s.remove(0, 1);
    while (s.endsWith(QLatin1Char('_'))) s.chop(1);
    s = s.toUpper();
    if (s.isEmpty()) return QString();
    return s.startsWith(QLatin1String("TRAINER_CLASS_")) ? s : QStringLiteral("TRAINER_CLASS_") + s;
}

bool readLines(const QString &path, QStringList *lines, bool *crlf) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    QString t = QString::fromUtf8(f.readAll());
    *crlf = t.contains(QStringLiteral("\r\n"));
    t.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    *lines = t.split(QLatin1Char('\n'));
    return true;
}

bool writeLines(const QString &path, const QStringList &lines, bool crlf) {
    QString t = lines.join(QLatin1Char('\n'));
    if (crlf) t.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    const QByteArray b = t.toUtf8();
    return f.write(b) == b.size();
}

// .c/.h/.inc de src e include, fora das pastas excluidas e dos gerados (relativos ao projeto)
QStringList sourceFiles(const QString &projectDir) {
    QStringList out;
    const QDir root(projectDir);
    const QStringList subs = {QStringLiteral("src"), QStringLiteral("include")};
    for (const QString &sub : subs) {
        QDirIterator it(projectDir + QLatin1Char('/') + sub, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString p = it.next();
            if (!(p.endsWith(QLatin1String(".c")) || p.endsWith(QLatin1String(".h")) || p.endsWith(QLatin1String(".inc"))))
                continue;
            const QString rel = root.relativeFilePath(p);
            bool skip = isAutogen(rel);
            for (const QString &part : rel.split(QLatin1Char('/'))) {
                if (isExcludedDir(part)) { skip = true; break; }
            }
            if (!skip) out << rel;
        }
    }
    out.sort();
    out.removeDuplicates();
    return out;
}

// Porta de scan_consts: #define PREFIXO_X e entradas de enum PREFIXO_X, / PREFIXO_X = ...,
QStringList scanConsts(const QString &projectDir, const QString &prefix, const QString &hint) {
    const QRegularExpression r1(QStringLiteral("^\\s*#define\\s+(") + prefix + QStringLiteral("[A-Z0-9_]+)\\b"),
                                QRegularExpression::MultilineOption);
    const QRegularExpression r2(QStringLiteral("^\\s*(") + prefix + QStringLiteral("[A-Z0-9_]+)\\s*(?:=[^,\\n]*)?,"),
                                QRegularExpression::MultilineOption);
    QStringList paths;
    QDirIterator it(projectDir + QStringLiteral("/include/constants"), QStringList() << QStringLiteral("*.h"),
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString p = it.next();
        if (QFileInfo(p).completeBaseName().toLower().contains(hint)) paths << p;
    }
    paths.sort();
    QStringList out;
    QSet<QString> seen;
    for (const QString &p : paths) {
        bool ok = false;
        const QString t = readText(p, &ok);
        if (!ok) continue;
        for (const QRegularExpression *rx : {&r1, &r2}) {
            QRegularExpressionMatchIterator mi = rx->globalMatch(t);
            while (mi.hasNext()) {
                const QString n = mi.next().captured(1);
                if (seen.contains(n) || badConstRx().match(n).hasMatch()) continue;
                seen.insert(n);
                out << n;
            }
        }
    }
    return out;
}

} // namespace

namespace TrainerParty {

QString constTitle(const QString &name) {
    QString s = name;
    s.replace(QLatin1Char('_'), QLatin1Char(' '));
    QString out;
    bool prevLetter = false;
    for (const QChar ch : s) {
        if (ch.isLetter()) {
            out += prevLetter ? ch.toLower() : ch.toUpper();
            prevLetter = true;
        } else {
            out += ch;
            prevLetter = false;
        }
    }
    return out.simplified();
}

QStringList startingStatuses(const QString &projectDir) {
    const QString pre = QStringLiteral("STARTING_STATUS_");
    QStringList names;
    for (const QString &n : scanConsts(projectDir, pre, QStringLiteral("battle")))
        names << n.mid(pre.size());
    bool ok = false;
    const QString t = readText(projectDir + QStringLiteral("/include/constants/battle.h"), &ok);
    if (ok) {
        static const QRegularExpression defs(QStringLiteral("#define\\s+STARTING_STATUS_DEFINITIONS\\(\\w+\\)(.*?)\\n\\n"),
                                             QRegularExpression::DotMatchesEverythingOption);
        static const QRegularExpression fRx(QStringLiteral("\\bF\\(\\s*([A-Z0-9_]+)\\s*,"));
        const QRegularExpressionMatch m = defs.match(t);
        if (m.hasMatch()) {
            QRegularExpressionMatchIterator it = fRx.globalMatch(m.captured(1));
            while (it.hasNext()) names << it.next().captured(1);
        }
    }
    QSet<QString> out;
    for (const QString &n : names) {
        if (n == QLatin1String("NONE") || n == QLatin1String("DEFINITIONS") || n.endsWith(QLatin1String("_COUNT"))
            || n.endsWith(QLatin1String("_DEFINITIONS")))
            continue;
        out.insert(constTitle(n));
    }
    QStringList list = out.values();
    list.sort(Qt::CaseInsensitive);
    return list;
}

QStringList battleItems(const QString &projectDir, bool *fallbackAll) {
    if (fallbackAll) *fallbackAll = false;
    QStringList out;
    QSet<QString> seen;
    bool ok = false;
    const QString t = readText(projectDir + QStringLiteral("/src/data/items.h"), &ok);
    if (ok) {
        static const QRegularExpression start(QStringLiteral("^\\s*\\[\\s*(ITEM_[A-Z0-9_]+)\\s*\\]\\s*="),
                                              QRegularExpression::MultilineOption);
        QList<QPair<QString, int>> marks;
        QRegularExpressionMatchIterator it = start.globalMatch(t);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            marks.append(qMakePair(m.captured(1), int(m.capturedStart(0))));
        }
        for (int k = 0; k < marks.size(); k++) {
            const QString &c = marks.at(k).first;
            const int from = marks.at(k).second;
            const int to = (k + 1 < marks.size()) ? marks.at(k + 1).second : t.size();
            const QString block = t.mid(from, to - from);
            if (c == QLatin1String("ITEM_NONE") || !block.contains(QLatin1String(".battleUsage"))
                || block.contains(QLatin1String("EFFECT_ITEM_THROW_BALL")))
                continue;
            const QString title = constTitle(c.mid(5));
            if (!seen.contains(title)) { seen.insert(title); out << title; }
        }
    }
    if (out.isEmpty()) {
        if (fallbackAll) *fallbackAll = true;
        for (const QString &c : scanConsts(projectDir, QStringLiteral("ITEM_"), QStringLiteral("item"))) {
            if (c == QLatin1String("ITEM_NONE")) continue;
            const QString title = constTitle(c.mid(5));
            if (!seen.contains(title)) { seen.insert(title); out << title; }
        }
    }
    out.sort(Qt::CaseInsensitive);
    return out;
}

bool classDisplayName(const QString &name, const QString &disp, QString *out, QString *error) {
    const QString d = (disp.trimmed().isEmpty() ? name : disp).trimmed().toUpper();
    if (d.isEmpty()) { if (error) *error = QStringLiteral("informe o nome da classe"); return false; }
    if (d.size() > 12) {
        if (error) *error = QStringLiteral("nome exibido '%1' tem %2 caracteres - maximo 12 (preencha o Nome exibido)").arg(d).arg(d.size());
        return false;
    }
    if (d.contains(QLatin1Char('"')) || d.contains(QLatin1Char('\\'))) {
        if (error) *error = QStringLiteral("nome exibido nao pode ter aspas nem barra");
        return false;
    }
    if (out) *out = d;
    return true;
}

QList<ClassHit> findClassHits(const QString &projectDir, const QString &ref, const QString &name,
                              const QString &disp, QString *newConst, QString *error) {
    QList<ClassHit> hits;
    auto fail = [&](const QString &m) { if (error) *error = m; return QList<ClassHit>(); };
    const QString refc = classConstName(ref), newc = classConstName(name);
    if (refc.isEmpty() || newc.isEmpty()) return fail(QStringLiteral("nome de classe invalido"));
    if (refc == newc) return fail(QStringLiteral("referencia e nova classe sao iguais"));
    if (newConst) *newConst = newc;

    const QString thRel = QStringLiteral("include/constants/trainers.h");
    QStringList lines;
    bool crlf = false;
    if (!readLines(projectDir + QLatin1Char('/') + thRel, &lines, &crlf))
        return fail(QStringLiteral("nao consegui ler ") + thRel);
    static const QRegularExpression countRx(QStringLiteral("^\\s*TRAINER_CLASS_COUNT\\s*,"));
    int ix = -1;
    for (int i = 0; i < lines.size(); i++) {
        if (countRx.match(lines.at(i)).hasMatch()) { ix = i; break; }
    }
    if (ix < 0) return fail(QStringLiteral("TRAINER_CLASS_COUNT nao encontrado em include/constants/trainers.h"));
    static const QRegularExpression indRx(QStringLiteral("^\\s*"));
    const QString ind = indRx.match(lines.at(ix)).captured(0);
    const QRegularExpression alreadyRx(QStringLiteral("^\\s*") + QRegularExpression::escape(newc) + QStringLiteral("\\b\\s*[,=]"));
    bool already = false;
    for (const QString &l : lines) {
        if (alreadyRx.match(l).hasMatch()) { already = true; break; }
    }
    ClassHit h0;
    h0.file = thRel;
    h0.line = ix;
    h0.newLines << ind + newc + QLatin1Char(',');
    h0.exists = already;
    h0.before = true;
    hits << h0;

    const QRegularExpression refRx(QStringLiteral("\\[\\s*") + QRegularExpression::escape(refc) + QStringLiteral("\\s*\\]"));
    const QRegularExpression swRx(QStringLiteral("(?<![A-Za-z0-9_])") + QRegularExpression::escape(refc) + QStringLiteral("(?![A-Za-z0-9_])"));
    static const QRegularExpression litRx(QString::fromLatin1(R"rx(_\("(?:[^"\\]|\\.)*"\))rx"));
    const QString newLit = QStringLiteral("_(\"%1\")").arg(disp);

    for (const QString &rel : sourceFiles(projectDir)) {
        QStringList L;
        bool c = false;
        if (!readLines(projectDir + QLatin1Char('/') + rel, &L, &c)) continue;
        const QString all = L.join(QLatin1Char('\n'));
        if (!all.contains(refc)) continue;
        int endPrev = -1;
        for (int i = 0; i < L.size(); i++) {
            if (i <= endPrev || !refRx.match(L.at(i)).hasMatch()) continue;
            const int j = captureBlock(L, i);
            ClassHit h;
            h.file = rel;
            h.line = i;
            h.oldLines = L.mid(i, j - i + 1);
            for (QString x : h.oldLines) {
                x.replace(swRx, newc);
                x.replace(litRx, newLit);
                h.newLines << x;
            }
            h.exists = all.contains(h.newLines.join(QLatin1Char('\n')));
            h.before = false;
            endPrev = j;
            hits << h;
        }
    }
    return hits;
}

bool applyClassHits(const QString &projectDir, const QList<ClassHit> &hits, const QString &newConst,
                    QStringList *log) {
    auto say = [&](const QString &m) { if (log) log->append(m); };
    QMap<QString, QList<ClassHit>> byFile;
    for (const ClassHit &h : hits) {
        if (!h.exists) byFile[h.file].append(h);
    }
    if (byFile.isEmpty()) { say(QStringLiteral("[aviso] nada selecionado/aplicado")); return false; }

    // 1) prepara tudo em memoria e confere com a previa
    QMap<QString, QStringList> result;
    QMap<QString, bool> crlfs;
    for (auto it = byFile.constBegin(); it != byFile.constEnd(); ++it) {
        QStringList lines;
        bool crlf = false;
        if (!readLines(projectDir + QLatin1Char('/') + it.key(), &lines, &crlf)) {
            say(QStringLiteral("[ERRO] nao consegui ler ") + it.key());
            return false;
        }
        QList<ClassHit> hs = it.value();
        std::sort(hs.begin(), hs.end(), [](const ClassHit &a, const ClassHit &b) { return a.line > b.line; });
        for (const ClassHit &h : hs) {
            const bool same = h.before
                ? (h.line < lines.size() && lines.at(h.line).contains(QLatin1String("TRAINER_CLASS_COUNT")))
                : (h.line + h.oldLines.size() <= lines.size() && lines.mid(h.line, h.oldLines.size()) == h.oldLines);
            if (!same) {
                say(QStringLiteral("[ERRO] %1 mudou desde a previa (linha %2). Nada foi gravado; clique em Ver previa de novo.")
                        .arg(it.key()).arg(h.line + 1));
                return false;
            }
            const int at = h.before ? h.line : h.line + h.oldLines.size();
            for (int k = 0; k < h.newLines.size(); k++)
                lines.insert(at + k, h.newLines.at(k));
        }
        result.insert(it.key(), lines);
        crlfs.insert(it.key(), crlf);
    }

    // 2) grava (com .bak)
    for (auto it = result.constBegin(); it != result.constEnd(); ++it) {
        const QString path = projectDir + QLatin1Char('/') + it.key();
        const QString bak = path + QStringLiteral(".bak");
        if (!QFile::exists(bak)) {
            if (!QFile::copy(path, bak)) {
                say(QStringLiteral("[ERRO] nao consegui criar %1; parei antes de gravar %2").arg(bak, it.key()));
                return false;
            }
            say(QStringLiteral("  (backup criado: %1)").arg(QFileInfo(bak).fileName()));
        }
        if (!writeLines(path, it.value(), crlfs.value(it.key()))) {
            say(QStringLiteral("[ERRO] falha ao gravar ") + it.key());
            return false;
        }
        say(QStringLiteral("[ok] %1 entrada(s) em %2").arg(byFile.value(it.key()).size()).arg(it.key()));
    }

    // 3) verifica
    QStringList th;
    bool c = false;
    readLines(projectDir + QStringLiteral("/include/constants/trainers.h"), &th, &c);
    const QRegularExpression enumRx(QStringLiteral("^\\s*") + QRegularExpression::escape(newConst) + QStringLiteral("\\s*,"));
    bool inEnum = false;
    for (const QString &l : th) {
        if (enumRx.match(l).hasMatch()) { inEnum = true; break; }
    }
    say(inEnum ? QStringLiteral("[ok] verificado: %1 existe no enum").arg(newConst)
               : QStringLiteral("[ERRO] %1 NAO foi adicionada ao enum - o build falha").arg(newConst));
    const QString tag = QLatin1Char('[') + newConst + QLatin1Char(']');
    bool inTable = false;
    for (auto it = result.constBegin(); it != result.constEnd() && !inTable; ++it)
        inTable = it.value().join(QLatin1Char('\n')).contains(tag);
    if (!inTable) {
        for (const QString &rel : sourceFiles(projectDir)) {
            QStringList L;
            if (readLines(projectDir + QLatin1Char('/') + rel, &L, &c) && L.join(QLatin1Char('\n')).contains(tag)) {
                inTable = true;
                break;
            }
        }
    }
    if (!inTable)
        say(QStringLiteral("[ERRO] nenhuma linha de tabela %1 - gTrainerClasses ficou sem entrada").arg(tag));
    return inEnum && inTable;
}

} // namespace TrainerParty


namespace {

struct MonPicIndex {
    QHash<QString, QString> pal; // SPECIES_X -> gMonPalette_X
    QString dir;
    bool built = false;
    QHash<QString, QString> inc; // gMonFrontPic_X -> caminho do INCBIN/INCGFX
    QHash<QString, QString> sp;  // SPECIES_X -> gMonFrontPic_X
};

MonPicIndex &monPicIndex() {
    static MonPicIndex x;
    return x;
}

// Remove o lado do "#if !P_GBA_STYLE_SPECIES_GFX" que o jogo nao compila
QString filterGbaStyle(const QString &t, bool gba) {
    static const QRegularExpression ifRx(QStringLiteral("^\\s*#\\s*if"));
    static const QRegularExpression gbaRx(QStringLiteral("^\\s*#\\s*if\\s+(!?)\\s*P_GBA_STYLE_SPECIES_GFX\\s*(?://.*)?$"));
    static const QRegularExpression elseRx(QStringLiteral("^\\s*#\\s*else\\b"));
    static const QRegularExpression endRx(QStringLiteral("^\\s*#\\s*endif\\b"));
    struct Frame { bool ours; bool active; };
    QList<Frame> stack;
    QStringList out;
    for (const QString &line : t.split(QLatin1Char('\n'))) {
        if (ifRx.match(line).hasMatch()) {
            const QRegularExpressionMatch m = gbaRx.match(line.trimmed());
            const bool ours = m.hasMatch();
            stack.append({ours, !ours || (m.captured(1).isEmpty() ? gba : !gba)});
        } else if (elseRx.match(line).hasMatch()) {
            if (!stack.isEmpty() && stack.last().ours) stack.last().active = !stack.last().active;
        } else if (endRx.match(line).hasMatch()) {
            if (!stack.isEmpty()) stack.removeLast();
        }
        bool keep = true;
        for (const Frame &f : stack) keep = keep && f.active;
        if (keep) out << line;
    }
    return out.join(QLatin1Char('\n'));
}

// Porta de mon_pic_map (aceita INCBIN_ e INCGFX_)
void buildMonPicIndex(const QString &projectDir) {
    MonPicIndex &x = monPicIndex();
    if (x.built && x.dir == projectDir) return;
    x = MonPicIndex();
    x.dir = projectDir;
    x.built = true;
    static const QRegularExpression incRx(QStringLiteral(
        "(gMon(?:FrontPic|Palette)_\\w+)\\s*\\[\\s*\\]\\s*=\\s*(?:INCBIN|INCGFX)_\\w+\\(\\s*\"([^\"]+)\""));
    static const QRegularExpression spRx(QStringLiteral("\\[(SPECIES_\\w+)\\]\\s*="));
    static const QRegularExpression fpRx(QStringLiteral("\\.frontPic\\s*=\\s*(\\w+)"));
    static const QRegularExpression palRx(QStringLiteral("\\.palette\\s*=\\s*(\\w+)"));
    static const QRegularExpression gbaOn(QStringLiteral("#define\\s+P_GBA_STYLE_SPECIES_GFX\\s+TRUE\\b"));
    bool cfgOk = false;
    const bool gba = gbaOn.match(readText(projectDir + QStringLiteral("/include/config/pokemon.h"), &cfgOk)).hasMatch();
    const QDir root(projectDir);
    QStringList paths;
    QDirIterator it(projectDir + QStringLiteral("/src"), QStringList() << QStringLiteral("*.h"), QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString p = it.next();
        bool skip = false;
        for (const QString &part : root.relativeFilePath(p).split(QLatin1Char('/'))) {
            if (isExcludedDir(part)) { skip = true; break; }
        }
        if (!skip) paths << p;
    }
    paths.sort();
    for (const QString &p : paths) {
        bool ok = false;
        QString t = readText(p, &ok);
        if (!ok || !(t.contains(QLatin1String("gMonFrontPic_")) || t.contains(QLatin1String("gMonPalette_")))) continue;
        t = filterGbaStyle(t, gba);
        QRegularExpressionMatchIterator mi = incRx.globalMatch(t);
        while (mi.hasNext()) {
            const QRegularExpressionMatch m = mi.next();
            x.inc.insert(m.captured(1), m.captured(2));
        }
        struct Mark { QString name; int start; int end; };
        QList<Mark> marks;
        QRegularExpressionMatchIterator si = spRx.globalMatch(t);
        while (si.hasNext()) {
            const QRegularExpressionMatch m = si.next();
            marks.append({m.captured(1), int(m.capturedStart(0)), int(m.capturedEnd(0))});
        }
        for (int k = 0; k < marks.size(); k++) {
            const int from = marks.at(k).end;
            const int to = (k + 1 < marks.size()) ? marks.at(k + 1).start : t.size();
            const QRegularExpressionMatch f = fpRx.match(t.mid(from, to - from));
            if (f.hasMatch() && !x.sp.contains(marks.at(k).name))
                x.sp.insert(marks.at(k).name, f.captured(1));
            const QRegularExpressionMatch pm = palRx.match(t.mid(from, to - from));
            if (pm.hasMatch() && !x.pal.contains(marks.at(k).name))
                x.pal.insert(marks.at(k).name, pm.captured(1));
        }
    }
}

QPixmap loadMonPng(const QString &full, const QString &palFile) {
    QImage img(full);
    if (img.isNull()) return QPixmap();
    if (img.format() == QImage::Format_Indexed8) {
        QVector<QRgb> table;
        QString pal = palFile;
        if (pal.isEmpty() || !QFile::exists(pal))
            pal = QFileInfo(full).absolutePath()
                  + (full.endsWith(QLatin1String("_gba.png")) ? QStringLiteral("/normal_gba.pal")
                                                              : QStringLiteral("/normal.pal"));
        if (!(QFile::exists(pal) && readPal(pal, &table))) {
            table.clear();
            table = img.colorTable();
        }
        while (table.size() < 256) table.append(qRgb(0, 0, 0));
        table[0] = qRgba(0, 0, 0, 0);
        img.setColorTable(table);
    }
    img = img.convertToFormat(QImage::Format_ARGB32);
    if (img.height() > img.width())
        img = img.copy(0, 0, img.width(), img.width()); // anim_front: so o primeiro quadro
    return QPixmap::fromImage(img);
}

} // namespace

namespace TrainerParty {

QStringList scanConstants(const QString &projectDir, const QString &prefix, const QStringList &hints) {
    QStringList out;
    QSet<QString> seen;
    for (const QString &h : hints) {
        for (const QString &n : scanConsts(projectDir, prefix, h)) {
            if (seen.contains(n)) continue;
            seen.insert(n);
            out << n;
        }
    }
    return out;
}

const QStringList &statNames() {
    static const QStringList s = {QStringLiteral("HP"), QStringLiteral("Atk"), QStringLiteral("Def"),
                                  QStringLiteral("SpA"), QStringLiteral("SpD"), QStringLiteral("Spe")};
    return s;
}

PartyMon parseMonLines(const QStringList &lines) {
    QStringList g;
    for (const QString &l : lines) {
        const QString s = l.trimmed();
        if (!s.isEmpty()) g << s;
    }
    if (g.isEmpty()) return PartyMon();
    return parseMon(g);
}

QStringList serializeMon(const PartyMon &m) {
    auto ser = [](const QMap<QString, int> &d) {
        QStringList a;
        for (const QString &k : statNames()) {
            if (d.contains(k)) a << QStringLiteral("%1 %2").arg(d.value(k)).arg(k);
        }
        return a.join(QStringLiteral(" / "));
    };
    QStringList L;
    const QString sp = m.species.trimmed(), nick = m.nick.trimmed();
    QString first = nick.isEmpty() ? sp : QStringLiteral("%1 (%2)").arg(nick, sp);
    if (!m.gender.trimmed().isEmpty()) first += QStringLiteral(" (%1)").arg(m.gender.trimmed());
    if (!m.item.trimmed().isEmpty()) first += QStringLiteral(" @ ") + m.item.trimmed();
    L << first;
    auto add = [&L](const char *k, const QString &v) {
        if (!v.trimmed().isEmpty()) L << QString::fromLatin1(k) + QStringLiteral(": ") + v.trimmed();
    };
    add("Level", m.level);
    add("Ability", m.ability);
    add("Ball", m.ball);
    add("Happiness", m.happiness);
    add("Shiny", m.shiny);
    add("Dynamax Level", m.dynamax);
    add("Gigantamax", m.gmax);
    add("Tera Type", m.tera);
    if (!ser(m.evs).isEmpty()) L << QStringLiteral("EVs: ") + ser(m.evs);
    if (!m.nature.trimmed().isEmpty()) L << m.nature.trimmed() + QStringLiteral(" Nature");
    if (!ser(m.ivs).isEmpty()) L << QStringLiteral("IVs: ") + ser(m.ivs);
    for (const QString &e : m.extra) {
        if (!e.trimmed().isEmpty()) L << e.trimmed();
    }
    for (const QString &mv : m.moves) {
        if (!mv.trimmed().isEmpty()) L << QStringLiteral("- ") + mv.trimmed();
    }
    return L;
}

QString speciesConst(const QString &species) {
    QString s = species.trimmed();
    if (s.isEmpty()) return QString();
    static const QRegularExpression nonAlnum(QStringLiteral("[^A-Za-z0-9]+"));
    static const QRegularExpression bad(QStringLiteral("[^A-Z0-9_]"));
    if (!s.startsWith(QLatin1String("SPECIES_"))) {
        s.remove(QLatin1Char('\''));
        s.remove(QChar(0x2019));
        s.remove(QLatin1Char('.'));
        s.replace(nonAlnum, QStringLiteral("_"));
        while (s.startsWith(QLatin1Char('_'))) s.remove(0, 1);
        while (s.endsWith(QLatin1Char('_'))) s.chop(1);
        if (s.isEmpty()) return QString();
        s = QStringLiteral("SPECIES_") + s.toUpper();
    }
    s.remove(bad);
    return s;
}

QPixmap monFrontPic(const QString &projectDir, const QString &species) {
    const QString sp = speciesConst(species);
    if (sp.isEmpty() || sp == QLatin1String("SPECIES_")) return QPixmap();
    buildMonPicIndex(projectDir);
    const MonPicIndex &x = monPicIndex();
    QStringList cands;
    const QString pic = x.sp.value(sp);
    if (!pic.isEmpty() && x.inc.contains(pic)) {
        const QString path = x.inc.value(pic);
        const int slash = path.lastIndexOf(QLatin1Char('/'));
        const QString d = path.left(slash), base = path.mid(slash + 1);
        cands << d + QLatin1Char('/') + base.section(QLatin1Char('.'), 0, 0) + QStringLiteral(".png")
              << d + QStringLiteral("/anim_front.png") << d + QStringLiteral("/front.png");
    }
    const QString n = sp.mid(8).toLower();
    cands << QStringLiteral("graphics/pokemon/%1/anim_front.png").arg(n)
          << QStringLiteral("graphics/pokemon/%1/front.png").arg(n);
    const QStringList parts = n.split(QLatin1Char('_'));
    for (int k = parts.size() - 1; k > 0; k--) {
        const QString a = parts.mid(0, k).join(QLatin1Char('_')), b = parts.mid(k).join(QLatin1Char('_'));
        cands << QStringLiteral("graphics/pokemon/%1/%2/anim_front.png").arg(a, b)
              << QStringLiteral("graphics/pokemon/%1/%2/front.png").arg(a, b);
    }
    QString palFile;
    const QString palPath = x.inc.value(x.pal.value(sp));
    if (!palPath.isEmpty()) {
        const int slash = palPath.lastIndexOf(QLatin1Char('/'));
        palFile = projectDir + QLatin1Char('/') + palPath.left(slash + 1)
                  + palPath.mid(slash + 1).section(QLatin1Char('.'), 0, 0) + QStringLiteral(".pal");
    }
    for (const QString &c : cands) {
        const QString full = projectDir + QLatin1Char('/') + c;
        if (QFile::exists(full)) {
            const QPixmap pm = loadMonPng(full, palFile);
            if (!pm.isNull()) return pm;
        }
    }
    return QPixmap();
}

void clearCaches() {
    monPicIndex() = MonPicIndex();
}

} // namespace TrainerParty

// ===== gravacao do .party (porta de build_lines / replace_trainer_blocks do Python) =====
#include <QSaveFile>
#include <QSet>

namespace TrainerParty {
namespace {

const QStringList &sharedHeaderKeys() {
    static const QStringList k = {
        QStringLiteral("Name"), QStringLiteral("Class"), QStringLiteral("Pic"), QStringLiteral("Back Pic"),
        QStringLiteral("Gender"), QStringLiteral("Music"), QStringLiteral("Battle Type"),
        QStringLiteral("Double Battle"), QStringLiteral("Mugshot"), QStringLiteral("Starting Status"),
        QStringLiteral("Multi Party")};
    return k;
}

QString kvOut(const QString &k, const QString &v) {
    return v.isEmpty() ? k + QLatin1Char(':') : k + QStringLiteral(": ") + v;
}

// normal == nullptr: este e o bloco Normal (cabecalho como esta).
// Easy/Hard: campos compartilhados vem do Normal; Items/AI/Party Size vazios herdam do Normal.
QStringList blockOut(const QString &id, const PartyBlock &b, const PartyBlock *normal) {
    QStringList L;
    L << QStringLiteral("=== %1 ===").arg(id);
    if (!normal) {
        for (const auto &kv : b.header)
            L << (kv.first.isEmpty() ? kv.second : kvOut(kv.first, kv.second));
    } else {
        QSet<QString> sk;
        for (const QString &k : sharedHeaderKeys()) {
            sk.insert(k.toLower());
            const QString v = normal->get(k).trimmed();
            if (!v.isEmpty() || k == QLatin1String("Name")) L << kvOut(k, v);
        }
        QSet<QString> own;
        for (const auto &kv : b.header) {
            if (!kv.first.isEmpty() && sk.contains(kv.first.toLower())) continue;
            L << (kv.first.isEmpty() ? kv.second : kvOut(kv.first, kv.second));
            if (!kv.first.isEmpty()) own.insert(kv.first.toLower());
        }
        static const char *const inh[] = {"Items", "AI", "Party Size"};
        for (const char *k : inh) {
            const QString key = QString::fromLatin1(k);
            if (own.contains(key.toLower())) continue;
            const QString v = normal->get(key).trimmed();
            if (!v.isEmpty()) L << kvOut(key, v);
        }
    }
    for (const PartyMon &m : b.mons) {
        L << QString();
        L += serializeMon(m);
    }
    return L;
}

} // namespace

QStringList trainerLines(const TrainerEntry &e) {
    QStringList out;
    const PartyBlock *nrm = nullptr;
    auto n = e.blocks.constFind(QStringLiteral("Normal"));
    if (n != e.blocks.constEnd()) nrm = &n.value();
    static const char *const order[] = {"Normal", "Easy", "Hard"};
    for (const char *dn : order) {
        auto it = e.blocks.constFind(QString::fromLatin1(dn));
        if (it == e.blocks.constEnd()) continue;
        const bool isN = QLatin1String(dn) == QLatin1String("Normal");
        if (!isN) {
            if (!nrm) continue;
            bool any = false;
            for (const PartyMon &m : it->mons)
                if (!m.species.trimmed().isEmpty()) any = true;
            if (!any) continue; // Easy/Hard sem Pokemon = nao definida (o jogo usa o Medio)
        }
        if (!out.isEmpty()) out << QString();
        out += blockOut(e.id, it.value(), isN ? nullptr : nrm);
    }
    return out;
}

bool saveTrainer(const QString &projectDir, const TrainerEntry &e, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m;
        return false;
    };
    for (auto it = e.blocks.constBegin(); it != e.blocks.constEnd(); ++it) {
        const QString k = it.key();
        if (k != QLatin1String("Normal") && k != QLatin1String("Easy") && k != QLatin1String("Hard"))
            return fail(QStringLiteral("%1: dificuldade '%2' desconhecida; edite no .party.").arg(e.id, k));
    }
    auto n = e.blocks.constFind(QStringLiteral("Normal"));
    if (n == e.blocks.constEnd())
        return fail(QStringLiteral("%1: a variante Normal (Médio) é obrigatória.").arg(e.id));
    if (n->get(QStringLiteral("Pic")).trimmed().isEmpty())
        return fail(QStringLiteral("%1: campo Pic é obrigatório.").arg(e.id));

    const QStringList newLines = trainerLines(e);
    const QString path = projectDir + QLatin1Char('/') + e.file;
    QFile rf(path);
    if (!rf.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("não consegui ler %1").arg(path));
    const QByteArray raw = rf.readAll();
    rf.close();
    const bool crlf = raw.contains("\r\n");
    QString text = QString::fromUtf8(raw);
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    QStringList lines = text.split(QLatin1Char('\n'));

    QList<Span> spans;
    for (const Span &s : findSpans(lines))
        if (s.id == e.id) spans.append(s);

    if (spans.isEmpty()) {
        while (!lines.isEmpty() && lines.last().trimmed().isEmpty()) lines.removeLast();
        lines << QString() << newLines << QString();
    } else {
        for (const Span &s : spans) {
            if (parseBlock(lines.mid(s.head + 1, s.end - s.head - 1)).locked)
                return fail(QStringLiteral("%1: bloco com comentário ou #if no meio; salvar está bloqueado, edite no .party.").arg(e.id));
        }
        const Span &lastSp = spans.last();
        QStringList tl = parseBlock(lines.mid(lastSp.head + 1, lastSp.end - lastSp.head - 1)).tail;
        for (int k = spans.size() - 1; k >= 1; --k)
            lines = lines.mid(0, spans.at(k).head) + lines.mid(spans.at(k).end);
        const Span &f = spans.first();
        if (tl.isEmpty() || !tl.first().trimmed().isEmpty()) tl.prepend(QString());
        lines = lines.mid(0, f.head) + newLines + tl + lines.mid(f.end);
    }

    QByteArray out = lines.join(QLatin1Char('\n')).toUtf8();
    if (crlf) out.replace("\n", "\r\n");
    QFile::remove(path + QStringLiteral(".prev"));
    QFile::copy(path, path + QStringLiteral(".prev"));            // estado antes deste salvar
    if (!QFile::exists(path + QStringLiteral(".bak")))
        QFile::copy(path, path + QStringLiteral(".bak"));         // primeira vez, como o Python
    QSaveFile sf(path);
    if (!sf.open(QIODevice::WriteOnly))
        return fail(QStringLiteral("não consegui abrir %1 para gravar").arg(path));
    sf.write(out);
    if (!sf.commit())
        return fail(QStringLiteral("não consegui gravar %1").arg(path));
    return true;
}

} // namespace TrainerParty

// ===== opponents.h: leitura e registro de constantes (porta de opp_defs / register_trainer_const) =====
#include <QDir>
#include <QRegularExpression>

namespace TrainerParty {
namespace {

bool isReservedTrainerName(const QString &n) {
    return n.startsWith(QLatin1String("TRAINER_CLASS_")) || n.startsWith(QLatin1String("TRAINER_PIC_"))
        || n.startsWith(QLatin1String("TRAINER_FLAG"));
}

QString oppPath(const QString &projectDir) {
    return projectDir + QStringLiteral("/include/constants/opponents.h");
}

QRegularExpressionMatch findCountDefine(const QString &t) {
    static const QRegularExpression a(QStringLiteral("#define\\s+TRAINERS_COUNT_EMERALD[ \\t]+(\\d+)"));
    static const QRegularExpression b(QStringLiteral("#define\\s+TRAINERS_COUNT[ \\t]+(\\d+)"));
    const QRegularExpressionMatch m = a.match(t);
    if (m.hasMatch()) return m;
    return b.match(t);
}

} // namespace

OppInfo readOpponents(const QString &projectDir) {
    OppInfo o;
    bool ok = false;
    const QString t = readText(oppPath(projectDir), &ok);
    if (!ok) {
        o.error = QString::fromUtf8("não consegui ler include/constants/opponents.h");
        return o;
    }
    const QRegularExpressionMatch m = findCountDefine(t);
    if (!m.hasMatch()) {
        o.error = QString::fromUtf8("não achei TRAINERS_COUNT numérico em opponents.h");
        return o;
    }
    o.count = m.captured(1).toInt();
    o.cname = m.captured(0).contains(QLatin1String("_EMERALD")) ? QStringLiteral("TRAINERS_COUNT_EMERALD")
                                                                 : QStringLiteral("TRAINERS_COUNT");
    const QRegularExpression mx(QStringLiteral("#define\\s+MAX_") + o.cname + QStringLiteral("\\s+(\\d+)"));
    const QRegularExpressionMatch mm = mx.match(t);
    o.maxCount = mm.hasMatch() ? mm.captured(1).toInt() : 0;

    static const QRegularExpression defRx(
        QStringLiteral("^[ \\t]*#define[ \\t]+(TRAINER_\\w+)[ \\t]+(\\w+)[ \\t]*(?://.*|/\\*.*)?$"),
        QRegularExpression::MultilineOption);
    QSet<int> used;
    QRegularExpressionMatchIterator it = defRx.globalMatch(t);
    while (it.hasNext()) {
        const QRegularExpressionMatch d = it.next();
        const QString n = d.captured(1), v = d.captured(2);
        if (isReservedTrainerName(n)) continue;
        bool isNum = false;
        const int iv = v.toInt(&isNum);
        if (isNum) {
            o.nums.insert(n, iv);
            used.insert(iv);
        } else if (v.startsWith(QLatin1String("TRAINER_"))) {
            o.alias.insert(n, v);
        }
    }
    for (int i = 1; i < o.count; i++)
        if (!used.contains(i)) o.freeSlots.append(i);

    static const QRegularExpression tokRx(QStringLiteral("(?<![A-Za-z0-9_])TRAINER_[A-Za-z0-9_]+"));
    const QDir dir(projectDir + QStringLiteral("/include/constants"));
    const QStringList names = dir.entryList(QStringList() << QStringLiteral("opponents*.h"), QDir::Files);
    for (const QString &fn : names) {
        bool ok2 = false;
        const QString tx = readText(dir.filePath(fn), &ok2);
        if (!ok2) continue;
        QRegularExpressionMatchIterator ti = tokRx.globalMatch(tx);
        while (ti.hasNext()) o.anyName.insert(ti.next().captured(0));
    }
    o.ok = true;
    return o;
}

bool registerTrainerConst(const QString &projectDir, const QString &tid, QString *info, QString *err) {
    auto fail = [err](const QString &m) {
        if (err) *err = m;
        return false;
    };
    const OppInfo o = readOpponents(projectDir);
    if (!o.ok) return fail(o.error);
    if (o.anyName.contains(tid)) {
        if (info) *info = QString::fromUtf8("a constante já existia em opponents.h (slot reaproveitado)");
        return true;
    }
    const QString path = oppPath(projectDir);
    QFile rf(path);
    if (!rf.open(QIODevice::ReadOnly)) return fail(QStringLiteral("não consegui ler %1").arg(path));
    const QByteArray raw = rf.readAll();
    rf.close();
    const bool crlf = raw.contains("\r\n");
    QString t = QString::fromUtf8(raw);
    t.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    const QRegularExpressionMatch m = findCountDefine(t);
    if (!m.hasMatch()) return fail(QString::fromUtf8("não achei TRAINERS_COUNT numérico em opponents.h"));
    const int n = m.captured(1).toInt();
    const QString defLine = QStringLiteral("#define ") + tid.leftJustified(40);

    QString out;
    if (!o.freeSlots.isEmpty()) {
        const int i = o.freeSlots.first();
        int pos = m.capturedStart();
        int bestV = -1;
        static const QRegularExpression numDef(
            QStringLiteral("^[ \\t]*#define[ \\t]+(TRAINER_\\w+)[ \\t]+(\\d+)[ \\t]*$"),
            QRegularExpression::MultilineOption);
        QRegularExpressionMatchIterator it = numDef.globalMatch(t);
        while (it.hasNext()) {
            const QRegularExpressionMatch d = it.next();
            const int v = d.captured(2).toInt();
            if (i < v && v < n && !isReservedTrainerName(d.captured(1)) && (bestV < 0 || v < bestV)) {
                bestV = v;
                pos = d.capturedStart();
            }
        }
        out = t.left(pos) + defLine + QString::number(i) + QStringLiteral("\n") + t.mid(pos);
        if (info) *info = QString::fromUtf8("slot %1 reaproveitado (restam %2 livres)").arg(i).arg(o.freeSlots.size() - 1);
    } else {
        if (o.maxCount > 0 && n + 1 > o.maxCount)
            return fail(QString::fromUtf8("%1 já está no máximo (%2) e não há slot livre; libere um slot ou aumente o MAX em opponents.h")
                            .arg(o.cname).arg(o.maxCount));
        const QString newCount = QStringLiteral("#define ") + o.cname.leftJustified(26) + QString::number(n + 1);
        out = t.left(m.capturedStart()) + defLine + QString::number(n) + QStringLiteral("\n") + newCount + t.mid(m.capturedEnd());
        if (info) *info = QString::fromUtf8("número %1 (%2 passou para %3)").arg(n).arg(o.cname).arg(n + 1);
    }

    QByteArray data = out.toUtf8();
    if (crlf) data.replace("\n", "\r\n");
    QFile::remove(path + QStringLiteral(".prev"));
    QFile::copy(path, path + QStringLiteral(".prev"));
    if (!QFile::exists(path + QStringLiteral(".bak")))
        QFile::copy(path, path + QStringLiteral(".bak"));
    QSaveFile sf(path);
    if (!sf.open(QIODevice::WriteOnly)) return fail(QStringLiteral("não consegui abrir %1 para gravar").arg(path));
    sf.write(data);
    if (!sf.commit()) return fail(QStringLiteral("não consegui gravar %1").arg(path));
    return true;
}

} // namespace TrainerParty
