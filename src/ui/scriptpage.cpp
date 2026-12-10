#if __has_include("ui/scriptpage.h")
#include "ui/scriptpage.h"
#else
#include "scriptpage.h"
#endif
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "editor.h"
#include "project.h"

#include <QPlainTextEdit>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QFontDatabase>
#include <QMessageBox>
#include <QRegularExpression>
#include <QRegularExpressionMatchIterator>
#include <QSet>
#include <QHash>

#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QColor>
#include <QFont>

#include <QDirIterator>
#include <QDir>
#include <QInputDialog>
#include <QLineEdit>
#include <QDateTime>
#include <QDirIterator>
#include <QSet>
#include <QSpinBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QCheckBox>
#include <QVBoxLayout>
#include <QLabel>
#include <QStyledItemDelegate>
#include <QPainter>
#include <QProcess>
#include <QStandardPaths>
#include <QMessageBox>
#include <QInputDialog>
#include <QApplication>
#include <QCoreApplication>
#include <QSplitter>
#include <QScrollArea>
#include <QSettings>
#include <QShortcut>
#include <QWheelEvent>
#include <QPainter>
#include <QVector>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDir>
#include <QFileInfo>
#include <QTimer>
#include <QLabel>
#include <QVBoxLayout>
#include <QRegularExpression>
#include <functional>
static const char *kBlockTypes = "(?:script|text|movement|raw|mapscripts)";

// Colorizacao visual do editor de script (nao altera o texto)
class ScriptHighlighter : public QSyntaxHighlighter {
public:
    explicit ScriptHighlighter(QTextDocument *d) : QSyntaxHighlighter(d) {
        auto mk = [](const char *col, bool bold = false, bool italic = false) {
            QTextCharFormat f;
            f.setForeground(QColor(col));
            if (bold) f.setFontWeight(QFont::Bold);
            f.setFontItalic(italic);
            return f;
        };
        fText    = mk("#9fb0c0");
        fComment = mk("#ffffff", false, true);
        fString  = mk("#ffa040");
        fFunc    = mk("#4fa8ff");
        fBracket = mk("#ffffff", true);
        fFlag    = mk("#5fd35f");
        fKeyword = mk("#c586c0", true);
        fConst   = mk("#e5c07b");
        fNumber  = mk("#b5cea8");
        fLabel   = mk("#4ec9d4");
        fMarker  = mk("#ffd700", true);
    }

protected:
    void highlightBlock(const QString &t) override {
        static const QSet<QString> keywords = {
            "script", "text", "movement", "raw", "mapscripts", "if", "elif", "else", "while", "do",
            "switch", "case", "default", "break", "continue", "return", "end", "const", "format"
        };
        const int n = t.length();
        setFormat(0, n, fText);
        int st = previousBlockState();
        if (st < 0) st = 0;

        if (st == 0 && t.startsWith("//===== ") && t.contains(" | ")) {
            setFormat(0, n, fMarker);
            setCurrentBlockState(0);
            return;
        }

        int i = 0;
        if (st == 2) {
            const int e = t.indexOf("*/");
            if (e < 0) { setFormat(0, n, fComment); setCurrentBlockState(2); return; }
            setFormat(0, e + 2, fComment);
            i = e + 2;
        } else if (st == 1) {
            const int e = stringEnd(t, 0);
            if (e < 0) { setFormat(0, n, fString); setCurrentBlockState(1); return; }
            setFormat(0, e + 1, fString);
            i = e + 1;
        }

        while (i < n) {
            const QChar c = t.at(i);
            if (c == '"') {
                const int e = stringEnd(t, i + 1);
                if (e < 0) { setFormat(i, n - i, fString); setCurrentBlockState(1); return; }
                setFormat(i, e - i + 1, fString);
                i = e + 1;
                continue;
            }
            if (c == '/' && i + 1 < n && t.at(i + 1) == '/') {
                setFormat(i, n - i, fComment);
                break;
            }
            if (c == '/' && i + 1 < n && t.at(i + 1) == '*') {
                const int e = t.indexOf("*/", i + 2);
                if (e < 0) { setFormat(i, n - i, fComment); setCurrentBlockState(2); return; }
                setFormat(i, e + 2 - i, fComment);
                i = e + 2;
                continue;
            }
            if (c == '{' || c == '}' || c == '(' || c == ')' || c == '[' || c == ']') {
                setFormat(i, 1, fBracket);
                i++;
                continue;
            }
            if (c.isDigit()) {
                int j = i;
                while (j < n && (t.at(j).isLetterOrNumber() || t.at(j) == '_')) j++;
                setFormat(i, j - i, fNumber);
                i = j;
                continue;
            }
            if (c.isLetter() || c == '_') {
                int j = i;
                while (j < n && (t.at(j).isLetterOrNumber() || t.at(j) == '_')) j++;
                const QString w = t.mid(i, j - i);
                int k = j;
                while (k < n && t.at(k) == ' ') k++;
                const bool isCall = (k < n && t.at(k) == '(');
                if (keywords.contains(w)) {
                    setFormat(i, j - i, fKeyword);
                } else if (w.startsWith("FLAG_") || w.startsWith("VAR_")) {
                    setFormat(i, j - i, fFlag);
                } else if (isCall) {
                    setFormat(i, j - i, fFunc);
                } else if (w.contains("_EventScript_") || w.contains("_Text_") || w.contains("_Movement_") || w.contains("_MapScripts")) {
                    setFormat(i, j - i, fLabel);
                } else if (w.length() > 1 && w.contains('_') && w == w.toUpper()) {
                    setFormat(i, j - i, fConst);
                }
                i = j;
                continue;
            }
            i++;
        }
        setCurrentBlockState(0);
    }

private:
    static int stringEnd(const QString &t, int from) {
        for (int j = from; j < t.length(); j++) {
            if (t.at(j) == '\\') { j++; continue; }
            if (t.at(j) == '"') return j;
        }
        return -1;
    }

    QTextCharFormat fText, fComment, fString, fFunc, fBracket, fFlag, fKeyword, fConst, fNumber, fLabel, fMarker;
};

#include <QCompleter>
#include <QStringListModel>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStandardItemModel>
#include <QStandardItem>
#include <QTimer>
#include <QToolTip>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QProcess>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextEdit>
#include <QAbstractItemView>
#include <QPair>
#include <QList>

struct ScriptCmd {
    QString name;
    QStringList req;   // argumentos obrigatorios
    QStringList opt;   // opcionais ("nome" ou "nome=padrao")
    bool vararg = false;
    QString doc;       // comentario do event.inc
    QString sig;       // "nome req [opt]"
};

struct ScriptHelp {
    QString what;
    QStringList opts;
    QString example;
};

static QString scriptU(const char *s) { return QString::fromUtf8(s); }

// Explicacoes escritas a mao (iniciantes). Os demais comandos usam o comentario do event.inc.
static const QHash<QString, ScriptHelp> &scriptHelpTable() {
    static QHash<QString, ScriptHelp> t;
    if (!t.isEmpty()) return t;
    auto add = [&](const char *name, const char *what, const char *opts, const char *ex) {
        ScriptHelp h;
        h.what = scriptU(what);
        const QString o = scriptU(opts);
        if (!o.isEmpty()) h.opts = o.split('|');
        h.example = scriptU(ex);
        t.insert(QString::fromLatin1(name), h);
    };
    add("msgbox", "Mostra uma caixa de mensagem na tela com um texto que você escreveu em um bloco text.",
        "MSGBOX_DEFAULT: só mostra o texto e espera um botão (é o padrão)|MSGBOX_NPC: conversa com NPC; trava o NPC, vira ele para o jogador e libera no fim|MSGBOX_SIGN: para placas; o jogador fica parado durante a leitura|MSGBOX_YESNO: mostra Sim/Não e guarda a resposta em VAR_RESULT (YES = 1, NO = 0)|MSGBOX_AUTOCLOSE: fecha a caixa sozinha depois de lida",
        "msgbox(MeuMapa_Text_Oi, MSGBOX_NPC)");
    add("setflag", "Liga uma flag. Flag é um interruptor de sim/não que o jogo lembra, por exemplo \"já falou com a mãe\".",
        "Nomes de flag começam com FLAG_|FLAG_TEMP_* são zeradas toda vez que o mapa carrega; use só para coisas temporárias",
        "setflag(FLAG_FALOU_COM_MAE)");
    add("clearflag", "Desliga uma flag (volta para \"não\"). Também faz reaparecer um objeto que estava escondido por uma flag FLAG_HIDE_*.",
        "", "clearflag(FLAG_HIDE_MEU_NPC)");
    add("checkflag", "Confere se uma flag está ligada. No poryscript, o jeito normal é usar flag(...) dentro de um if.",
        "", "if (flag(FLAG_FALOU_COM_MAE)) { ... }");
    add("setvar", "Guarda um número em uma variável. Variável é como uma flag, mas guarda um número em vez de sim/não.",
        "Nomes de variável começam com VAR_|VAR_TEMP_* são zeradas toda vez que o mapa carrega",
        "setvar(VAR_ETAPA_HISTORIA, 2)");
    add("addvar", "Soma um número ao valor atual de uma variável.", "", "addvar(VAR_CONTADOR, 1)");
    add("subvar", "Subtrai um número do valor atual de uma variável.", "", "subvar(VAR_CONTADOR, 1)");
    add("copyvar", "Copia o valor de uma variável para outra.", "O primeiro argumento é o destino; o segundo é a origem", "copyvar(VAR_A, VAR_B)");
    add("applymovement", "Faz um NPC (ou o jogador) andar seguindo uma sequência de passos definida em um bloco movement.",
        "1º argumento: LOCALID do NPC, ou OBJ_EVENT_ID_PLAYER para o jogador|2º argumento: o nome do bloco movement|3º argumento (opcional): o mapa do NPC",
        "applymovement(LOCALID_MAE, MeuMapa_Movement_Anda)");
    add("waitmovement", "Espera um movimento terminar antes de passar para a próxima linha. Use logo depois de applymovement.",
        "waitmovement(0) espera o último movimento aplicado|waitmovement(LOCALID) espera só aquele objeto",
        "waitmovement(0)");
    add("lock", "Trava o NPC com quem o jogador está falando, para ele não andar durante o script.", "", "lock");
    add("release", "Destrava o NPC e devolve o controle ao jogador. Costuma ser a última linha de um script de NPC.", "", "release");
    add("lockall", "Trava o jogador e todos os NPCs. Usado em cenas e placas.", "", "lockall");
    add("releaseall", "Destrava o jogador e todos os NPCs. Par do lockall.", "", "releaseall");
    add("faceplayer", "Vira o NPC de frente para o jogador.", "", "faceplayer");
    add("closemessage", "Fecha a caixa de mensagem que está aberta.", "", "closemessage");
    add("waitmessage", "Espera a mensagem terminar de aparecer na tela.", "", "waitmessage");
    add("end", "Termina o script aqui.", "", "end");
    add("return", "Volta para o script que chamou este com call.", "", "return");
    add("goto", "Pula para outro script e não volta.", "", "goto(MeuMapa_EventScript_Outro)");
    add("call", "Executa outro script e, quando ele terminar com return, volta para a linha seguinte.", "", "call(MeuMapa_EventScript_Outro)");
    add("goto_if_set", "Pula para outro script se a flag estiver ligada.", "O 1º argumento é a flag; o 2º é o script de destino", "goto_if_set(FLAG_X, MeuMapa_EventScript_Y)");
    add("goto_if_unset", "Pula para outro script se a flag estiver desligada.", "O 1º argumento é a flag; o 2º é o script de destino", "goto_if_unset(FLAG_X, MeuMapa_EventScript_Y)");
    add("call_if_set", "Chama outro script se a flag estiver ligada e depois volta.", "", "call_if_set(FLAG_X, MeuMapa_EventScript_Y)");
    add("call_if_unset", "Chama outro script se a flag estiver desligada e depois volta.", "", "call_if_unset(FLAG_X, MeuMapa_EventScript_Y)");
    add("warp", "Leva o jogador para outro mapa.", "O 1º argumento é o mapa (MAP_...); os seguintes dizem onde o jogador chega (veja o uso acima)", "warp(MAP_OLDALE_TOWN, 0)");
    add("additem", "Dá itens ao jogador e mostra a mensagem de item recebido.", "2º argumento (opcional): quantidade|O resultado indica se coube na bolsa", "additem(ITEM_POTION, 5)");
    add("checkitem", "Confere se o jogador tem o item.", "2º argumento (opcional): quantidade mínima", "if (checkitem(ITEM_POTION)) { ... }");
    add("delay", "Espera um tempo antes de seguir. A unidade é frame; 60 é aproximadamente 1 segundo.", "", "delay(30)");
    add("playse", "Toca um efeito sonoro.", "Os nomes começam com SE_", "playse(SE_PIN)");
    add("fadescreen", "Escurece ou clareia a tela aos poucos.", "FADE_TO_BLACK, FADE_FROM_BLACK, FADE_TO_WHITE, FADE_FROM_WHITE", "fadescreen(FADE_TO_BLACK)");
    add("trainerbattle_single", "Cria uma batalha com um treinador: texto antes, texto ao perder e, opcionalmente, script depois.", "", "trainerbattle_single(TRAINER_X, MeuMapa_Text_Antes, MeuMapa_Text_Perdeu)");
    add("special", "Chama uma função especial do jogo (código em C).", "", "special(HealPlayerParty)");
    add("specialvar", "Chama uma função especial e guarda o resultado em uma variável.", "O 1º argumento é a variável que recebe o resultado", "specialvar(VAR_RESULT, GetLeadMonFriendship)");
    add("random", "Sorteia um número de 0 até o valor menos 1 e guarda em VAR_RESULT.", "", "random(4)");
    add("yesnobox", "Mostra uma caixa Sim/Não na posição indicada e guarda a resposta em VAR_RESULT.", "YES = 1, NO = 0", "yesnobox(20, 8)");
    add("multichoice", "Mostra um menu de escolhas e guarda a opção escolhida em VAR_RESULT.", "", "multichoice(0, 0, MULTI_X, FALSE)");
    add("if", "Executa o bloco só se a condição for verdadeira.",
        "if (flag(FLAG_X)) { ... } testa uma flag|if (var(VAR_X) == 3) { ... } testa uma variável|&& significa \"e\", || significa \"ou\", ! inverte|Encadeie com elif e else",
        "if (flag(FLAG_X)) {\n    msgbox(...)\n}");
    add("elif", "Testa outra condição quando o if anterior (ou elif) deu falso.", "", "elif (var(VAR_X) == 2) { ... }");
    add("else", "Executa o bloco quando nenhuma condição anterior foi verdadeira.", "", "else { ... }");
    add("while", "Repete o bloco enquanto a condição for verdadeira. Cuidado para a condição mudar, senão trava o jogo.", "", "while (var(VAR_X) < 3) { ... }");
    add("switch", "Escolhe um caminho conforme o valor de uma variável, junto com case.", "", "switch (var(VAR_X)) {\n    case 1: ...\n}");
    add("case", "Um dos caminhos de um switch.", "", "case 1:");
    add("flag", "Usada em condição: verdadeira se a flag estiver ligada.", "!flag(...) inverte: verdadeira se estiver desligada", "if (flag(FLAG_X)) { ... }");
    add("var", "Usada em condição: lê o valor de uma variável para comparar.", "Compare com ==, !=, <, >, <=, >=", "if (var(VAR_X) == 2) { ... }");
    add("script", "Começa um bloco de script, que é o que o jogo executa quando o jogador interage com um evento.", "O nome do bloco é o que você escolhe no campo Script do evento", "script MeuMapa_EventScript_Mae { ... }");
    add("text", "Começa um bloco com o texto que o msgbox mostra.", "Cada texto entre aspas é uma fala", "text MeuMapa_Text_Oi {\n    \"Olá!\"\n}");
    add("movement", "Começa um bloco com uma lista de passos para applymovement.", "", "movement MeuMapa_Movement_Anda {\n    walk_down\n}");
    add("mapscripts", "Bloco que liga o mapa a scripts automáticos (ao entrar, ao carregar, por variável).", "", "mapscripts MeuMapa_MapScripts { ... }");
    add("MSGBOX_DEFAULT", "Tipo de msgbox padrão: mostra o texto e espera o jogador apertar um botão.", "", "msgbox(Texto, MSGBOX_DEFAULT)");
    add("MSGBOX_NPC", "Tipo de msgbox para conversa com NPC: trava o NPC, vira ele para o jogador e libera no fim.", "", "msgbox(Texto, MSGBOX_NPC)");
    add("MSGBOX_SIGN", "Tipo de msgbox para placas: o jogador fica parado durante a leitura.", "", "msgbox(Texto, MSGBOX_SIGN)");
    add("MSGBOX_YESNO", "Tipo de msgbox com pergunta Sim/Não. A resposta fica em VAR_RESULT (YES = 1, NO = 0).", "", "msgbox(Texto, MSGBOX_YESNO)");
    add("MSGBOX_AUTOCLOSE", "Tipo de msgbox que fecha a caixa sozinha depois de lida.", "", "msgbox(Texto, MSGBOX_AUTOCLOSE)");
    return t;
}

