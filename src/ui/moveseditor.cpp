#include "ui/moveseditor.h"

#include <QCompleter>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QGroupBox>
#include <QPushButton>
#include <QTableWidget>
#include <QHeaderView>
#include <QStyledItemDelegate>
#include <QHBoxLayout>
#include <QPlainTextEdit>
#include <QFontDatabase>
#include <QFormLayout>
#include <QBoxLayout>
#include <QCompleter>
#include <QSignalBlocker>
#include <QBrush>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSplitter>
#include <QGridLayout>
#include <QCheckBox>
#include <QScrollArea>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>

static const char *kNameRx = R"RX(\.name\s*=\s*COMPOUND_STRING\(\s*"((?:[^"\\]|\\.)*)"\s*\))RX";
static const char *kDescRx = R"RX(\.description\s*=\s*COMPOUND_STRING\(((?:\s*"(?:[^"\\]|\\.)*")+)\s*\))RX";
static const char *kAnimRx = R"RX(\.battleAnimScript\s*=\s*([A-Za-z_][A-Za-z0-9_]*))RX";
static const char *kEffRx = R"RX(\.effect\s*=\s*(EFFECT_[A-Z0-9_]+))RX";
static const char *kArgRx = R"RX(\.argument\s*=\s*\{\s*([^{}]*?)\s*\})RX";
static const char *kAddRx = R"RX(\.additionalEffects\s*=\s*ADDITIONAL_EFFECTS\((\{[\s\S]*?\})\),)RX";

// traducao revisada (EFFECT|texto); o que nao esta aqui sai com traducao automatica
static const char *kEffHand[] = {
"EFFECT_PLACEHOLDER|Sem efeito (reservado)",
"EFFECT_HIT|Dano comum (efeitos extras vêm de .additionalEffects)",
"EFFECT_STAT_CHANGE|Muda atributos (sobe/baixa)",
"EFFECT_NON_VOLATILE_STATUS|Causa status: sono, veneno, paralisia, queimadura, congelamento (.argument)",
"EFFECT_ABSORB|Dano e cura parte do dano causado",
"EFFECT_DREAM_EATER|Come sonho: só funciona se o alvo dorme",
"EFFECT_MIRROR_MOVE|Copia o último golpe do alvo",
"EFFECT_HAZE|Zera as mudanças de atributo de todos",
"EFFECT_BIDE|Segura o dano por 2-3 turnos e devolve o dobro",
"EFFECT_ROAR|Força o oponente a trocar de Pokémon",
"EFFECT_CONVERSION|Muda o seu tipo para o de um dos seus golpes",
"EFFECT_RESTORE_HP|Cura metade do HP de quem usa",
"EFFECT_LIGHT_SCREEN|Reduz dano especial por alguns turnos",
"EFFECT_REFLECT|Reduz dano físico por alguns turnos",
"EFFECT_MIST|Impede redução de atributos por alguns turnos",
"EFFECT_FOCUS_ENERGY|Aumenta a taxa de acerto crítico",
"EFFECT_REST|Dorme e recupera todo o HP e status",
"EFFECT_OHKO|Nocaute com um golpe só",
"EFFECT_FIXED_PERCENT_DAMAGE|Dano em % do HP do alvo",
"EFFECT_FIXED_HP_DAMAGE|Dano fixo",
"EFFECT_RECOIL_IF_MISS|Se errar, o usuário se machuca",
"EFFECT_CONFUSE|Confunde o alvo",
"EFFECT_TRANSFORM|Transforma-se no alvo",
"EFFECT_TWO_TURNS_ATTACK|Carrega um turno e ataca no seguinte",
"EFFECT_SUBSTITUTE|Cria um substituto gastando HP",
"EFFECT_MIMIC|Copia um golpe do alvo",
"EFFECT_METRONOME|Usa um golpe aleatório",
"EFFECT_LEECH_SEED|Semeia o alvo: drena HP a cada turno",
"EFFECT_DO_NOTHING|Não faz nada",
"EFFECT_DISABLE|Impede o alvo de usar o último golpe",
"EFFECT_LEVEL_DAMAGE|Dano igual ao nível do usuário",
"EFFECT_PSYWAVE|Dano aleatório baseado no nível",
"EFFECT_REFLECT_DAMAGE|Devolve o dobro do dano recebido",
"EFFECT_ENCORE|Força o alvo a repetir o último golpe por alguns turnos",
"EFFECT_PAIN_SPLIT|Divide o HP entre usuário e alvo",
"EFFECT_SNORE|Só funciona se o usuário estiver dormindo",
"EFFECT_CONVERSION_2|Muda o tipo para resistir ao último golpe recebido",
"EFFECT_LOCK_ON|O próximo ataque sempre acerta",
"EFFECT_SKETCH|Copia o golpe do alvo de forma permanente",
"EFFECT_SLEEP_TALK|Usa um golpe aleatório enquanto dorme",
"EFFECT_DESTINY_BOND|Se for derrotado, leva o atacante junto",
"EFFECT_FLAIL|Força depende do HP restante",
"EFFECT_SPITE|Reduz o PP do último golpe do alvo",
"EFFECT_FALSE_SWIPE|Nunca nocauteia o alvo (deixa com 1 HP)",
"EFFECT_HEAL_BELL|Cura o status de todo o grupo",
"EFFECT_TRIPLE_KICK|Até 3 golpes, dano crescente",
"EFFECT_MEAN_LOOK|Impede o alvo de fugir ou trocar",
"EFFECT_NIGHTMARE|Alvo dormindo perde HP a cada turno",
"EFFECT_CURSE|Maldição (muda conforme o tipo do usuário)",
"EFFECT_PROTECT|Protege o usuário (o método vem do .argument)",
"EFFECT_SPIKES|Espalha espinhos no campo inimigo",
"EFFECT_PERISH_SONG|Todos desmaiam em 3 turnos",
"EFFECT_ENDURE|Sobrevive com 1 HP",
"EFFECT_ROLLOUT|Rolagem: golpes seguidos com dano crescente",
"EFFECT_SWAGGER|Confunde o alvo e sobe muito o ataque dele",
"EFFECT_ATTRACT|Apaixona o alvo",
"EFFECT_RETURN|Força depende da amizade",
"EFFECT_FRUSTRATION|Força depende da falta de amizade",
"EFFECT_SAFEGUARD|Protege o grupo de status",
"EFFECT_BATON_PASS|Troca passando as mudanças de atributo",
"EFFECT_PURSUIT|Dobra o dano se o alvo está trocando",
"EFFECT_MORNING_SUN|Cura HP conforme o clima",
"EFFECT_SYNTHESIS|Cura HP conforme o clima",
"EFFECT_MOONLIGHT|Cura HP conforme o clima",
"EFFECT_HIDDEN_POWER|Tipo e força dependem dos IVs",
"EFFECT_WEATHER|Muda o clima",
"EFFECT_BELLY_DRUM|Perde metade do HP e vai ao máximo de ataque",
"EFFECT_FUTURE_SIGHT|Ataque que acerta alguns turnos depois",
"EFFECT_SOLAR_BEAM|Carrega um turno (sol dispensa) e ataca",
"EFFECT_SEMI_INVULNERABLE|Some no 1º turno (voa, cava, mergulha) e ataca no 2º",
"EFFECT_FIRST_TURN_ONLY|Só funciona no primeiro turno em campo",
"EFFECT_STOCKPILE|Acumula forças (defesas sobem)",
"EFFECT_TORMENT|Alvo não pode repetir o mesmo golpe",
"EFFECT_MEMENTO|Desmaia e derruba muito os atributos do alvo",
"EFFECT_TAUNT|Alvo só pode usar golpes de ataque",
"EFFECT_TRICK|Troca o item com o alvo",
"EFFECT_YAWN|Alvo dorme no turno seguinte",
"EFFECT_KNOCK_OFF|Derruba o item do alvo",
"EFFECT_STEAL_ITEM|Rouba o item do alvo",
"EFFECT_POWER_BASED_ON_USER_HP|Força depende do HP do usuário",
"EFFECT_POWER_BASED_ON_TARGET_HP|Força depende do HP do alvo",
"EFFECT_HIT_ESCAPE|Acerta e troca de Pokémon",
"EFFECT_RECOIL|Dano de recuo (% no .argument)",
"EFFECT_MAX_MOVE|Golpe Dynamax",
"EFFECT_DOUBLE_POWER_ON_ARG_STATUS|Dobra a força se o alvo tem certo status",
"EFFECT_TERRAIN_BOOST|Mais forte em certo terreno",
"EFFECT_SUPER_EFFECTIVE_ON_ARG|Super efetivo contra um tipo (.argument)",
"EFFECT_FAIL_IF_NOT_ARG_TYPE|Falha se o usuário não for de certo tipo",
"EFFECT_SPECIES_POWER_OVERRIDE|Força depende da espécie",
"EFFECT_POPULATION_BOMB|Vários golpes seguidos (até 10)",
"EFFECT_SCALE_SHOT|Vários golpes e muda atributos",
NULL};