// Explicacoes dos arquivos ajuda_scripts/*.txt (ao lado do executavel)
static const QHash<QString, ScriptHelp> &scriptHelpAll() {
    static QHash<QString, ScriptHelp> t;
    static bool loaded = false;
    if (loaded) return t;
    loaded = true;
    t = scriptHelpTable();
    const QDir dir(QCoreApplication::applicationDirPath() + "/ajuda_scripts");
    const QStringList files = dir.entryList(QStringList() << "*.txt", QDir::Files, QDir::Name);
    for (const QString &fn : files) {
        QFile f(dir.filePath(fn));
        if (!f.open(QIODevice::ReadOnly)) continue;
        QString name;
        ScriptHelp h;
        const QStringList lines = QString::fromUtf8(f.readAll()).split('\n');
        for (const QString &ln : lines) {
            if (ln.startsWith("# ")) {
                if (!name.isEmpty()) t.insert(name, h);
                name = ln.mid(2).trimmed();
                h = ScriptHelp();
            } else if (ln.startsWith("F: ")) {
                h.what = ln.mid(3);
            } else if (ln.startsWith("U: ")) {
                h.opts << ln.mid(3);
            } else if (ln.startsWith("E: ")) {
                if (!h.example.isEmpty()) h.example += "\n";
                h.example += ln.mid(3);
            }
        }
        if (!name.isEmpty()) t.insert(name, h);
    }
    return t;
}

struct ScriptIssue {
    int from;
    int to;
    QString msg;
};

static ScriptIssue mkIssue(int a, int b, const QString &m) {
    ScriptIssue i;
    i.from = a;
    i.to = b;
    i.msg = m;
    return i;
}

// Mesmo tamanho do texto: apaga o conteudo de strings (mantem as aspas) e de comentarios (mantem as quebras de linha)
static QString scriptBlank(const QString &t) {
    QString o = t;
    const int n = t.length();
    int i = 0;
    while (i < n) {
        const QChar c = t.at(i);
        if (c == '"') {
            i++;
            while (i < n && t.at(i) != '"') {
                if (t.at(i) == '\\' && i + 1 < n) {
                    if (t.at(i) != '\n') o[i] = ' ';
                    i++;
                }
                if (t.at(i) != '\n') o[i] = ' ';
                i++;
            }
            i++; // aspa de fechamento fica
        } else if (c == '/' && i + 1 < n && t.at(i + 1) == '/') {
            while (i < n && t.at(i) != '\n') { o[i] = ' '; i++; }
        } else if (c == '/' && i + 1 < n && t.at(i + 1) == '*') {
            while (i < n && !(t.at(i) == '*' && i + 1 < n && t.at(i + 1) == '/')) {
                if (t.at(i) != '\n') o[i] = ' ';
                i++;
            }
            if (i < n) o[i] = ' ';
            if (i + 1 < n) o[i + 1] = ' ';
            i += 2;
        } else {
            i++;
        }
    }
    return o;
}

// Le os ".macro nome arg:req, arg, arg=padrao" do event.inc
static QHash<QString, ScriptCmd> scriptLoadCommands(const QString &eventInc) {
    QHash<QString, ScriptCmd> out;
    QFile f(eventInc);
    if (!f.open(QIODevice::ReadOnly)) return out;
    const QString text = QString::fromUtf8(f.readAll());
    f.close();
    QRegularExpression re("^[ \\t]*\\.macro[ \\t]+([A-Za-z_][A-Za-z0-9_]*)[ \\t]*([^\\r\\n]*)", QRegularExpression::MultilineOption);
    QRegularExpressionMatchIterator it = re.globalMatch(text);
    while (it.hasNext()) {
        QRegularExpressionMatch m = it.next();
        ScriptCmd c;
        c.name = m.captured(1);
        if (c.name.startsWith('_') || out.contains(c.name)) continue;
        QString args = m.captured(2);
        const int at = args.indexOf('@');
        if (at >= 0) args.truncate(at);
        const QStringList parts = args.split(',');
        for (QString a : parts) {
            a = a.trimmed();
            if (a.isEmpty()) continue;
            QString def;
            const int eq = a.indexOf('=');
            if (eq >= 0) { def = a.mid(eq + 1).trimmed(); a = a.left(eq).trimmed(); }
            bool isReq = false;
            const int co = a.indexOf(':');
            if (co >= 0) {
                const QString q = a.mid(co + 1).trimmed();
                a = a.left(co).trimmed();
                if (q == "req") isReq = true;
                else if (q == "vararg") { c.vararg = true; a += "..."; }
            }
            if (isReq) c.req << a;
            else c.opt << (def.isEmpty() ? a : a + "=" + def);
        }
        QStringList sg;
        sg << c.name;
        for (const QString &r : c.req) sg << r;
        for (const QString &o : c.opt) sg << "[" + o + "]";
        c.sig = sg.join(' ');
        {
        QStringList cm;
        int p = m.capturedStart();
        while (p > 0) {
            const int lineEnd = p - 1;
            if (lineEnd <= 0) break;
            const int lineStart = text.lastIndexOf('\n', lineEnd - 1) + 1;
            const QString ln = text.mid(lineStart, lineEnd - lineStart).trimmed();
            if (!ln.startsWith('@')) break;
            cm.prepend(ln.mid(1).trimmed());
            p = lineStart;
        }
        c.doc = cm.join(' ');
        }
        out.insert(c.name, c);
    }
    return out;
}

// Faixas [inicio, fim) do corpo de cada bloco "script". Em 'issues' (se dado) entram chaves sem fechar.
static QList<QPair<int, int>> scriptRanges(const QString &b, QList<ScriptIssue> *issues) {
    QList<QPair<int, int>> out;
    static const QRegularExpression hdr("^[ \\t]*(script|text|movement|raw|mapscripts)(?:\\([^)]*\\))?[ \\t]+[A-Za-z_][A-Za-z0-9_]*\\s*\\{",
                                        QRegularExpression::MultilineOption);
    int lastEnd = 0;
    QRegularExpressionMatchIterator it = hdr.globalMatch(b);
    while (it.hasNext()) {
        QRegularExpressionMatch m = it.next();
        if (m.capturedStart() < lastEnd) continue;
        const int open = m.capturedEnd() - 1;
        int depth = 0, close = -1;
        for (int i = open; i < b.length(); i++) {
            if (b.at(i) == '{') depth++;
            else if (b.at(i) == '}') { if (--depth == 0) { close = i; break; } }
        }
        if (close < 0) {
            if (issues) issues->append(mkIssue(open, open + 1, QStringLiteral("'{' sem '}' correspondente")));
            close = b.length();
        }
        lastEnd = close;
        if (m.captured(1) == "script") out.append(qMakePair(open + 1, close));
    }
    return out;
}

// Le "#define FLAG_X ..." / "#define VAR_X ..." (TEMP primeiro, o resto em ordem alfabetica)
static QStringList scriptLoadDefines(const QString &path, const QString &prefix) {
    QStringList temp, rest;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return temp;
    const QString text = QString::fromUtf8(f.readAll());
    f.close();
    QRegularExpression re("^[ \\t]*#define[ \\t]+(" + prefix + "[A-Za-z0-9_]*)", QRegularExpression::MultilineOption);
    QSet<QString> seen;
    QRegularExpressionMatchIterator it = re.globalMatch(text);
    while (it.hasNext()) {
        const QString nm = it.next().captured(1);
        if (seen.contains(nm)) continue;
        seen.insert(nm);
        if (nm.startsWith(prefix + "TEMP_")) temp << nm;
        else rest << nm;
    }
    rest.sort();
    return temp + rest;
}

// ---- flags/vars do editor (quadro verde no popup) ----
struct EdInfo { QStringList nomes; int total = 0; int livres = 0; };
static QSet<QString> g_edVerdes;

static EdInfo edInfo(const QString &root, bool flag) {
    static QHash<QString, QPair<qint64, EdInfo>> cache;
    EdInfo r;
    if (root.isEmpty()) return r;
    const QString path = root + (flag ? "/include/constants/flags.h" : "/include/constants/vars.h");
    const QFileInfo fi(path);
    if (!fi.exists()) return r;
    const qint64 stamp = fi.lastModified().toMSecsSinceEpoch() * 31 + fi.size();
    const auto hit = cache.constFind(path);
    if (hit != cache.constEnd() && hit.value().first == stamp) return hit.value().second;
    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) {
        const QString t = QString::fromUtf8(f.readAll());
        f.close();
        const QString tag = flag ? "FLAGS" : "VARS";
        const int a = t.indexOf("// === EDITOR " + tag + " BEGIN");
        const int b = (a >= 0) ? t.indexOf("// === EDITOR " + tag + " END", a) : -1;
        if (a >= 0 && b > a) {
            const QString bl = t.mid(a, b - a);
            const QString pre = flag ? "FLAG_EDITOR_" : "VAR_EDITOR_";
            const QRegularExpression slot("^#define[ \\t]+" + pre + "[0-9]+[ \\t]+\\(", QRegularExpression::MultilineOption);
            const QRegularExpression ali("^#define[ \\t]+([A-Za-z_][A-Za-z0-9_]*)[ \\t]+(" + pre + "[0-9]+)[ \\t\\r]*$",
                                         QRegularExpression::MultilineOption);
            QRegularExpressionMatchIterator is = slot.globalMatch(bl);
            while (is.hasNext()) { is.next(); r.total++; }
            QSet<QString> usados;
            QRegularExpressionMatchIterator ia = ali.globalMatch(bl);
            while (ia.hasNext()) {
                const QRegularExpressionMatch m = ia.next();
                r.nomes << m.captured(1);
                usados.insert(m.captured(2));
            }
            r.livres = qMax(0, r.total - int(usados.size()));
        }
    }
    cache.insert(path, qMakePair(stamp, r));
    return r;
}

// Desenha as entradas do editor dentro de um quadro verde
class SimboloDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override {
        const QString t = idx.data(Qt::DisplayRole).toString();
        const bool especial = t.startsWith(QString::fromUtf8("＋"));
        if (!especial && !g_edVerdes.contains(t)) { QStyledItemDelegate::paint(p, opt, idx); return; }
        p->save();
        const QRect r = opt.rect.adjusted(2, 1, -2, -1);
        const bool sel = opt.state & QStyle::State_Selected;
        const QColor g(46, 160, 67);
        QColor fill = g;
        fill.setAlpha(sel ? 150 : 55);
        p->setRenderHint(QPainter::Antialiasing, true);
        p->setPen(QPen(g, 1));
        p->setBrush(fill);
        p->drawRoundedRect(r, 4, 4);
        p->setPen(opt.palette.color(QPalette::Text));
        QFont fn = opt.font;
        if (especial) fn.setBold(true);
        p->setFont(fn);
        p->drawText(r.adjusted(8, 0, -4, 0), Qt::AlignVCenter | Qt::AlignLeft, t);
        p->restore();
    }
};