static const QHash<QString, QString> &efHand() {
    static QHash<QString, QString> h;
    if (h.isEmpty())
        for (int i = 0; kEffHand[i]; i++) {
            const QString s = QString::fromUtf8(kEffHand[i]);
            const int k = s.indexOf('|');
            h.insert(s.left(k), s.mid(k + 1));
        }
    return h;
}

static QString efAuto(const QString &e) {
    static const QHash<QString, QString> w = {
        {"HIT", "acerta"}, {"POWER", "força"}, {"BASED", "baseada"}, {"ON", "em"}, {"USER", "usuário"},
        {"TARGET", "alvo"}, {"SWAP", "troca"}, {"SPLIT", "divide"}, {"TERRAIN", "terreno"}, {"ROOM", "sala"},
        {"SHIELD", "escudo"}, {"DAMAGE", "dano"}, {"STATUS", "status"}, {"TYPE", "tipo"}, {"ITEM", "item"},
        {"SWITCH", "troca"}, {"HEAL", "cura"}, {"STAT", "atributo"}, {"CHANGE", "muda"}, {"ARG", "(argumento)"},
        {"DOUBLE", "dobro"}, {"MOVE", "golpe"}, {"WEATHER", "clima"}, {"FAIL", "falha"}, {"IF", "se"},
        {"NOT", "não"}, {"RECOIL", "recuo"}, {"TWO", "2"}, {"TURNS", "turnos"}, {"ATTACK", "ataque"}};
    QStringList out;
    for (const QString &p : e.mid(7).split('_')) {
        if (p.isEmpty()) continue;
        out << (w.contains(p) ? w.value(p) : p.left(1) + p.mid(1).toLower());
    }
    return out.join(' ');
}

static QLayout *efFindLay(QLayout *l, QWidget *w) {
    if (!l) return nullptr;
    if (l->indexOf(w) >= 0) return l;
    for (int i = 0; i < l->count(); i++)
        if (QLayout *ch = l->itemAt(i)->layout())
            if (QLayout *r = efFindLay(ch, w)) return r;
    return nullptr;
}

static QString efFromBox(QComboBox *b, const QString &fallback) {
    const QString t = b->currentText().trimmed();
    if (t.isEmpty()) return fallback;
    const int i = b->findText(t, Qt::MatchFixedString);
    if (i >= 0) return b->itemData(i).toString();
    const int k = t.lastIndexOf(QString::fromUtf8("·"));
    if (k >= 0) return t.mid(k + 1).trimmed();
    return t;
}

static bool efBalanced(const QString &s) {
    int b = 0, p = 0;
    for (const QChar ch : s) {
        if (ch == QLatin1Char('{')) b++;
        else if (ch == QLatin1Char('}')) { if (--b < 0) return false; }
        else if (ch == QLatin1Char('(')) p++;
        else if (ch == QLatin1Char(')')) { if (--p < 0) return false; }
        else if (ch == QLatin1Char(';') || ch == QLatin1Char('"')) return false;
    }
    return b == 0 && p == 0;
}

struct EfRow { QString eff, chance, other; };

static QStringList efSplitTop(const QString &s, QChar sep) {
    QStringList out;
    int d = 0, st = 0;
    for (int i = 0; i < s.size(); i++) {
        const QChar ch = s.at(i);
        if (ch == QLatin1Char('{') || ch == QLatin1Char('(')) d++;
        else if (ch == QLatin1Char('}') || ch == QLatin1Char(')')) d--;
        else if (ch == sep && d == 0) { out << s.mid(st, i - st); st = i + 1; }
    }
    out << s.mid(st);
    return out;
}

static QList<EfRow> efParse(const QString &blk) {
    QList<EfRow> rows;
    const QStringList pieces = efSplitTop(blk, QLatin1Char(','));
    for (QString piece : pieces) {
        piece = piece.trimmed();
        if (piece.isEmpty()) continue;
        if (piece.startsWith(QLatin1Char('{'))) piece = piece.mid(1);
        if (piece.endsWith(QLatin1Char('}'))) piece.chop(1);
        EfRow r;
        QStringList others;
        const QStringList fields = efSplitTop(piece, QLatin1Char(','));
        for (QString f : fields) {
            f = f.trimmed();
            if (f.isEmpty()) continue;
            const int k = f.indexOf(QLatin1Char('='));
            const QString key = k > 0 ? f.left(k).trimmed() : QString();
            const QString val = k > 0 ? f.mid(k + 1).trimmed() : QString();
            if (key == QLatin1String(".moveEffect")) r.eff = val;
            else if (key == QLatin1String(".chance")) r.chance = val;
            else others << f;
        }
        r.other = others.join(QLatin1String(", "));
        rows << r;
    }
    return rows;
}

static QString efSerialize(const QList<EfRow> &rows) {
    QStringList parts;
    for (const EfRow &r : rows) {
        QString s = "{\n";
        if (!r.eff.isEmpty()) s += "            .moveEffect = " + r.eff + ",\n";
        if (!r.chance.isEmpty()) s += "            .chance = " + r.chance + ",\n";
        const QStringList o = efSplitTop(r.other, QLatin1Char(','));
        for (const QString &f : o)
            if (!f.trimmed().isEmpty()) s += "            " + f.trimmed() + ",\n";
        s += "        }";
        parts << s;
    }
    return parts.join(QLatin1String(", "));
}

static QString efReadTable(QTableWidget *t) {
    QList<EfRow> rows;
    for (int r = 0; r < t->rowCount(); r++) {
        auto tx = [t, r](int col) -> QString {
            const QTableWidgetItem *it = t->item(r, col);
            return it ? it->text().trimmed() : QString();
        };
        EfRow x;
        x.eff = tx(0);
        x.chance = tx(1);
        x.other = tx(2);
        if (x.eff.isEmpty() && x.chance.isEmpty() && x.other.isEmpty()) continue;
        rows << x;
    }
    return efSerialize(rows);
}

static bool efRowsOk(const QString &blk) {
    const QList<EfRow> rows = efParse(blk);
    if (rows.isEmpty()) return false;
    for (const EfRow &r : rows)
        if (r.eff.isEmpty()) return false;
    return true;
}

class EfDelegate : public QStyledItemDelegate {
public:
    EfDelegate(const QStringList *l, QObject *p) : QStyledItemDelegate(p), list(l) {}
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &, const QModelIndex &) const override {
        auto *e = new QLineEdit(parent);
        auto *cp = new QCompleter(*list, e);
        cp->setCaseSensitivity(Qt::CaseInsensitive);
        cp->setFilterMode(Qt::MatchContains);
        e->setCompleter(cp);
        return e;
    }
    const QStringList *list;
};

static QString traduzEfeito(const QString &e) {
    return efHand().contains(e) ? efHand().value(e) : QString::fromUtf8("≈ ") + efAuto(e);
}

static const QSet<QString> &efPedeArg() {
    static const QSet<QString> s = {"EFFECT_STAT_CHANGE", "EFFECT_NON_VOLATILE_STATUS", "EFFECT_RECOIL", "EFFECT_ABSORB",
        "EFFECT_PROTECT", "EFFECT_WEATHER", "EFFECT_TERRAIN_BOOST", "EFFECT_FIXED_PERCENT_DAMAGE", "EFFECT_FIXED_HP_DAMAGE",
        "EFFECT_DOUBLE_POWER_ON_ARG_STATUS", "EFFECT_SUPER_EFFECTIVE_ON_ARG", "EFFECT_FAIL_IF_NOT_ARG_TYPE"};
    return s;
}


// '{' ... '}' do bloco, ignorando strings e comentarios
static bool blocoChaves(const QString &t, int from, int &bs, int &be) {
    int i = t.indexOf('{', from);
    if (i < 0) return false;
    bs = i;
    int depth = 0;
    const int n = t.size();
    for (; i < n; i++) {
        const QChar c = t.at(i);
        if (c == '"') {
            i++;
            while (i < n && t.at(i) != '"') { if (t.at(i) == '\\') i++; i++; }
        } else if (c == '/' && i + 1 < n && t.at(i + 1) == '/') {
            while (i < n && t.at(i) != '\n') i++;
        } else if (c == '/' && i + 1 < n && t.at(i + 1) == '*') {
            i += 2;
            while (i + 1 < n && !(t.at(i) == '*' && t.at(i + 1) == '/')) i++;
            i++;
        } else if (c == '{') {
            depth++;
        } else if (c == '}') {
            depth--;
            if (depth == 0) { be = i + 1; return true; }
        }
    }
    return false;
}