// ---- localizar python e os scripts auxiliares (flagvar.py / inc2pory.py) em qualquer sistema
static QString acharPython() {
#ifdef Q_OS_WIN
    const char *nomes[] = {"python", "py", "python3"};
#else
    const char *nomes[] = {"python3", "python", "py"};
#endif
    for (const char *n : nomes) {
        const QString c = QStandardPaths::findExecutable(QString::fromLatin1(n));
        if (!c.isEmpty()) return c;
    }
    return QString();
}

static QString acharScriptAuxiliar(const QString &nome) {
    const QString app = QCoreApplication::applicationDirPath();
    const QStringList dirs = {app, app + "/..", app + "/../.."};
    for (const QString &d : dirs) {
        const QString c = QDir::cleanPath(d + "/" + nome);
        if (QFile::exists(c)) return c;
    }
    return QDir::cleanPath(app + "/" + nome);
}

static bool rodarScriptPython(const QString &script, const QStringList &args, int timeoutMs, QString &saida) {
    const QString py = acharPython();
    if (py.isEmpty()) {
        saida = "Python nao encontrado (instale python3 e deixe no PATH)";
        return false;
    }
    const QString sc = acharScriptAuxiliar(script);
    if (!QFile::exists(sc)) {
        saida = "script auxiliar nao encontrado: " + script + " (deve ficar ao lado do executavel)";
        return false;
    }
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(py, QStringList() << sc << args);
    if (!p.waitForFinished(timeoutMs)) {
        p.kill();
        p.waitForFinished(500);
        saida = "tempo esgotado";
        return false;
    }
    saida = QString::fromUtf8(p.readAll()).trimmed();
    return p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
}

static bool rodarFlagvar(const QStringList &args, QString &saida) {
    return rodarScriptPython("flagvar.py", args, 180000, saida);
}

static bool criarEditorDialog(QWidget *parent, const QString &root, bool flag) {
    const QString nm = flag ? "flags" : "vars";
    QDialog d(parent);
    d.setWindowTitle("Criar novas " + nm);
    d.setMinimumWidth(520);
    QVBoxLayout *l = new QVBoxLayout(&d);
    QLabel *msg = new QLabel(&d);
    msg->setWordWrap(true);
    msg->setTextFormat(Qt::RichText);
    msg->setText(QString::fromUtf8(
        "<b>Por que existe este aviso?</b><br>"
        "Criar %1 novas aumenta o tamanho do <b>save</b> (cada flag usa 1 bit; cada var usa 2 bytes) "
        "e desloca os dados que vêm depois delas. <b>Saves antigos podem ser lidos errado</b>; "
        "para testar, comece um jogo novo. Isso <b>não</b> aumenta a ROM.<br><br>"
        "Por isso crie <b>de uma vez e com folga</b> (recomendado: 100 ou mais), em vez de mexer no layout toda hora. "
        "Depois de criadas, o editor usa só estas e esta opção some até elas acabarem.<br><br>"
        "Antes, vale usar as <b>%2UNUSED_*</b> existentes: elas não mexem no save.").arg(nm, flag ? "FLAG_" : "VAR_"));
    l->addWidget(msg);
    QSpinBox *sp = new QSpinBox(&d);
    sp->setRange(1, 5000);
    sp->setValue(100);
    sp->setPrefix("Quantidade: ");
    l->addWidget(sp);
    QLabel *custo = new QLabel(&d);
    l->addWidget(custo);
    auto atualiza = [sp, custo, flag]() {
        const int n = sp->value();
        custo->setText(QString("Custo no save: ~%1 bytes").arg(flag ? (n + 7) / 8 : n * 2));
    };
    QObject::connect(sp, QOverload<int>::of(&QSpinBox::valueChanged), &d, [atualiza](int) { atualiza(); });
    atualiza();
    QCheckBox *ck = new QCheckBox("Entendi que isso muda o layout do save", &d);
    l->addWidget(ck);
    QDialogButtonBox *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    bb->button(QDialogButtonBox::Ok)->setEnabled(false);
    QObject::connect(ck, &QCheckBox::toggled, bb->button(QDialogButtonBox::Ok), &QWidget::setEnabled);
    QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    l->addWidget(bb);
    if (d.exec() != QDialog::Accepted) return false;
    QString saida;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const bool ok = rodarFlagvar(QStringList() << "criar" << root << (flag ? "flag" : "var") << QString::number(sp->value()), saida);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        QMessageBox::warning(parent, "Criar " + nm, "Nada foi alterado:\n" + saida);
        return false;
    }
    QMessageBox::information(parent, "Criar " + nm, saida);
    return true;
}

// Cria (se preciso) e nomeia um slot do editor. Devolve o nome novo ou "" (cancelou/falhou).
static QString editorSymbolFlow(QWidget *parent, const QString &root, bool flag) {
    if (root.isEmpty() || !QFile::exists(root + "/include/constants/flags.h")) {
        QMessageBox::warning(parent, "Script", "Nao achei a raiz do projeto.");
        return QString();
    }
    EdInfo ed = edInfo(root, flag);
    if (ed.livres <= 0) {
        if (!criarEditorDialog(parent, root, flag)) return QString();
        ed = edInfo(root, flag);
        if (ed.livres <= 0) return QString();
    }
    const QString kp = flag ? "FLAG_" : "VAR_";
    const QString tipo = flag ? "flag" : "var";
    QString nome = kp, erro;
    for (;;) {
        bool ok = false;
        QString msg = QString("Nome da %1 (comeca com %2; so letras, numeros e _).\nEx.: %2FALOU_COM_MAE").arg(tipo, kp);
        if (!erro.isEmpty()) msg = "ERRO: " + erro + "\n\n" + msg;
        nome = QInputDialog::getText(parent, "Nova " + tipo, msg, QLineEdit::Normal, nome, &ok).trimmed();
        if (!ok) return QString();
        QString saida;
        if (rodarFlagvar(QStringList() << "nomear" << root << tipo << nome, saida)) return nome;
        if (saida.startsWith("NOME:")) { erro = saida.mid(5).trimmed(); continue; }
        QMessageBox::warning(parent, "Script", saida);
        return QString();
    }
}

// Caixa de texto do script: lista de comandos ao digitar + faixa vermelha de erro
class ScriptEdit : public QPlainTextEdit {
public:
    explicit ScriptEdit(QWidget *parent) : QPlainTextEdit(parent) {
        comp = new QCompleter(this);
        comp->setWidget(this);
        comp->setCompletionMode(QCompleter::PopupCompletion);
        comp->setCaseSensitivity(Qt::CaseInsensitive);
        comp->setMaxVisibleItems(8);
        comp->popup()->setStyleSheet(
            "QListView { background: #1e1e1e; color: #d4d4d4; border: 1px solid #2d7be5; }"
            "QListView::item { padding: 6px; }"
            "QListView::item:selected { background: #094771; color: #ffffff; }");
        connect(comp, QOverload<const QString &>::of(&QCompleter::activated), this,
                [this](const QString &s) { insertCommand(s.section(' ', 0, 0)); });
        timer = new QTimer(this);
        symModel = new QStringListModel(this);
        compSym = new QCompleter(symModel, this);
        compSym->setWidget(this);
        compSym->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
        compSym->setCaseSensitivity(Qt::CaseInsensitive);
        compSym->setMaxVisibleItems(8);
        compSym->popup()->setStyleSheet(
            "QListView { background: #1e1e1e; color: #d4d4d4; border: 1px solid #2d7be5; }"
            "QListView::item { padding: 6px; }"
            "QListView::item:selected { background: #094771; color: #ffffff; }");
        connect(compSym, QOverload<const QString &>::of(&QCompleter::activated), this,
                [this](const QString &s) { insertSymbol(s); });
        hoverTimer = new QTimer(this);
        hoverTimer->setSingleShot(true);
        hoverTimer->setInterval(1000);
        connect(hoverTimer, &QTimer::timeout, this, [this]() { showHover(); });
        viewport()->setMouseTracking(true);
        timer->setSingleShot(true);
        timer->setInterval(600);
        connect(timer, &QTimer::timeout, this, [this]() { runChecks(); });
        connect(this, &QPlainTextEdit::textChanged, this, [this]() { timer->start(); });
    }

    // Acha a raiz do projeto (pasta com asm/macros/event.inc) a partir de qualquer arquivo dele
    void setRoot(const QString &anyPath) {
        QDir d(QFileInfo(anyPath).absolutePath());
        QString r;
        for (int i = 0; i < 8; i++) {
            if (QFile::exists(d.filePath("asm/macros/event.inc"))) { r = d.absolutePath(); break; }
            if (!d.cdUp()) break;
        }
        if (r == root) return;
        root = r;
        cmds.clear();
        poryscript.clear();
        flagList.clear();
        varList.clear();
        retVar.clear();
        cfg.clear();
        fontCfg.clear();
        QStandardItemModel *model = new QStandardItemModel(comp);
        if (!root.isEmpty()) {
            cmds = scriptLoadCommands(root + "/asm/macros/event.inc");
            QStringList names = cmds.keys();
            names.sort();
            for (const QString &nm : names) {
                QStandardItem *item = new QStandardItem(cmds.value(nm).sig);
                item->setEditable(false);
                item->setTextAlignment(Qt::AlignCenter);
                model->appendRow(item);
            }
            flagList = scriptLoadDefines(root + "/include/constants/flags.h", "FLAG_");
            varList = scriptLoadDefines(root + "/include/constants/vars.h", "VAR_");
            const QFileInfo p(root + "/tools/poryscript/poryscript");
            if (p.exists() && p.isExecutable()) poryscript = p.absoluteFilePath();
            if (QFile::exists(root + "/tools/poryscript/command_config.json")) cfg = root + "/tools/poryscript/command_config.json";
            if (!cfg.isEmpty()) {
                QFile cf(cfg);
                if (cf.open(QIODevice::ReadOnly)) {
                    const QJsonObject av = QJsonDocument::fromJson(cf.readAll()).object().value("autovar_commands").toObject();
                    for (auto it = av.constBegin(); it != av.constEnd(); ++it) {
                        const QJsonObject o = it.value().toObject();
                        if (o.contains("var_name")) retVar.insert(it.key(), o.value("var_name").toString());
                        else if (o.contains("var_name_arg_position")) retVar.insert(it.key(), "@" + QString::number(o.value("var_name_arg_position").toInt()));
                    }
                }
            }
            if (QFile::exists(root + "/tools/poryscript/font_config.json")) fontCfg = root + "/tools/poryscript/font_config.json";
        }
        QAbstractItemModel *old = comp->model();
        comp->setModel(model);
        if (old) old->deleteLater();
    }

protected:
    void keyPressEvent(QKeyEvent *e) override {
        hoverTimer->stop();
        QToolTip::hideText();
        if (!isReadOnly() && handleAutoClose(e)) return;
        QAbstractItemView *pop = comp->popup();
        if (pop->isVisible() || compSym->popup()->isVisible()) {
            switch (e->key()) {
            case Qt::Key_Enter:
            case Qt::Key_Return:
            case Qt::Key_Escape:
            case Qt::Key_Tab:
            case Qt::Key_Backtab:
                e->ignore(); // o QCompleter trata
                return;
            default:
                break;
            }
        }
        QPlainTextEdit::keyPressEvent(e);
        if (isReadOnly() || cmds.isEmpty()) return;
        const bool ctrl = e->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
        const bool typed = !ctrl && ((!e->text().isEmpty() && e->text().at(0).isPrint()) || e->key() == Qt::Key_Backspace);
        if (!typed) return;
        if (showSymbols()) return;

        const int pos = textCursor().position();
        const QString b = scriptBlank(toPlainText());
        const QString prefix = wordBefore(b, pos);
        if (prefix.isEmpty() || !prefixAllowed(b, pos)) { pop->hide(); return; }
        if (prefix != comp->completionPrefix()) {
            comp->setCompletionPrefix(prefix);
            pop->setCurrentIndex(comp->completionModel()->index(0, 0));
        }
        if (comp->completionCount() == 0) { pop->hide(); return; }
        QRect cr = cursorRect();
        cr.setWidth(430);
        comp->complete(cr);
    }

    bool viewportEvent(QEvent *e) override {
        if (e->type() == QEvent::MouseMove) {
            hoverPos = static_cast<QMouseEvent *>(e)->pos();
            QToolTip::hideText();
            hoverTimer->start();
        } else if (e->type() == QEvent::Leave) {
            hoverTimer->stop();
        }
        if (e->type() == QEvent::ToolTip) return true; // erro e ajuda saem juntos em showHover()
        return QPlainTextEdit::viewportEvent(e);
    }

private:
    static QString wordBefore(const QString &b, int pos) {
        if (pos <= 0 || pos > b.length()) return QString();
        const int ls = b.lastIndexOf('\n', pos - 1) + 1;
        const QString seg = b.mid(ls, pos - ls);
        static const QRegularExpression re("(?<![A-Za-z0-9_])([A-Za-z_][A-Za-z0-9_]*)$");
        const QRegularExpressionMatch m = re.match(seg);
        return m.hasMatch() ? m.captured(1) : QString();
    }

    // so dentro de um bloco "script" e fora de parenteses abertos na linha (la dentro vao argumentos, nao comandos)
    static bool prefixAllowed(const QString &b, int pos) {
        const int ls = (pos > 0) ? b.lastIndexOf('\n', pos - 1) + 1 : 0;
        const QString seg = b.mid(ls, pos - ls);
        if (seg.count('(') > seg.count(')')) return false;
        const QList<QPair<int, int>> rs = scriptRanges(b, nullptr);
        for (const auto &r : rs)
            if (pos >= r.first && pos <= r.second) return true;
        return false;
    }

    // 0 = codigo, 1 = dentro de string, 2 = dentro de comentario de linha (olhando so o texto da linha ate o cursor)
    static int scanState(const QString &s) {
        bool in = false;
        for (int i = 0; i < s.length(); i++) {
            const QChar ch = s.at(i);
            if (in) {
                if (ch == '\\') i++;
                else if (ch == '"') in = false;
            } else if (ch == '"') {
                in = true;
            } else if (ch == '/' && i + 1 < s.length() && s.at(i + 1) == '/') {
                return 2;
            }
        }
        return in ? 1 : 0;
    }