// Decodifica "a\n" "b" -> "a\nb" (quebras reais). false se houver outro escape.
static bool decodificaDesc(const QString &lits, QString &out) {
    static const QRegularExpression one(R"RX("((?:[^"\\]|\\.)*)")RX");
    QString raw;
    QRegularExpressionMatchIterator it = one.globalMatch(lits);
    while (it.hasNext()) raw += it.next().captured(1);
    QString t = raw;
    t.replace("\\n", "\n");
    if (t.contains('\\')) return false;
    out = t;
    return true;
}

// ---- campos simples do golpe (tipo, categoria, alvo, numeros, flags) ----
static const QStringList kXVals = {"type", "category", "target", "power", "accuracy", "pp", "priority", "criticalHitStage", "strikeCount"};
static const QStringList kXOpt = {"criticalHitStage", "strikeCount"};
static const QStringList kXFlags = {"makesContact", "ignoresProtect", "ignoresSubstitute", "magicCoatAffected", "snatchAffected",
    "healingMove", "soundMove", "punchingMove", "bitingMove", "pulseMove", "slicingMove", "windMove", "ballisticMove", "danceMove",
    "mirrorMoveBanned", "metronomeBanned", "copycatBanned", "assistBanned", "instructBanned", "sleepTalkBanned"};

struct XL { int count = 0; int line = -1; bool pp = false; bool simple = true; QString val; };

// varre as linhas do bloco: so campos no nivel principal ('{' do golpe), conta repeticoes e marca os dentro de #if
static QMap<QString, XL> xScan(const QStringList &L, int *anchor) {
    QMap<QString, XL> out;
    static const QRegularExpression kv(R"RX(^\s*\.(\w+)\s*=\s*(.*)$)RX");
    static const QSet<QString> before = {"contestEffect", "contestCategory", "contestComboStarterId", "contestComboMoves",
                                         "additionalEffects", "argument", "battleAnimScript"};
    int depth = 0, pp = 0, firstBefore = -1, closeLine = -1;
    for (int i = 0; i < L.size(); i++) {
        QString ln = L.at(i);
        if (ln.endsWith(QLatin1Char('\r'))) ln.chop(1);
        const QString t = ln.trimmed();
        if (t.startsWith(QLatin1Char('#'))) {
            if (t.startsWith(QLatin1String("#if"))) pp++;
            else if (t.startsWith(QLatin1String("#endif")) && pp > 0) pp--;
            continue;
        }
        if (depth == 1) {
            if (t.startsWith(QLatin1Char('}'))) closeLine = i;
            const QRegularExpressionMatch m = kv.match(ln);
            if (m.hasMatch()) {
                const QString key = m.captured(1);
                QString rest = m.captured(2);
                const int c = rest.indexOf(QLatin1String("//"));
                if (c >= 0) rest = rest.left(c);
                rest = rest.trimmed();
                bool simple = rest.endsWith(QLatin1Char(','));
                if (simple) rest.chop(1);
                rest = rest.trimmed();
                if (rest.contains(QLatin1Char('{'))) simple = false;
                XL &x = out[key];
                if (x.count == 0) { x.line = i; x.val = rest; }
                x.count++;
                x.pp = x.pp || pp > 0;
                x.simple = x.simple && simple;
                if (pp == 0 && firstBefore < 0 && before.contains(key)) firstBefore = i;
            }
        }
        bool inStr = false;
        for (int k = 0; k < ln.size(); k++) {
            const QChar ch = ln.at(k);
            if (inStr) { if (ch == QLatin1Char('\\')) k++; else if (ch == QLatin1Char('"')) inStr = false; continue; }
            if (ch == QLatin1Char('"')) inStr = true;
            else if (ch == QLatin1Char('/') && k + 1 < ln.size() && ln.at(k + 1) == QLatin1Char('/')) break;
            else if (ch == QLatin1Char('{')) depth++;
            else if (ch == QLatin1Char('}')) depth--;
        }
    }
    if (anchor) *anchor = firstBefore >= 0 ? firstBefore : closeLine;
    return out;
}

// valores originais dos campos editaveis de um bloco (flag: "TRUE" ou "")
static QMap<QString, QString> xParseBlock(const QString &blk) {
    QMap<QString, QString> r;
    const QMap<QString, XL> S = xScan(blk.split(QLatin1Char('\n')), nullptr);
    for (const QString &k : kXVals) {
        if (!S.contains(k)) { if (kXOpt.contains(k)) r.insert(k, QString()); continue; }
        const XL &x = S.value(k);
        if (x.count == 1 && !x.pp && x.simple) r.insert(k, x.val);
    }
    for (const QString &k : kXFlags) {
        if (!S.contains(k)) { r.insert(k, QString()); continue; }
        const XL &x = S.value(k);
        if (x.count == 1 && !x.pp && x.simple && (x.val == QLatin1String("TRUE") || x.val == QLatin1String("FALSE")))
            r.insert(k, x.val == QLatin1String("TRUE") ? QStringLiteral("TRUE") : QString());
    }
    return r;
}

static bool aplicarCampos(QString &text, const QString &id, const QMap<QString, QString> &chg, QString &err) {
    const QRegularExpressionMatch h = QRegularExpression("^[ \\t]*\\[" + QRegularExpression::escape(id) + "\\][ \\t]*=",
                                                         QRegularExpression::MultilineOption).match(text);
    int bs = 0, be = 0;
    if (!h.hasMatch() || !blocoChaves(text, h.capturedEnd(), bs, be)) { err = id + ": bloco nao encontrado"; return false; }
    QStringList L = text.mid(bs, be - bs).split(QLatin1Char('\n'));
    int anchor = -1;
    const QMap<QString, XL> S = xScan(L, &anchor);
    static const QRegularExpression safe(R"RX(^[A-Za-z0-9_ ?:<>=!&|()+*/.\-]+$)RX");
    QStringList add;
    QList<int> drop;
    auto indentOf = [](const QString &s) {
        int i = 0;
        while (i < s.size() && (s.at(i) == QLatin1Char(' ') || s.at(i) == QLatin1Char('\t'))) i++;
        return s.left(i);
    };
    for (auto it = chg.constBegin(); it != chg.constEnd(); ++it) {
        const QString &k = it.key();
        const QString &v = it.value();
        const bool flag = kXFlags.contains(k);
        if (!flag && !kXVals.contains(k)) { err = id + ": campo ." + k + " desconhecido"; return false; }
        const XL x = S.value(k);
        if (x.count > 1 || (x.count == 1 && (x.pp || !x.simple))) { err = id + ": ." + k + " em formato nao suportado"; return false; }
        if (flag) {
            if (v == QLatin1String("TRUE")) {
                if (x.count == 0) add << "        ." + k + " = TRUE,";
                else L[x.line] = indentOf(L.at(x.line)) + "." + k + " = TRUE,";
            } else if (x.count == 1) {
                drop << x.line;
            }
            continue;
        }
        if (v.isEmpty()) {
            if (!kXOpt.contains(k)) { err = id + ": ." + k + " nao pode ficar vazio"; return false; }
            if (x.count == 1) drop << x.line;
            continue;
        }
        if (!safe.match(v).hasMatch()) { err = id + ": valor invalido em ." + k + " (sem virgula, ponto e virgula, aspas ou chaves)"; return false; }
        if (x.count == 0) add << "        ." + k + " = " + v + ",";
        else L[x.line] = indentOf(L.at(x.line)) + "." + k + " = " + v + ",";
    }
    if (!add.isEmpty() && anchor < 0) { err = id + ": nao achei onde inserir os campos novos"; return false; }
    QStringList R;
    for (int i = 0; i < L.size(); i++) {
        if (i == anchor) R << add;
        if (drop.contains(i)) continue;
        R << L.at(i);
    }
    text.replace(bs, be - bs, R.join(QLatin1Char('\n')));
    return true;
}

static QString xRead(QWidget *w) {
    if (auto *cb = qobject_cast<QCheckBox *>(w)) return cb->isChecked() ? QStringLiteral("TRUE") : QString();
    if (auto *co = qobject_cast<QComboBox *>(w)) return efFromBox(co, QString()).trimmed();
    if (auto *le = qobject_cast<QLineEdit *>(w)) return le->text().trimmed();
    return QString();
}

MovesPage::MovesPage(QWidget *parent) : QWidget(parent) {
    auto *lay = new QVBoxLayout(this);
    auto *top = new QHBoxLayout;
    btnBack = new QPushButton("< Voltar", this);
    btnSave = new QPushButton("Salvar", this);
    btnRevert = new QPushButton(QString::fromUtf8("Desfazer este move"), this);
    status = new QLabel(this);
    top->addWidget(btnBack);
    top->addWidget(btnSave);
    top->addWidget(btnRevert);
    top->addWidget(status, 1);
    lay->addLayout(top);

    auto *left = new QWidget;
    auto *ll = new QVBoxLayout(left);
    left->setMinimumWidth(320);
    ll->setContentsMargins(0, 0, 0, 0);
    filter = new QLineEdit(left);
    filter->setPlaceholderText(QString::fromUtf8("Filtrar por ID, nome ou animação..."));
    filter->setClearButtonEnabled(true);
    table = new QTableWidget(0, 3, left);
    table->setHorizontalHeaderLabels(QStringList() << "ID" << "Nome" << QString::fromUtf8("Animação"));
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setColumnWidth(0, 230);
    table->setColumnWidth(1, 170);
    ll->addWidget(filter);
    ll->addWidget(table, 1);

    auto *right = new QWidget;
    auto *rl = new QVBoxLayout(right);
    rl->setSpacing(6);
    idLabel = new QLabel(right);
    QFont bf = idLabel->font();
    bf.setBold(true);
    idLabel->setFont(bf);
    nameEdit = new QLineEdit(right);
    nameInfo = new QLabel(right);
    descEdit = new QPlainTextEdit(right);
    descEdit->setLineWrapMode(QPlainTextEdit::NoWrap);
    descEdit->setFont(QFont("monospace"));
    descInfo = new QLabel(right);
    descInfo->setWordWrap(true);
    animBox = new QComboBox(right);
    animBox->setEditable(true);
    animBox->setInsertPolicy(QComboBox::NoInsert);
    rl->addWidget(idLabel);
    rl->addWidget(new QLabel("Nome", right));
    rl->addWidget(nameEdit);
    rl->addWidget(nameInfo);
    rl->addWidget(new QLabel(QString::fromUtf8("Descrição (uma linha da caixa por linha aqui)"), right));
    rl->addWidget(descEdit);
    rl->addWidget(descInfo);
    rl->addWidget(new QLabel(QString::fromUtf8("Animação"), right));
    rl->addWidget(animBox);

        effBox = new QComboBox;
    effBox->setEditable(true);
    effBox->setInsertPolicy(QComboBox::NoInsert);
    effBox->setMaxVisibleItems(20);
    effInfo = new QLabel;
    effInfo->setWordWrap(true);
    effInfo->setStyleSheet(QStringLiteral("color: gray;"));
    {
        auto *effLbl = new QLabel(QString::fromUtf8("Efeito do golpe"));
        QLayout *al = efFindLay(right->layout(), animBox);
        if (auto *fl = qobject_cast<QFormLayout *>(al)) {
            int row = -1;
            QFormLayout::ItemRole role;
            fl->getWidgetPosition(animBox, &row, &role);
            if (row < 0) row = fl->rowCount() - 1;
            fl->insertRow(row + 1, effLbl, effBox);
            fl->insertRow(row + 2, QString(), effInfo);
        } else if (auto *bl = qobject_cast<QBoxLayout *>(al)) {
            const int ix = bl->indexOf(animBox);
            bl->insertWidget(ix + 1, effLbl);
            bl->insertWidget(ix + 2, effBox);
            bl->insertWidget(ix + 3, effInfo);
        } else if (right->layout()) {
            right->layout()->addWidget(effLbl);
            right->layout()->addWidget(effBox);
            right->layout()->addWidget(effInfo);
        }
    }

    for (QLabel *lb : right->findChildren<QLabel *>())
        if (lb != idLabel && lb != nameInfo && lb != descInfo && lb != effInfo) lb->setStyleSheet("font-weight: bold;");
    descEdit->setMinimumHeight(80);
    descEdit->setMaximumHeight(140);

    {
        // campos simples do golpe
        auto *xb = new QGroupBox(QString::fromUtf8("Dados de batalha"));
        auto *xg = new QGridLayout(xb);
        struct XF { const char *key; const char *label; const char *tip; bool combo; int row; int col; };
        const XF xf[] = {
            {"type", "Tipo", "TYPE_*", true, 0, 0},
            {"category", "Categoria", "Físico, Especial ou Status", true, 0, 2},
            {"target", "Alvo", "TARGET_*", true, 1, 0},
            {"power", "Poder", "0 = sem dano direto", false, 2, 0},
            {"accuracy", "Precisão", "0 = nunca erra. Pode ser uma expressão (B_UPDATED_MOVE_DATA ...)", false, 2, 2},
            {"pp", "PP", "Pode ser uma expressão (B_UPDATED_MOVE_DATA ...)", false, 3, 0},
            {"priority", "Prioridade", "de -7 a +5", false, 3, 2},
            {"criticalHitStage", "Estágio de crítico", "vazio = sem a linha .criticalHitStage", false, 4, 0},
            {"strikeCount", "Nº de golpes", "vazio = sem a linha .strikeCount", false, 4, 2},
        };
        for (const XF &f : xf) {
            QWidget *w = nullptr;
            if (f.combo) {
                auto *c = new QComboBox;
                c->setEditable(true);
                c->setInsertPolicy(QComboBox::NoInsert);
                c->setMaxVisibleItems(20);
                if (QString::fromLatin1(f.key) == QLatin1String("category")) {
                    c->addItem(QString::fromUtf8("Físico  ·  DAMAGE_CATEGORY_PHYSICAL"), QStringLiteral("DAMAGE_CATEGORY_PHYSICAL"));
                    c->addItem(QString::fromUtf8("Especial  ·  DAMAGE_CATEGORY_SPECIAL"), QStringLiteral("DAMAGE_CATEGORY_SPECIAL"));
                    c->addItem(QString::fromUtf8("Status  ·  DAMAGE_CATEGORY_STATUS"), QStringLiteral("DAMAGE_CATEGORY_STATUS"));
                }
                connect(c, &QComboBox::editTextChanged, this, [this]() { xChanged(); });
                w = c;
            } else {
                auto *le = new QLineEdit;
                connect(le, &QLineEdit::textChanged, this, [this]() { xChanged(); });
                w = le;
            }
            w->setToolTip(QString::fromUtf8(f.tip));
            xW.insert(QString::fromLatin1(f.key), w);
            xg->addWidget(new QLabel(QString::fromUtf8(f.label)), f.row, f.col);
            xg->addWidget(w, f.row, f.col + 1);
        }
        xg->setColumnStretch(1, 1);
        xg->setColumnStretch(3, 1);
        right->layout()->addWidget(xb);

        auto *fb = new QGroupBox(QString::fromUtf8("Flags do golpe"));
        auto *fg = new QGridLayout(fb);
        struct FL { const char *key; const char *label; };
        const FL fl[] = {
            {"makesContact", "Faz contato"}, {"ignoresProtect", "Ignora Protect"},
            {"ignoresSubstitute", "Ignora Substitute"}, {"magicCoatAffected", "Refletido (Magic Coat)"},
            {"snatchAffected", "Roubável (Snatch)"}, {"healingMove", "Golpe de cura"},
            {"soundMove", "Som"}, {"punchingMove", "Soco"},
            {"bitingMove", "Mordida"}, {"pulseMove", "Pulso"},
            {"slicingMove", "Corte"}, {"windMove", "Vento"},
            {"ballisticMove", "Balístico"}, {"danceMove", "Dança"},
            {"mirrorMoveBanned", "Proibido: Mirror Move"}, {"metronomeBanned", "Proibido: Metronome"},
            {"copycatBanned", "Proibido: Copycat"}, {"assistBanned", "Proibido: Assist"},
            {"instructBanned", "Proibido: Instruct"}, {"sleepTalkBanned", "Proibido: Sleep Talk"},
        };
        int fi = 0;
        for (const FL &f : fl) {
            auto *cb = new QCheckBox(QString::fromUtf8(f.label));
            cb->setToolTip(QStringLiteral(".") + QString::fromLatin1(f.key) + QStringLiteral(" = TRUE"));
            connect(cb, &QCheckBox::toggled, this, [this](bool) { xChanged(); });
            xW.insert(QString::fromLatin1(f.key), cb);
            fg->addWidget(cb, fi / 2, fi % 2);
            fi++;
        }
        right->layout()->addWidget(fb);
    }
    argStatus = new QComboBox;
    argStatus->addItem(QString::fromUtf8("Atalho de status primário..."));
    {
        const char *st[] = {"SLEEP", "POISON", "TOXIC", "BURN", "PARALYSIS", "FREEZE_OR_FROSTBITE"};
        for (const char *s : st) argStatus->addItem(QString::fromLatin1(s), QString::fromLatin1(s));
    }
    argEdit = new QLineEdit;
    argEdit->setPlaceholderText(QString::fromUtf8("vazio = sem .argument  (ex.: .nonVolatileStatus = MOVE_EFFECT_SLEEP)"));
    {
        auto *argBox = new QGroupBox(QString::fromUtf8("Argumento (.argument)"));
        auto *av = new QVBoxLayout(argBox);
        av->addWidget(argStatus);
        av->addWidget(argEdit);
        right->layout()->addWidget(argBox);
    }

    addTable = new QTableWidget(0, 3);
    addTable->setHorizontalHeaderLabels(QStringList() << QString::fromUtf8("Efeito") << QString::fromUtf8("Chance (%)") << QString::fromUtf8("Outros campos"));
    addTable->horizontalHeader()->setStretchLastSection(true);
    addTable->verticalHeader()->setVisible(false);
    addTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    addTable->setSelectionMode(QAbstractItemView::SingleSelection);
    addTable->setItemDelegateForColumn(0, new EfDelegate(&addEffects, addTable));
    addTable->setColumnWidth(0, 250);
    addTable->setColumnWidth(1, 90);
    addTable->setMinimumHeight(200);
    addBtn = new QPushButton(QString::fromUtf8("+ Adicionar"));
    dupBtn = new QPushButton(QString::fromUtf8("Duplicar"));
    delBtn = new QPushButton(QString::fromUtf8("Remover"));
    {
        auto *addBox = new QGroupBox(QString::fromUtf8("Efeitos adicionais (.additionalEffects)"));
        auto *vb = new QVBoxLayout(addBox);
        auto *hint = new QLabel(QString::fromUtf8("Cada linha é um efeito extra do golpe. Chance vazia = sempre acontece. Outros campos: .attack = 2, .self = TRUE, etc."));
        hint->setWordWrap(true);
        hint->setStyleSheet("color: gray;");
        auto *hb = new QHBoxLayout;
        hb->addWidget(addBtn);
        hb->addWidget(dupBtn);
        hb->addWidget(delBtn);
        hb->addStretch(1);
        vb->addWidget(hint);
        vb->addWidget(addTable);
        vb->addLayout(hb);
        right->layout()->addWidget(addBox);
    }

    auto syncAdd = [this]() { curAdd = efReadTable(addTable); onEdited(); };
    connect(addTable, &QTableWidget::itemChanged, this, [syncAdd](QTableWidgetItem *) { syncAdd(); });
    connect(addBtn, &QPushButton::clicked, this, [this, syncAdd]() {
        {
            QSignalBlocker sb(addTable);
            const int r = addTable->rowCount();
            addTable->insertRow(r);
            addTable->setItem(r, 0, new QTableWidgetItem(QString::fromLatin1("MOVE_EFFECT_BURN")));
            addTable->setItem(r, 1, new QTableWidgetItem(QString::fromLatin1("10")));
            addTable->setItem(r, 2, new QTableWidgetItem(QString()));
            addTable->setCurrentCell(r, 0);
        }
        syncAdd();
    });
    connect(dupBtn, &QPushButton::clicked, this, [this, syncAdd]() {
        const int r = addTable->currentRow();
        if (r < 0) return;
        {
            QSignalBlocker sb(addTable);
            addTable->insertRow(r + 1);
            for (int col = 0; col < 3; col++) {
                const QTableWidgetItem *it = addTable->item(r, col);
                addTable->setItem(r + 1, col, new QTableWidgetItem(it ? it->text() : QString()));
            }
            addTable->setCurrentCell(r + 1, 0);
        }
        syncAdd();
    });
    connect(delBtn, &QPushButton::clicked, this, [this, syncAdd]() {
        const int r = addTable->currentRow();
        if (r < 0) return;
        {
            QSignalBlocker sb(addTable);
            addTable->removeRow(r);
        }
        syncAdd();
    });
    connect(argStatus, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [this](int i) {
        if (i <= 0) return;
        argEdit->setText(QString::fromLatin1(".nonVolatileStatus = MOVE_EFFECT_") + argStatus->itemData(i).toString());
        argStatus->setCurrentIndex(0);
    });

    auto *split = new QSplitter(Qt::Horizontal, this);
    split->setChildrenCollapsible(false);
    split->addWidget(left);
    auto *rightScroll = new QScrollArea;
    rightScroll->setWidget(right);
    rightScroll->setWidgetResizable(true);
    rightScroll->setFrameShape(QFrame::NoFrame);
    rightScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    rightScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    split->addWidget(rightScroll);
    split->setStretchFactor(0, 2);
    split->setStretchFactor(1, 3);
    {
        QSettings st;
        const QByteArray sv = st.value(QStringLiteral("movesPage/splitter")).toByteArray();
        if (sv.isEmpty() || !split->restoreState(sv)) split->setSizes(QList<int>() << 520 << 640);
    }
    connect(split, &QSplitter::splitterMoved, split, [split](int, int) {
        QSettings().setValue(QStringLiteral("movesPage/splitter"), split->saveState());
    });
    lay->addWidget(split, 1);

    connect(btnBack, &QPushButton::clicked, this, [this]() { if (onBack) onBack(); });
    connect(btnSave, &QPushButton::clicked, this, [this]() { save(); });
    connect(btnRevert, &QPushButton::clicked, this, [this]() {
        if (cur.isEmpty() || !edits.contains(cur)) return;
        xEdit.remove(cur);
        edits.remove(cur);
        showMove(cur);
        updateRow(cur);
        updateInfo();
    });
    connect(filter, &QLineEdit::textChanged, this, [this]() { applyFilter(); });
    connect(table, &QTableWidget::currentCellChanged, this, [this](int r, int, int, int) {
        if (r < 0) return;
        const QTableWidgetItem *it = table->item(r, 0);
        if (it) showMove(it->text());
    });
    connect(nameEdit, &QLineEdit::textEdited, this, [this]() { onEdited(); });
    connect(descEdit, &QPlainTextEdit::textChanged, this, [this]() { onEdited(); });
    connect(animBox, &QComboBox::editTextChanged, this, [this]() { onEdited(); });
    connect(effBox, &QComboBox::editTextChanged, this, [this]() { onEdited(); });
    connect(argEdit, &QLineEdit::textChanged, this, [this]() { onEdited(); });
    updateInfo();
}

QString MovesPage::effName(const Move &m) const {
    return edits.contains(m.id) ? edits.value(m.id).name : m.name;
}
QString MovesPage::effAnim(const Move &m) const {
    return edits.contains(m.id) ? edits.value(m.id).anim : m.anim;
}

bool MovesPage::parse(QString *err) {
    moves.clear();
    index.clear();
    anims.clear();
    animSet.clear();
    widths.clear();
    xOrig.clear();
    xEdit.clear();

    QFile f(root + "/src/data/moves_info.h");
    if (!f.open(QIODevice::ReadOnly)) { *err = "Nao consegui ler src/data/moves_info.h"; return false; }
    const QString text = QString::fromUtf8(f.readAll());
    f.close();

    QFile c(root + "/include/constants/moves.h");
    nameLen = 16;
    if (c.open(QIODevice::ReadOnly)) {
        const QRegularExpressionMatch m = QRegularExpression("#define\\s+MOVE_NAME_LENGTH\\s+(\\d+)").match(QString::fromUtf8(c.readAll()));
        if (m.hasMatch()) nameLen = m.captured(1).toInt();
    }
    QFile a(root + "/data/battle_anim_scripts.s");
    if (a.open(QIODevice::ReadOnly)) {
        const QString at = QString::fromUtf8(a.readAll());
        QRegularExpressionMatchIterator it = QRegularExpression("^(gBattleAnimMove_[A-Za-z0-9_]+)::", QRegularExpression::MultilineOption).globalMatch(at);
        while (it.hasNext()) { const QString s = it.next().captured(1); if (!animSet.contains(s)) { animSet.insert(s); anims << s; } }
        anims.sort();
    }
    QFile fc(root + "/tools/poryscript/font_config.json");
    if (fc.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(fc.readAll()).object();
        const QJsonObject fonts = o.value("fonts").toObject();
        QJsonObject fo = fonts.value(o.value("defaultFontId").toString()).toObject();
        if (fo.isEmpty() && !fonts.isEmpty()) fo = fonts.constBegin().value().toObject();
        const QJsonObject w = fo.value("widths").toObject();
        for (auto it = w.constBegin(); it != w.constEnd(); ++it) widths.insert(it.key(), it.value().toInt());
    }

    effects.clear();
    effSet.clear();
    {
        QFile ef(root + "/include/constants/battle_move_effects.h");
        if (ef.open(QIODevice::ReadOnly)) {
            const QString et = QString::fromUtf8(ef.readAll());
            const int a = et.indexOf('{'), b = et.indexOf("};");
            if (a >= 0 && b > a) {
                QRegularExpressionMatchIterator it = QRegularExpression(R"RX(^[ \t]*(EFFECT_[A-Z0-9_]+))RX", QRegularExpression::MultilineOption).globalMatch(et.mid(a, b - a));
                while (it.hasNext()) { const QString s = it.next().captured(1); if (!effSet.contains(s)) { effSet.insert(s); effects << s; } }
            }
        }
    }
    addEffects.clear();
    {
        QFile mf(root + "/src/data/moves_info.h");
        if (mf.open(QIODevice::ReadOnly)) {
            const QString mt = QString::fromUtf8(mf.readAll());
            QRegularExpressionMatchIterator mi = QRegularExpression(R"RX(\.moveEffect\s*=\s*((?:MOVE_EFFECT|STAT_CHANGE_EFFECT)_[A-Z0-9_]+))RX").globalMatch(mt);
            while (mi.hasNext()) addEffects << mi.next().captured(1);
        }
        addEffects << QString::fromLatin1("STAT_CHANGE_EFFECT_PLUS") << QString::fromLatin1("STAT_CHANGE_EFFECT_MINUS");
        addEffects.removeDuplicates();
        addEffects.sort();
    }
    const QRegularExpression nameRe(kNameRx), descRe(kDescRx), animRe(kAnimRx);
    QRegularExpressionMatchIterator hi = QRegularExpression(R"RX(^[ \t]*\[(MOVE_[A-Za-z0-9_]+)\][ \t]*=)RX", QRegularExpression::MultilineOption).globalMatch(text);
    while (hi.hasNext()) {
        const QRegularExpressionMatch h = hi.next();
        const QString id = h.captured(1);
        if (index.contains(id)) continue;
        int bs = 0, be = 0;
        if (!blocoChaves(text, h.capturedEnd(), bs, be)) continue;
        const QString blk = text.mid(bs, be - bs);
        Move mv;
        mv.id = id;
        auto contar = [&](const QRegularExpression &re, QRegularExpressionMatch &first) {
            int n = 0;
            QRegularExpressionMatchIterator it = re.globalMatch(blk);
            while (it.hasNext()) { const QRegularExpressionMatch m = it.next(); if (n == 0) first = m; n++; }
            return n;
        };
        QRegularExpressionMatch m;
        if (contar(nameRe, m) == 1 && !m.captured(1).contains('\\')) { mv.name = m.captured(1); mv.nameOk = true; }
        if (contar(descRe, m) == 1) { QString d; if (decodificaDesc(m.captured(1), d)) { mv.desc = d; mv.descOk = true; } }
        if (contar(animRe, m) == 1) { mv.anim = m.captured(1); mv.animOk = true; }
        if (contar(QRegularExpression(kEffRx), m) == 1) { mv.effect = m.captured(1); mv.effOk = true; }
        if (contar(QRegularExpression(kArgRx), m) == 1) { mv.arg = m.captured(1); mv.argOk = true; }
        if (contar(QRegularExpression(kAddRx), m) == 1) { mv.addfx = m.captured(1); mv.addOk = true; }
        if (contar(QRegularExpression(R"RX(\.argument\b)RX"), m) == 0) mv.argNew = true;
        if (contar(QRegularExpression(R"RX(\.additionalEffects\b)RX"), m) == 0) mv.addNew = true;
        xOrig.insert(id, xParseBlock(blk));
        index.insert(id, moves.size());
        moves.append(mv);
    }
    if (moves.isEmpty()) { *err = "Nenhum move encontrado em moves_info.h"; return false; }
    return true;
}

void MovesPage::fillTable() {
    loading = true;
    table->setRowCount(0);
    table->setRowCount(moves.size());
    for (int i = 0; i < moves.size(); i++) {
        const Move &m = moves.at(i);
        table->setItem(i, 0, new QTableWidgetItem(m.id));
        table->setItem(i, 1, new QTableWidgetItem(effName(m)));
        table->setItem(i, 2, new QTableWidgetItem(effAnim(m)));
        if (!(m.nameOk || m.descOk || m.animOk))
            for (int c = 0; c < 3; c++) table->item(i, c)->setForeground(Qt::gray);
    }
    animBox->clear();
    animBox->addItems(anims);
    QCompleter *cp = new QCompleter(anims, animBox);
    cp->setCaseSensitivity(Qt::CaseInsensitive);
    cp->setFilterMode(Qt::MatchContains);
    animBox->setCompleter(cp);
    effBox->blockSignals(true);
    effBox->clear();
    for (int pass = 0; pass < 2; pass++)
        for (const QString &e : effects) {
            const bool rev = efHand().contains(e);
            if (rev != (pass == 0)) continue;
            effBox->addItem(traduzEfeito(e) + QString::fromUtf8("    ·    ") + e, e);
            if (!rev) effBox->setItemData(effBox->count() - 1, QBrush(Qt::gray), Qt::ForegroundRole);
        }
    {
        auto *ecp = new QCompleter(effBox->model(), effBox);
        ecp->setFilterMode(Qt::MatchContains);
        ecp->setCaseSensitivity(Qt::CaseInsensitive);
        effBox->setCompleter(ecp);
    }
    effBox->setCurrentIndex(-1);
    effBox->blockSignals(false);
    loading = false;
    applyFilter();
}

void MovesPage::loadProject(const QString &dir) {
    if (dir == root && !moves.isEmpty()) return;
    root = dir;
    cur.clear();
    edits.clear();
    QString err;
    if (!parse(&err)) {
        moves.clear();
        table->setRowCount(0);
        status->setText(err);
        return;
    }
    fillTable();
    status->setText(QString("%1 moves").arg(moves.size()));
    if (table->rowCount() > 0) table->selectRow(0);
    updateInfo();
}

void MovesPage::xShow() {
    const QMap<QString, QString> orig = xOrig.value(cur);
    const QMap<QString, QString> chg = xEdit.value(cur);
    auto fillList = [this](const char *key, const char *prefix) {
        auto *c = qobject_cast<QComboBox *>(xW.value(QString::fromLatin1(key)));
        if (!c || c->count() > 0) return;
        const QRegularExpression re(QStringLiteral("^") + QString::fromLatin1(prefix) + QStringLiteral("[A-Z0-9_]+$"));
        QStringList l;
        for (auto it = xOrig.constBegin(); it != xOrig.constEnd(); ++it) {
            const QString v = it.value().value(QString::fromLatin1(key));
            if (re.match(v).hasMatch() && !l.contains(v)) l << v;
        }
        l.sort();
        for (const QString &s : l) c->addItem(s, s);
    };
    fillList("type", "TYPE_");
    fillList("target", "TARGET_");
    for (auto it = xW.constBegin(); it != xW.constEnd(); ++it) {
        QWidget *w = it.value();
        const bool ok = orig.contains(it.key());
        QString v;
        if (ok) v = chg.contains(it.key()) ? chg.value(it.key()) : orig.value(it.key());
        w->setEnabled(ok);
        if (auto *cb = qobject_cast<QCheckBox *>(w)) {
            cb->setChecked(v == QLatin1String("TRUE"));
        } else if (auto *co = qobject_cast<QComboBox *>(w)) {
            int ix = -1;
            for (int i = 0; i < co->count(); i++)
                if (co->itemData(i).toString() == v) { ix = i; break; }
            if (ix >= 0) co->setCurrentIndex(ix);
            else co->setEditText(v);
        } else if (auto *le = qobject_cast<QLineEdit *>(w)) {
            le->setText(v);
        }
        if (!ok) w->setToolTip(QString::fromUtf8("Formato não suportado neste golpe (aparece mais de uma vez, está dentro de #if ou tem várias linhas): somente leitura."));
    }
}

void MovesPage::xChanged() {
    if (loading || cur.isEmpty() || !index.contains(cur)) return;
    const QMap<QString, QString> orig = xOrig.value(cur);
    QMap<QString, QString> chg;
    for (auto it = xW.constBegin(); it != xW.constEnd(); ++it) {
        if (!orig.contains(it.key())) continue;
        const QString nv = xRead(it.value());
        if (nv != orig.value(it.key())) chg.insert(it.key(), nv);
    }
    if (chg.isEmpty()) xEdit.remove(cur);
    else xEdit.insert(cur, chg);
    onEdited();
}

void MovesPage::showMove(const QString &id) {
    if (!index.contains(id)) return;
    cur = id;
    const Move &m = moves.at(index.value(id));
    const Edit e = edits.contains(id) ? edits.value(id) : Edit{m.name, m.desc, m.anim, m.effect, m.arg, m.addfx};
    loading = true;
    idLabel->setText(id);
    nameEdit->setText(e.name);
    nameEdit->setEnabled(m.nameOk);
    descEdit->setPlainText(e.desc);
    descEdit->setEnabled(m.descOk);
    animBox->setEditText(e.anim);
    animBox->setEnabled(m.animOk);
    effBox->setEnabled(m.effOk);
    xShow();
    argEdit->setEnabled(m.argOk || m.argNew);
    argStatus->setEnabled(m.argOk || m.argNew);
    {
        QSignalBlocker sb1(argEdit);
        argEdit->setText((m.argOk || m.argNew) ? e.arg : QString());
    }
    {
        const bool podeAdd = m.addOk || m.addNew;
        QSignalBlocker sb2(addTable);
        curAdd = podeAdd ? e.addfx : QString();
        addTable->setRowCount(0);
        const QList<EfRow> rows = efParse(curAdd);
        for (const EfRow &x : rows) {
            const int rr = addTable->rowCount();
            addTable->insertRow(rr);
            addTable->setItem(rr, 0, new QTableWidgetItem(x.eff));
            addTable->setItem(rr, 1, new QTableWidgetItem(x.chance));
            addTable->setItem(rr, 2, new QTableWidgetItem(x.other));
        }
        addTable->setEnabled(podeAdd);
        addBtn->setEnabled(podeAdd);
        dupBtn->setEnabled(podeAdd);
        delBtn->setEnabled(podeAdd);
    }
    {
        QSignalBlocker sb(effBox);
        int ix = -1;
        for (int i = 0; i < effBox->count(); i++)
            if (effBox->itemData(i).toString() == e.effect) { ix = i; break; }
        if (ix >= 0) effBox->setCurrentIndex(ix);
        else effBox->setEditText(e.effect);
    }
    loading = false;
    updateInfo();
}

void MovesPage::onEdited() {
    if (loading || cur.isEmpty() || !index.contains(cur)) return;
    const Move &m = moves.at(index.value(cur));
    Edit e{m.nameOk ? nameEdit->text() : m.name,
           m.descOk ? descEdit->toPlainText() : m.desc,
           m.animOk ? animBox->currentText().trimmed() : m.anim,
           m.effOk ? efFromBox(effBox, m.effect) : m.effect,
           (m.argOk || m.argNew) ? argEdit->text().trimmed() : m.arg,
           (m.addOk || m.addNew) ? curAdd : m.addfx};
    if (e.name == m.name && e.desc == m.desc && e.anim == m.anim && e.effect == m.effect && e.arg == m.arg && e.addfx == m.addfx && !xEdit.contains(cur)) edits.remove(cur);
    else edits.insert(cur, e);
    updateRow(cur);
    updateInfo();
}

void MovesPage::updateRow(const QString &id) {
    if (!index.contains(id)) return;
    const int r = index.value(id);
    const Move &m = moves.at(r);
    const bool ed = edits.contains(id);
    const QString vals[3] = {m.id, effName(m), effAnim(m)};
    for (int c = 0; c < 3; c++) {
        QTableWidgetItem *it = table->item(r, c);
        if (!it) continue;
        it->setText(vals[c]);
        QFont f = it->font();
        f.setBold(ed);
        it->setFont(f);
    }
}

void MovesPage::updateInfo() {
    btnSave->setEnabled(!edits.isEmpty());
    btnRevert->setEnabled(!cur.isEmpty() && edits.contains(cur));
    if (!edits.isEmpty()) status->setText(QString::fromUtf8("%1 move(s) alterado(s), não salvo(s)").arg(edits.size()));
    if (cur.isEmpty() || !index.contains(cur)) { nameInfo->clear(); descInfo->clear(); effInfo->clear(); return; }
    {
        const Move &mv = moves.at(index.value(cur));
        const QString ef = edits.contains(cur) ? edits.value(cur).effect : mv.effect;
        QString t = mv.effOk ? traduzEfeito(ef) + "\n" + ef : QString::fromUtf8("Efeito em formato não suportado (somente leitura).");
        if (mv.effOk && ef != mv.effect) {
            t += QString::fromUtf8("\n\nAtenção: trocar o efeito não muda .argument nem .additionalEffects deste move. Confira se combinam.");
            if (efPedeArg().contains(ef)) t += QString::fromUtf8("\nEste efeito costuma usar .argument.");
        }
        effInfo->setText(t);
    }
    const Move &m = moves.at(index.value(cur));
    if (!m.nameOk) nameInfo->setText(QString::fromUtf8("Nome em formato não suportado (somente leitura)."));
    else {
        const int n = nameEdit->text().size();
        nameInfo->setText(QString::fromUtf8("%1/%2 caracteres").arg(n).arg(nameLen));
        nameInfo->setStyleSheet(n > nameLen ? "color:#d33" : "");
    }
    if (!m.descOk) { descInfo->setText(QString::fromUtf8("Descrição em formato não suportado (somente leitura).")); return; }
    QStringList parts;
    const QStringList lines = descEdit->toPlainText().split('\n');
    for (int i = 0; i < lines.size(); i++) {
        int w = 0;
        for (const QChar &ch : lines.at(i)) w += widths.value(QString(ch), 6);
        parts << QString("linha %1: %2 px").arg(i + 1).arg(w);
    }
    descInfo->setText(parts.join("  |  ") + QString::fromUtf8("  (medido pelo font_config.json; o limite real depende da tela do jogo)"));
}

void MovesPage::applyFilter() {
    const QString q = filter->text().trimmed();
    for (int r = 0; r < table->rowCount(); r++) {
        bool ok = q.isEmpty();
        for (int c = 0; c < 3 && !ok; c++) {
            const QTableWidgetItem *it = table->item(r, c);
            if (it && it->text().contains(q, Qt::CaseInsensitive)) ok = true;
        }
        table->setRowHidden(r, !ok);
    }
}

// Troca so o conteudo dos tres campos dentro do bloco [id]
static bool aplicar(QString &text, const QString &id, const QString *name, const QString *desc, const QString *anim, const QString *eff, const QString *arg, const QString *addfx, QString &err) {
    const QRegularExpressionMatch h = QRegularExpression("^[ \\t]*\\[" + QRegularExpression::escape(id) + "\\][ \\t]*=",
                                                         QRegularExpression::MultilineOption).match(text);
    int bs = 0, be = 0;
    if (!h.hasMatch() || !blocoChaves(text, h.capturedEnd(), bs, be)) { err = id + ": bloco nao encontrado"; return false; }
    QString blk = text.mid(bs, be - bs);
    struct R { int s, l; QString v; };
    QList<R> rs;
    auto um = [&](const char *rx, const QString *novo, QString tipo) -> bool {
        if (!novo) return true;
        QList<QRegularExpressionMatch> ms;
        QRegularExpressionMatchIterator it = QRegularExpression(rx).globalMatch(blk);
        while (it.hasNext()) ms << it.next();
        if (ms.size() != 1) { err = id + ": campo " + tipo + " nao e unico/esperado"; return false; }
        rs.append({ms.first().capturedStart(1), ms.first().capturedLength(1), *novo});
        return true;
    };
    QString d;
    if (desc) {
        QStringList ln = desc->split('\n');
        for (int i = 0; i < ln.size(); i++)
            d += "\n            \"" + ln.at(i) + (i + 1 < ln.size() ? "\\n" : "") + "\"";
    }
    if (!um(kNameRx, name, "name") || !um(kDescRx, desc ? &d : nullptr, "description") || !um(kAnimRx, anim, "battleAnimScript") || !um(kEffRx, eff, "effect") ) return false;
    std::sort(rs.begin(), rs.end(), [](const R &a, const R &b) { return a.s > b.s; });
    for (const R &r : rs) blk.replace(r.s, r.l, r.v);
    if (arg || addfx) {
        const QString tb = blk.trimmed();
        const bool comChaves = tb.startsWith(QLatin1Char('{')) && tb.endsWith(QLatin1Char('}'));
        auto inserir = [&](const QString &linha) {
            int pos = -1;
            const QRegularExpressionMatch cm = QRegularExpression(R"RX(^[ \t]*\.(contestEffect|contestCategory|contestComboStarterId|contestComboMoves|battleAnimScript)\b)RX", QRegularExpression::MultilineOption).match(blk);
            if (cm.hasMatch()) {
                pos = cm.capturedStart(0);
            } else {
                pos = comChaves ? blk.lastIndexOf(QLatin1Char('}')) : blk.size();
                if (pos < 0) pos = blk.size();
                while (pos > 0 && (blk.at(pos - 1) == QLatin1Char(' ') || blk.at(pos - 1) == QLatin1Char('\t'))) pos--;
                if (pos > 0 && blk.at(pos - 1) != QLatin1Char('\n')) { blk.insert(pos, QLatin1Char('\n')); pos++; }
            }
            blk.insert(pos, linha + "\n");
        };
        if (arg) {
            const QRegularExpression fr(R"RX(^[ \t]*\.argument\s*=\s*\{[^{}]*\},?[ \t]*\n?)RX", QRegularExpression::MultilineOption);
            QList<QRegularExpressionMatch> ms;
            QRegularExpressionMatchIterator it = fr.globalMatch(blk);
            while (it.hasNext()) ms << it.next();
            if (ms.size() > 1) { err = id + ": .argument nao e unico"; return false; }
            if (ms.isEmpty()) {
                if (!arg->isEmpty()) {
                    if (blk.contains(QLatin1String(".argument"))) { err = id + ": .argument em formato nao suportado"; return false; }
                    inserir("        .argument = { " + *arg + " },");
                }
            } else {
                const QString mt = ms.first().captured(0);
                QString ind;
                for (int i = 0; i < mt.size() && (mt.at(i) == QLatin1Char(' ') || mt.at(i) == QLatin1Char('\t')); i++) ind += mt.at(i);
                const QString novo = arg->isEmpty() ? QString() : ind + ".argument = { " + *arg + " }," + (mt.endsWith(QLatin1Char('\n')) ? "\n" : "");
                blk.replace(ms.first().capturedStart(0), ms.first().capturedLength(0), novo);
            }
        }
        if (addfx) {
            const QRegularExpression fr(R"RX(^[ \t]*\.additionalEffects\s*=\s*ADDITIONAL_EFFECTS\(\{[\s\S]*?\}\),?[ \t]*\n?)RX", QRegularExpression::MultilineOption);
            QList<QRegularExpressionMatch> ms;
            QRegularExpressionMatchIterator it = fr.globalMatch(blk);
            while (it.hasNext()) ms << it.next();
            if (ms.size() > 1) { err = id + ": .additionalEffects nao e unico"; return false; }
            if (ms.isEmpty()) {
                if (!addfx->isEmpty()) {
                    if (blk.contains(QLatin1String(".additionalEffects"))) { err = id + ": .additionalEffects em formato nao suportado"; return false; }
                    inserir("        .additionalEffects = ADDITIONAL_EFFECTS(" + *addfx + "),");
                }
            } else {
                const QString mt = ms.first().captured(0);
                QString ind;
                for (int i = 0; i < mt.size() && (mt.at(i) == QLatin1Char(' ') || mt.at(i) == QLatin1Char('\t')); i++) ind += mt.at(i);
                const QString novo = addfx->isEmpty() ? QString() : ind + ".additionalEffects = ADDITIONAL_EFFECTS(" + *addfx + ")," + (mt.endsWith(QLatin1Char('\n')) ? "\n" : "");
                blk.replace(ms.first().capturedStart(0), ms.first().capturedLength(0), novo);
            }
        }
    }
    text.replace(bs, be - bs, blk);
    return true;
}

bool MovesPage::save() {
    if (edits.isEmpty()) return true;
    const QRegularExpression ruim("[\"\\\\\\x00-\\x08\\x0b-\\x1f]");
    for (auto it = edits.constBegin(); it != edits.constEnd(); ++it) {
        const Move &m = moves.at(index.value(it.key()));
        const Edit &e = it.value();
        QString p;
        if (e.name != m.name) {
            if (e.name.trimmed().isEmpty()) p = "nome vazio";
            else if (e.name.size() > nameLen) p = QString("nome com mais de %1 caracteres").arg(nameLen);
            else if (e.name.contains(ruim) || e.name.contains('\n')) p = "nome com aspas, barra ou caractere invalido";
        }
        if (p.isEmpty() && e.desc != m.desc && (e.desc.contains(ruim.pattern().contains("x") ? QRegularExpression("[\"\\\\]") : ruim)))
            p = QString::fromUtf8("descrição com aspas ou barra invertida");
        if (p.isEmpty() && e.effect != m.effect && !effSet.contains(e.effect)) p = "efeito '" + e.effect + "' nao existe em battle_move_effects.h";
        if (p.isEmpty() && e.arg != m.arg && (!(m.argOk || m.argNew) || (!e.arg.isEmpty() && !efBalanced(e.arg)))) p = "argumento com chaves/parenteses desbalanceados (ou este move nao permite editar o argumento)";
        if (p.isEmpty() && e.addfx != m.addfx && (!(m.addOk || m.addNew) || (!e.addfx.isEmpty() && (!e.addfx.startsWith(QLatin1Char('{')) || !e.addfx.endsWith(QLatin1Char('}')) || !efBalanced(e.addfx) || !efRowsOk(e.addfx))))) p = "efeitos adicionais: toda linha precisa de um Efeito, sem ; nem aspas e com chaves/parenteses balanceados";
        if (p.isEmpty() && e.anim != m.anim) {
            if (!animSet.contains(e.anim)) p = "animacao '" + e.anim + "' nao existe em battle_anim_scripts.s";
        }
        if (!p.isEmpty()) {
            QMessageBox::warning(this, "Moves", it.key() + ": " + p + ".\nNada foi gravado.");
            return false;
        }
    }
    const QString path = root + "/src/data/moves_info.h";
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { QMessageBox::warning(this, "Moves", "Nao consegui ler " + path); return false; }
    const QByteArray orig = f.readAll();
    f.close();
    const bool crlf = orig.contains("\r\n");
    QString text = QString::fromUtf8(orig);
    text.replace("\r\n", "\n");
    for (auto it = edits.constBegin(); it != edits.constEnd(); ++it) {
        const Move &m = moves.at(index.value(it.key()));
        const Edit &e = it.value();
        QString err;
        if (!aplicar(text, it.key(), e.name != m.name ? &e.name : nullptr, e.desc != m.desc ? &e.desc : nullptr,
                     e.anim != m.anim ? &e.anim : nullptr, e.effect != m.effect ? &e.effect : nullptr, e.arg != m.arg ? &e.arg : nullptr, e.addfx != m.addfx ? &e.addfx : nullptr, err)) {
            QMessageBox::warning(this, "Moves", err + ".\nNada foi gravado.");
            return false;
        }
    }
    for (auto it = xEdit.constBegin(); it != xEdit.constEnd(); ++it) {
        QString err;
        if (!aplicarCampos(text, it.key(), it.value(), err)) {
            QMessageBox::warning(this, "Moves", err + ".\nNada foi gravado.");
            return false;
        }
    }
    if (crlf) text.replace("\n", "\r\n");
    int n = 1;
    while (QFile::exists(QString(QDir::tempPath() + "/movespage_backup%1_moves_info.h").arg(n))) n++;
    const QString bk = QString(QDir::tempPath() + "/movespage_backup%1_moves_info.h").arg(n);
    QFile::copy(path, bk);
    QFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, "Moves", "Nao consegui gravar " + path + " (backup em " + bk + ").");
        return false;
    }
    out.write(text.toUtf8());
    out.close();
    const int qtd = edits.size();
    const QString keep = cur;
    edits.clear();
    QString err;
    if (!parse(&err)) { status->setText(err); return false; }
    fillTable();
    if (index.contains(keep)) { table->selectRow(index.value(keep)); showMove(keep); }
    status->setText(QString("Salvo: %1 move(s). Backup: %2").arg(qtd).arg(bk));
    updateInfo();
    return true;
}

bool MovesPage::confirmLeave() {
    if (edits.isEmpty()) return true;
    QMessageBox b(this);
    b.setIcon(QMessageBox::Question);
    b.setWindowTitle("Moves");
    b.setText(QString::fromUtf8("Há %1 move(s) com alterações não salvas.").arg(edits.size()));
    QPushButton *s = b.addButton("Salvar", QMessageBox::AcceptRole);
    QPushButton *d = b.addButton(QString::fromUtf8("Descartar"), QMessageBox::DestructiveRole);
    b.addButton("Cancelar", QMessageBox::RejectRole);
    b.exec();
    if (b.clickedButton() == s) return save();
    if (b.clickedButton() == d) {
        edits.clear();
        const QString keep = cur;
        fillTable();
        if (index.contains(keep)) showMove(keep);
        updateInfo();
        return true;
    }
    return false;
}