    // 1 = argumento de flag, 2 = argumento de var, 0 = nenhum
    static int symKindForArg(const QString &cmd, const QString &argRaw) {
        const QString a = argRaw.section('=', 0, 0).toLower();
        if (a == "flag" || a == "flagid" || a.endsWith("flag")) return 1;
        if (a.startsWith("var")) return 2;
        if ((cmd == "setvar" || cmd == "addvar" || cmd == "subvar" || cmd == "copyvar" || cmd == "setorcopyvar") && a == "destination") return 2;
        if (cmd == "copyvar" && a == "source") return 2;
        return 0;
    }

    int symbolKind(const QString &b, int pos) const {
        bool inScript = false;
        const QList<QPair<int, int>> rs = scriptRanges(b, nullptr);
        for (const auto &r : rs)
            if (pos >= r.first && pos <= r.second) inScript = true;
        if (!inScript) return 0;
        int depth = 0, commas = 0, open = -1;
        for (int i = pos - 1; i >= 0 && i < b.length(); i--) {
            const QChar ch = b.at(i);
            if (ch == ')') depth++;
            else if (ch == '(') { if (depth == 0) { open = i; break; } depth--; }
            else if (ch == ',' && depth == 0) commas++;
            else if (ch == '{' || ch == '}') break;
        }
        if (open < 0) return 0;
        int e = open;
        while (e > 0 && (b.at(e - 1) == ' ' || b.at(e - 1) == '\t')) e--;
        int s = e;
        while (s > 0 && (b.at(s - 1).isLetterOrNumber() || b.at(s - 1) == '_')) s--;
        const QString name = b.mid(s, e - s);
        if (name == "flag") return 1;
        if (name == "var") return 2;
        auto ci = cmds.constFind(name);
        if (ci == cmds.constEnd()) return 0;
        const QStringList all = ci->req + ci->opt;
        if (commas >= all.size()) return 0;
        return symKindForArg(name, all.at(commas));
    }

    void hidePopups() {
        comp->popup()->hide();
        compSym->popup()->hide();
    }

    // Lista de flags/vars quando o cursor esta num argumento que pede isso. true = e um argumento de flag/var.
    bool showSymbols() {
        QAbstractItemView *sp = compSym->popup();
        const int pos = textCursor().position();
        const QString b = scriptBlank(toPlainText());
        const int kind = symbolKind(b, pos);
        const QStringList &src = (kind == 1) ? flagList : varList;
        if (kind == 0 || src.isEmpty()) { sp->hide(); return false; }
        const QString kp = (kind == 1) ? QStringLiteral("FLAG_") : QStringLiteral("VAR_");
        const QString prefix = wordBefore(b, pos);
        QStringList out;
        if (prefix.length() < 3) {
            const QString tp = kp + "TEMP_";
            for (const QString &s : src)
                if (s.startsWith(tp) && (prefix.isEmpty() || s.startsWith(prefix, Qt::CaseInsensitive))) out << s;
        } else {
            for (const QString &s : src)
                if (s.startsWith(prefix, Qt::CaseInsensitive)) out << s;
            for (const QString &s : src) {
                if (out.size() >= 500) break;
                if (!s.startsWith(prefix, Qt::CaseInsensitive) && s.mid(kp.length()).startsWith(prefix, Qt::CaseInsensitive)) out << s;
            }
            while (out.size() > 500) out.removeLast();
        }
        {
            const EdInfo ed = edInfo(root, kind == 1);
            const QString slotPre = (kind == 1) ? QStringLiteral("FLAG_EDITOR_") : QStringLiteral("VAR_EDITOR_");
            QSet<QString> nomesEd;
            for (const QString &n : ed.nomes) nomesEd.insert(n);
            QStringList temps, others, green;
            for (const QString &s : out) {
                if (nomesEd.contains(s) || s.startsWith(slotPre)) continue;
                if (s.startsWith(kp + "TEMP_")) temps << s; else others << s;
            }
            for (const QString &n : ed.nomes)
                if (prefix.isEmpty() || n.startsWith(prefix, Qt::CaseInsensitive)
                        || n.mid(kp.length()).startsWith(prefix, Qt::CaseInsensitive)) green << n;
            const QString tp = QString(kind == 1 ? "flag" : "var");
            const QString especial = (ed.livres > 0)
                ? QString::fromUtf8("＋ Nova %1 do editor (%2 livres)").arg(tp).arg(ed.livres)
                : QString::fromUtf8("＋ Criar novas %1s (as do editor acabaram)").arg(tp);
            out = temps;
            if (!root.isEmpty()) out << especial;
            out << green << others;
            g_edVerdes.clear();
            for (const QString &g : green) g_edVerdes.insert(g);
            g_edVerdes.insert(especial);
            if (!sp->property("simbDeleg").toBool()) {
                sp->setItemDelegate(new SimboloDelegate(sp));
                sp->setProperty("simbDeleg", true);
            }
        }
        comp->popup()->hide();
        if (out.isEmpty()) { sp->hide(); return true; }
        symModel->setStringList(out);
        QRect cr = cursorRect();
        cr.setWidth(430);
        compSym->complete(cr);
        sp->setCurrentIndex(symModel->index(0, 0));
        return true;
    }

    void insertSymbol(const QString &name) {
        if (name.startsWith(QString::fromUtf8("＋"))) {
            const bool ehFlag = symbolKind(scriptBlank(toPlainText()), textCursor().position()) == 1;
            const QString novo = editorSymbolFlow(this, root, ehFlag);
            if (!root.isEmpty()) {
                flagList = scriptLoadDefines(root + "/include/constants/flags.h", "FLAG_");
                varList = scriptLoadDefines(root + "/include/constants/vars.h", "VAR_");
            }
            if (!novo.isEmpty()) insertSymbol(novo);
            return;
        }
        QTextCursor tc = textCursor();
        const QString b = scriptBlank(toPlainText());
        const QString pre = wordBefore(b, tc.position());
        tc.movePosition(QTextCursor::Left, QTextCursor::KeepAnchor, pre.length());
        tc.insertText(name);
        setTextCursor(tc);
    }

    // Fechamento automatico de ( [ { " e atalhos relacionados. true = a tecla ja foi tratada.
    bool handleAutoClose(QKeyEvent *e) {
        if (e->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) return false;
        const bool popOn = comp->popup()->isVisible() || compSym->popup()->isVisible();
        QTextCursor tc = textCursor();
        const int pos = tc.position();
        const QChar prev = pos > 0 ? document()->characterAt(pos - 1) : QChar();
        const QChar next = document()->characterAt(pos);
        const int key = e->key();

        if (key == Qt::Key_Backspace && !tc.hasSelection()) {
            const QString pr = QString(prev) + QString(next);
            if (pr == "()" || pr == "[]" || pr == "{}" || pr == "\"\"") {
                hidePopups();
                tc.beginEditBlock();
                tc.deleteChar();
                tc.deletePreviousChar();
                tc.endEditBlock();
                setTextCursor(tc);
                return true;
            }
            return false;
        }

        if ((key == Qt::Key_Return || key == Qt::Key_Enter) && !popOn && !tc.hasSelection() && prev == '{' && next == '}') {
            QString ind;
            const QString lt = tc.block().text();
            for (int i = 0; i < lt.length() && (lt.at(i) == ' ' || lt.at(i) == '\t'); i++) ind += lt.at(i);
            tc.beginEditBlock();
            tc.insertText("\n" + ind + "    \n" + ind);
            tc.movePosition(QTextCursor::Up);
            tc.movePosition(QTextCursor::EndOfLine);
            tc.endEditBlock();
            setTextCursor(tc);
            return true;
        }

        const QString t = e->text();
        if (t.size() != 1 || tc.hasSelection()) return false;
        const QChar ch = t.at(0);
        const int st = scanState(tc.block().text().left(tc.positionInBlock()));
        const bool nextOk = next.isNull() || next.isSpace() || next == ')' || next == ']' || next == '}' || next == ',';

        if (ch == ')' || ch == ']' || ch == '}') {
            if (next == ch && st == 0) {
                hidePopups();
                tc.movePosition(QTextCursor::Right);
                setTextCursor(tc);
                return true;
            }
            return false;
        }
        if (ch == '"') {
            if (st == 2) return false;
            if (st == 1) {
                if (next == '"' && prev != '\\') {
                    hidePopups();
                    tc.movePosition(QTextCursor::Right);
                    setTextCursor(tc);
                    return true;
                }
                return false;
            }
            if (nextOk && !(prev.isLetterOrNumber() || prev == '_' || prev == '\\')) {
                hidePopups();
                tc.insertText("\"\"");
                tc.movePosition(QTextCursor::Left);
                setTextCursor(tc);
                return true;
            }
            return false;
        }
        if ((ch == '(' || ch == '[' || ch == '{') && st == 0 && nextOk) {
            const QChar cl = (ch == '(') ? QChar(')') : (ch == '[') ? QChar(']') : QChar('}');
            hidePopups();
            tc.insertText(QString(ch) + QString(cl));
            tc.movePosition(QTextCursor::Left);
            setTextCursor(tc);
            if (ch == '(') showSymbols();
            return true;
        }
        return false;
    }

    static bool isWordCh(QChar ch) { return ch.isLetterOrNumber() || ch == '_'; }

    QString helpHtml(const QString &w, bool isCall) const {
        static const QSet<QString> kw = {"if", "elif", "else", "while", "switch", "case", "script", "text", "movement", "mapscripts"};
        const QHash<QString, ScriptHelp> &tb = scriptHelpAll();
        auto hi = tb.constFind(w);
        auto ci = cmds.constFind(w);
        const bool hasHelp = hi != tb.constEnd();
        const bool isCmd = ci != cmds.constEnd();
        if (!hasHelp && !isCmd) return QString();
        if (!isCall && !kw.contains(w) && !w.startsWith("MSGBOX_")
            && !(isCmd && ci->req.isEmpty()) && !(hasHelp && !isCmd)) return QString();

        QString h = "<table width='400'><tr><td><b>" + w.toHtmlEscaped() + "</b>";
        if (isCmd) h += "<br><code>" + ci->sig.toHtmlEscaped() + "</code>";

        h += "<p><b>O que faz</b><br>";
        if (hasHelp) h += hi->what.toHtmlEscaped();
        else if (isCmd && !ci->doc.isEmpty()) h += ci->doc.toHtmlEscaped() + "<br><i>(texto original em inglês, do event.inc)</i>";
        else h += "Ainda não há descrição detalhada para este comando. Veja o uso abaixo.";
        h += "</p>";

        if (isCmd && (!ci->req.isEmpty() || !ci->opt.isEmpty())) {
            h += "<p><b>Argumentos</b><br>";
            for (const QString &a : ci->req) h += "&bull; <code>" + a.toHtmlEscaped() + "</code> (obrigatório)<br>";
            for (const QString &a : ci->opt) {
                const int eq = a.indexOf('=');
                if (eq >= 0) h += "&bull; <code>" + a.left(eq).toHtmlEscaped() + "</code> (opcional, padrão " + a.mid(eq + 1).toHtmlEscaped() + ")<br>";
                else h += "&bull; <code>" + a.toHtmlEscaped() + "</code> (opcional)<br>";
            }
            h += "</p>";
        }

        if (isCmd) {
            h += "<p><b>Retorno</b><br>";
            const QString rv = retVar.value(w);
            if (rv.startsWith("@"))
                h += "O resultado é guardado na variável passada no argumento nº " + QString::number(rv.mid(1).toInt() + 1) + ".";
            else if (!rv.isEmpty())
                h += "Guarda o resultado em <code>" + rv.toHtmlEscaped() + "</code>. No poryscript dá para usar direto numa condição, por exemplo <code>if (" + w.toHtmlEscaped() + "(...)) { ... }</code>.";
            else
                h += "Não guarda um resultado automático (não consta no command_config.json do poryscript).";
            h += "</p>";
        }

        if (hasHelp && !hi->opts.isEmpty()) {
            h += "<p><b>Como usar</b><br>";
            for (const QString &o : hi->opts) h += "&bull; " + o.toHtmlEscaped() + "<br>";
            h += "</p>";
        }
        if (hasHelp && !hi->example.isEmpty())
            h += "<p><b>Exemplo</b><br><code>" + hi->example.toHtmlEscaped().replace("\n", "<br>").replace("    ", "&nbsp;&nbsp;&nbsp;&nbsp;") + "</code></p>";
        h += "</td></tr></table>";
        return h;
    }

    void showHover() {
        if (!viewport()->underMouse()) return;
        const int pos = cursorForPosition(hoverPos).position();
        QString err;
        int errFrom = -1;
        for (const ScriptIssue &is : issues) {
            if (pos >= is.from && pos <= is.to) {
                err = is.msg;
                errFrom = is.from;
                break;
            }
        }
        const QString b = scriptBlank(toPlainText());
        QString html;
        if (!isReadOnly() && pos >= 0 && pos <= b.length()) {
            int s = pos, e = pos;
            while (s > 0 && isWordCh(b.at(s - 1))) s--;
            while (e < b.length() && isWordCh(b.at(e))) e++;
            if (e > s) {
                QTextCursor c0(document());
                c0.setPosition(s);
                QTextCursor c1(document());
                c1.setPosition(e);
                const QRect r0 = cursorRect(c0), r1 = cursorRect(c1);
                if (hoverPos.y() >= r0.top() && hoverPos.y() <= r0.bottom()
                        && hoverPos.x() >= r0.left() - 2 && hoverPos.x() <= r1.left() + 2)
                    html = helpHtml(b.mid(s, e - s), true);
            }
            // erro em cima de um argumento: explica o comando onde o erro comeca
            if (html.isEmpty() && errFrom >= 0 && errFrom < b.length()) {
                int z = errFrom;
                while (z < b.length() && isWordCh(b.at(z))) z++;
                if (z > errFrom) html = helpHtml(b.mid(errFrom, z - errFrom), true);
            }
        }
        if (!err.isEmpty()) {
            const QString box = "<table width='400'><tr><td><b>Erro aqui</b><br>" + err.toHtmlEscaped() + "</td></tr></table>";
            html = html.isEmpty() ? box : box + "<hr>" + html;
        }
        if (html.isEmpty()) return;
        QToolTip::showText(viewport()->mapToGlobal(hoverPos) + QPoint(10, 14), html, viewport(), QRect(), 30000);
    }

    void insertCommand(const QString &name) {
        QTextCursor tc = textCursor();
        const int pos = tc.position();
        const QString b = scriptBlank(toPlainText());
        const QString pre = wordBefore(b, pos);
        const QChar next = document()->characterAt(pos);
        auto ci = cmds.constFind(name);
        const bool hasArgs = ci != cmds.constEnd() && (!ci->req.isEmpty() || !ci->opt.isEmpty());
        const bool parens = hasArgs && next != '(';
        tc.movePosition(QTextCursor::Left, QTextCursor::KeepAnchor, pre.length());
        tc.insertText(parens ? name + "()" : name);
        if (parens) tc.movePosition(QTextCursor::Left);
        setTextCursor(tc);
    }

    void runChecks() {
        issues.clear();
        const QString text = toPlainText();
        if (!isReadOnly() && !text.trimmed().isEmpty()) {
            const QString b = scriptBlank(text);
            const QList<QPair<int, int>> rs = scriptRanges(b, &issues);
            if (!cmds.isEmpty()) checkCalls(b, rs);
            runPoryscript(text);
        }
        applySelections();
    }

    void checkCalls(const QString &b, const QList<QPair<int, int>> &rs) {
        static const QSet<QString> skip = {"if", "elif", "while", "switch", "case", "flag", "var", "defeated", "poryswitch", "format", "do", "for"};
        static const QRegularExpression call("\\b([A-Za-z_][A-Za-z0-9_]*)[ \\t]*\\(");
        for (const auto &r : rs) {
            QRegularExpressionMatchIterator it = call.globalMatch(b, r.first);
            while (it.hasNext()) {
                QRegularExpressionMatch m = it.next();
                if (m.capturedStart() >= r.second) break;
                const QString name = m.captured(1);
                if (skip.contains(name)) continue;
                const int ns = m.capturedStart(1), ne = m.capturedEnd(1);
                auto ci = cmds.constFind(name);
                if (ci == cmds.constEnd()) {
                    issues.append(mkIssue(ns, ne, "Comando desconhecido: '" + name + "' (nao existe em asm/macros/event.inc)"));
                    continue;
                }
                const int open = m.capturedEnd() - 1;
                int depth = 0, close = -1;
                for (int i = open; i < b.length(); i++) {
                    if (b.at(i) == '(') depth++;
                    else if (b.at(i) == ')') { if (--depth == 0) { close = i; break; } }
                }
                if (close < 0 || close > r.second) {
                    issues.append(mkIssue(ns, ne, "Parentese '(' sem ')' em '" + name + "'"));
                    continue;
                }
                QStringList pieces;
                QString cur;
                int d = 0;
                for (int i = open + 1; i < close; i++) {
                    const QChar ch = b.at(i);
                    if (ch == '(') d++;
                    else if (ch == ')') d--;
                    if (ch == ',' && d == 0) { pieces << cur; cur.clear(); }
                    else cur += ch;
                }
                pieces << cur;
                const int n = (pieces.size() == 1 && pieces.first().trimmed().isEmpty()) ? 0 : pieces.size();
                const ScriptCmd &c = ci.value();
                const int total = c.req.size() + c.opt.size();
                if (n < c.req.size()) {
                    issues.append(mkIssue(ns, close + 1, QString("'%1' precisa de pelo menos %2 argumento(s) e recebeu %3. Uso: %4")
                                                              .arg(name).arg(c.req.size()).arg(n).arg(c.sig)));
                } else if (!c.vararg && n > total) {
                    issues.append(mkIssue(ns, close + 1, QString("'%1' aceita no maximo %2 argumento(s) e recebeu %3. Uso: %4")
                                                              .arg(name).arg(total).arg(n).arg(c.sig)));
                }
            }
        }
    }

    // Compila o texto inteiro com o poryscript do projeto; ele para no primeiro erro e informa a linha
    void runPoryscript(const QString &text) {
        if (poryscript.isEmpty() || cfg.isEmpty()) return;
        QTemporaryDir dir;
        if (!dir.isValid()) return;
        const QString in = dir.filePath("in.pory");
        const QString out = dir.filePath("out.inc");
        {
            QFile f(in);
            if (!f.open(QIODevice::WriteOnly)) return;
            f.write(text.toUtf8());
        }
        QStringList args;
        args << "-i" << in << "-o" << out << "-cc" << cfg;
        if (!fontCfg.isEmpty()) args << "-fc" << fontCfg;
        QProcess p;
        p.setProcessChannelMode(QProcess::MergedChannels);
        p.start(poryscript, args);
        if (!p.waitForFinished(4000)) { p.kill(); p.waitForFinished(500); return; }
        if (p.exitCode() == 0) return;
        const QString msg = QString::fromUtf8(p.readAll()).trimmed();
        static const QRegularExpression re("line (\\d+):?[ \\t]*([^\\r\\n]*)");
        const QRegularExpressionMatch m = re.match(msg);
        if (!m.hasMatch()) return;
        QTextBlock bl = document()->findBlockByNumber(m.captured(1).toInt() - 1);
        if (!bl.isValid()) return;
        const QString lt = bl.text();
        int lead = 0;
        while (lead < lt.size() && lt.at(lead).isSpace()) lead++;
        const int from = bl.position() + lead;
        const int to = bl.position() + lt.size();
        if (to <= from) return;
        for (const ScriptIssue &is : issues)
            if (is.from >= bl.position() && is.from <= to) return; // a linha ja tem marcacao propria
        issues.append(mkIssue(from, to, "poryscript: " + m.captured(2).trimmed()));
    }

    void applySelections() {
        QList<QTextEdit::ExtraSelection> sels;
        const int len = document()->characterCount() - 1;
        for (const ScriptIssue &is : issues) {
            const int a = qBound(0, is.from, len);
            const int z = qBound(0, is.to, len);
            if (z <= a) continue;
            QTextEdit::ExtraSelection s;
            QTextCursor c(document());
            c.setPosition(a);
            c.setPosition(z, QTextCursor::KeepAnchor);
            s.cursor = c;
            s.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
            s.format.setUnderlineColor(QColor("#ff3030"));
            s.format.setBackground(QColor(255, 48, 48, 40));
            sels.append(s);
        }
        setExtraSelections(sels);
    }

    QCompleter *comp = nullptr;
    QCompleter *compSym = nullptr;
    QStringListModel *symModel = nullptr;
    QStringList flagList, varList;
    QTimer *timer = nullptr;
    QString root, poryscript, cfg, fontCfg;
    QHash<QString, ScriptCmd> cmds;
    QHash<QString, QString> retVar;
    QTimer *hoverTimer = nullptr;
    QPoint hoverPos;
    QList<ScriptIssue> issues;
};

// ---- Previa da caixa de texto (lateral) + zoom ----
struct PvFonte {
    int maxLen = 208;
    int rows = 2;
    QHash<QString, int> w;
    bool ok = false;
};
struct PvGlyph { QString s; int w; bool tag; bool approx; };
struct PvLine {
    int page = 0;
    int idx = 0;
    int row = 0;
    int width = 0;
    bool overflowRow = false;
    QList<PvGlyph> g;
};
struct PvLayout {
    QList<PvLine> lines;
    int pages = 0;
    int maxW = 0;
    bool approx = false;
    QStringList avisos;
};

static PvFonte pvCarregaFonte(const QString &root) {
    static QHash<QString, PvFonte> cache;
    if (cache.contains(root)) return cache.value(root);
    PvFonte c;
    QFile f(root + "/tools/poryscript/font_config.json");
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        const QJsonObject fonts = o.value("fonts").toObject();
        QJsonObject fo = fonts.value(o.value("defaultFontId").toString()).toObject();
        if (fo.isEmpty() && !fonts.isEmpty()) fo = fonts.constBegin().value().toObject();
        if (!fo.isEmpty()) {
            c.maxLen = fo.value("maxLineLength").toInt(208);
            c.rows = qMax(1, fo.value("numLines").toInt(2));
            const QJsonObject w = fo.value("widths").toObject();
            for (auto it = w.constBegin(); it != w.constEnd(); ++it) c.w.insert(it.key(), it.value().toInt());
            c.ok = true;
        }
    }
    cache.insert(root, c);
    return c;
}

static PvLayout pvLayout(const QString &raw, const PvFonte &cfg) {
    PvLayout L;
    int page = 0, row = 0;
    PvLine cur;
    auto fecha = [&]() {
        if (cur.width > cfg.maxLen)
            L.avisos << QString("página %1, linha %2: %3 px a mais (limite %4)")
                            .arg(cur.page + 1).arg(cur.idx + 1).arg(cur.width - cfg.maxLen).arg(cfg.maxLen);
        if (cur.overflowRow)
            L.avisos << QString("página %1, linha %2: passa de %3 linhas (use \\l ou \\p)")
                            .arg(cur.page + 1).arg(cur.idx + 1).arg(cfg.rows);
        L.maxW = qMax(L.maxW, cur.width);
        L.lines << cur;
    };
    auto addG = [&](const QString &s, int w, bool tag, bool approx) {
        cur.g.append(PvGlyph{s, w, tag, approx});
        cur.width += w;
        if (approx) L.approx = true;
    };
    const int n = raw.size();
    for (int i = 0; i < n; i++) {
        const QChar ch = raw.at(i);
        if (ch == '$') break;
        if (ch == '\\' && i + 1 < n) {
            const QChar nx = raw.at(i + 1);
            if (nx == 'n' || nx == 'l' || nx == 'p') {
                fecha();
                PvLine nl;
                if (nx == 'p') {
                    page++;
                    row = 0;
                    nl.idx = 0;
                } else if (nx == 'n') {
                    row++;
                    nl.idx = cur.idx + 1;
                    nl.overflowRow = row >= cfg.rows;
                } else {
                    if (row < cfg.rows - 1) row++;
                    nl.idx = cur.idx + 1;
                }
                nl.page = page;
                nl.row = row;
                cur = nl;
                i++;
                continue;
            }
            if (nx == '"' || nx == '\\') {
                const QString s(nx);
                addG(s, cfg.w.value(s, 6), false, false);
                i++;
                continue;
            }
        }
        if (ch == '{') {
            const int e = raw.indexOf('}', i);
            if (e > i) {
                const QString tok = raw.mid(i, e - i + 1);
                int w = cfg.w.value(tok, -1);
                bool approx = false;
                if (w < 0) {
                    approx = true;
                    w = (tok == "{PLAYER}" || tok == "{RIVAL}") ? 42 : 48;
                }
                addG(tok, w, true, approx);
                i = e;
                continue;
            }
        }
        const QString s(ch);
        addG(s, cfg.w.value(s, 6), false, false);
    }
    if (!cur.g.isEmpty()) fecha();
    L.pages = L.lines.isEmpty() ? 0 : L.lines.last().page + 1;
    return L;
}

// Conteudo das strings "..." (escapes mantidos como estao), ignorando comentarios fora de string
static QString pvExtraiStrings(const QString &s, int from) {
    QString out;
    const int n = s.size();
    for (int i = from; i < n; i++) {
        const QChar c = s.at(i);
        if (c == '"') {
            i++;
            while (i < n && s.at(i) != '"') {
                if (s.at(i) == '\\' && i + 1 < n) { out += s.at(i); out += s.at(i + 1); i += 2; continue; }
                if (s.at(i) == '\n') break;
                out += s.at(i);
                i++;
            }
        } else if (c == '/' && i + 1 < n && s.at(i + 1) == '/') {
            while (i < n && s.at(i) != '\n') i++;
        } else if (c == '@') {
            while (i < n && s.at(i) != '\n') i++;
        }
    }
    return out;
}

static bool pvCorpoEhTexto(const QString &body, QString &raw) {
    static const QRegularExpression hdr("^\\s*text(?:\\([^)]*\\))?\\s+[A-Za-z_][A-Za-z0-9_]*\\s*\\{");
    const QRegularExpressionMatch m = hdr.match(body);
    if (m.hasMatch()) { raw = pvExtraiStrings(body, m.capturedEnd()); return true; }
    if (body.contains(".string")) { raw = pvExtraiStrings(body, 0); return true; }
    return false;
}

static bool pvTextoNoCursor(const QString &all, int pos, QString &label, QString &raw) {
    const QRegularExpression mk("^//===== ([A-Za-z_][A-Za-z0-9_]*) \\| .* =====[ \\t]*$",
                                QRegularExpression::MultilineOption);
    QList<QRegularExpressionMatch> ms;
    QRegularExpressionMatchIterator it = mk.globalMatch(all);
    while (it.hasNext()) ms << it.next();
    if (ms.isEmpty()) return false;
    QHash<QString, QString> bodies;
    int cur = -1;
    for (int i = 0; i < ms.size(); i++) {
        const int bs = ms.at(i).capturedEnd();
        const int be = (i + 1 < ms.size()) ? ms.at(i + 1).capturedStart() : all.size();
        bodies.insert(ms.at(i).captured(1), all.mid(bs, be - bs));
        if (ms.at(i).capturedStart() <= pos) cur = i;
    }
    if (cur < 0) return false;
    const QString curLabel = ms.at(cur).captured(1);
    if (pvCorpoEhTexto(bodies.value(curLabel), raw)) { label = curLabel; return true; }
    const int ls = (pos > 0) ? all.lastIndexOf('\n', pos - 1) + 1 : 0;
    int le = all.indexOf('\n', pos);
    if (le < 0) le = all.size();
    const QString line = all.mid(ls, le - ls);
    const QRegularExpression id("[A-Za-z_][A-Za-z0-9_]*");
    QRegularExpressionMatchIterator ii = id.globalMatch(line);
    while (ii.hasNext()) {
        const QString nm = ii.next().captured(0);
        if (nm == curLabel || !bodies.contains(nm)) continue;
        if (pvCorpoEhTexto(bodies.value(nm), raw)) { label = nm; return true; }
    }
    if (line.contains('"')) {
        raw = pvExtraiStrings(line, 0);
        if (!raw.isEmpty()) { label = QString::fromUtf8("texto da linha"); return true; }
    }
    return false;
}

class PreviewCanvas : public QWidget {
public:
    PvLayout lay;
    PvFonte cfg;
    int scale = 3;
    explicit PreviewCanvas(QWidget *p = nullptr) : QWidget(p) {}
    void setData(const PvLayout &l, const PvFonte &c) { lay = l; cfg = c; refit(); }
    void setScale(int s) { scale = qBound(1, s, 8); refit(); }
    QSize sizeHint() const override {
        QVector<int> tops, cnt;
        int total = 0;
        geom(tops, cnt, total);
        return QSize((cfg.maxLen + 2 * PAD) * scale + 2 * GAP, total);
    }
protected:
    enum { PAD = 8, LH = 16, GAP = 18 };
    void refit() { resize(sizeHint()); updateGeometry(); update(); }
    void geom(QVector<int> &tops, QVector<int> &cnt, int &total) const {
        cnt = QVector<int>(qMax(1, lay.pages), 0);
        for (const PvLine &l : lay.lines)
            if (l.page < cnt.size()) cnt[l.page]++;
        int y = GAP;
        for (int c : cnt) {
            tops << y;
            y += (cfg.rows * LH + 2 * PAD + qMax(0, c - cfg.rows) * LH) * scale + GAP;
        }
        total = y;
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        if (lay.lines.isEmpty()) return;
        QVector<int> tops, cnt;
        int total = 0;
        geom(tops, cnt, total);
        const int boxW = (cfg.maxLen + 2 * PAD) * scale;
        const int boxH = (cfg.rows * LH + 2 * PAD) * scale;
        QFont f = font(); f.setPixelSize(11 * scale);
        QFont ft = font(); ft.setPixelSize(qMax(6, 7 * scale));
        QFont fl = font(); fl.setPixelSize(11);
        const QColor txt(60, 60, 72), bad(214, 40, 40);
        for (int pg = 0; pg < tops.size(); pg++) {
            p.setFont(fl);
            p.setPen(palette().color(QPalette::Text));
            p.drawText(GAP, tops[pg] - 5, QString("Página %1").arg(pg + 1));
            p.setPen(QPen(QColor(90, 90, 110), 2));
            p.setBrush(QColor(250, 250, 250));
            p.drawRoundedRect(QRect(GAP, tops[pg], boxW, boxH), 6, 6);
            p.setPen(QPen(QColor(214, 40, 40, 150), 1, Qt::DashLine));
            const int lx = GAP + (PAD + cfg.maxLen) * scale;
            p.drawLine(lx, tops[pg] + 3, lx, tops[pg] + boxH - 3);
        }
        for (const PvLine &l : lay.lines) {
            if (l.page >= tops.size()) continue;
            const bool fora = l.idx >= cfg.rows;
            const int y = fora ? tops[l.page] + boxH + (l.idx - cfg.rows) * LH * scale
                               : tops[l.page] + (PAD + l.idx * LH) * scale;
            int px = 0;
            for (const PvGlyph &g : l.g) {
                const bool ruim = l.overflowRow || px + g.w > cfg.maxLen;
                const int x = GAP + PAD * scale + px * scale;
                if (g.tag) {
                    const QRect r(x, y + 2 * scale, g.w * scale - 1, 12 * scale);
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(70, 130, 220, 70));
                    p.drawRoundedRect(r, 3, 3);
                    p.setFont(ft);
                    p.setPen(ruim ? bad : QColor(40, 80, 160));
                    p.drawText(r, Qt::AlignCenter, g.s.mid(1, g.s.size() - 2));
                } else {
                    p.setFont(f);
                    p.setPen(ruim ? bad : (fora ? palette().color(QPalette::Text) : txt));
                    p.drawText(x, y + 12 * scale, g.s);
                }
                px += g.w;
            }
        }
    }
};

class PreviewPane : public QWidget {
public:
    QLabel *resumo = nullptr;
    QScrollArea *sc = nullptr;
    PreviewCanvas *cv = nullptr;
    explicit PreviewPane(QWidget *parent) : QWidget(parent) {
        QVBoxLayout *l = new QVBoxLayout(this);
        l->setContentsMargins(4, 0, 0, 0);
        resumo = new QLabel(this);
        resumo->setWordWrap(true);
        resumo->setTextFormat(Qt::RichText);
        cv = new PreviewCanvas(nullptr);
        sc = new QScrollArea(this);
        sc->setWidget(cv);
        sc->setWidgetResizable(false);
        l->addWidget(resumo);
        l->addWidget(sc, 1);
    }
    void vazio(const QString &msg) {
        cv->setData(PvLayout(), PvFonte());
        resumo->setText(msg.toHtmlEscaped());
    }
    void mostra(const QString &titulo, const QString &raw, const PvFonte &cfg) {
        const PvLayout L = pvLayout(raw, cfg);
        cv->setData(L, cfg);
        QString h = QString("<b>%1</b> — %2 página(s), maior linha %3/%4 px")
                        .arg(titulo.toHtmlEscaped()).arg(L.pages).arg(L.maxW).arg(cfg.maxLen);
        if (!cfg.ok)
            h += "<br><span style='color:#c80'>font_config.json não encontrado: larguras estimadas em 6 px.</span>";
        if (L.approx)
            h += "<br><span style='color:#c80'>Códigos como {PLAYER} têm largura estimada.</span>";
        if (L.avisos.isEmpty()) {
            h += QString::fromUtf8("<br><span style='color:#2a2'>✓ cabe na caixa</span>");
        } else {
            for (const QString &a : L.avisos)
                h += QString::fromUtf8("<br><span style='color:#d33'>⚠ ") + a.toHtmlEscaped() + "</span>";
        }
        resumo->setText(h);
    }
};

// Ctrl + roda do mouse
class ZoomFilter : public QObject {
public:
    ZoomFilter(QObject *parent, std::function<void(int)> f) : QObject(parent), fn(std::move(f)) {}
protected:
    bool eventFilter(QObject *o, QEvent *e) override {
        if (e->type() == QEvent::Wheel) {
            QWheelEvent *w = static_cast<QWheelEvent *>(e);
            if (w->modifiers() & Qt::ControlModifier) {
                const int d = w->angleDelta().y();
                if (d != 0) fn(d > 0 ? 1 : -1);
                return true;
            }
        }
        return QObject::eventFilter(o, e);
    }
private:
    std::function<void(int)> fn;
};

ScriptPage::ScriptPage(QWidget *parent) : QWidget(parent) {
    QVBoxLayout *lay = new QVBoxLayout(this);
    QHBoxLayout *top = new QHBoxLayout();
    this->btnBack = new QPushButton("< Voltar", this);
    this->btnSave = new QPushButton("Salvar", this);
    this->info = new QLabel(this);
    top->addWidget(this->btnBack);
    top->addWidget(this->btnSave);
    top->addWidget(this->info, 1);
    this->edit = new ScriptEdit(this);
    this->edit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    this->edit->setLineWrapMode(QPlainTextEdit::NoWrap);
    new ScriptHighlighter(this->edit->document());
    this->edit->setTabStopDistance(4 * this->edit->fontMetrics().horizontalAdvance(' '));
    lay->addLayout(top);
    // ---- previa lateral + zoom
    QSettings cfgS("EmeraldEditor", "ScriptPage");
    QSplitter *split = new QSplitter(Qt::Horizontal, this);
    PreviewPane *pane = new PreviewPane(split);
    split->addWidget(this->edit);
    split->addWidget(pane);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);
    split->setChildrenCollapsible(false);
    split->restoreState(cfgS.value("splitter").toByteArray());
    lay->addWidget(split, 1);
    connect(split, &QSplitter::splitterMoved, this, [split]() {
        QSettings("EmeraldEditor", "ScriptPage").setValue("splitter", split->saveState());
    });

    QTimer *tm = new QTimer(this);
    tm->setSingleShot(true);
    tm->setInterval(150);
    connect(tm, &QTimer::timeout, this, [this, pane]() {
        if (this->segs.isEmpty() || !pane->isVisible()) return;
        QString root;
        QDir d(QFileInfo(this->segs.first().path).absolutePath());
        for (int i = 0; i < 8; i++) {
            if (QFile::exists(d.filePath("tools/poryscript/font_config.json"))) { root = d.absolutePath(); break; }
            if (!d.cdUp()) break;
        }
        const PvFonte cfg = root.isEmpty() ? PvFonte() : pvCarregaFonte(root);
        QString label, raw;
        if (!pvTextoNoCursor(this->edit->toPlainText(), this->edit->textCursor().position(), label, raw)) {
            pane->vazio(QString::fromUtf8("Coloque o cursor num bloco de texto ou numa linha que cite um (ex.: msgbox(...))."));
            return;
        }
        pane->mostra(label, raw, cfg);
    });
    connect(this->edit, &QPlainTextEdit::textChanged, this, [tm]() { tm->start(); });
    connect(this->edit, &QPlainTextEdit::cursorPositionChanged, this, [tm]() { tm->start(); });

    QPushButton *btnPrev = new QPushButton(QString::fromUtf8("Prévia"), this);
    btnPrev->setCheckable(true);
    btnPrev->setChecked(cfgS.value("previewVisible", true).toBool());
    pane->setVisible(btnPrev->isChecked());
    top->addWidget(btnPrev);
    connect(btnPrev, &QPushButton::toggled, this, [pane, tm](bool on) {
        pane->setVisible(on);
        QSettings("EmeraldEditor", "ScriptPage").setValue("previewVisible", on);
        if (on) tm->start();
    });

    // zoom do editor
    const qreal basePt = this->edit->font().pointSizeF() > 0 ? this->edit->font().pointSizeF() : 10.0;
    auto applyEdit = [this](qreal pt) {
        pt = qBound(6.0, pt, 40.0);
        QFont f = this->edit->font();
        f.setPointSizeF(pt);
        this->edit->setFont(f);
        this->edit->setTabStopDistance(4 * this->edit->fontMetrics().horizontalAdvance(' '));
        QSettings("EmeraldEditor", "ScriptPage").setValue("editFontPt", pt);
    };
    auto stepEdit = [this, basePt, applyEdit](int d) {
        const qreal cur = this->edit->font().pointSizeF() > 0 ? this->edit->font().pointSizeF() : basePt;
        applyEdit(cur + d);
    };
    const qreal savedPt = cfgS.value("editFontPt", basePt).toReal();
    if (!qFuzzyCompare(savedPt, basePt)) applyEdit(savedPt);
    this->edit->viewport()->installEventFilter(new ZoomFilter(this->edit, stepEdit));
    QShortcut *scIn = new QShortcut(QKeySequence(QKeySequence::ZoomIn), this->edit);
    QShortcut *scOut = new QShortcut(QKeySequence(QKeySequence::ZoomOut), this->edit);
    QShortcut *scReset = new QShortcut(QKeySequence("Ctrl+0"), this->edit);
    for (QShortcut *s : {scIn, scOut, scReset}) s->setContext(Qt::WidgetWithChildrenShortcut);
    connect(scIn, &QShortcut::activated, this, [stepEdit]() { stepEdit(1); });
    connect(scOut, &QShortcut::activated, this, [stepEdit]() { stepEdit(-1); });
    connect(scReset, &QShortcut::activated, this, [applyEdit, basePt]() { applyEdit(basePt); });

    // zoom da previa
    pane->cv->scale = qBound(1, cfgS.value("previewScale", 3).toInt(), 8);
    ZoomFilter *zp = new ZoomFilter(pane, [pane](int d) {
        pane->cv->setScale(pane->cv->scale + d);
        QSettings("EmeraldEditor", "ScriptPage").setValue("previewScale", pane->cv->scale);
    });
    pane->sc->viewport()->installEventFilter(zp);
    pane->cv->installEventFilter(zp);
    pane->vazio(QString::fromUtf8("Abra um script para ver a prévia."));

    connect(this->btnBack, &QPushButton::clicked, this, [this]() {
        emit backClicked();
    });
    connect(this->btnSave, &QPushButton::clicked, this, [this]() { save(); });
}

bool ScriptPage::isDirty() const {
    return !this->segs.isEmpty() && this->edit->toPlainText() != this->shown;
}

bool ScriptPage::confirmLeave() {
    if (!isDirty())
        return true;
    auto r = QMessageBox::question(this, "Script", "Ha alteracoes nao salvas. Salvar antes de sair?",
                                   QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (r == QMessageBox::Cancel) return false;
    if (r == QMessageBox::Save) return save();
    return true;
}

// Acha o bloco "<tipo> Label { ... }" e devolve [start, end). Ignora chaves dentro de strings e comentarios.
bool ScriptPage::findBlock(const QString &text, const QString &label, int &start, int &end) {
    QRegularExpression re(QString("^[ \\t]*%1(?:\\([^)]*\\))?[ \\t]+").arg(kBlockTypes)
                          + QRegularExpression::escape(label) + "\\s*\\{",
                          QRegularExpression::MultilineOption);
    QRegularExpressionMatch m = re.match(text);
    if (!m.hasMatch()) {
        // formato .inc: "Label:" ate a linha antes do proximo label
        QRegularExpression ri("^" + QRegularExpression::escape(label) + "::?[ \\t]*(?:@.*)?\\r?$",
                              QRegularExpression::MultilineOption);
        QRegularExpressionMatch mi = ri.match(text);
        if (!mi.hasMatch()) return false;
        start = mi.capturedStart();
        QRegularExpression nx("^[A-Za-z_][A-Za-z0-9_]*::?[ \\t]*(?:@.*)?\\r?$",
                              QRegularExpression::MultilineOption);
        QRegularExpressionMatch mn = nx.match(text, mi.capturedEnd());
        int e2 = mn.hasMatch() ? mn.capturedStart() : text.length();
        for (;;) {
            while (e2 > start && text.at(e2 - 1).isSpace()) e2--;
            const int ls = text.lastIndexOf('\n', e2 - 1) + 1;
            if (ls > start && text.mid(ls, e2 - ls).trimmed().startsWith(".align")) e2 = ls;
            else break;
        }
        end = e2;
        return true;
    }
    if (false) return false;
    start = m.capturedStart();
    int i = m.capturedEnd() - 1; // posicao do '{'
    int depth = 0;
    const int n = text.length();
    for (; i < n; i++) {
        const QChar ch = text.at(i);
        if (ch == '"' || ch == '`') {
            const QChar q = ch;
            i++;
            while (i < n && text.at(i) != q) { if (q == '"' && text.at(i) == '\\') i++; i++; }
        } else if (ch == '/' && i + 1 < n && text.at(i + 1) == '/') {
            while (i < n && text.at(i) != '\n') i++;
        } else if (ch == '/' && i + 1 < n && text.at(i + 1) == '*') {
            i += 2;
            while (i + 1 < n && !(text.at(i) == '*' && text.at(i + 1) == '/')) i++;
            i++;
        } else if (ch == '{') {
            depth++;
        } else if (ch == '}') {
            depth--;
            if (depth == 0) { end = i + 1; return true; }
        }
    }
    return false;
}

// Troca por espacos o conteudo de strings e comentarios (mantem o tamanho)
QString ScriptPage::blankStringsAndComments(const QString &t) {
    QString o = t;
    const int n = t.length();
    for (int i = 0; i < n; i++) {
        const QChar c = t.at(i);
        if (c == '"' || c == '`') {
            const QChar q = c;
            o[i] = ' ';
            i++;
            while (i < n && t.at(i) != q) {
                if (q == '"' && t.at(i) == '\\' && i + 1 < n) { o[i] = ' '; i++; }
                o[i] = ' ';
                i++;
            }
            if (i < n) o[i] = ' ';
        } else if (c == '/' && i + 1 < n && t.at(i + 1) == '/') {
            while (i < n && t.at(i) != '\n') { o[i] = ' '; i++; }
        } else if (c == '/' && i + 1 < n && t.at(i + 1) == '*') {
            while (i < n && !(t.at(i) == '*' && i + 1 < n && t.at(i + 1) == '/')) { o[i] = ' '; i++; }
            if (i < n) o[i] = ' ';
            if (i + 1 < n) o[i + 1] = ' ';
            i++;
        }
    }
    return o;
}

// Identificadores do bloco, na ordem em que aparecem (candidatos a label de outro bloco)
QStringList ScriptPage::collectRelated(const QString &block) {
    const QString clean = blankStringsAndComments(block);
    QStringList out;
    QRegularExpression id("[A-Za-z_][A-Za-z0-9_]*");
    QRegularExpressionMatchIterator it = id.globalMatch(clean);
    while (it.hasNext())
        out << it.next().captured(0);
    return out;
}

QString ScriptPage::buildText() const {
    QString t;
    for (const Seg &s : this->segs) {
        t += QString("//===== %1 | %2 =====\n").arg(s.label, QFileInfo(s.path).dir().dirName() + "/" + QFileInfo(s.path).fileName());
        t += s.text;
        t += "\n\n";
    }
    return t;
}

static bool rodarInc2pory(const QStringList &args, QString &saida) {
    return rodarScriptPython("inc2pory.py", args, 30000, saida);
}

// ---- Create Script: indice de labels definidos, validacao e criacao do bloco
static QString g_defRoot;
static QSet<QString> g_defs;
static qint64 g_defTime = 0;

static QSet<QString> scanDefinidos(const QString &root) {
    QSet<QString> out;
    const QRegularExpression lblLine("^([A-Za-z_][A-Za-z0-9_]*)::?", QRegularExpression::MultilineOption);
    const QRegularExpression blk("^[ \\t]*(?:script|text|movement|raw|mapscripts|mart)(?:\\([^)]*\\))?[ \\t]+([A-Za-z_][A-Za-z0-9_]*)",
                                 QRegularExpression::MultilineOption);
    QDirIterator di(root + "/data", QStringList() << "*.inc" << "*.pory" << "*.s", QDir::Files,
                    QDirIterator::Subdirectories);
    while (di.hasNext()) {
        const QString p = di.next();
        QFile f(p);
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QString t = QString::fromUtf8(f.readAll());
        f.close();
        QRegularExpressionMatchIterator it = lblLine.globalMatch(t);
        while (it.hasNext()) out.insert(it.next().captured(1));
        if (p.endsWith(".pory")) {
            QRegularExpressionMatchIterator ib = blk.globalMatch(t);
            while (ib.hasNext()) out.insert(ib.next().captured(1));
        }
    }
    return out;
}

static QSet<QString> scanReservados(const QString &root) {
    QSet<QString> out;
    for (const char *k : {"script", "text", "movement", "raw", "mapscripts", "mart", "if", "elif", "else", "while",
                          "do", "break", "continue", "switch", "case", "default", "const", "end", "return", "goto"})
        out.insert(QString::fromLatin1(k));
    const QRegularExpression def("^[ \\t]*#[ \\t]*define[ \\t]+([A-Za-z_][A-Za-z0-9_]*)", QRegularExpression::MultilineOption);
    const QRegularExpression mac("^[ \\t]*\\.(?:macro|set|equ)[ \\t]+([A-Za-z_][A-Za-z0-9_]*)", QRegularExpression::MultilineOption);
    struct Alvo { QString dir; QString filtro; const QRegularExpression *re; };
    const Alvo alvos[] = {{root + "/include/constants", "*.h", &def}, {root + "/asm/macros", "*.inc", &mac}};
    for (const Alvo &a : alvos) {
        QDirIterator di(a.dir, QStringList() << a.filtro, QDir::Files, QDirIterator::Subdirectories);
        while (di.hasNext()) {
            QFile f(di.next());
            if (!f.open(QIODevice::ReadOnly)) continue;
            const QString t = QString::fromUtf8(f.readAll());
            f.close();
            QRegularExpressionMatchIterator it = a.re->globalMatch(t);
            while (it.hasNext()) out.insert(it.next().captured(1));
        }
    }
    return out;
}

bool scriptLabelExiste(const QString &label, const QString &scriptsPath, bool forcar) {
    QDir d(QFileInfo(scriptsPath).absolutePath());
    if (!(d.cdUp() && d.cdUp() && d.cdUp())) return true; // sem raiz: nao oferece criar
    const QString root = d.absolutePath();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (forcar || root != g_defRoot || now - g_defTime > 60000) {
        g_defs = scanDefinidos(root);
        g_defRoot = root;
        g_defTime = now;
    }
    return g_defs.contains(label);
}

void scriptCacheInvalidar() { g_defTime = 0; }

// Pede o nome, valida e cria o script no scripts.pory do mapa. Devolve o nome criado ou "" (cancelou/falhou).
QString criarScriptNpc(QWidget *parent, const QString &scriptsPath, const QString &inicial) {
    QString base = scriptsPath;
    if (base.endsWith(".pory")) base.chop(5);
    else if (base.endsWith(".inc")) base.chop(4);
    const QString pory = base + ".pory";
    const QString inc = base + ".inc";
    const QString mapName = QFileInfo(base).dir().dirName();
    QDir rd(QFileInfo(base).absolutePath());
    if (!(rd.cdUp() && rd.cdUp() && rd.cdUp())) {
        QMessageBox::warning(parent, "Create Script", "Nao achei a raiz do projeto; nada foi gravado.");
        return QString();
    }
    const QString root = rd.absolutePath();
    const QSet<QString> defs = scanDefinidos(root);
    const QSet<QString> reservados = scanReservados(root);
    const QRegularExpression valido("^[A-Za-z_][A-Za-z0-9_]*$");

    QString nome = inicial.isEmpty() ? mapName + "_EventScript_" : inicial;
    QString erro;
    for (;;) {
        bool ok = false;
        QString msg = "Nome do novo script:";
        if (!erro.isEmpty()) msg = "ERRO: " + erro + "\n\n" + msg;
        nome = QInputDialog::getText(parent, "Create Script", msg, QLineEdit::Normal, nome, &ok).trimmed();
        if (!ok) return QString();
        if (nome.isEmpty()) erro = "o nome esta vazio.";
        else if (!valido.match(nome).hasMatch()) erro = "use so letras, numeros e _ (sem espacos, sem comecar por numero).";
        else if (nome.endsWith('_')) erro = "complete o nome (nao pode terminar em _).";
        else if (defs.contains(nome)) erro = "'" + nome + "' ja existe no projeto.";
        else if (reservados.contains(nome)) erro = "'" + nome + "' e uma palavra/macro/constante reservada.";
        else break;
    }

    // o mapa precisa ter .pory: converte o .inc antes (se falhar, nada e gravado)
    if (!QFile::exists(pory)) {
        QFileInfo fi(inc);
        QString nota;
        if (fi.exists() && fi.size() > 0 && !rodarInc2pory(QStringList() << inc, nota)) {
            QMessageBox::warning(parent, "Create Script", "Nao converti o .inc (nada foi gravado):\n" + nota);
            return QString();
        }
    }
    const bool existia = QFile::exists(pory);
    QByteArray original;
    if (existia) {
        QFile f(pory);
        if (!f.open(QIODevice::ReadOnly)) {
            QMessageBox::warning(parent, "Create Script", "Nao consegui ler " + pory + "; nada foi gravado.");
            return QString();
        }
        original = f.readAll();
        f.close();
    }
    const bool crlf = original.contains("\r\n");
    QString novo = QString::fromUtf8(original);
    novo.replace("\r\n", "\n");
    while (!novo.isEmpty() && novo.at(novo.size() - 1).isSpace()) novo.chop(1);
    if (!novo.isEmpty()) novo += "\n\n";
    novo += QString("script(global) %1 {\n    msgbox(\"I'm an NPC!\", MSGBOX_NPC)\n    end\n}\n").arg(nome);
    if (crlf) novo.replace("\n", "\r\n");

    QString bk;
    if (existia) {
        int n = 1;
        while (QFile::exists(QString(QDir::tempPath() + "/criarscript_backup%1_%2_scripts.pory").arg(n).arg(mapName))) n++;
        bk = QString(QDir::tempPath() + "/criarscript_backup%1_%2_scripts.pory").arg(n).arg(mapName);
        QFile::copy(pory, bk);
    }
    QFile out(pory);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(parent, "Create Script", "Nao consegui gravar " + pory + ".");
        return QString();
    }
    out.write(novo.toUtf8());
    out.close();

    QString saida;
    if (!rodarInc2pory(QStringList() << "--compilar" << pory, saida)) {
        // desfaz: volta o .pory como estava
        if (existia) {
            QFile r(pory);
            if (r.open(QIODevice::WriteOnly | QIODevice::Truncate)) { r.write(original); r.close(); }
        } else {
            QFile::remove(pory);
        }
        QMessageBox::warning(parent, "Create Script", "O poryscript recusou o script; nada foi alterado:\n" + saida);
        return QString();
    }
    scriptCacheInvalidar();
    return nome;
}

void ScriptPage::openLabel(const QString &lbl, const QStringList &paths) {
    this->rootLabel = lbl;
    this->segs.clear();
    this->crlf.clear();
    this->shown.clear();
    this->edit->clear();
    this->edit->setReadOnly(true);
    this->btnSave->setEnabled(false);

    // o mapa so tem scripts.inc: converte antes de abrir
    QString nota;
    if (!paths.isEmpty()) {
        QString inc = paths.first();
        if (inc.endsWith(".pory")) inc = inc.left(inc.length() - 5) + ".inc";
        QFile fi(inc);
        if (inc.endsWith("/scripts.inc") && !QFile::exists(inc.left(inc.length() - 4) + ".pory")
                && fi.open(QIODevice::ReadOnly)) {
            const QString src = QString::fromUtf8(fi.readAll());
            fi.close();
            const QRegularExpression def("^" + lbl + "::?", QRegularExpression::MultilineOption);
            if (def.match(src).hasMatch() && !rodarInc2pory(QStringList() << inc, nota)) {
                this->info->setText("Nao converti o .inc (nada foi gravado): " + nota);
                return;
            }
        }
    }

    // use_poryscript=0 devolve .inc: tenta o .pory irmao
    QStringList expanded;
    for (const QString &q : paths) {
        if (q.endsWith(".inc")) expanded << q.left(q.length() - 4) + ".pory";
        expanded << q;
    }

    // indice label -> arquivo (o primeiro arquivo da lista, o do mapa, tem prioridade)
    QHash<QString, QString> texts;
    QHash<QString, QString> where;
    QSet<QString> seenPaths;
    QRegularExpression head(QString("^[ \\t]*%1(?:\\([^)]*\\))?[ \\t]+([A-Za-z_][A-Za-z0-9_]*)\\s*\\{").arg(kBlockTypes),
                            QRegularExpression::MultilineOption);
    for (const QString &p : expanded) {
        if (p.isEmpty() || !p.endsWith(".pory") || seenPaths.contains(p)) continue;
        seenPaths.insert(p);
        QFile f(p);
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QString text = QString::fromUtf8(f.readAll());
        f.close();
        texts.insert(p, text);
        QRegularExpressionMatchIterator it = head.globalMatch(text);
        while (it.hasNext()) {
            const QString l = it.next().captured(1);
            if (!where.contains(l)) where.insert(l, p);
        }
    }

    // textos/scripts compartilhados (.inc de data/text e data/scripts): abrem como estao, sem conversao
    if (!paths.isEmpty()) {
        QDir root(QFileInfo(paths.first()).absolutePath());
        if (root.cdUp() && root.cdUp() && root.cdUp()) {
            const QRegularExpression lblLine("^([A-Za-z_][A-Za-z0-9_]*)::?[ \\t]*(?:@.*)?\\r?$",
                                             QRegularExpression::MultilineOption);
            const QStringList subs = QStringList() << "data/text" << "data/scripts";
            for (const QString &sub : subs) {
                QDirIterator di(root.absoluteFilePath(sub), QStringList() << "*.inc", QDir::Files,
                                QDirIterator::Subdirectories);
                while (di.hasNext()) {
                    const QString p = di.next();
                    if (seenPaths.contains(p)) continue;
                    seenPaths.insert(p);
                    QFile f(p);
                    if (!f.open(QIODevice::ReadOnly)) continue;
                    const QString text = QString::fromUtf8(f.readAll());
                    f.close();
                    texts.insert(p, text);
                    QRegularExpressionMatchIterator it = lblLine.globalMatch(text);
                    while (it.hasNext()) {
                        const QString l = it.next().captured(1);
                        if (!where.contains(l)) where.insert(l, p);
                    }
                }
            }
        }
    }

    if (!where.contains(lbl)) {
        this->info->setText(QString("'%1' nao encontrado em nenhum scripts.pory (o label pode existir so no .inc gerado; a edicao e so em .pory).").arg(lbl));
        return;
    }

    // busca em largura a partir do label clicado
    QStringList queue;
    QSet<QString> seen;
    queue << lbl;
    seen.insert(lbl);
    for (int qi = 0; qi < queue.size(); qi++) {
        const QString label = queue.at(qi);
        const QString path = where.value(label);
        const QString &text = texts[path];
        int s = 0, e = 0;
        if (!findBlock(text, label, s, e)) continue;
        QString block = text.mid(s, e - s);
        this->crlf[path] = text.contains("\r\n");
        block.replace("\r\n", "\n");
        this->segs.append({label, path, block});
        if (path.endsWith(".inc")) continue; // bloco compartilhado: nao segue referencias
        for (const QString &rel : collectRelated(block)) {
            if (queue.size() >= 80) break;
            if (seen.contains(rel) || !where.contains(rel)) continue;
            seen.insert(rel);
            queue << rel;
        }
    }

    this->shown = buildText();
    static_cast<ScriptEdit *>(this->edit)->setRoot(where.value(lbl));
    this->edit->setPlainText(this->shown);
    this->edit->setReadOnly(false);
    this->btnSave->setEnabled(true);
    this->info->setText(QString("%1  -  %2 bloco(s) relacionado(s)").arg(lbl).arg(this->segs.size() - 1));
    if (!nota.isEmpty()) this->info->setText(this->info->text() + "  |  " + nota);
}

bool ScriptPage::save() {
    if (this->segs.isEmpty()) return false;
    const QString cur = this->edit->toPlainText();

    // 1) separa os blocos pelas linhas marcadoras
    QRegularExpression mk("^//===== ([A-Za-z_][A-Za-z0-9_]*) \\| .* =====[ \\t]*$", QRegularExpression::MultilineOption);
    QList<QRegularExpressionMatch> ms;
    QRegularExpressionMatchIterator it = mk.globalMatch(cur);
    while (it.hasNext()) ms << it.next();

    QStringList labels;
    QStringList bodies;
    for (int i = 0; i < ms.size(); i++) {
        const int bs = ms.at(i).capturedEnd();
        const int be = (i + 1 < ms.size()) ? ms.at(i + 1).capturedStart() : cur.length();
        QString body = cur.mid(bs, be - bs);
        while (body.startsWith('\n') || body.startsWith('\r')) body.remove(0, 1);
        body.replace(QRegularExpression("\\s+$"), "");
        labels << ms.at(i).captured(1);
        bodies << body;
    }

    QStringList want;
    for (const Seg &s : this->segs) want << s.label;
    if (labels != want) {
        QMessageBox::warning(this, "Script", "As linhas '//===== Label | arquivo =====' foram apagadas, mudadas ou reordenadas; nada foi gravado.");
        return false;
    }

    // 2) cada corpo tem que ser exatamente um bloco com o mesmo label
    for (int i = 0; i < bodies.size(); i++) {
        int s = 0, e = 0;
        if (!findBlock(bodies.at(i), labels.at(i), s, e) || s != 0 || e != bodies.at(i).length()) {
            QMessageBox::warning(this, "Script", "Bloco '" + labels.at(i) + "' invalido (label mudou, chaves desbalanceadas ou texto fora do bloco); nada foi gravado.");
            return false;
        }
    }

    // 3) monta os textos novos na memoria; so grava se tudo der certo
    QHash<QString, QString> newTexts;
    QStringList changedLabels;
    for (int i = 0; i < bodies.size(); i++) {
        const Seg &sg = this->segs.at(i);
        if (bodies.at(i) == sg.text) continue;
        QString text;
        if (newTexts.contains(sg.path)) {
            text = newTexts.value(sg.path);
        } else {
            QFile f(sg.path);
            if (!f.open(QIODevice::ReadOnly)) {
                QMessageBox::warning(this, "Script", "Nao consegui ler " + sg.path + "; nada foi gravado.");
                return false;
            }
            text = QString::fromUtf8(f.readAll());
            f.close();
        }
        int s = 0, e = 0;
        if (!findBlock(text, sg.label, s, e)) {
            QMessageBox::warning(this, "Script", "O bloco de '" + sg.label + "' mudou no arquivo; nada foi gravado.");
            return false;
        }
        QString rep = bodies.at(i);
        if (this->crlf.value(sg.path)) rep.replace("\n", "\r\n");
        text.replace(s, e - s, rep);
        newTexts.insert(sg.path, text);
        changedLabels << sg.label;
    }

    if (newTexts.isEmpty()) {
        this->info->setText("Sem alteracoes para salvar.");
        return true;
    }

    // 4) backup numerado na pasta temporaria do sistema e gravacao
    QStringList backups;
    for (auto itn = newTexts.constBegin(); itn != newTexts.constEnd(); ++itn) {
        const QString base = QFileInfo(itn.key()).dir().dirName() + "_" + QFileInfo(itn.key()).fileName();
        int n = 1;
        while (QFile::exists(QString(QDir::tempPath() + "/scriptpage_backup%1_%2").arg(n).arg(base))) n++;
        const QString bk = QString(QDir::tempPath() + "/scriptpage_backup%1_%2").arg(n).arg(base);
        QFile::copy(itn.key(), bk);
        backups << bk;
        QFile out(itn.key());
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QMessageBox::warning(this, "Script", "Nao consegui gravar " + itn.key() + " (backup em " + bk + ").");
            return false;
        }
        out.write(itn.value().toUtf8());
        out.close();
    }

    for (int i = 0; i < this->segs.size(); i++)
        this->segs[i].text = bodies.at(i);
    this->shown = cur;
    this->info->setText(QString("Salvo: %1 bloco(s). Backup: %2").arg(changedLabels.size()).arg(backups.join(", ")));
    for (auto itn = newTexts.constBegin(); itn != newTexts.constEnd(); ++itn) {
        QString saida;
        if (itn.key().endsWith("/scripts.pory") && !rodarInc2pory(QStringList() << "--compilar" << itn.key(), saida))
            QMessageBox::warning(this, "Script", "Salvo no .pory, mas o .inc NAO foi atualizado:\n" + saida);
    }
    return true;
}

// ---- MainWindow: abre a pagina de script (chamado pelo botao Edit Script via invokeMethod)
#include <QTabBar>
#include <QShortcut>
#include <QPointer>
#include <QSignalBlocker>
#include <QBoxLayout>
#include <QStyle>

// Ultima pagina "normal" (mapa/eventos, trainers, items...) para a aba fixa voltar a ela.
static QPointer<QWidget> s_lastNonScriptPage;

static ScriptPage *scriptPageAt(QTabBar *bar, int i) {
    if (!bar || i < 0 || i >= bar->count())
        return nullptr;
    return qobject_cast<ScriptPage *>(qvariant_cast<QObject *>(bar->tabData(i)));
}

void MainWindow::initScriptTabs() {
    if (this->scriptTabs)
        return;
    const int pos = ui->verticalLayout_13->indexOf(ui->mainStackedWidget);
    if (pos < 0) {
        qWarning("scriptTabs: mainStackedWidget nao esta em verticalLayout_13");
        return;
    }
    QTabBar *bar = new QTabBar(ui->mainStackedWidget->parentWidget());
    this->scriptTabs = bar;
    bar->setObjectName("scriptTabs");
    bar->setTabsClosable(true);
    bar->setMovable(true);
    bar->setExpanding(false);
    bar->setElideMode(Qt::ElideRight);
    bar->setUsesScrollButtons(true);

    // aba fixa 0: Mapa / Eventos (sem botao de fechar)
    const int t0 = bar->addTab(QString::fromUtf8("Mapa / Eventos"));
    bar->setTabData(t0, QVariant::fromValue<QObject *>(static_cast<QObject *>(nullptr)));
    const auto side = static_cast<QTabBar::ButtonPosition>(
        bar->style()->styleHint(QStyle::SH_TabBar_CloseButtonPosition, nullptr, bar));
    bar->setTabButton(t0, side, nullptr);

    ui->verticalLayout_13->insertWidget(pos, bar);

    // clicar numa aba mostra a pagina dela
    connect(bar, &QTabBar::currentChanged, this, [this](int i) {
        if (i < 0)
            return;
        ScriptPage *p = scriptPageAt(this->scriptTabs, i);
        if (p) {
            this->scriptPage = p;
            ui->mainStackedWidget->setCurrentWidget(p);
        } else {
            QWidget *w = s_lastNonScriptPage ? s_lastNonScriptPage.data() : ui->mainStackedWidget->widget(0);
            ui->mainStackedWidget->setCurrentWidget(w);
        }
    });
    connect(bar, &QTabBar::tabCloseRequested, this, [this](int i) { closeScriptTab(i); });
    // a aba fixa nunca sai da posicao 0
    connect(bar, &QTabBar::tabMoved, this, [this](int, int) {
        for (int i = 0; i < this->scriptTabs->count(); ++i) {
            if (!scriptPageAt(this->scriptTabs, i)) {
                if (i != 0) {
                    QSignalBlocker block(this->scriptTabs);
                    this->scriptTabs->moveTab(i, 0);
                }
                break;
            }
        }
    });
    // qualquer troca de pagina feita por outro codigo mantem a faixa em sincronia
    connect(ui->mainStackedWidget, &QStackedWidget::currentChanged, this, [this](int) {
        QWidget *w = ui->mainStackedWidget->currentWidget();
        ScriptPage *p = qobject_cast<ScriptPage *>(w);
        int want = 0;
        if (p) {
            want = -1;
            for (int i = 1; i < this->scriptTabs->count(); ++i) {
                if (scriptPageAt(this->scriptTabs, i) == p) { want = i; break; }
            }
            this->scriptPage = p;
        } else if (w) {
            s_lastNonScriptPage = w;
        }
        if (want >= 0 && want != this->scriptTabs->currentIndex()) {
            QSignalBlocker block(this->scriptTabs);
            this->scriptTabs->setCurrentIndex(want);
        }
    });

    auto *scClose = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+W")), this);
    connect(scClose, &QShortcut::activated, this, [this]() {
        const int i = this->scriptTabs->currentIndex();
        if (i > 0)
            closeScriptTab(i);
    });
    auto *scNext = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Tab")), this);
    connect(scNext, &QShortcut::activated, this, [this]() {
        const int n = this->scriptTabs->count();
        if (n > 1)
            this->scriptTabs->setCurrentIndex((this->scriptTabs->currentIndex() + 1) % n);
    });
    auto *scPrev = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Tab")), this);
    connect(scPrev, &QShortcut::activated, this, [this]() {
        const int n = this->scriptTabs->count();
        if (n > 1)
            this->scriptTabs->setCurrentIndex((this->scriptTabs->currentIndex() + n - 1) % n);
    });
}

void MainWindow::closeScriptTab(int i) {
    ScriptPage *p = scriptPageAt(this->scriptTabs, i);
    if (!p)
        return;
    this->scriptTabs->setCurrentIndex(i); // mostra a aba antes de perguntar
    if (!p->confirmLeave())
        return;
    this->scriptPages.removeAll(p);
    int next;
    {
        QSignalBlocker block(this->scriptTabs);
        this->scriptTabs->removeTab(i);
        next = qMin(i, this->scriptTabs->count() - 1);
        this->scriptTabs->setCurrentIndex(next);
    }
    ui->mainStackedWidget->removeWidget(p);
    p->deleteLater();
    ScriptPage *np = scriptPageAt(this->scriptTabs, next);
    QWidget *target = np ? static_cast<QWidget *>(np)
                         : (s_lastNonScriptPage ? s_lastNonScriptPage.data() : ui->mainStackedWidget->widget(0));
    ui->mainStackedWidget->setCurrentWidget(target);
    this->scriptPage = np;
}

bool MainWindow::confirmCloseScripts() {
    if (!this->scriptTabs)
        return true;
    for (int i = 1; i < this->scriptTabs->count(); ++i) {
        ScriptPage *p = scriptPageAt(this->scriptTabs, i);
        if (!p)
            continue;
        this->scriptTabs->setCurrentIndex(i);
        if (!p->confirmLeave())
            return false;
    }
    return true;
}

void MainWindow::showScriptPage(const QString &label) {
    if (!this->editor || !this->editor->map || !this->editor->project)
        return;
    initScriptTabs();
    if (!this->scriptTabs)
        return;
    QWidget *cur = ui->mainStackedWidget->currentWidget();
    if (cur && !qobject_cast<ScriptPage *>(cur))
        s_lastNonScriptPage = cur;

    // label ja aberto: so ativa a aba
    for (int i = 1; i < this->scriptTabs->count(); ++i) {
        ScriptPage *p = scriptPageAt(this->scriptTabs, i);
        if (p && p->property("scriptLabel").toString() == label) {
            this->scriptTabs->setCurrentIndex(i);
            ui->mainStackedWidget->setCurrentWidget(p);
            return;
        }
    }

    ScriptPage *page = new ScriptPage;
    page->setProperty("scriptLabel", label);
    ui->mainStackedWidget->addWidget(page);
    this->scriptPages.append(page);
    connect(page, &ScriptPage::backClicked, this, [this]() {
        this->scriptTabs->setCurrentIndex(0); // volta para Mapa / Eventos sem fechar o script
    });
    QStringList paths;
    paths << this->editor->map->getScriptsFilepath();
    paths << this->editor->project->getAllEventScriptsFilepaths();
    page->openLabel(label, paths);

    const int ti = this->scriptTabs->addTab(label);
    this->scriptTabs->setTabData(ti, QVariant::fromValue<QObject *>(static_cast<QObject *>(page)));
    this->scriptTabs->setTabToolTip(ti, label);
    this->scriptTabs->setCurrentIndex(ti);
    ui->mainStackedWidget->setCurrentWidget(page);
}
