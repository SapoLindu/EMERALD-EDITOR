#include "trainerspage.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QTreeView>
#include <QFileInfo>
#include <QTimer>
#include <QShortcut>
#include <QSignalBlocker>
#include <QMessageBox>
#include "traineraitab.h"
#include "trainerimagetab.h"
#include "maplistmodels.h"
#include "maplisttoolbar.h"
#include "filterchildrenproxymodel.h"
#include "log.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QApplication>
#include <QFontDatabase>
#include <QListWidget>
#include <QMessageBox>
#include <QClipboard>
#include <QGuiApplication>
#include <QIntValidator>
#include <QListView>
#include <QMouseEvent>
#include <QStringListModel>
#include <functional>
#include <utility>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QTabWidget>
#include <QApplication>
#include <QGroupBox>
#include <QScrollArea>
#include <QTextCodec>
#include <QDirIterator>
#include <QFileInfo>
#include <QDateTime>
#include <QSet>
#include <QHash>
#include <QPair>
#include <QVector>
#include <QAudioOutput>
#include <QAudioFormat>
#include <QAudioDeviceInfo>
#include <QDirIterator>
#include <QCoreApplication>
#include <QIODevice>
#include <QVector>
#include <QHash>
#include <algorithm>
#include <cmath>
#include <QCompleter>
#include <QGroupBox>
#include <QSlider>
#include <QListWidget>
#include <QToolButton>
#include <QScrollArea>
#include <QLineEdit>
#include <QStringListModel>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QRegularExpression>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QComboBox>
#include <QPushButton>
#include <QFileDialog>
#include <QFile>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QGuiApplication>
#include <QClipboard>
#include <QRegularExpression>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

const int SearchRole = Qt::UserRole + 10; // texto usado pela pesquisa (id, nome, classe, arquivo)
const char *const kDiffNames[3]  = {"Easy", "Normal", "Hard"};
const char *const kDiffLabels[3] = {"Fácil", "Médio", "Difícil"};
struct GenLock {
    int &r;
    explicit GenLock(int &x) : r(x) { ++r; }
    ~GenLock() { --r; }
};

// O MapTree do Porymap trata Delete/remocao de mapas. Aqui isso nao se aplica.
class TrainerTree : public MapTree {
public:
    explicit TrainerTree(QWidget *parent) : MapTree(parent) {}
protected:
    void keyPressEvent(QKeyEvent *event) override { QTreeView::keyPressEvent(event); }
};

QLabel *boldLabel(const QString &text) {
    auto *l = new QLabel(text);
    QFont f = l->font();
    f.setBold(true);
    l->setFont(f);
    return l;
}

// Seleciona o valor no combo (sem diferenciar maiusculas); se nao existir, adiciona.
void setComboValue(QComboBox *c, const QString &v) {
    int i = c->findText(v, Qt::MatchFixedString);
    if (i < 0) {
        c->addItem(v);
        i = c->count() - 1;
    }
    c->setCurrentIndex(i);
}

// Combo editavel com pesquisa por "contem".
QComboBox *makeChoiceCombo() {
    auto *c = new QComboBox;
    c->setEditable(true);
    c->setInsertPolicy(QComboBox::NoInsert);
    c->setMaxVisibleItems(20);
    c->completer()->setFilterMode(Qt::MatchContains);
    c->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    c->completer()->setCompletionMode(QCompleter::PopupCompletion);
    return c;
}

void fillChoices(QComboBox *c, const QStringList &items) {
    const QSignalBlocker b(c);
    c->clear();
    c->addItem(QString());
    c->addItems(items);
}

// Seleciona o valor se estiver na lista; se nao, so escreve o texto (sem adicionar a lista).
void setEditableValue(QComboBox *c, const QString &v) {
    const QSignalBlocker b(c);
    const int i = v.isEmpty() ? 0 : c->findText(v, Qt::MatchFixedString);
    if (i >= 0) {
        c->setCurrentIndex(i);
    } else {
        c->setCurrentIndex(-1);
        c->setEditText(v);
    }
}

// "Black Belt Frlg" e "BLACK_BELT_FRLG" viram a mesma chave
QString classKey(const QString &c) {
    static const QRegularExpression rx(QStringLiteral("[^A-Z0-9]+"));
    QString k = c.trimmed().toUpper();
    k.replace(rx, QStringLiteral("_"));
    return k;
}

// ================= aba Time =================
const char *const kTypes[] = {"Normal", "Fighting", "Flying", "Poison", "Ground", "Rock", "Bug", "Ghost", "Steel", "Fire",
                              "Water", "Grass", "Electric", "Psychic", "Ice", "Dragon", "Dark", "Fairy", "Stellar"};

// Combo editavel que usa uma lista compartilhada (nao copia milhares de itens por campo)
QComboBox *makeModelCombo(QStringListModel *model) {
    auto *c = new QComboBox;
    c->setEditable(true);
    c->setInsertPolicy(QComboBox::NoInsert);
    c->setModel(model);
    c->setMaxVisibleItems(20);
    c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    c->setMinimumContentsLength(1);
    c->setMinimumWidth(40);
    c->view()->setMinimumWidth(240); // a lista aberta continua larga
    if (auto *lv = qobject_cast<QListView *>(c->view()))
        lv->setUniformItemSizes(true);
    c->completer()->setFilterMode(Qt::MatchContains);
    c->completer()->setCaseSensitivity(Qt::CaseInsensitive);
    c->completer()->setCompletionMode(QCompleter::PopupCompletion);
    return c;
}

QLineEdit *numEdit(int lo, int hi, const QString &placeholder) {
    auto *e = new QLineEdit;
    e->setValidator(new QIntValidator(lo, hi, e));
    e->setPlaceholderText(placeholder);
    e->setMinimumWidth(28);
    return e;
}

QString statSum(const QMap<QString, int> &d, const QString &label) {
    QStringList a;
    for (const QString &k : TrainerParty::statNames()) {
        if (d.contains(k)) a << QStringLiteral("%1 %2").arg(d.value(k)).arg(k);
    }
    return a.isEmpty() ? label : label + QStringLiteral(" (") + a.join(QStringLiteral(" / ")) + QLatin1Char(')');
}

// Secao recolhivel (como o <details> do Python), comeca fechada
class Section : public QWidget {
public:
    explicit Section(QWidget *content) : body(content) {
        auto *l = new QVBoxLayout(this);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(2);
        btn = new QToolButton;
        btn->setCheckable(true);
        btn->setAutoRaise(true);
        btn->setArrowType(Qt::RightArrow);
        btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        btn->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        l->addWidget(btn);
        l->addWidget(body);
        body->setVisible(false);
        connect(btn, &QToolButton::toggled, this, [this](bool on) {
            body->setVisible(on);
            btn->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
        });
    }
    void setTitle(const QString &t) {
        full = t;
        btn->setToolTip(t);
        refresh();
    }
    void refresh() {
        btn->ensurePolished();
        btn->setText(btn->fontMetrics().elidedText(full, Qt::ElideRight, qMax(40, width() - 36)));
    }

protected:
    void resizeEvent(QResizeEvent *e) override {
        QWidget::resizeEvent(e);
        refresh();
    }

private:
    QString full;
    QWidget *body = nullptr;
    QToolButton *btn = nullptr;
};

struct MonChoices {
    QStringListModel *species = nullptr;
    QStringListModel *items = nullptr;
    QStringListModel *abilities = nullptr;
    QStringListModel *natures = nullptr;
    QStringListModel *balls = nullptr;
    QStringListModel *moves = nullptr;
    QStringListModel *types = nullptr;
    const QSet<QString> *speciesSet = nullptr;
    std::function<QPixmap(const QString &)> pic;
};

class MonCard : public QFrame {
public:
    std::function<void(int, const PartyMon &)> changed;
    std::function<void(int, int)> moveBy;
    std::function<void(int)> copyMon;
    std::function<void(int)> pasteAfter;
    std::function<void(int)> removeMon;
    std::function<void(int, bool)> openChanged;

    MonCard(int index, int total, const PartyMon &mon, const MonChoices &ch, bool open, bool canPaste)
        : idx(index), m(mon), c(ch) {
        setFrameShape(QFrame::StyledPanel);
        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(6, 4, 6, 6);

        header = new QWidget;
        auto *head = new QHBoxLayout(header);
        head->setContentsMargins(0, 0, 0, 0);
        arrow = new QToolButton;
        arrow->setAutoRaise(true);
        smallPic = new QLabel;
        smallPic->setFixedSize(32, 32);
        smallPic->setAlignment(Qt::AlignCenter);
        title = new QLabel;
        title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        QFont f = title->font();
        f.setBold(true);
        title->setFont(f);
        head->addWidget(arrow);
        head->addWidget(smallPic);
        head->addWidget(title, 1);
        auto btn = [head](const QString &text, const QString &tip) {
            auto *b = new QToolButton;
            b->setText(text);
            b->setToolTip(tip);
            head->addWidget(b);
            return b;
        };
        QToolButton *up = btn(QString::fromUtf8("↑"), QString::fromUtf8("Subir na party"));
        QToolButton *down = btn(QString::fromUtf8("↓"), QString::fromUtf8("Descer na party"));
        QToolButton *cp = btn(QString::fromUtf8("Copiar"),
                              QString::fromUtf8("Copia este Pokémon para a área de transferência (texto do .party / Showdown)"));
        pasteBtn = btn(QString::fromUtf8("Colar"), QString::fromUtf8("Cola o Pokémon copiado logo abaixo deste"));
        QToolButton *del = btn(QString::fromUtf8("✕"), QString::fromUtf8("Apagar este Pokémon"));
        del->setStyleSheet(QStringLiteral("color:#c33;"));
        up->setEnabled(index > 0);
        down->setEnabled(index < total - 1);
        pasteBtn->setVisible(canPaste);
        root->addWidget(header);

        body = new QWidget;
        root->addWidget(body);
        buildBody();
        loadValues();
        connectFields();
        setOpen(open, false);

        connect(arrow, &QToolButton::clicked, this, [this]() { setOpen(!body->isVisible(), true); });
        connect(up, &QToolButton::clicked, this, [this]() { if (moveBy) moveBy(idx, -1); });
        connect(down, &QToolButton::clicked, this, [this]() { if (moveBy) moveBy(idx, 1); });
        connect(cp, &QToolButton::clicked, this, [this]() { if (copyMon) copyMon(idx); });
        connect(pasteBtn, &QToolButton::clicked, this, [this]() { if (pasteAfter) pasteAfter(idx); });
        connect(del, &QToolButton::clicked, this, [this]() { if (removeMon) removeMon(idx); });
    }

    void setPasteVisible(bool on) { pasteBtn->setVisible(on); }

protected:
    void resizeEvent(QResizeEvent *e) override {
        QFrame::resizeEvent(e);
        applyWidth(width());
    }

    void mousePressEvent(QMouseEvent *e) override {
        if (header->geometry().contains(e->pos())) // clicar no titulo abre/fecha
            setOpen(!body->isVisible(), true);
        QFrame::mousePressEvent(e);
    }

private:
    static QWidget *cell(const QString &label, QWidget *field) {
        auto *w = new QWidget;
        auto *l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(1);
        l->addWidget(boldLabel(label));
        l->addWidget(field);
        return w;
    }

    static void place(QGridLayout *g, const QList<QWidget *> &cells, int cols) {
        for (int i = 0; i < cells.size(); i++) {
            g->removeWidget(cells.at(i));
            g->addWidget(cells.at(i), i / cols, i % cols);
        }
        for (int c = 0; c < 6; c++) g->setColumnStretch(c, c < cols ? 1 : 0);
    }

    // 3 = larga, 2 = media, 1 = estreita, 0 = muito estreita
    void applyWidth(int w) {
        const int now = w >= 640 ? 3 : w >= 460 ? 2 : w >= 340 ? 1 : 0;
        if (now == mode) return;
        mode = now;
        setStyleSheet(now == 3 ? QString()
                               : QStringLiteral("QWidget { font-size: %1px; }").arg(now == 2 ? 11 : 10));
        bigPic->setVisible(now >= 2);
        bigPic->setFixedSize(now == 3 ? 64 : 48, now == 3 ? 64 : 48);
        smallPic->setFixedSize(now == 3 ? 32 : 24, now == 3 ? 32 : 24);
        place(fieldsGrid, fieldCells, now == 3 ? 3 : now >= 1 ? 2 : 1);
        place(mechGrid, mechCells, now >= 2 ? 3 : 1);
        place(ivGrid, ivCells, now >= 2 ? 6 : 3);
        place(evGrid, evCells, now >= 2 ? 6 : 3);
        place(movesGrid, moveCells, now >= 1 ? 2 : 1);
        updatePics();
        refreshTitles();
    }

    void buildBody() {
        auto *v = new QVBoxLayout(body);
        v->setContentsMargins(0, 0, 0, 0);

        auto *top = new QHBoxLayout;
        bigPic = new QLabel;
        bigPic->setFixedSize(64, 64);
        bigPic->setAlignment(Qt::AlignCenter);
        top->addWidget(bigPic, 0, Qt::AlignTop);
        auto *g = new QGridLayout;
        species = makeModelCombo(c.species);
        nick = new QLineEdit;
        gender = new QComboBox;
        gender->addItems({QString(), QStringLiteral("M"), QStringLiteral("F")});
        level = numEdit(1, 100, QString());
        item = makeModelCombo(c.items);
        ability = makeModelCombo(c.abilities);
        nature = makeModelCombo(c.natures);
        ball = makeModelCombo(c.balls);
        happiness = numEdit(0, 255, QStringLiteral("0 a 255"));
        shiny = new QComboBox;
        shiny->addItems({QString(), QStringLiteral("Yes"), QStringLiteral("No")});
        struct F { const char *label; QWidget *w; };
        const F fields[] = {{"Species", species}, {"Nickname", nick}, {"Gender", gender}, {"Level", level},
                            {"Item", item},       {"Ability", ability}, {"Nature", nature}, {"Ball", ball},
                            {"Happiness", happiness}, {"Shiny", shiny}};
        for (int i = 0; i < 10; i++) {
            fieldCells << cell(QString::fromLatin1(fields[i].label), fields[i].w);
        }
        fieldsGrid = g;
        top->addLayout(g, 1);
        v->addLayout(top);

        // mecanicas especiais
        auto *mech = new QWidget;
        auto *mg = new QGridLayout(mech);
        mg->setContentsMargins(16, 0, 0, 0);
        tera = makeModelCombo(c.types);
        dynamax = numEdit(0, 10, QStringLiteral("0 a 10"));
        gmax = new QComboBox;
        gmax->addItems({QString(), QStringLiteral("Yes"), QStringLiteral("No")});
        gmax->setToolTip(QString::fromUtf8("Yes só tem efeito se a espécie tiver forma Gigantamax."));
        gmaxWarn = new QLabel;
        gmaxWarn->setWordWrap(true);
        gmaxWarn->setStyleSheet(QStringLiteral("color:#c33;"));
        mechCells << cell(QStringLiteral("Tera Type"), tera) << cell(QStringLiteral("Dynamax Level"), dynamax)
                  << cell(QStringLiteral("Gigantamax"), gmax);
        mg->addWidget(gmaxWarn, 9, 0, 1, 3);
        mechGrid = mg;
        mechSec = new Section(mech);
        v->addWidget(mechSec);

        // IVs
        auto *ivw = new QWidget;
        auto *il = new QVBoxLayout(ivw);
        il->setContentsMargins(16, 0, 0, 0);
        il->addWidget(new QLabel(QString::fromUtf8("IVs (vazio = padrão 31)")));
        auto *ir = new QGridLayout;
        for (int i = 0; i < 6; i++) {
            ivEd[i] = numEdit(0, 31, TrainerParty::statNames().at(i));
            ivCells << ivEd[i];
        }
        il->addLayout(ir);
        ivGrid = ir;
        ivSec = new Section(ivw);
        v->addWidget(ivSec);

        // EVs
        auto *evw = new QWidget;
        auto *el = new QVBoxLayout(evw);
        el->setContentsMargins(16, 0, 0, 0);
        evTotal = new QLabel;
        el->addWidget(evTotal);
        auto *er = new QGridLayout;
        for (int i = 0; i < 6; i++) {
            evEd[i] = numEdit(0, 252, TrainerParty::statNames().at(i));
            evCells << evEd[i];
        }
        el->addLayout(er);
        evGrid = er;
        evSec = new Section(evw);
        v->addWidget(evSec);

        // moves
        auto *mw = new QWidget;
        auto *mgl = new QGridLayout(mw);
        mgl->setContentsMargins(16, 0, 0, 0);
        for (int j = 0; j < 4; j++) {
            moveCb[j] = makeModelCombo(c.moves);
            moveCb[j]->lineEdit()->setPlaceholderText(QStringLiteral("move %1").arg(j + 1));
            moveCells << moveCb[j];
        }
        movesSec = new Section(mw);
        movesGrid = mgl;
        v->addWidget(movesSec);

        extraInfo = new QLabel;
        extraInfo->setWordWrap(true);
        v->addWidget(extraInfo);
        applyWidth(1000);
    }

    void loadValues() {
        setEditableValue(species, m.species);
        nick->setText(m.nick);
        setComboValue(gender, m.gender);
        level->setText(m.level);
        setEditableValue(item, m.item);
        setEditableValue(ability, m.ability);
        setEditableValue(nature, m.nature);
        setEditableValue(ball, m.ball);
        happiness->setText(m.happiness);
        setComboValue(shiny, m.shiny);
        setEditableValue(tera, m.tera);
        dynamax->setText(m.dynamax);
        setComboValue(gmax, m.gmax);
        for (int i = 0; i < 6; i++) {
            const QString k = TrainerParty::statNames().at(i);
            ivEd[i]->setText(m.ivs.contains(k) ? QString::number(m.ivs.value(k)) : QString());
            evEd[i]->setText(m.evs.contains(k) ? QString::number(m.evs.value(k)) : QString());
        }
        for (int j = 0; j < 4; j++)
            setEditableValue(moveCb[j], j < m.moves.size() ? m.moves.at(j) : QString());
        if (m.moves.size() > 4)
            extraInfo->setText(QString::fromUtf8("Este Pokémon tem %1 golpes; só os 4 primeiros aparecem (os outros são mantidos).")
                                   .arg(m.moves.size()));
        if (!m.extra.isEmpty())
            extraInfo->setText(extraInfo->text() + (extraInfo->text().isEmpty() ? QString() : QStringLiteral("\n"))
                               + QString::fromUtf8("%1 linha(s) não reconhecida(s), preservadas: %2")
                                     .arg(m.extra.size()).arg(m.extra.join(QStringLiteral(" | "))));
        extraInfo->setVisible(!extraInfo->text().isEmpty());
        updatePics();
        updateGmaxWarn();
        refreshTitles();
    }

    void connectFields() {
        connect(species, &QComboBox::currentTextChanged, this, [this](const QString &t) {
            m.species = t.trimmed();
            updatePics();
            updateGmaxWarn();
            emitChanged();
        });
        connect(nick, &QLineEdit::textEdited, this, [this](const QString &t) { m.nick = t; emitChanged(); });
        connect(gender, &QComboBox::currentTextChanged, this, [this](const QString &t) { m.gender = t; emitChanged(); });
        connect(level, &QLineEdit::textEdited, this, [this](const QString &t) { m.level = t.trimmed(); emitChanged(); });
        connect(item, &QComboBox::currentTextChanged, this, [this](const QString &t) { m.item = t.trimmed(); emitChanged(); });
        connect(ability, &QComboBox::currentTextChanged, this, [this](const QString &t) { m.ability = t.trimmed(); emitChanged(); });
        connect(nature, &QComboBox::currentTextChanged, this, [this](const QString &t) { m.nature = t.trimmed(); emitChanged(); });
        connect(ball, &QComboBox::currentTextChanged, this, [this](const QString &t) { m.ball = t.trimmed(); emitChanged(); });
        connect(happiness, &QLineEdit::textEdited, this, [this](const QString &t) { m.happiness = t.trimmed(); emitChanged(); });
        connect(shiny, &QComboBox::currentTextChanged, this, [this](const QString &t) { m.shiny = t; emitChanged(); });
        connect(tera, &QComboBox::currentTextChanged, this, [this](const QString &t) { m.tera = t.trimmed(); emitChanged(); });
        connect(dynamax, &QLineEdit::textEdited, this, [this](const QString &t) { m.dynamax = t.trimmed(); emitChanged(); });
        connect(gmax, &QComboBox::currentTextChanged, this, [this](const QString &t) {
            m.gmax = t;
            updateGmaxWarn();
            emitChanged();
        });
        for (int i = 0; i < 6; i++) {
            connect(ivEd[i], &QLineEdit::textEdited, this, [this, i](const QString &t) {
                const QString k = TrainerParty::statNames().at(i);
                if (t.trimmed().isEmpty()) m.ivs.remove(k);
                else m.ivs.insert(k, qMin(31, t.toInt()));
                emitChanged();
            });
            connect(evEd[i], &QLineEdit::textEdited, this, [this, i](const QString &t) { onEvEdited(i, t); });
        }
        for (int j = 0; j < 4; j++) {
            connect(moveCb[j], &QComboBox::currentTextChanged, this, [this, j](const QString &t) {
                while (m.moves.size() <= j) m.moves << QString();
                m.moves[j] = t.trimmed();
                emitChanged();
            });
        }
    }

    // Nao deixa passar de 252 por stat nem de 510 no total
    void onEvEdited(int i, const QString &t) {
        const QString k = TrainerParty::statNames().at(i);
        if (t.trimmed().isEmpty()) {
            m.evs.remove(k);
        } else {
            int v = t.toInt();
            int others = 0;
            for (auto it = m.evs.constBegin(); it != m.evs.constEnd(); ++it) {
                if (it.key() != k) others += it.value();
            }
            const int maxHere = qMax(0, qMin(252, 510 - others));
            if (v > maxHere) {
                v = maxHere;
                const QSignalBlocker b(evEd[i]);
                evEd[i]->setText(QString::number(v));
            }
            m.evs.insert(k, v);
        }
        emitChanged();
    }

    void setOpen(bool on, bool notify) {
        body->setVisible(on);
        arrow->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
        if (notify && openChanged) openChanged(idx, on);
    }

    void updatePics() {
        const QPixmap pm = c.pic ? c.pic(m.species) : QPixmap();
        if (pm.isNull()) {
            bigPic->setPixmap(QPixmap());
            smallPic->setPixmap(QPixmap());
        } else {
            bigPic->setPixmap(pm.scaled(bigPic->width(), bigPic->height(), Qt::KeepAspectRatio, Qt::FastTransformation));
            smallPic->setPixmap(pm.scaled(smallPic->width(), smallPic->height(), Qt::KeepAspectRatio, Qt::FastTransformation));
        }
    }

    void updateGmaxWarn() {
        QString w;
        if (m.gmax.compare(QLatin1String("Yes"), Qt::CaseInsensitive) == 0 && c.speciesSet && !c.speciesSet->isEmpty()) {
            const QString sc = TrainerParty::speciesConst(m.species);
            bool has = false;
            for (const QString &s : *c.speciesSet) {
                if (s.endsWith(QLatin1String("_GMAX")) && (s == sc + QStringLiteral("_GMAX") || s.startsWith(sc + QLatin1Char('_')))) {
                    has = true;
                    break;
                }
            }
            if (!sc.isEmpty() && !has)
                w = QString::fromUtf8("%1 não tem forma Gigantamax (nenhum %1_..._GMAX no projeto): Yes não muda nada.").arg(sc);
        }
        gmaxWarn->setText(w);
        gmaxWarn->setVisible(!w.isEmpty());
    }

    void refreshTitles() {
        title->setText(QStringLiteral("#%1 %2%3")
                           .arg(idx + 1)
                           .arg(m.species.isEmpty() ? QStringLiteral("?")
                                : mode < 3 && m.species.startsWith(QLatin1String("SPECIES_")) ? m.species.mid(8)
                                                                                             : m.species)
                           .arg(m.level.isEmpty() ? QString() : QStringLiteral(" Lv") + m.level));
        QStringList mech;
        if (!m.tera.isEmpty()) mech << m.tera;
        if (!m.dynamax.isEmpty()) mech << QStringLiteral("Dyn ") + m.dynamax;
        if (m.gmax.compare(QLatin1String("Yes"), Qt::CaseInsensitive) == 0) mech << QStringLiteral("Gmax");
        mechSec->setTitle(QString::fromUtf8("Mecânicas especiais (Tera, Dynamax, Gigantamax)")
                          + (mech.isEmpty() ? QString() : QStringLiteral(" - ") + mech.join(QStringLiteral(", "))));
        ivSec->setTitle(statSum(m.ivs, QStringLiteral("IVs")));
        int total = 0;
        for (int v : m.evs) total += v;
        evSec->setTitle(statSum(m.evs, QStringLiteral("EVs")) + QStringLiteral("  [%1/510]").arg(total));
        evTotal->setText(QString::fromUtf8("Total: %1 / 510 (máx. 252 por stat)").arg(total));
        evTotal->setStyleSheet(total > 510 ? QStringLiteral("color:#c33;") : QString());
        QStringList mv;
        for (const QString &s : m.moves) {
            if (!s.trimmed().isEmpty()) mv << s.trimmed();
        }
        movesSec->setTitle(QStringLiteral("Moves (%1)").arg(mv.size())
                           + (mv.isEmpty() ? QString() : QStringLiteral(": ") + mv.join(QStringLiteral(", "))));
    }

    void emitChanged() {
        refreshTitles();
        if (changed) changed(idx, m);
    }

    int mode = -1;
    QGridLayout *fieldsGrid = nullptr, *mechGrid = nullptr, *ivGrid = nullptr, *evGrid = nullptr, *movesGrid = nullptr;
    QList<QWidget *> fieldCells, mechCells, ivCells, evCells, moveCells;
    int idx;
    PartyMon m;
    MonChoices c;
    QWidget *header = nullptr;
    QWidget *body = nullptr;
    QToolButton *arrow = nullptr;
    QToolButton *pasteBtn = nullptr;
    QLabel *smallPic = nullptr;
    QLabel *title = nullptr;
    QLabel *bigPic = nullptr;
    QLabel *gmaxWarn = nullptr;
    QLabel *evTotal = nullptr;
    QLabel *extraInfo = nullptr;
    QComboBox *species = nullptr;
    QComboBox *gender = nullptr;
    QComboBox *item = nullptr;
    QComboBox *ability = nullptr;
    QComboBox *nature = nullptr;
    QComboBox *ball = nullptr;
    QComboBox *shiny = nullptr;
    QComboBox *tera = nullptr;
    QComboBox *gmax = nullptr;
    QComboBox *moveCb[4] = {nullptr, nullptr, nullptr, nullptr};
    QLineEdit *nick = nullptr;
    QLineEdit *level = nullptr;
    QLineEdit *happiness = nullptr;
    QLineEdit *dynamax = nullptr;
    QLineEdit *ivEd[6] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    QLineEdit *evEd[6] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    Section *mechSec = nullptr;
    Section *ivSec = nullptr;
    Section *evSec = nullptr;
    Section *movesSec = nullptr;
};

} // namespace

TrainersPage::TrainersPage(QWidget *parent) : QWidget(parent) {
    // ---- lista (reaproveita MapTree + FilterChildrenProxyModel + MapListToolBar do Porymap) ----
    model = new QStandardItemModel(this);
    proxy = new FilterChildrenProxyModel(this);
    proxy->setSourceModel(model);
    proxy->setFilterRole(SearchRole);
    proxy->sort(0, Qt::AscendingOrder);

    toolbar = new MapListToolBar(this);
    tree = new TrainerTree(this);
    tree->setModel(proxy);
    tree->setHeaderHidden(true);
    tree->setUniformRowHeights(true);
    toolbar->setList(tree);
    toolbar->setEditsAllowedButtonVisible(false);
    tree->setSelectionMode(QAbstractItemView::SingleSelection); // setList desliga a selecao
    const char *hideNames[] = {"button_AddFolder", "button_ToggleEmptyFolders"};
    for (const char *n : hideNames) {
        if (auto *b = toolbar->findChild<QToolButton *>(QString::fromLatin1(n)))
            b->setVisible(false);
    }

    auto *left = new QWidget(this);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->addWidget(toolbar);
    leftLayout->addWidget(tree);
    left->setMinimumWidth(285);
    left->setMaximumWidth(420);

    // ---- topo: voltar, titulo, recarregar ----
    backButton = new QPushButton(QString::fromUtf8("← Início (Ctrl+G)"));
    reloadButton = new QPushButton(QString::fromUtf8("Recarregar"));
    titleLabel = new QLabel;
    QFont tf = titleLabel->font();
    tf.setPointSize(13);
    tf.setBold(true);
    titleLabel->setFont(tf);
    titleLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto *top = new QHBoxLayout;
    top->addWidget(backButton);
    top->addWidget(titleLabel, 1);
    top->addWidget(reloadButton);

    // ---- dificuldades: caixinha = bloco existe; botao = qual time mostrar ----
    auto *diffRow = new QHBoxLayout;
    diffGroup = new QButtonGroup(this);
    diffGroup->setExclusive(true);
    for (int i = 0; i < 3; i++) {
        diffCheck[i] = new QCheckBox;
        diffCheck[i]->setEnabled(false); // habilitado em showTrainer (Facil/Dificil); Medio fica travado
        connect(diffCheck[i], &QCheckBox::clicked, this, [this, i](bool on) { onDiffToggled(i, on); });
        diffCheck[i]->setToolTip(QString::fromUtf8("Marcada = o trainer tem bloco desta dificuldade."));
        diffButton[i] = new QToolButton;
        diffButton[i]->setText(QString::fromUtf8(kDiffLabels[i]));
        diffButton[i]->setCheckable(true);
        diffButton[i]->setToolTip(QString::fromUtf8("Mostrar o time desta dificuldade na aba Time."));
        diffGroup->addButton(diffButton[i], i);
        connect(diffButton[i], &QToolButton::clicked, this, [this]() { showTeam(); });
        diffRow->addWidget(diffCheck[i]);
        diffRow->addWidget(diffButton[i]);
        diffRow->addSpacing(10);
    }
    auto *diffHint = new QLabel(QString::fromUtf8(
        "desmarcada (ou sem Pokémon) = usa o time Médio; Items/AI/Party Size vazios herdam do Médio"));
    diffHint->setWordWrap(true);
    diffRow->addWidget(diffHint, 1);

    // ---- abas ----
    tabs = new QTabWidget;
    auto *generalScroll = new QScrollArea;
    generalScroll->setWidgetResizable(true);
    generalScroll->setFrameShape(QFrame::NoFrame);
    generalScroll->setWidget(buildGeneralTab());
    tabs->addTab(generalScroll, QString::fromUtf8("Geral"));

    tabs->addTab(buildTeamTab(), QString::fromUtf8("Time"));

    const char *const later[] = {"Variações", "IA", "Música", "Falas", "Imagens", "Import/Export"};
    for (const char *t : later) {
        auto *ph = new QLabel(QString::fromUtf8("Em breve."));
        ph->setAlignment(Qt::AlignCenter);
        const int idx = tabs->addTab(ph, QString::fromUtf8(t));
        tabs->setTabEnabled(idx, false);
    }

    // aba Imagens no lugar do espaco reservado
    imageTab = new TrainerImageTab;
    imageTab->projectDirFn = [this]() { return projectDir; };
    imageTab->trainerFn = [this]() { return currentId; };
    imageTab->doneFn = [this](const QString &name, bool use) {
        TrainerParty::clearCaches();
        monPicCache.clear();
        if (picCombo->findText(name) < 0) picCombo->addItem(name);
        auto it = entries.find(currentId);
        if (!use || it == entries.end()) return;
        const QString value = TrainerParty::constTitle(name.toUpper());
        for (auto b = it->blocks.begin(); b != it->blocks.end(); ++b) {
            bool found = false;
            for (auto &kv : b->header) {
                if (kv.first.compare(QLatin1String("Pic"), Qt::CaseInsensitive) == 0) {
                    kv.second = value;
                    found = true;
                }
            }
            if (!found && b.key() == QLatin1String("Normal"))
                b->header.append(qMakePair(QStringLiteral("Pic"), value));
        }
        picCombo->setCurrentText(name);
        updatePreview(name, true);
    };
    for (int i = 0; i < tabs->count(); i++) {
        if (tabs->tabText(i) != QStringLiteral("Imagens")) continue;
        QWidget *old = tabs->widget(i);
        tabs->removeTab(i);
        old->deleteLater();
        tabs->insertTab(i, imageTab, QStringLiteral("Imagens"));
        break;
    }

    // aba IA no lugar do espaco reservado
    aiTab = new TrainerAiTab;
    aiTab->projectDirFn = [this]() { return projectDir; };
    aiTab->trainerFn = [this]() { return currentId; };
    aiTab->difficultyFn = [this]() { return selectedDifficulty(); };
    aiTab->blockFn = [this](const QString &diff) -> PartyBlock * {
        auto it = entries.find(currentId);
        if (currentId.isEmpty() || it == entries.end()) return nullptr;
        auto b = it->blocks.find(diff);
        return b == it->blocks.end() ? nullptr : &b.value();
    };
    int aiAt = -1;
    for (int i = 0; i < tabs->count(); i++) {
        if (tabs->tabText(i) == QStringLiteral("IA")) aiAt = i;
    }
    if (aiAt >= 0) {
        QWidget *old = tabs->widget(aiAt);
        tabs->removeTab(aiAt);
        old->deleteLater();
        tabs->insertTab(aiAt, aiTab, QStringLiteral("IA"));
    } else {
        tabs->addTab(aiTab, QStringLiteral("IA"));
    }

    // aba Import/Export no lugar do espaco reservado
    for (int i = 0; i < tabs->count(); i++) {
        if (tabs->tabText(i) != QStringLiteral("Import/Export")) continue;
        QWidget *old = tabs->widget(i);
        tabs->removeTab(i);
        old->deleteLater();
        tabs->insertTab(i, buildIoTab(), QStringLiteral("Import/Export"));
        break;
    }

    // aba Variacoes no lugar do espaco reservado
    for (int i = 0; i < tabs->count(); i++) {
        if (tabs->tabText(i) != QString::fromUtf8("Variações")) continue;
        QWidget *old = tabs->widget(i);
        tabs->removeTab(i);
        old->deleteLater();
        tabs->insertTab(i, buildVarsTab(), QString::fromUtf8("Variações"));
        break;
    }
    connect(tabs, &QTabWidget::currentChanged, this, [this](int i) {
        if (tabs->tabText(i) == QString::fromUtf8("Variações")) varsRefresh();
    });

    // aba Musica no lugar do espaco reservado
    for (int i = 0; i < tabs->count(); i++) {
        if (tabs->tabText(i) != QString::fromUtf8("Música")) continue;
        QWidget *old = tabs->widget(i);
        tabs->removeTab(i);
        old->deleteLater();
        tabs->insertTab(i, buildMusicTab(), QString::fromUtf8("Música"));
        break;
    }
    connect(tabs, &QTabWidget::currentChanged, this, [this](int i) {
        if (tabs->tabText(i) == QString::fromUtf8("Música")) musicLoadFor(currentId);
    });

    // aba Falas no lugar do espaco reservado
    for (int i = 0; i < tabs->count(); i++) {
        if (tabs->tabText(i) != QString::fromUtf8("Falas")) continue;
        QWidget *old = tabs->widget(i);
        tabs->removeTab(i);
        old->deleteLater();
        tabs->insertTab(i, buildPhrasesTab(), QString::fromUtf8("Falas"));
        break;
    }
    connect(tabs, &QTabWidget::currentChanged, this, [this](int i) {
        if (tabs->tabText(i) == QString::fromUtf8("Falas")) phrasesLoad(currentId);
    });

    statusLabel = new QLabel;
    statusLabel->setWordWrap(true);

    auto *right = new QWidget(this);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->addLayout(top);
    rightLayout->addLayout(diffRow);
    rightLayout->addWidget(tabs, 1);
    rightLayout->addWidget(statusLabel);
    saveBtn = new QPushButton(QString::fromUtf8("💾 Salvar trainer"));
    saveBtn->setStyleSheet(QStringLiteral("QPushButton { background:#2e7d32; color:white; font-weight:bold; padding:6px 14px; }"
                                          "QPushButton:hover { background:#388e3c; }"));
    saveBtn->setToolTip(QString::fromUtf8("Grava o .party (todas as dificuldades), a música e as variações deste trainer. Atalho: Ctrl+S"));
    dupBtn = new QPushButton(QStringLiteral("Duplicar"));
    dupBtn->setToolTip(QString::fromUtf8("Copia este trainer para um ID novo (pede o ID e registra a constante em opponents.h)"));
    delBtn = new QPushButton(QStringLiteral("Excluir"));
    delBtn->setEnabled(false);
    delBtn->setToolTip(QString::fromUtf8("Vem na etapa 2 (exclusão limpa)."));
    auto *barRow = new QHBoxLayout;
    barRow->addWidget(saveBtn);
    barRow->addStretch(1);
    newBtn = new QPushButton(QString::fromUtf8("+ Novo"));
    newBtn->setToolTip(QString::fromUtf8("Cria um trainer novo (pede o ID e registra a constante em opponents.h)"));
    barRow->addWidget(newBtn);
    barRow->addWidget(dupBtn);
    barRow->addWidget(delBtn);
    rightLayout->addLayout(barRow);

    auto *root = new QHBoxLayout(this);
    root->addWidget(left);
    root->addWidget(right, 1);

    connect(backButton, &QPushButton::clicked, this, &TrainersPage::backClicked);
    connect(reloadButton, &QPushButton::clicked, this, [this]() {
        if (!confirmLeave())
            return;
        rebuildList();
    });
    connect(saveBtn, &QPushButton::clicked, this, [this]() { saveTrainer(); });
    connect(newBtn, &QPushButton::clicked, this, [this]() { newTrainer(); });
    connect(dupBtn, &QPushButton::clicked, this, [this]() {
        if (currentId.isEmpty()) {
            setStatus(QString::fromUtf8("Selecione um trainer na lista para duplicar."), true);
            return;
        }
        newTrainer(currentId);
    });
    {
        auto *sc = new QShortcut(QKeySequence(QStringLiteral("Ctrl+S")), this);
        sc->setContext(Qt::WidgetWithChildrenShortcut);
        connect(sc, &QShortcut::activated, this, [this]() { saveTrainer(); });
        auto *tm = new QTimer(this);
        tm->setInterval(500);
        connect(tm, &QTimer::timeout, this, [this]() { refreshDirtyUi(); });
        tm->start();
    }
    connect(tree->selectionModel(), &QItemSelectionModel::currentChanged, this,
            [this](const QModelIndex &cur, const QModelIndex &) { onItemChosen(cur); });

    clearDetails();
}

QWidget *TrainersPage::buildGeneralTab() {
    auto *w = new QWidget;
    auto *g = new QGridLayout(w);

    auto *hint = new QLabel(QString::fromUtf8(
        "Campos compartilhados entre as dificuldades (lidos do bloco Médio). "
        "Edite e use 💾 Salvar trainer (Ctrl+S) para gravar."));
    hint->setWordWrap(true);

    nameEdit = new QLineEdit;
    classCombo = makeChoiceCombo();
    picCombo = makeChoiceCombo();
    backPicCombo = makeChoiceCombo();

    genderCombo = new QComboBox;
    genderCombo->addItems({QString(), QStringLiteral("Male"), QStringLiteral("Female")});
    battleTypeCombo = new QComboBox;
    battleTypeCombo->addItems({QString(), QStringLiteral("Singles"), QStringLiteral("Doubles")});
    mugshotCombo = new QComboBox;
    mugshotCombo->addItems({QString(), QStringLiteral("Purple"), QStringLiteral("Green"),
                            QStringLiteral("Pink"), QStringLiteral("Blue"), QStringLiteral("Yellow")});
    multiPartyCombo = new QComboBox;
    multiPartyCombo->addItems({QString(), QStringLiteral("Half"), QStringLiteral("Full")});
    multiPartyCombo->setToolTip(QString::fromUtf8(
        "Só vale com dois trainers do mesmo lado (multi battle).\n"
        "Half = no máximo 3 Pokémon (metade do time).\n"
        "Full = time inteiro (até 6).\n"
        "Vazio = segue B_MULTI_HALF_TEAMS em include/config/battle.h."));

    previewLabel = new QLabel;
    previewLabel->setFixedSize(132, 132);
    previewLabel->setAlignment(Qt::AlignCenter);
    previewLabel->setFrameShape(QFrame::Box);

    extraLabel = new QLabel;
    extraLabel->setWordWrap(true);
    extraLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    g->addWidget(hint, 0, 0, 1, 2);
    g->addWidget(boldLabel(QStringLiteral("Name")), 1, 0);
    g->addWidget(boldLabel(QString::fromUtf8("Prévia do Pic")), 1, 1);
    g->addWidget(nameEdit, 2, 0);
    g->addWidget(previewLabel, 2, 1, 5, 1, Qt::AlignTop | Qt::AlignLeft);
    g->addWidget(boldLabel(QStringLiteral("Class")), 3, 0);
    g->addWidget(classCombo, 4, 0);
    g->addWidget(boldLabel(QStringLiteral("Pic (front)")), 5, 0);
    g->addWidget(picCombo, 6, 0);
    g->addWidget(boldLabel(QStringLiteral("Back Pic")), 7, 0);
    g->addWidget(boldLabel(QStringLiteral("Battle Type")), 7, 1);
    g->addWidget(backPicCombo, 8, 0);
    g->addWidget(battleTypeCombo, 8, 1);
    g->addWidget(boldLabel(QStringLiteral("Gender")), 9, 0);
    g->addWidget(boldLabel(QStringLiteral("Mugshot")), 9, 1);
    g->addWidget(genderCombo, 10, 0);
    g->addWidget(mugshotCombo, 10, 1);
    g->addWidget(boldLabel(QStringLiteral("Multi Party")), 11, 1);
    g->addWidget(multiPartyCombo, 12, 1);
    // ---- nova classe (recolhida por padrao) ----
    newClassToggle = new QToolButton;
    newClassToggle->setText(QString::fromUtf8("Nova classe de trainer"));
    newClassToggle->setCheckable(true);
    newClassToggle->setArrowType(Qt::RightArrow);
    newClassToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    newClassToggle->setAutoRaise(true);
    newClassBox = buildNewClassBox();
    newClassBox->setVisible(false);
    connect(newClassToggle, &QToolButton::toggled, this, [this](bool on) {
        newClassBox->setVisible(on);
        newClassToggle->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
    });

    // ---- starting status ----
    statusCombo = makeChoiceCombo();
    statusCombo->lineEdit()->setPlaceholderText(QString::fromUtf8("vazio = nenhum"));
    statusCombo->setToolTip(QString::fromUtf8(
        "Efeito já ativo quando a batalha começa (terreno, clima, tela...).\n"
        "As opções com Temporary duram só alguns turnos."));

    // ---- so desta dificuldade ----
    diffSectionLabel = boldLabel(QString());
    diffSectionLabel->setContentsMargins(0, 12, 0, 0);
    auto *itemsHint = new QLabel(QString::fromUtf8(
        "Itens que o trainer usa durante a batalha (até 4). A lista mostra só itens com uso em batalha "
        "(.battleUsage em src/data/items.h). Vazio em Fácil/Difícil = herda do Médio."));
    itemsHint->setWordWrap(true);
    auto *itemsBox = new QWidget;
    auto *ig = new QGridLayout(itemsBox);
    ig->setContentsMargins(0, 0, 0, 0);
    for (int i = 0; i < 4; i++) {
        itemCombo[i] = makeChoiceCombo();
        ig->addWidget(new QLabel(QStringLiteral("Item %1").arg(i + 1)), (i / 2) * 2, i % 2);
        ig->addWidget(itemCombo[i], (i / 2) * 2 + 1, i % 2);
    }

    g->addWidget(newClassToggle, 13, 0, 1, 2, Qt::AlignLeft);
    g->addWidget(newClassBox, 14, 0, 1, 2);
    g->addWidget(boldLabel(QString::fromUtf8("Starting Status (efeito já ativo no começo da batalha)")), 15, 0, 1, 2);
    g->addWidget(statusCombo, 16, 0, 1, 2);
    g->addWidget(diffSectionLabel, 17, 0, 1, 2);
    g->addWidget(boldLabel(QStringLiteral("Items")), 18, 0, 1, 2);
    g->addWidget(itemsHint, 19, 0, 1, 2);
    g->addWidget(itemsBox, 20, 0, 1, 2);
    g->addWidget(extraLabel, 21, 0, 1, 2);
    g->setColumnStretch(0, 1);
    g->setColumnStretch(1, 1);
    g->setRowStretch(22, 1);

    // prévia ao vivo enquanto digita o Pic
    connect(picCombo, &QComboBox::currentTextChanged, this, [this](const QString &t) { updatePreview(t, false); });
    // edicao ao vivo: widgets -> entries (so conta quando nao e preenchimento; ver genLock)
    connect(nameEdit, &QLineEdit::textChanged, this, [this](const QString &t) { setHdr(QStringLiteral("Name"), t, false, true); });
    connect(classCombo, &QComboBox::currentTextChanged, this, [this](const QString &t) { setHdr(QStringLiteral("Class"), t, true, true); });
    connect(picCombo, &QComboBox::currentTextChanged, this, [this](const QString &t) {
        const QString f = TrainerParty::picFileName(t);
        if (!f.isEmpty()) setHdr(QStringLiteral("Pic"), TrainerParty::constTitle(f.toUpper()), false, true);
    });
    connect(backPicCombo, &QComboBox::currentTextChanged, this, [this](const QString &t) {
        const QString f = TrainerParty::picFileName(t);
        setHdr(QStringLiteral("Back Pic"), f.isEmpty() ? QString() : TrainerParty::constTitle(f.toUpper()), true, true);
    });
    connect(genderCombo, &QComboBox::currentTextChanged, this, [this](const QString &t) { setHdr(QStringLiteral("Gender"), t, true, true); });
    connect(mugshotCombo, &QComboBox::currentTextChanged, this, [this](const QString &t) { setHdr(QStringLiteral("Mugshot"), t, true, true); });
    connect(multiPartyCombo, &QComboBox::currentTextChanged, this, [this](const QString &t) { setHdr(QStringLiteral("Multi Party"), t, true, true); });
    connect(statusCombo, &QComboBox::currentTextChanged, this, [this](const QString &t) { setHdr(QStringLiteral("Starting Status"), t, true, true); });
    connect(battleTypeCombo, &QComboBox::currentTextChanged, this, [this](const QString &t) {
        setHdr(QStringLiteral("Double Battle"), QString(), true, true);
        setHdr(QStringLiteral("Battle Type"), t, true, true);
    });
    for (int i = 0; i < 4; i++)
        connect(itemCombo[i], &QComboBox::currentTextChanged, this, [this](const QString &) { commitItems(); });
    return w;
}

void TrainersPage::loadProject(const QString &dir) {
    if (loaded && dir == projectDir)
        return;
    projectDir = dir;
    toolbar->clearFilter();
    rebuildList();
}

void TrainersPage::clearDetails() {
    GenLock gl_(genLock);
    currentId.clear();
    titleLabel->setText(QString::fromUtf8("Selecione um trainer na lista"));
    diffGroup->setExclusive(false);
    for (int i = 0; i < 3; i++) {
        diffCheck[i]->setChecked(false);
        diffCheck[i]->setEnabled(false);
        diffButton[i]->setChecked(false);
        diffButton[i]->setEnabled(false);
    }
    diffGroup->setExclusive(true);
    nameEdit->clear();
    setEditableValue(classCombo, QString());
    setEditableValue(picCombo, QString());
    setEditableValue(backPicCombo, QString());
    genderCombo->setCurrentIndex(0);
    battleTypeCombo->setCurrentIndex(0);
    mugshotCombo->setCurrentIndex(0);
    multiPartyCombo->setCurrentIndex(0);
    setEditableValue(statusCombo, QString());
    for (QComboBox *c : itemCombo)
        setEditableValue(c, QString());
    previewLabel->setPixmap(QPixmap());
    previewLabel->clear();
    extraLabel->clear();
    openKey.clear();
    rebuildTeam();
}

void TrainersPage::rebuildList() {
    model->clear();
    entries.clear();
    savedEntries.clear();
    monPicCache.clear();
    TrainerParty::clearCaches();
    clearDetails();

    QStringList warnings;
    const QList<TrainerEntry> list = TrainerParty::loadAll(projectDir, &warnings);
    QMap<QString, QStandardItem *> classItems;
    for (const TrainerEntry &e : list) {
        entries.insert(e.id, e);
        savedEntries.insert(e.id, e);
        QString cls = e.className();
        if (cls.isEmpty())
            cls = QString::fromUtf8("(sem classe)");
        QStandardItem *parent = classItems.value(cls, nullptr);
        if (!parent) {
            parent = new QStandardItem(cls);
            parent->setEditable(false);
            parent->setData(cls, SearchRole);
            parent->setData(QStringLiteral("trainer_class"), TypeRole);
            model->appendRow(parent);
            classItems.insert(cls, parent);
        }
        auto *item = new QStandardItem(e.id);
        item->setEditable(false);
        item->setData(e.id, NameRole);
        item->setData(QStringLiteral("trainer"), TypeRole);
        item->setData(QStringLiteral("%1 %2 %3 %4").arg(e.id, e.name(), cls, e.file), SearchRole);
        item->setToolTip(QStringLiteral("%1\n%2 (%3)").arg(e.name(), cls, e.file));
        parent->appendRow(item);
    }
    loaded = true;
    loadChoices();

    for (const QString &w : warnings)
        logWarn(QStringLiteral("Trainers: %1").arg(w));
    QString msg = QStringLiteral("%1 trainers em %2 classes carregados.").arg(list.size()).arg(classItems.size());
    if (!warnings.isEmpty())
        msg += QStringLiteral(" %1 aviso(s), veja o log. Primeiro: %2").arg(warnings.size()).arg(warnings.first());
    setStatus(msg, !warnings.isEmpty());
}

void TrainersPage::onItemChosen(const QModelIndex &index) {
    if (!index.isValid())
        return;
    if (index.data(TypeRole).toString() != QLatin1String("trainer"))
        return;
    const QString nid = index.data(NameRole).toString();
    if (nid == currentId && lastIndex.isValid())
        return;
    if (!currentId.isEmpty() && !confirmLeave()) {
        QSignalBlocker blk(tree->selectionModel());
        if (lastIndex.isValid())
            tree->setCurrentIndex(lastIndex);
        else
            tree->clearSelection();
        return;
    }
    lastIndex = QPersistentModelIndex(index);
    showTrainer(nid);
}

void TrainersPage::showTrainer(const QString &id) {
    auto it = entries.constFind(id);
    if (it == entries.constEnd())
        return;
    const TrainerEntry &e = it.value();
    currentId = id;
    statusLabel->clear();
    titleLabel->setText(QStringLiteral("%1  [%2]").arg(id, e.file));

    int pick = -1;
    for (int i = 0; i < 3; i++) {
        const bool has = e.blocks.contains(QString::fromLatin1(kDiffNames[i]));
        diffCheck[i]->setChecked(has || i == 1); // Medio sempre existe na pratica
        diffCheck[i]->setEnabled(i != 1);
        diffButton[i]->setEnabled(has);
        if (has && (pick < 0 || i == 1))
            pick = i;
    }
    if (pick >= 0)
        diffButton[pick]->setChecked(true);

    fillGeneral(e);
    showTeam();
}

void TrainersPage::fillGeneral(const TrainerEntry &e) {
    GenLock gl_(genLock);
    musicLoadFor(e.id);
    if (tabs && tabs->tabText(tabs->currentIndex()) == QString::fromUtf8("Falas"))
        phrasesLoad(e.id);
    const PartyBlock *b = e.mainBlock();
    auto get = [b](const char *k) { return b ? b->get(QString::fromLatin1(k)) : QString(); };

    nameEdit->setText(get("Name"));
    setEditableValue(classCombo, get("Class"));
    setEditableValue(picCombo, TrainerParty::picFileName(get("Pic")));
    const QString backPic = get("Back Pic");
    setEditableValue(backPicCombo, backPic.isEmpty() ? QString() : TrainerParty::picFileName(backPic));
    setComboValue(genderCombo, get("Gender"));

    QString bt = get("Battle Type");
    if (bt.isEmpty()) {
        const QString dbl = get("Double Battle");
        if (!dbl.isEmpty())
            bt = dbl.compare(QLatin1String("Yes"), Qt::CaseInsensitive) == 0 ? QStringLiteral("Doubles")
                                                                             : QStringLiteral("Singles");
    }
    setComboValue(battleTypeCombo, bt);
    setComboValue(mugshotCombo, get("Mugshot"));
    setComboValue(multiPartyCombo, get("Multi Party"));
    setEditableValue(statusCombo, get("Starting Status"));

    static const QStringList shown = {
        QStringLiteral("name"), QStringLiteral("class"), QStringLiteral("pic"), QStringLiteral("back pic"),
        QStringLiteral("gender"), QStringLiteral("battle type"), QStringLiteral("double battle"),
        QStringLiteral("mugshot"), QStringLiteral("multi party"), QStringLiteral("difficulty"),
        QStringLiteral("starting status"), QStringLiteral("items")};
    QStringList extra;
    if (b) {
        for (const auto &kv : b->header) {
            if (shown.contains(kv.first.toLower()))
                continue;
            extra << (kv.first.isEmpty() ? kv.second : kv.first + QStringLiteral(": ") + kv.second);
        }
    }
    QString txt;
    if (!extra.isEmpty())
        txt = QString::fromUtf8("Outros campos (ganham lugar nas próximas abas):\n") + extra.join(QLatin1Char('\n')) + QStringLiteral("\n\n");
    if (b)
        txt += QStringLiteral("Arquivo: %1 (linha %2)").arg(e.file).arg(b->startLine + 1);
    extraLabel->setText(txt);

    updatePreview(picCombo->currentText(), true);

    const QString cls = classCombo->currentText().trimmed();
    if (!knownClassKeys.isEmpty() && !cls.isEmpty() && !knownClassKeys.contains(classKey(cls))) {
        const QString msg = QString::fromUtf8("%1: classe '%2' não existe em gTrainerClasses (o build provavelmente falha).")
                                .arg(currentId, cls);
        logWarn(msg);
        const QString prev = statusLabel->text();
        statusLabel->setText((prev.isEmpty() ? QString() : prev + QLatin1Char('\n')) + QString::fromUtf8("Aviso: ") + msg);
    }
}

void TrainersPage::updatePreview(const QString &picText, bool logWarning) {
    QString warn;
    const QPixmap pm = TrainerParty::loadPic(projectDir, picText, &warn, true); // mantem a cor de fundo da paleta
    if (pm.isNull()) {
        previewLabel->setPixmap(QPixmap());
        previewLabel->setText(QString::fromUtf8("sem sprite"));
        const QString msg = QStringLiteral("%1: %2").arg(currentId, warn);
        if (logWarning)
            setStatus(msg, true);
        else
            statusLabel->setText(QString::fromUtf8("Aviso: ") + msg);
    } else {
        previewLabel->setText(QString());
        previewLabel->setPixmap(pm.scaled(128, 128, Qt::KeepAspectRatio, Qt::FastTransformation));
        if (!logWarning)
            statusLabel->clear();
    }
}

void TrainersPage::onDiffToggled(int i, bool on) {
    // so chamada por clique do usuario (clicked); setChecked do showTrainer nao passa por aqui
    if (i < 0 || i > 2) return;
    if (i == 1) { // Medio e obrigatorio
        diffCheck[1]->setChecked(true);
        return;
    }
    if (currentId.isEmpty()) {
        diffCheck[i]->setChecked(!on);
        return;
    }
    auto it = entries.find(currentId);
    if (it == entries.end()) {
        diffCheck[i]->setChecked(!on);
        return;
    }
    const QString dn = QString::fromLatin1(kDiffNames[i]);
    const QString label = QString::fromUtf8(kDiffLabels[i]);

    bool anyLocked = false;
    for (auto b = it->blocks.constBegin(); b != it->blocks.constEnd(); ++b)
        if (b->locked) anyLocked = true;
    if (anyLocked) {
        diffCheck[i]->setChecked(!on);
        setStatus(QString::fromUtf8("%1 tem comentário ou #if no meio do bloco: edite a dificuldade direto no .party.").arg(currentId), true);
        return;
    }

    if (on) {
        auto nit = it->blocks.constFind(QStringLiteral("Normal"));
        if (nit == it->blocks.constEnd()) {
            diffCheck[i]->setChecked(false);
            setStatus(QString::fromUtf8("%1 não tem bloco Normal (Médio): não dá para criar %2 a partir dele.").arg(currentId, label), true);
            return;
        }
        PartyBlock nb = nit.value(); // copia do Medio (como no Python)
        nb.difficulty = dn;
        nb.startLine = 0;
        nb.endLine = 0;
        nb.locked = false;
        nb.tail.clear();
        for (int k = nb.header.size() - 1; k >= 0; --k)
            if (nb.header[k].first.compare(QLatin1String("Difficulty"), Qt::CaseInsensitive) == 0)
                nb.header.removeAt(k);
        nb.header.append(qMakePair(QStringLiteral("Difficulty"), dn));
        it->blocks.insert(dn, nb);
        diffButton[i]->setEnabled(true);
        diffButton[i]->setChecked(true);
        showTeam();
        refreshDirtyUi();
        setStatus(QString::fromUtf8("%1 criada copiando o Médio. Edite o time e clique em Salvar trainer.").arg(label));
        return;
    }

    const QMessageBox::StandardButton r = QMessageBox::question(
        this, QString::fromUtf8("Desativar dificuldade"),
        QString::fromUtf8("Desativar %1? O time dessa dificuldade será removido do .party ao salvar.").arg(label),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (r != QMessageBox::Yes) {
        diffCheck[i]->setChecked(true);
        return;
    }
    const bool wasCurrent = selectedDifficulty() == dn;
    it->blocks.remove(dn);
    if (wasCurrent) diffButton[1]->setChecked(true);
    diffButton[i]->setEnabled(false);
    showTeam();
    refreshDirtyUi();
    setStatus(QString::fromUtf8("%1 desativada. Clique em Salvar trainer para remover do .party.").arg(label));
}

QString TrainersPage::selectedDifficulty() const {
    const int id = diffGroup->checkedId();
    if (id < 0 || id > 2)
        return QStringLiteral("Normal");
    return QString::fromLatin1(kDiffNames[id]);
}

void TrainersPage::showTeam() {
    fillItems();
    rebuildTeam();
}

void TrainersPage::setStatus(const QString &msg, bool warning) {
    statusLabel->setText(warning ? QString::fromUtf8("Aviso: ") + msg : msg);
    if (warning)
        logWarn(msg);
    else
        logInfo(msg);
}

void TrainersPage::loadChoices() {
    // Classes: gTrainerClasses + as usadas nos .party (a grafia do .party tem preferencia)
    knownClassKeys.clear();
    QMap<QString, QString> byKey;
    const QStringList consts = TrainerParty::classConstants(projectDir);
    for (const QString &c : consts) {
        knownClassKeys.insert(classKey(c));
        byKey.insert(classKey(c), c);
    }
    for (const TrainerEntry &e : entries) {
        const QString c = e.className();
        if (!c.isEmpty())
            byKey.insert(classKey(c), c);
    }
    QStringList classes = byKey.values();
    classes.sort(Qt::CaseInsensitive);
    fillChoices(classCombo, classes);

    const QStringList fronts = TrainerParty::picFiles(projectDir, QStringLiteral("front_pics"));
    const QStringList backs = TrainerParty::picFiles(projectDir, QStringLiteral("back_pics"));
    fillChoices(picCombo, fronts);
    fillChoices(backPicCombo, backs);

    fillChoices(newClassRef, classes);
    setEditableValue(newClassRef, QStringLiteral("Pkmn Trainer 1"));

    QSet<QString> st;
    for (const QString &s : TrainerParty::startingStatuses(projectDir))
        st.insert(s);
    for (const TrainerEntry &e : entries) {
        for (const PartyBlock &b : e.blocks) {
            const QString v = b.get(QStringLiteral("Starting Status"));
            if (!v.isEmpty()) st.insert(v);
        }
    }
    QStringList statuses = st.values();
    statuses.sort(Qt::CaseInsensitive);
    fillChoices(statusCombo, statuses);

    bool allItems = false;
    const QStringList items = TrainerParty::battleItems(projectDir, &allItems);
    for (QComboBox *c : itemCombo)
        fillChoices(c, items);
    if (allItems)
        logWarn(QStringLiteral("Trainers: nao achei .battleUsage em src/data/items.h; a lista de Items mostra todos os ITEM_*"));
    logInfo(QStringLiteral("Trainers: %1 starting status, %2 itens de batalha").arg(statuses.size()).arg(items.size()));

    // listas da aba Time (como o /api/constants do Python)
    auto setList = [](QStringListModel *mdl, QStringList l) {
        l.prepend(QString());
        mdl->setStringList(l);
    };
    const QStringList sp = TrainerParty::scanConstants(projectDir, QStringLiteral("SPECIES_"), {QStringLiteral("species")});
    setList(speciesModel, sp);
    speciesSet.clear();
    for (const QString &s : sp) speciesSet.insert(s);
    const QStringList heldItems = TrainerParty::scanConstants(projectDir, QStringLiteral("ITEM_"), {QStringLiteral("items")});
    const QStringList moves = TrainerParty::scanConstants(projectDir, QStringLiteral("MOVE_"), {QStringLiteral("moves")});
    const QStringList abilities = TrainerParty::scanConstants(projectDir, QStringLiteral("ABILITY_"), {QStringLiteral("abilit")});
    const QStringList natures = TrainerParty::scanConstants(projectDir, QStringLiteral("NATURE_"),
                                                            {QStringLiteral("pokemon"), QStringLiteral("nature")});
    const QStringList balls = TrainerParty::scanConstants(projectDir, QStringLiteral("BALL_"),
                                                          {QStringLiteral("pokeball"), QStringLiteral("ball"), QStringLiteral("items")});
    setList(heldItemModel, heldItems);
    setList(moveModel, moves);
    setList(abilityModel, abilities);
    setList(natureModel, natures);
    setList(ballModel, balls);
    logInfo(QStringLiteral("Trainers: species=%1 items=%2 moves=%3 abilities=%4 natures=%5 balls=%6")
                .arg(sp.size()).arg(heldItems.size()).arg(moves.size()).arg(abilities.size())
                .arg(natures.size()).arg(balls.size()));
    updatePasteAvailable();

    if (consts.isEmpty())
        logWarn(QStringLiteral("Trainers: nao achei gTrainerClasses em src/battle_main.c nem TRAINER_CLASS_* em include/constants/trainers.h"));
    logInfo(QStringLiteral("Trainers: %1 classes, %2 front pics, %3 back pics disponiveis")
                .arg(classes.size()).arg(fronts.size()).arg(backs.size()));
}

QWidget *TrainersPage::buildNewClassBox() {
    auto *box = new QFrame;
    box->setFrameShape(QFrame::StyledPanel);
    auto *g = new QGridLayout(box);

    auto *hint = new QLabel(QString::fromUtf8(
        "Cria TRAINER_CLASS_* em include/constants/trainers.h e clona as linhas [TRAINER_CLASS_...] da classe "
        "de referência (gTrainerClasses em src/battle_main.c e outras tabelas). Grava na hora, com .bak de cada arquivo."));
    hint->setWordWrap(true);

    newClassName = new QLineEdit;
    newClassName->setPlaceholderText(QString::fromUtf8("Meu Treinador"));
    newClassDisp = new QLineEdit;
    newClassDisp->setMaxLength(12);
    newClassDisp->setPlaceholderText(QString::fromUtf8("vazio = nome em maiúsculas"));
    newClassRef = makeChoiceCombo();
    newClassPreviewBtn = new QPushButton(QString::fromUtf8("Ver prévia"));
    newClassInfo = new QLabel;
    newClassInfo->setWordWrap(true);
    newClassInfo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    newClassHits = new QListWidget;
    newClassHits->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    newClassHits->setMinimumHeight(170);
    newClassApplyBtn = new QPushButton(QString::fromUtf8("Aplicar selecionados"));
    newClassApplyBtn->setEnabled(false);

    g->addWidget(hint, 0, 0, 1, 3);
    g->addWidget(boldLabel(QStringLiteral("Nome")), 1, 0);
    g->addWidget(boldLabel(QString::fromUtf8("Nome exibido (máx 12)")), 1, 1);
    g->addWidget(boldLabel(QString::fromUtf8("Classe de referência")), 1, 2);
    g->addWidget(newClassName, 2, 0);
    g->addWidget(newClassDisp, 2, 1);
    g->addWidget(newClassRef, 2, 2);
    g->addWidget(newClassPreviewBtn, 3, 0, Qt::AlignLeft);
    g->addWidget(newClassInfo, 4, 0, 1, 3);
    g->addWidget(newClassHits, 5, 0, 1, 3);
    g->addWidget(newClassApplyBtn, 6, 0, Qt::AlignLeft);

    connect(newClassPreviewBtn, &QPushButton::clicked, this, [this]() { previewNewClass(); });
    connect(newClassApplyBtn, &QPushButton::clicked, this, [this]() { applyNewClass(); });
    auto invalidate = [this]() {
        if (classHits.isEmpty()) return;
        classHits.clear();
        newClassHits->clear();
        newClassApplyBtn->setEnabled(false);
        newClassInfo->setText(QString::fromUtf8("Você mudou algo: clique em Ver prévia de novo."));
    };
    connect(newClassName, &QLineEdit::textEdited, this, invalidate);
    connect(newClassDisp, &QLineEdit::textEdited, this, invalidate);
    connect(newClassRef, &QComboBox::currentTextChanged, this, invalidate);
    return box;
}

void TrainersPage::fillItems() {
    GenLock gl_(genLock);
    const int id = diffGroup->checkedId();
    const QString label = (id >= 0 && id <= 2) ? QString::fromUtf8(kDiffLabels[id]) : QString::fromUtf8("Médio");
    diffSectionLabel->setText(QString::fromUtf8("Só desta dificuldade (%1)").arg(label));
    const bool isNormal = selectedDifficulty() == QLatin1String("Normal");

    QStringList vals;
    auto it = entries.constFind(currentId);
    if (it != entries.constEnd()) {
        auto bit = it.value().blocks.constFind(selectedDifficulty());
        if (bit != it.value().blocks.constEnd()) {
            const QStringList parts = bit.value().get(QStringLiteral("Items")).split(QLatin1Char('/'), Qt::SkipEmptyParts);
            for (const QString &s : parts) {
                if (!s.trimmed().isEmpty()) vals << s.trimmed();
            }
        }
    }
    for (int i = 0; i < 4; i++) {
        itemCombo[i]->lineEdit()->setPlaceholderText(isNormal ? QString() : QString::fromUtf8("vazio = herda do Médio"));
        setEditableValue(itemCombo[i], i < vals.size() ? vals.at(i) : QString());
    }
    if (vals.size() > 4)
        logWarn(QStringLiteral("%1: Items tem %2 itens; so os 4 primeiros aparecem").arg(currentId).arg(vals.size()));
}

void TrainersPage::previewNewClass() {
    classHits.clear();
    classHitsConst.clear();
    newClassHits->clear();
    newClassApplyBtn->setEnabled(false);

    const QString name = newClassName->text().trimmed();
    if (name.isEmpty()) {
        newClassInfo->setText(QString::fromUtf8("Informe o nome da classe."));
        return;
    }
    QString disp, err, newConst;
    if (!TrainerParty::classDisplayName(name, newClassDisp->text(), &disp, &err)) {
        newClassInfo->setText(QString::fromUtf8("Erro: ") + err);
        return;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const QList<ClassHit> hits = TrainerParty::findClassHits(projectDir, newClassRef->currentText(), name, disp, &newConst, &err);
    QApplication::restoreOverrideCursor();
    if (!err.isEmpty()) {
        newClassInfo->setText(QString::fromUtf8("Erro: ") + err);
        return;
    }
    classHits = hits;
    classHitsConst = newConst;
    int todo = 0;
    for (const ClassHit &h : classHits) {
        auto *item = new QListWidgetItem(QStringLiteral("%1:%2%3\n%4")
                                             .arg(h.file).arg(h.line + 1)
                                             .arg(h.exists ? QString::fromUtf8("  (já existe)") : QString())
                                             .arg(h.newLines.join(QLatin1Char('\n'))));
        if (h.exists) {
            item->setFlags(item->flags() & ~(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable));
        } else {
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(Qt::Checked);
            todo++;
        }
        newClassHits->addItem(item);
    }
    QString info = QString::fromUtf8("%1 (exibido \"%2\"): %3 a criar, %4 já existente(s).")
                       .arg(newConst, disp).arg(todo).arg(classHits.size() - todo);
    if (classHits.size() < 2)
        info += QString::fromUtf8(" Aviso: nenhuma linha [TRAINER_CLASS_...] da referência encontrada; confira a classe de referência.");
    newClassInfo->setText(info);
    newClassApplyBtn->setEnabled(todo > 0);
}

void TrainersPage::applyNewClass() {
    QList<ClassHit> chosen;
    QStringList files;
    for (int i = 0; i < classHits.size() && i < newClassHits->count(); i++) {
        const ClassHit &h = classHits.at(i);
        if (h.exists || newClassHits->item(i)->checkState() != Qt::Checked) continue;
        chosen.append(h);
        if (!files.contains(h.file)) files << h.file;
    }
    if (chosen.isEmpty()) {
        newClassInfo->setText(QString::fromUtf8("Nada selecionado."));
        return;
    }
    const auto answer = QMessageBox::question(this, QString::fromUtf8("Nova classe"),
        QString::fromUtf8("Criar %1 em %2 arquivo(s)?\n\n%3\n\nUm .bak de cada arquivo é criado antes (se ainda não existir).")
            .arg(classHitsConst).arg(files.size()).arg(files.join(QLatin1Char('\n'))));
    if (answer != QMessageBox::Yes) return;

    QStringList log;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const bool ok = TrainerParty::applyClassHits(projectDir, chosen, classHitsConst, &log);
    QApplication::restoreOverrideCursor();
    for (const QString &l : log) {
        if (l.startsWith(QLatin1String("[ERRO]"))) logError(QStringLiteral("Trainers: ") + l);
        else logInfo(QStringLiteral("Trainers: ") + l);
    }
    newClassInfo->setText(log.join(QLatin1Char('\n')));
    if (!ok) return;

    const QString newConst = classHitsConst;
    const QString title = TrainerParty::constTitle(newConst.mid(QStringLiteral("TRAINER_CLASS_").size()));
    classHits.clear();
    classHitsConst.clear();
    newClassHits->clear();
    newClassApplyBtn->setEnabled(false);
    newClassName->clear();
    newClassDisp->clear();

    loadChoices();
    auto it = entries.constFind(currentId);
    if (it != entries.constEnd()) {
        fillGeneral(it.value());
        fillItems();
        setEditableValue(classCombo, title);
        setStatus(QString::fromUtf8("%1 criada. Class deste trainer trocada para '%2' só na tela (salvar o .party vem na etapa B).")
                      .arg(newConst, title));
    } else {
        setStatus(QString::fromUtf8("%1 criada.").arg(newConst));
    }
}

QWidget *TrainersPage::buildTeamTab() {
    speciesModel = new QStringListModel(this);
    heldItemModel = new QStringListModel(this);
    abilityModel = new QStringListModel(this);
    natureModel = new QStringListModel(this);
    ballModel = new QStringListModel(this);
    moveModel = new QStringListModel(this);
    typeModel = new QStringListModel(this);
    QStringList types;
    types << QString();
    for (const char *t : kTypes) types << QString::fromLatin1(t);
    typeModel->setStringList(types);

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    teamHint = new QLabel;
    teamHint->setWordWrap(true);
    v->addWidget(teamHint);
    cardsLayout = new QVBoxLayout;
    cardsLayout->setSpacing(6);
    v->addLayout(cardsLayout);
    auto *row = new QHBoxLayout;
    addMonBtn = new QPushButton(QString::fromUtf8("+ Adicionar Pokémon"));
    pasteMonBtn = new QPushButton(QString::fromUtf8("Colar Pokémon"));
    pasteMonBtn->setToolTip(QString::fromUtf8("Cola o Pokémon da área de transferência no fim do time"));
    pasteMonBtn->setVisible(false);
    row->addWidget(addMonBtn);
    row->addWidget(pasteMonBtn);
    row->addStretch();
    v->addLayout(row);
    v->addStretch();
    scroll->setWidget(w);

    connect(addMonBtn, &QPushButton::clicked, this, [this]() {
        QList<PartyMon> *mons = currentMons();
        if (!mons) return;
        if (mons->size() >= 6) {
            setStatus(QString::fromUtf8("O time já tem 6 Pokémon."), true);
            return;
        }
        mons->append(PartyMon());
        openCards.insert(mons->size() - 1);
        rebuildTeam();
    });
    connect(pasteMonBtn, &QPushButton::clicked, this, [this]() {
        if (QList<PartyMon> *mons = currentMons()) pasteMonAt(mons->size());
    });
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, [this]() { updatePasteAvailable(); });
    return scroll;
}

QList<PartyMon> *TrainersPage::currentMons() {
    if (currentId.isEmpty()) return nullptr;
    auto it = entries.find(currentId);
    if (it == entries.end()) return nullptr;
    auto bit = it->blocks.find(selectedDifficulty());
    if (bit == it->blocks.end()) return nullptr;
    return &bit->mons;
}

QPixmap TrainersPage::monPic(const QString &species) {
    const QString key = TrainerParty::speciesConst(species);
    if (key.isEmpty()) return QPixmap();
    auto it = monPicCache.constFind(key);
    if (it != monPicCache.constEnd()) return it.value();
    const QPixmap pm = TrainerParty::monFrontPic(projectDir, species);
    monPicCache.insert(key, pm);
    return pm;
}

void TrainersPage::rebuildTeam() {
    if (aiTab) aiTab->refresh(); // aba IA acompanha trainer e dificuldade
    if (imageTab) imageTab->refresh();
    varsRefresh();
    for (QWidget *w : monCards) {
        cardsLayout->removeWidget(w);
        w->hide();
        w->deleteLater(); // seguro mesmo quando o pedido veio de um botao do proprio cartao
    }
    monCards.clear();

    QList<PartyMon> *mons = currentMons();
    const QString key = currentId + QLatin1Char('|') + selectedDifficulty();
    if (key != openKey) {
        openKey = key;
        openCards.clear();
        if (mons && !mons->isEmpty()) openCards.insert(0);
    }
    if (!mons) {
        teamHint->setText(currentId.isEmpty() ? QString::fromUtf8("Selecione um trainer na lista.")
                                              : QString::fromUtf8("Este trainer não tem bloco desta dificuldade."));
        addMonBtn->setEnabled(false);
        pasteMonBtn->setVisible(false);
        return;
    }
    const int id = diffGroup->checkedId();
    const QString label = (id >= 0 && id <= 2) ? QString::fromUtf8(kDiffLabels[id]) : QString::fromUtf8("Médio");
    teamHint->setText(QString::fromUtf8("Editando time: <b>%1</b> (%2 Pokémon). As mudanças ficam na memória até você clicar "
                                        "em 💾 Salvar trainer (Ctrl+S).").arg(label).arg(mons->size()));

    MonChoices ch;
    ch.species = speciesModel;
    ch.items = heldItemModel;
    ch.abilities = abilityModel;
    ch.natures = natureModel;
    ch.balls = ballModel;
    ch.moves = moveModel;
    ch.types = typeModel;
    ch.speciesSet = &speciesSet;
    ch.pic = [this](const QString &s) { return monPic(s); };

    for (int i = 0; i < mons->size(); i++) {
        auto *card = new MonCard(i, mons->size(), mons->at(i), ch, openCards.contains(i), clipHasMon);
        card->changed = [this](int i, const PartyMon &m) {
            if (QList<PartyMon> *l = currentMons()) {
                if (i < l->size()) (*l)[i] = m;
            }
        };
        card->moveBy = [this](int i, int d) {
            QList<PartyMon> *l = currentMons();
            if (!l) return;
            const int j = i + d;
            if (i < 0 || j < 0 || i >= l->size() || j >= l->size()) return;
            std::swap((*l)[i], (*l)[j]);
            openCards.clear();
            openCards.insert(j);
            rebuildTeam();
        };
        card->copyMon = [this](int i) {
            QList<PartyMon> *l = currentMons();
            if (!l || i >= l->size()) return;
            QGuiApplication::clipboard()->setText(TrainerParty::serializeMon(l->at(i)).join(QLatin1Char('\n')));
            setStatus(QString::fromUtf8("Pokémon #%1 copiado para a área de transferência.").arg(i + 1));
        };
        card->pasteAfter = [this](int i) { pasteMonAt(i + 1); };
        card->removeMon = [this](int i) {
            QList<PartyMon> *l = currentMons();
            if (!l || i >= l->size()) return;
            const QString sp = l->at(i).species.isEmpty() ? QStringLiteral("?") : l->at(i).species;
            if (QMessageBox::question(this, QString::fromUtf8("Apagar Pokémon"),
                                      QString::fromUtf8("Apagar o Pokémon #%1 (%2) deste time?").arg(i + 1).arg(sp))
                != QMessageBox::Yes)
                return;
            l->removeAt(i);
            QSet<int> open;
            for (int k : openCards) {
                if (k < i) open.insert(k);
                else if (k > i) open.insert(k - 1);
            }
            openCards = open;
            rebuildTeam();
        };
        card->openChanged = [this](int i, bool on) {
            if (on) openCards.insert(i);
            else openCards.remove(i);
        };
        cardsLayout->addWidget(card);
        monCards << card;
    }
    addMonBtn->setEnabled(mons->size() < 6);
    pasteMonBtn->setVisible(clipHasMon);
}

void TrainersPage::pasteMonAt(int at) {
    QList<PartyMon> *mons = currentMons();
    if (!mons || !clipHasMon) return;
    if (mons->size() >= 6) {
        setStatus(QString::fromUtf8("O time já tem 6 Pokémon; apague um antes de colar."), true);
        return;
    }
    at = qBound(0, at, mons->size());
    mons->insert(at, clipMon);
    openCards.clear();
    openCards.insert(at);
    rebuildTeam();
}

// ---------------- Import/Export Showdown (porta de parse_showdown / to_showdown) ----------------
namespace {
QString sdxName(const QString &s, const QString &prefix) {
    const QString t = s.trimmed();
    return t.startsWith(prefix) ? TrainerParty::constTitle(t.mid(prefix.size())) : t;
}

QString sdxStats(const QMap<QString, int> &d) {
    QStringList p;
    for (const QString &k : TrainerParty::statNames())
        if (d.contains(k)) p << QStringLiteral("%1 %2").arg(d.value(k)).arg(k);
    return p.join(QStringLiteral(" / "));
}

QString sdxMonToShowdown(const PartyMon &m) {
    QString sp = m.species.trimmed();
    if (sp.startsWith(QLatin1String("SPECIES_")))
        sp = sdxName(sp, QStringLiteral("SPECIES_")).replace(QLatin1Char(' '), QLatin1Char('-'));
    const QString nick = m.nick.trimmed();
    QString first = nick.isEmpty() ? sp : QStringLiteral("%1 (%2)").arg(nick, sp);
    if (!m.gender.trimmed().isEmpty()) first += QStringLiteral(" (%1)").arg(m.gender.trimmed());
    if (!m.item.trimmed().isEmpty()) first += QStringLiteral(" @ ") + sdxName(m.item, QStringLiteral("ITEM_"));
    QStringList L;
    L << first;
    if (!m.ability.trimmed().isEmpty()) L << QStringLiteral("Ability: ") + sdxName(m.ability, QStringLiteral("ABILITY_"));
    if (!m.level.trimmed().isEmpty() && m.level.trimmed() != QLatin1String("100"))
        L << QStringLiteral("Level: ") + m.level.trimmed();
    if (!m.shiny.trimmed().isEmpty()) L << QStringLiteral("Shiny: ") + m.shiny.trimmed();
    if (!m.happiness.trimmed().isEmpty()) L << QStringLiteral("Happiness: ") + m.happiness.trimmed();
    if (!m.tera.trimmed().isEmpty()) L << QStringLiteral("Tera Type: ") + sdxName(m.tera, QStringLiteral("TYPE_"));
    if (!sdxStats(m.evs).isEmpty()) L << QStringLiteral("EVs: ") + sdxStats(m.evs);
    if (!m.nature.trimmed().isEmpty()) L << sdxName(m.nature, QStringLiteral("NATURE_")) + QStringLiteral(" Nature");
    if (!sdxStats(m.ivs).isEmpty()) L << QStringLiteral("IVs: ") + sdxStats(m.ivs);
    for (const QString &mv : m.moves)
        if (!mv.trimmed().isEmpty()) L << QStringLiteral("- ") + sdxName(mv, QStringLiteral("MOVE_"));
    return L.join(QLatin1Char('\n'));
}
} // namespace

QWidget *TrainersPage::buildIoTab() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);

    lay->addWidget(new QLabel(QString::fromUtf8("<b>Importar time do Showdown</b>")));

    auto *openRow = new QHBoxLayout;
    auto *openBtn = new QPushButton(QString::fromUtf8("Abrir arquivo .txt / .party…"));
    openRow->addWidget(openBtn);
    openRow->addStretch(1);
    lay->addLayout(openRow);

    ioText = new QPlainTextEdit;
    ioText->setPlaceholderText(QString::fromUtf8("Cole aqui o export do Showdown..."));
    lay->addWidget(ioText, 1);

    auto *opts = new QHBoxLayout;
    opts->addWidget(new QLabel(QString::fromUtf8("Se faltar Level, usar")));
    ioLevel = new QSpinBox;
    ioLevel->setRange(1, 100);
    ioLevel->setValue(50);
    opts->addWidget(ioLevel);
    opts->addSpacing(16);
    opts->addWidget(new QLabel(QString::fromUtf8("Modo")));
    ioMode = new QComboBox;
    ioMode->addItem(QString::fromUtf8("substituir time"), QStringLiteral("replace"));
    ioMode->addItem(QString::fromUtf8("adicionar ao time"), QStringLiteral("append"));
    opts->addWidget(ioMode);
    opts->addStretch(1);
    lay->addLayout(opts);

    auto *impBtn = new QPushButton(QString::fromUtf8("Importar (não salva ainda)"));
    impBtn->setStyleSheet(QStringLiteral(
        "QPushButton{background:#2e8b3d;color:white;font-weight:bold;padding:6px 14px;border-radius:4px;}"
        "QPushButton:hover{background:#37a349;}QPushButton:pressed{background:#256f31;}"));
    lay->addWidget(impBtn, 0, Qt::AlignLeft);

    lay->addSpacing(12);
    lay->addWidget(new QLabel(QString::fromUtf8("<b>Exportar</b>")));
    auto *expBtn = new QPushButton(QString::fromUtf8("Copiar time (Showdown)"));
    lay->addWidget(expBtn, 0, Qt::AlignLeft);
    lay->addStretch(0);

    connect(openBtn, &QPushButton::clicked, this, [this]() {
        const QString path = QFileDialog::getOpenFileName(
            this, QString::fromUtf8("Abrir time"), QString(), QString::fromUtf8("Texto (*.txt *.party);;Todos (*)"));
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            setStatus(QString::fromUtf8("Não consegui abrir o arquivo."), true);
            return;
        }
        ioText->setPlainText(QString::fromUtf8(f.readAll()));
    });
    connect(impBtn, &QPushButton::clicked, this, &TrainersPage::importShowdown);
    connect(expBtn, &QPushButton::clicked, this, &TrainersPage::exportShowdown);
    return w;
}

void TrainersPage::importShowdown() {
    QList<PartyMon> *mons = currentMons();
    if (!mons) {
        setStatus(QString::fromUtf8("Selecione um trainer antes de importar."), true);
        return;
    }
    static const QRegularExpression titleRe(QStringLiteral("^\\s*===.*===\\s*$"));
    static const QRegularExpression headerRe(QStringLiteral(
        "^(Name|Class|Pic|Back Pic|Gender|Music|Items|Battle Type|Double Battle|AI|Mugshot|Starting Status|"
        "Difficulty|Party Size|Multi Party)\\s*:"), QRegularExpression::CaseInsensitiveOption);

    QString t = ioText->toPlainText();
    t.remove(QLatin1Char('\r'));
    QStringList lines = t.split(QLatin1Char('\n'));
    lines << QString();
    QList<QStringList> groups;
    QStringList grp;
    for (const QString &l : lines) {
        if (titleRe.match(l).hasMatch()) continue;
        if (l.trimmed().isEmpty()) {
            if (!grp.isEmpty()) groups << grp;
            grp.clear();
        } else {
            grp << l.trimmed();
        }
    }

    QList<PartyMon> parsed;
    QStringList notes;
    for (const QStringList &g : groups) {
        if (headerRe.match(g.first()).hasMatch()) continue; // cabecalho de bloco .party
        PartyMon m = TrainerParty::parseMonLines(g);
        if (m.species.isEmpty()) continue;
        const QString sc = TrainerParty::speciesConst(m.species);
        if (sc.isEmpty() || (!speciesSet.isEmpty() && !speciesSet.contains(sc))) {
            notes << QString::fromUtf8("espécie desconhecida ignorada: ") + m.species;
            continue;
        }
        if (!m.extra.isEmpty()) {
            notes << QString::fromUtf8("%1 linha(s) ignorada(s) em %2").arg(m.extra.size()).arg(m.species);
            m.extra.clear();
        }
        if (m.level.trimmed().isEmpty() && ioLevel->value() > 0) m.level = QString::number(ioLevel->value());
        while (m.moves.size() < 4) m.moves << QString();
        parsed << m;
    }
    if (parsed.isEmpty()) {
        setStatus(QString::fromUtf8("Nenhum Pokémon válido encontrado no texto.")
                  + (notes.isEmpty() ? QString() : QStringLiteral(" (") + notes.join(QStringLiteral("; ")) + QStringLiteral(")")), true);
        return;
    }

    const bool append = ioMode->currentData().toString() == QLatin1String("append");
    int room = 6;
    if (append) {
        room = 6 - mons->size();
        if (room <= 0) {
            setStatus(QString::fromUtf8("O time já tem 6 Pokémon: nada foi adicionado."), true);
            return;
        }
    } else {
        mons->clear();
    }
    int added = 0;
    for (const PartyMon &m : parsed) {
        if (added >= room) {
            notes << QString::fromUtf8("limite de 6: %1 Pokémon não entraram").arg(parsed.size() - added);
            break;
        }
        mons->append(m);
        added++;
    }
    openCards.clear();
    rebuildTeam();
    for (int i = 0; i < tabs->count(); i++) {
        if (tabs->tabText(i) == QStringLiteral("Time")) {
            tabs->setCurrentIndex(i);
            break;
        }
    }
    QString msg = QString::fromUtf8("%1 Pokémon importado(s). Fica na memória: ainda não salvou o .party.").arg(added);
    if (!notes.isEmpty()) msg += QStringLiteral(" (") + notes.join(QStringLiteral("; ")) + QStringLiteral(")");
    setStatus(msg, !notes.isEmpty());
}

void TrainersPage::exportShowdown() {
    QList<PartyMon> *mons = currentMons();
    QStringList parts;
    if (mons) {
        for (const PartyMon &m : *mons)
            if (!m.species.trimmed().isEmpty()) parts << sdxMonToShowdown(m);
    }
    if (parts.isEmpty()) {
        setStatus(QString::fromUtf8("Não há Pokémon no time para exportar."), true);
        return;
    }
    QGuiApplication::clipboard()->setText(parts.join(QStringLiteral("\n\n")) + QLatin1Char('\n'));
    updatePasteAvailable();
    setStatus(QString::fromUtf8("%1 Pokémon copiado(s) em formato Showdown.").arg(parts.size()));
}

// ---------------- Aba Variacoes (porta de varmon_* do Python) ----------------
namespace {
typedef QMap<QString, QList<VarMonEntry>> VmTrainer;
typedef QMap<QString, VmTrainer> VmData;

const char *const kVmOps[6] = {"==", "!=", "<", "<=", ">", ">="};
const char *const kVmOpC[6] = {"TVM_EQ", "TVM_NE", "TVM_LT", "TVM_LE", "TVM_GT", "TVM_GE"};
const int kVmN = 25;

QString vmOpC(const QString &op) {
    for (int i = 0; i < 6; i++)
        if (op == QLatin1String(kVmOps[i])) return QString::fromLatin1(kVmOpC[i]);
    return QStringLiteral("TVM_EQ");
}
bool vmOpOk(const QString &op) {
    for (int i = 0; i < 6; i++)
        if (op == QLatin1String(kVmOps[i])) return true;
    return false;
}
QString vmJsonPath(const QString &dir) { return dir + QStringLiteral("/src/data/trainer_var_mons.json"); }
QString vmHPath(const QString &dir) { return dir + QStringLiteral("/src/data/trainer_var_mons.h"); }

QString vmMonTitle(const PartyMon &m) {
    QString s = m.species.trimmed().isEmpty() ? QStringLiteral("?") : m.species.trimmed();
    if (!m.level.trimmed().isEmpty()) s += QStringLiteral(" Lv") + m.level.trimmed();
    return s;
}

// ---- arquivos ----
bool vmReadText(const QString &path, QString *t, bool *crlf) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    QString s = QString::fromUtf8(f.readAll());
    *crlf = s.contains(QStringLiteral("\r\n"));
    s.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    *t = s;
    return true;
}
bool vmWriteText(const QString &path, QString t, bool crlf) {
    if (crlf) t.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    const QByteArray b = t.toUtf8();
    return f.write(b) == b.size();
}
bool vmWriteKeep(const QString &path, const QString &text) {
    bool crlf = false;
    QString old;
    if (QFileInfo::exists(path)) vmReadText(path, &old, &crlf);
    return vmWriteText(path, text, crlf);
}
void vmBak(const QString &path) {
    const QString b = path + QStringLiteral(".bak");
    if (QFileInfo::exists(path) && !QFileInfo::exists(b)) QFile::copy(path, b);
}
QStringList vmIncludeHeaders(const QString &dir) {
    QStringList out;
    QDirIterator it(dir + QStringLiteral("/include"), QStringList() << QStringLiteral("*.h"), QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) out << it.next();
    out.sort();
    return out;
}

// ---- vars.h ----
QString vmVarsFile(const QString &dir) {
    static const QRegularExpression rx(QStringLiteral("^[ \\t]*#define[ \\t]+VARS_END\\b"),
                                       QRegularExpression::MultilineOption);
    const QStringList hs = vmIncludeHeaders(dir);
    for (const QString &p : hs) {
        QString t;
        bool c = false;
        if (vmReadText(p, &t, &c) && rx.match(t).hasMatch()) return p;
    }
    return dir + QStringLiteral("/include/constants/vars.h");
}
QStringList vmNames() {
    QStringList out;
    for (int i = 1; i <= kVmN; i++)
        out << QStringLiteral("VAR_TRAINER_MON_%1").arg(i, 2, 10, QLatin1Char('0'));
    return out;
}
QStringList vmDefinedNames(const QString &text) {
    QStringList out;
    for (const QString &n : vmNames()) {
        if (QRegularExpression(QStringLiteral("#define\\s+") + n + QStringLiteral("\\b")).match(text).hasMatch()) out << n;
    }
    return out;
}
QStringList vmExistingVars(const QString &text) {
    QStringList out;
    const QStringList mine = vmNames();
    static const QRegularExpression rx(QStringLiteral("^[ \\t]*#define[ \\t]+(VAR_\\w+)[ \\t]+(0x[0-9A-Fa-f]+)\\b"),
                                       QRegularExpression::MultilineOption);
    QRegularExpressionMatchIterator it = rx.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QString n = m.captured(1);
        bool ok = false;
        const uint v = m.captured(2).toUInt(&ok, 16);
        if (!ok || mine.contains(n) || out.contains(n) || n.contains(QLatin1String("UNUSED")) ||
            n.startsWith(QLatin1String("VAR_TEMP_")))
            continue;
        if (v >= 0x4000 && v < 0x8000) out << n;
    }
    return out;
}
QString vmHex(uint v) {
    return QStringLiteral("0x") + QStringLiteral("%1").arg(v, 4, 16, QLatin1Char('0')).toUpper();
}

bool vmCreateVars(const QString &dir, QStringList *log, QString *err) {
    const QString p = vmVarsFile(dir);
    QString t;
    bool crlf = false;
    if (!QFileInfo::exists(p) || !vmReadText(p, &t, &crlf)) {
        *err = QString::fromUtf8("não achei o arquivo com #define VARS_END em include/");
        return false;
    }
    QStringList need;
    const QStringList have = vmDefinedNames(t);
    for (const QString &n : vmNames())
        if (!have.contains(n)) need << n;
    if (need.isEmpty()) {
        log->append(QString::fromUtf8("[ok] as 25 vars já existem"));
        return true;
    }
    static const QRegularExpression me(QStringLiteral("^([ \\t]*#define[ \\t]+VARS_END[ \\t]+)(0x[0-9A-Fa-f]+)([^\\n]*)$"),
                                       QRegularExpression::MultilineOption);
    const QRegularExpressionMatch mm = me.match(t);
    if (!mm.hasMatch()) {
        *err = QString::fromUtf8("VARS_END não está em formato hexadecimal em %1 - nada foi alterado").arg(p);
        return false;
    }
    const uint end = mm.captured(2).toUInt(nullptr, 16);
    QString allinc;
    const QStringList hs = vmIncludeHeaders(dir);
    for (const QString &h : hs) {
        QString x;
        bool c = false;
        if (vmReadText(h, &x, &c)) allinc += x + QLatin1Char('\n');
    }
    uint lim = 0x8000;
    const QRegularExpressionMatch ms =
        QRegularExpression(QStringLiteral("#define[ \\t]+SPECIAL_VARS_START[ \\t]+(0x[0-9A-Fa-f]+)")).match(allinc);
    if (ms.hasMatch()) lim = ms.captured(1).toUInt(nullptr, 16);
    const QRegularExpressionMatch mc =
        QRegularExpression(QStringLiteral("#define[ \\t]+VARS_COUNT[ \\t]+([^\\n]+)")).match(allinc);
    if (!mc.hasMatch() || !mc.captured(1).contains(QLatin1String("VARS_END"))) {
        *err = QString::fromUtf8("VARS_COUNT não é derivado de VARS_END (%1) - nada foi alterado")
                   .arg(mc.hasMatch() ? mc.captured(1).trimmed() : QString::fromUtf8("não achei"));
        return false;
    }
    const uint newEnd = end + uint(need.size());
    if (newEnd >= lim) {
        *err = QString::fromUtf8("sem espaço: %1 bateria em SPECIAL_VARS_START (%2)").arg(vmHex(newEnd), vmHex(lim));
        return false;
    }
    for (uint v = end + 1; v <= newEnd; v++) {
        const QRegularExpression dup(QStringLiteral("#define[ \\t]+VAR_\\w+[ \\t]+") + vmHex(v) + QStringLiteral("\\b"),
                                     QRegularExpression::CaseInsensitiveOption);
        if (dup.match(allinc).hasMatch()) {
            *err = QString::fromUtf8("%1 já está em uso por outra VAR_ - nada foi alterado").arg(vmHex(v));
            return false;
        }
    }
    QString lines;
    for (int k = 0; k < need.size(); k++)
        lines += QStringLiteral("#define ") + need.at(k).leftJustified(34) + QLatin1Char(' ') + vmHex(end + 1 + uint(k)) +
                 QLatin1Char('\n');
    const QString nt = t.left(mm.capturedStart()) + lines + mm.captured(1) + vmHex(newEnd) + mm.captured(3) +
                       t.mid(mm.capturedEnd());
    vmBak(p);
    if (!vmWriteText(p, nt, crlf)) {
        *err = QString::fromUtf8("Não consegui gravar %1").arg(p);
        return false;
    }
    for (int k = 0; k < need.size(); k++)
        log->append(QStringLiteral("[ok] %1 = %2").arg(need.at(k), vmHex(end + 1 + uint(k))));
    log->append(QString::fromUtf8("[ok] VARS_END %1 -> %2 em %3 (SaveBlock1 cresceu %4 bytes)")
                    .arg(vmHex(end), vmHex(newEnd), p).arg(2 * need.size()));
    return true;
}

// ---- JSON ----
QString vmStr(const QJsonValue &v) {
    if (v.isString()) return v.toString();
    if (v.isDouble()) return QString::number(v.toInt());
    return QString();
}
PartyMon vmMonFromJson(const QJsonObject &o) {
    PartyMon m;
    m.nick = vmStr(o.value(QStringLiteral("nick")));
    m.species = vmStr(o.value(QStringLiteral("species")));
    m.gender = vmStr(o.value(QStringLiteral("gender")));
    m.item = vmStr(o.value(QStringLiteral("item")));
    m.level = vmStr(o.value(QStringLiteral("level")));
    m.ability = vmStr(o.value(QStringLiteral("ability")));
    m.nature = vmStr(o.value(QStringLiteral("nature")));
    m.ball = vmStr(o.value(QStringLiteral("ball")));
    m.happiness = vmStr(o.value(QStringLiteral("happiness")));
    m.shiny = vmStr(o.value(QStringLiteral("shiny")));
    m.dynamax = vmStr(o.value(QStringLiteral("dynamax")));
    m.gmax = vmStr(o.value(QStringLiteral("gmax")));
    m.tera = vmStr(o.value(QStringLiteral("tera")));
    const QJsonArray mv = o.value(QStringLiteral("moves")).toArray();
    for (const QJsonValue &x : mv) m.moves << x.toString();
    while (m.moves.size() < 4) m.moves << QString();
    const QJsonArray ex = o.value(QStringLiteral("extra")).toArray();
    for (const QJsonValue &x : ex) m.extra << x.toString();
    const QJsonObject iv = o.value(QStringLiteral("ivs")).toObject();
    for (auto it = iv.begin(); it != iv.end(); ++it) m.ivs.insert(it.key(), it.value().toInt());
    const QJsonObject ev = o.value(QStringLiteral("evs")).toObject();
    for (auto it = ev.begin(); it != ev.end(); ++it) m.evs.insert(it.key(), it.value().toInt());
    return m;
}
QJsonObject vmMonToJson(const PartyMon &m) {
    QJsonObject o;
    o.insert(QStringLiteral("nick"), m.nick);
    o.insert(QStringLiteral("species"), m.species);
    o.insert(QStringLiteral("gender"), m.gender);
    o.insert(QStringLiteral("item"), m.item);
    o.insert(QStringLiteral("level"), m.level);
    o.insert(QStringLiteral("ability"), m.ability);
    o.insert(QStringLiteral("nature"), m.nature);
    o.insert(QStringLiteral("ball"), m.ball);
    o.insert(QStringLiteral("happiness"), m.happiness);
    o.insert(QStringLiteral("shiny"), m.shiny);
    o.insert(QStringLiteral("dynamax"), m.dynamax);
    o.insert(QStringLiteral("gmax"), m.gmax);
    o.insert(QStringLiteral("tera"), m.tera);
    QJsonArray mv;
    for (const QString &x : m.moves) mv.append(x);
    o.insert(QStringLiteral("moves"), mv);
    QJsonArray ex;
    for (const QString &x : m.extra) ex.append(x);
    o.insert(QStringLiteral("extra"), ex);
    QJsonObject iv, ev;
    for (auto it = m.ivs.constBegin(); it != m.ivs.constEnd(); ++it) iv.insert(it.key(), it.value());
    for (auto it = m.evs.constBegin(); it != m.evs.constEnd(); ++it) ev.insert(it.key(), it.value());
    o.insert(QStringLiteral("ivs"), iv);
    o.insert(QStringLiteral("evs"), ev);
    return o;
}
QJsonObject vmEntryToJson(const VarMonEntry &e) {
    QJsonObject o;
    o.insert(QStringLiteral("enabled"), e.enabled);
    o.insert(QStringLiteral("replaces"), e.replaces);
    o.insert(QStringLiteral("var"), e.var);
    o.insert(QStringLiteral("op"), e.op);
    o.insert(QStringLiteral("value"), e.value);
    o.insert(QStringLiteral("var2"), e.var2);
    o.insert(QStringLiteral("op2"), e.op2);
    o.insert(QStringLiteral("value2"), e.value2);
    o.insert(QStringLiteral("mon"), vmMonToJson(e.mon));
    return o;
}
VarMonEntry vmEntryFromJson(const QJsonObject &o) {
    VarMonEntry e;
    e.enabled = o.value(QStringLiteral("enabled")).toBool(true);
    e.replaces = o.value(QStringLiteral("replaces")).toInt();
    e.var = vmStr(o.value(QStringLiteral("var")));
    e.op = vmStr(o.value(QStringLiteral("op")));
    if (e.op.isEmpty()) e.op = QStringLiteral("==");
    e.value = o.value(QStringLiteral("value")).toInt();
    e.var2 = vmStr(o.value(QStringLiteral("var2")));
    e.op2 = vmStr(o.value(QStringLiteral("op2")));
    if (e.op2.isEmpty()) e.op2 = QStringLiteral("==");
    e.value2 = o.value(QStringLiteral("value2")).toInt();
    e.mon = vmMonFromJson(o.value(QStringLiteral("mon")).toObject());
    return e;
}
QJsonObject vmTrainerToJson(const VmTrainer &tr) {
    QJsonObject dd;
    for (auto d = tr.constBegin(); d != tr.constEnd(); ++d) {
        if (d.value().isEmpty()) continue;
        QJsonArray arr;
        for (const VarMonEntry &e : d.value()) arr.append(vmEntryToJson(e));
        dd.insert(d.key(), arr);
    }
    return dd;
}
QString vmTrainerJson(const VmTrainer &tr) {
    return QString::fromUtf8(QJsonDocument(vmTrainerToJson(tr)).toJson(QJsonDocument::Compact));
}
QByteArray vmToJson(const VmData &data) {
    QJsonObject root;
    for (auto t = data.constBegin(); t != data.constEnd(); ++t) {
        const QJsonObject dd = vmTrainerToJson(t.value());
        if (!dd.isEmpty()) root.insert(t.key(), dd);
    }
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}
bool vmLoadFile(const QString &dir, VmData *out, QString *err) {
    out->clear();
    QFile f(vmJsonPath(dir));
    if (!f.exists()) return true;
    if (!f.open(QIODevice::ReadOnly)) {
        *err = QString::fromUtf8("Não consegui abrir %1.").arg(f.fileName());
        return false;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        *err = QString::fromUtf8("trainer_var_mons.json inválido (%1).").arg(pe.errorString());
        return false;
    }
    const QJsonObject root = doc.object();
    for (auto t = root.begin(); t != root.end(); ++t) {
        const QJsonObject dd = t.value().toObject();
        for (auto d = dd.begin(); d != dd.end(); ++d) {
            if (!d.value().isArray()) {
                *err = QString::fromUtf8("trainer_var_mons.json está no formato antigo (%1/%2); abra uma vez no Python para migrar.")
                           .arg(t.key(), d.key());
                return false;
            }
            QList<VarMonEntry> lst;
            const QJsonArray arr = d.value().toArray();
            for (const QJsonValue &x : arr) lst << vmEntryFromJson(x.toObject());
            if (!lst.isEmpty()) (*out)[t.key()][d.key()] = lst;
        }
    }
    return true;
}

// ---- constantes e struct TrainerMon (porta de varmon_c_mon) ----
QSet<QString> vmToSet(const QStringList &l) {
    QSet<QString> s;
    for (const QString &x : l) s.insert(x);
    return s;
}
struct VmConsts {
    QSet<QString> species, items, moves, abilities, natures;
    QString tmonBody;
    QString dir;
    QString incAll;
    bool incLoaded = false;
    bool hasSymbol(const QString &name) {
        if (!incLoaded) {
            const QStringList hs = vmIncludeHeaders(dir);
            for (const QString &h : hs) {
                QString t;
                bool c = false;
                if (vmReadText(h, &t, &c)) incAll += t + QLatin1Char('\n');
            }
            incLoaded = true;
        }
        return incAll.contains(name);
    }
};
VmConsts vmMakeConsts(const QString &dir) {
    VmConsts c;
    c.dir = dir;
    c.species = vmToSet(TrainerParty::scanConstants(dir, QStringLiteral("SPECIES_"), {QStringLiteral("species")}));
    c.items = vmToSet(TrainerParty::scanConstants(dir, QStringLiteral("ITEM_"), {QStringLiteral("items")}));
    c.moves = vmToSet(TrainerParty::scanConstants(dir, QStringLiteral("MOVE_"), {QStringLiteral("moves")}));
    c.abilities = vmToSet(TrainerParty::scanConstants(dir, QStringLiteral("ABILITY_"), {QStringLiteral("abilit")}));
    c.natures = vmToSet(TrainerParty::scanConstants(dir, QStringLiteral("NATURE_"),
                                                    {QStringLiteral("pokemon"), QStringLiteral("nature")}));
    static const QRegularExpression rx(QStringLiteral("struct\\s+TrainerMon\\s*\\n?\\s*\\{(.*?)\\n\\};"),
                                       QRegularExpression::DotMatchesEverythingOption);
    const QStringList hs = vmIncludeHeaders(dir);
    for (const QString &h : hs) {
        QString t;
        bool cr = false;
        if (!vmReadText(h, &t, &cr)) continue;
        const QRegularExpressionMatch m = rx.match(t);
        if (m.hasMatch()) {
            c.tmonBody = m.captured(1);
            break;
        }
    }
    return c;
}
QString vmStatConst(const QString &k) {
    if (k == QLatin1String("HP")) return QStringLiteral("STAT_HP");
    if (k == QLatin1String("Atk")) return QStringLiteral("STAT_ATK");
    if (k == QLatin1String("Def")) return QStringLiteral("STAT_DEF");
    if (k == QLatin1String("Spe")) return QStringLiteral("STAT_SPEED");
    if (k == QLatin1String("SpA")) return QStringLiteral("STAT_SPATK");
    return QStringLiteral("STAT_SPDEF");
}
bool vmYes(const QString &s) {
    const QString l = s.trimmed().toLower();
    return l == QLatin1String("yes") || l == QLatin1String("true") || l == QLatin1String("1");
}
bool vmDigits(const QString &s) {
    return QRegularExpression(QStringLiteral("^\\d+$")).match(s).hasMatch();
}

bool vmCMon(VmConsts &c, const PartyMon &m, const QString &where, QString *body, QStringList *warns, QString *err) {
    if (c.tmonBody.isEmpty()) {
        *err = QString::fromUtf8("não achei struct TrainerMon em include/ - não sei quais campos existem");
        return false;
    }
    QString out;
    auto has = [&c](const QString &f) {
        return QRegularExpression(QStringLiteral("\\b") + f + QStringLiteral("\\b")).match(c.tmonBody).hasMatch();
    };
    auto isPtr = [&c](const QString &f) {
        return QRegularExpression(QStringLiteral("\\*\\s*") + f + QStringLiteral("\\b")).match(c.tmonBody).hasMatch();
    };
    auto isArr = [&c](const QString &f) {
        return QRegularExpression(QStringLiteral("\\b") + f + QStringLiteral("\\s*\\[")).match(c.tmonBody).hasMatch();
    };
    auto put = [&](const QString &f, const QString &v) {
        if (has(f))
            out += QStringLiteral("    .") + f + QStringLiteral(" = ") + v + QStringLiteral(",\n");
        else
            warns->append(QString::fromUtf8("campo .%1 não existe em struct TrainerMon - ignorado").arg(f));
    };
    auto cst = [&](const QString &val, const QString &prefix, const QSet<QString> &set, const QString &what,
                   QString *res) -> bool {
        QString s = val.trimmed();
        res->clear();
        if (s.isEmpty()) return true;
        if (!s.startsWith(prefix)) {
            s.remove(QLatin1Char('\''));
            s.remove(QChar(0x2019));
            s = s.toUpper();
            s.replace(QRegularExpression(QStringLiteral("[^A-Z0-9]+")), QStringLiteral("_"));
            s.remove(QRegularExpression(QStringLiteral("^_+|_+$")));
            s = prefix + s;
        }
        if (!set.contains(s)) {
            *err = QString::fromUtf8("%1: %2 '%3' não existe nas constantes do projeto").arg(where, what, s);
            return false;
        }
        *res = s;
        return true;
    };
    QString r;
    if (!cst(m.species, QStringLiteral("SPECIES_"), c.species, QStringLiteral("species"), &r)) return false;
    if (r.isEmpty()) {
        *err = QString::fromUtf8("%1: Pokémon sem species").arg(where);
        return false;
    }
    put(QStringLiteral("species"), r);
    const QString nick = m.nick.trimmed();
    if (!nick.isEmpty()) {
        QString n = nick;
        n.remove(QLatin1Char('\\'));
        n.remove(QLatin1Char('"'));
        put(QStringLiteral("nickname"), QStringLiteral("COMPOUND_STRING(\"") + n + QStringLiteral("\")"));
    }
    const QString g = m.gender.trimmed().toUpper();
    if (g == QLatin1String("M") || g == QLatin1String("F")) {
        const QString sym = g == QLatin1String("M") ? QStringLiteral("TRAINER_MON_MALE") : QStringLiteral("TRAINER_MON_FEMALE");
        if (c.hasSymbol(sym)) put(QStringLiteral("gender"), sym);
        else warns->append(QString::fromUtf8("%1 não existe - gender ignorado").arg(sym));
    }
    if (!cst(m.item, QStringLiteral("ITEM_"), c.items, QStringLiteral("item"), &r)) return false;
    if (!r.isEmpty()) put(QStringLiteral("heldItem"), r);
    QString lv = m.level.trimmed();
    if (lv.isEmpty()) lv = QStringLiteral("100");
    if (!vmDigits(lv) || lv.toInt() < 1 || lv.toInt() > 100) {
        *err = QString::fromUtf8("%1: level inválido (%2)").arg(where, lv);
        return false;
    }
    put(QStringLiteral("lvl"), lv);
    QStringList mvs;
    for (const QString &x : m.moves) {
        if (x.trimmed().isEmpty()) continue;
        if (!cst(x, QStringLiteral("MOVE_"), c.moves, QStringLiteral("move"), &r)) return false;
        mvs << r;
    }
    if (!mvs.isEmpty()) put(QStringLiteral("moves"), QStringLiteral("{") + mvs.join(QStringLiteral(", ")) + QStringLiteral("}"));
    if (!cst(m.ability, QStringLiteral("ABILITY_"), c.abilities, QStringLiteral("ability"), &r)) return false;
    if (!r.isEmpty()) put(QStringLiteral("ability"), r);
    if (!cst(m.nature, QStringLiteral("NATURE_"), c.natures, QStringLiteral("nature"), &r)) return false;
    if (!r.isEmpty()) put(QStringLiteral("nature"), r);
    QString b = m.ball.trimmed();
    if (!b.isEmpty()) {
        if (!b.startsWith(QLatin1String("ITEM_")) && !b.startsWith(QLatin1String("BALL_"))) {
            QString up = b.toUpper();
            up.replace(QRegularExpression(QStringLiteral("[^A-Z0-9]+")), QStringLiteral("_"));
            up.remove(QRegularExpression(QStringLiteral("^_+|_+$")));
            b = QStringLiteral("ITEM_") + (up.endsWith(QLatin1String("_BALL")) ? up : up + QStringLiteral("_BALL"));
        }
        if (b.startsWith(QLatin1String("ITEM_")) && !c.items.contains(b)) {
            *err = QString::fromUtf8("%1: ball '%2' não existe nas constantes").arg(where, b);
            return false;
        }
        put(QStringLiteral("ball"), b);
    }
    if (vmDigits(m.happiness.trimmed())) put(QStringLiteral("friendship"), m.happiness.trimmed());
    if (vmYes(m.shiny)) put(QStringLiteral("isShiny"), QStringLiteral("TRUE"));
    QString tt = m.tera.trimmed().toUpper();
    tt.replace(QLatin1Char(' '), QLatin1Char('_'));
    if (tt.startsWith(QLatin1String("TYPE_"))) tt = tt.mid(5);
    if (!tt.isEmpty()) {
        bool okT = false;
        for (const char *t : kTypes)
            if (QString::fromLatin1(t).toUpper() == tt) okT = true;
        if (!okT) {
            *err = QString::fromUtf8("%1: Tera Type '%2' inválido").arg(where, m.tera);
            return false;
        }
        put(QStringLiteral("teraType"), QStringLiteral("TYPE_") + tt);
    }
    if (vmDigits(m.dynamax.trimmed())) put(QStringLiteral("dynamaxLevel"), m.dynamax.trimmed());
    if (vmYes(m.gmax)) put(QStringLiteral("gigantamaxFactor"), QStringLiteral("TRUE"));
    auto stats = [&](const QString &f, const QMap<QString, int> &d, int dflt) {
        if (d.isEmpty()) return;
        if (!has(f)) {
            warns->append(QString::fromUtf8("campo .%1 não existe em struct TrainerMon - ignorado").arg(f));
            return;
        }
        QStringList vals;
        for (const QString &k : TrainerParty::statNames())
            vals << QStringLiteral("[%1] = %2").arg(vmStatConst(k)).arg(d.contains(k) ? d.value(k) : dflt);
        const QString v = vals.join(QStringLiteral(", "));
        if (isPtr(f)) put(f, QStringLiteral("(const u8[NUM_STATS]){") + v + QStringLiteral("}"));
        else if (isArr(f)) put(f, QStringLiteral("{") + v + QStringLiteral("}"));
        else warns->append(QString::fromUtf8("campo .%1 não é ponteiro nem array - ignorado").arg(f));
    };
    stats(QStringLiteral("ev"), m.evs, 0);
    stats(QStringLiteral("iv"), m.ivs, 31);
    for (const QString &x : m.extra) {
        if (!x.trimmed().isEmpty()) {
            warns->append(QString::fromUtf8("linhas não reconhecidas do Pokémon foram ignoradas"));
            break;
        }
    }
    *body = out;
    return true;
}

// ---- trainer_var_mons.h (porta de varmon_write_h) ----
const char kVmHdrHead[] = R"HDR(// AUTO-GERADO por trainer_tool_web.py - nao edite a mao (use a aba Variacoes).
// Variacao = Pokemon completo que substitui o slot monIndex do time quando a condicao bate.
// Condicao: (var op value) E, se var2 != 0, (var2 op2 value2). A primeira que bater vale.
#ifndef GUARD_TRAINER_VAR_MONS_H
#define GUARD_TRAINER_VAR_MONS_H

#include "global.h"
#include "data.h"
#include "constants/opponents.h"
#include "constants/species.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/abilities.h"
#include "constants/pokemon.h"
#include "constants/trainers.h"
#include "constants/vars.h"
#include "event_data.h"

enum { TVM_EQ, TVM_NE, TVM_LT, TVM_LE, TVM_GT, TVM_GE };

)HDR";
const char kVmHdrMid[] = R"HDR(struct TrainerVarMon
{
    u16 trainerId;
    u8 difficulty;
    u8 monIndex;
    u16 var;
    u8 op;
    u16 value;
    u16 var2;
    u8 op2;
    u16 value2;
    const struct TrainerMon *mon;
};

static const struct TrainerVarMon sTrainerVarMons[] =
{
)HDR";
const char kVmHdrTail[] = R"HDR(    { TRAINER_NONE, 0, 0, 0, 0, 0, 0, 0, 0, NULL }, // sentinela
};

static inline bool32 TrainerVarMonCmp(u16 a, u8 op, u16 b)
{
    switch (op)
    {
    case TVM_NE: return a != b;
    case TVM_LT: return a < b;
    case TVM_LE: return a <= b;
    case TVM_GT: return a > b;
    case TVM_GE: return a >= b;
    default: return a == b;
    }
}

static inline const struct TrainerVarMon *FindTrainerVarMon(u16 trainerId, u8 difficulty, u8 monIndex)
{
    u32 i;
    for (i = 0; i < ARRAY_COUNT(sTrainerVarMons); i++)
    {
        const struct TrainerVarMon *e = &sTrainerVarMons[i];
        if (e->trainerId == trainerId && e->difficulty == difficulty && e->monIndex == monIndex
         && e->mon != NULL && TrainerVarMonCmp(VarGet(e->var), e->op, e->value)
         && (e->var2 == 0 || TrainerVarMonCmp(VarGet(e->var2), e->op2, e->value2)))
            return e;
    }
    return NULL;
}

// devolve o Pokemon completo da variacao (ou o original se nenhuma bater)
static inline const struct TrainerMon *GetTrainerVarMon(u16 trainerId, u8 difficulty, u8 monIndex, const struct TrainerMon *orig)
{
    const struct TrainerVarMon *e = FindTrainerVarMon(trainerId, difficulty, monIndex);
    return e ? e->mon : orig;
}

// compatibilidade com o hook antigo: so a species
static inline u16 GetTrainerVarMonSpecies(u16 trainerId, u8 difficulty, u8 monIndex, u16 species)
{
    const struct TrainerVarMon *e = FindTrainerVarMon(trainerId, difficulty, monIndex);
    return e ? e->mon->species : species;
}

#endif // GUARD_TRAINER_VAR_MONS_H
)HDR";

QString vmGenHeader(VmConsts &c, const VmData &data, QStringList *log, int *rowCount) {
    QString mons, rows;
    int n = 0;
    for (auto t = data.constBegin(); t != data.constEnd(); ++t) {
        for (const char *dn : kDiffNames) {
            const QString d = QString::fromLatin1(dn);
            const QList<VarMonEntry> lst = t.value().value(d);
            for (const VarMonEntry &e : lst) {
                if (!(e.enabled && !e.var.isEmpty())) continue;
                QString body, err;
                QStringList warns;
                const QString where = t.key() + QStringLiteral(" (") + d + QStringLiteral(")");
                if (!vmCMon(c, e.mon, where, &body, &warns, &err)) {
                    log->append(QString::fromUtf8("[aviso] variação ignorada: ") + err);
                    continue;
                }
                for (const QString &w : warns)
                    log->append(QStringLiteral("[aviso] ") + t.key() + QStringLiteral(": ") + w);
                const QString idx = QStringLiteral("%1").arg(n, 3, 10, QLatin1Char('0'));
                mons += QStringLiteral("static const struct TrainerMon sTVMon_") + idx + QStringLiteral(" =\n{\n") + body +
                        QStringLiteral("};\n\n");
                const bool two = !e.var2.isEmpty();
                QString row = QStringLiteral("    { %1, DIFFICULTY_%2, %3, %4, %5, %6, ")
                                  .arg(t.key(), d.toUpper(), QString::number(e.replaces), e.var, vmOpC(e.op),
                                       QString::number(e.value));
                row += QStringLiteral("%1, %2, %3, &sTVMon_%4 },\n")
                           .arg(two ? e.var2 : QStringLiteral("0"), two ? vmOpC(e.op2) : QStringLiteral("TVM_EQ"),
                                QString::number(two ? e.value2 : 0), idx);
                rows += row;
                n++;
            }
        }
    }
    *rowCount = n;
    QString out = QString::fromLatin1(kVmHdrHead);
    out += mons;
    out += QString::fromLatin1(kVmHdrMid);
    out += rows;
    out += QString::fromLatin1(kVmHdrTail);
    return out;
}

// ---- validacao (porta de varmon_prepare) ----
bool vmValidate(VmConsts &c, const TrainerEntry &te, const VmTrainer &work, const QSet<QString> &names, VmTrainer *out,
                QString *err) {
    out->clear();
    for (const char *dn : kDiffNames) {
        const QString d = QString::fromLatin1(dn);
        const QList<VarMonEntry> lst = work.value(d);
        if (lst.isEmpty()) continue;
        auto b = te.blocks.constFind(d);
        if (b == te.blocks.constEnd()) b = te.blocks.constFind(QStringLiteral("Normal"));
        const int nm = b == te.blocks.constEnd() ? 0 : b->mons.size();
        QList<VarMonEntry> res;
        for (int k = 0; k < lst.size(); k++) {
            VarMonEntry e = lst.at(k);
            const QString where = QString::fromUtf8("Variação #%1 (%2)").arg(k + 1).arg(d);
            if (e.mon.species.trimmed().isEmpty()) {
                *err = where + QString::fromUtf8(": escolha a species do Pokémon");
                return false;
            }
            if (e.replaces < 0 || e.replaces >= nm) {
                *err = where + QString::fromUtf8(": o Pokémon substituído não existe no time %1").arg(d);
                return false;
            }
            e.var = e.var.trimmed();
            e.var2 = e.var2.trimmed();
            if (!names.contains(e.var)) {
                *err = where + QString::fromUtf8(": escolha uma var válida para A (definida em vars.h)");
                return false;
            }
            if (!e.var2.isEmpty() && !names.contains(e.var2)) {
                *err = where + QString::fromUtf8(": var B '%1' não existe em vars.h").arg(e.var2);
                return false;
            }
            if (!e.var2.isEmpty() && e.var2 == e.var) {
                *err = where + QString::fromUtf8(": A e B são a mesma var");
                return false;
            }
            if (!vmOpOk(e.op) || (!e.var2.isEmpty() && !vmOpOk(e.op2))) {
                *err = where + QString::fromUtf8(": operador inválido");
                return false;
            }
            if (e.value < 0 || e.value > 65535 || e.value2 < 0 || e.value2 > 65535) {
                *err = where + QString::fromUtf8(": valor deve ficar entre 0 e 65535");
                return false;
            }
            if (e.var2.isEmpty()) {
                e.op2 = QStringLiteral("==");
                e.value2 = 0;
            }
            QString body;
            QStringList warns;
            if (!vmCMon(c, e.mon, where, &body, &warns, err)) return false;
            res << e;
        }
        (*out)[d] = res;
    }
    return true;
}

// ---- uso das vars (porta de varmon_usage) ----
QMap<QString, QStringList> vmUsageOf(const VmData &disk, const VmData &work) {
    QMap<QString, QStringList> out;
    QStringList tids = disk.keys() + work.keys();
    tids.removeDuplicates();
    tids.sort();
    for (const QString &tid : tids) {
        const VmTrainer tr = work.contains(tid) ? work.value(tid) : disk.value(tid);
        for (auto d = tr.constBegin(); d != tr.constEnd(); ++d) {
            for (int k = 0; k < d.value().size(); k++) {
                const VarMonEntry &e = d.value().at(k);
                if (!e.enabled) continue;
                const QString label = tid + QString::fromUtf8(" variação #%1 (%2)").arg(k + 1).arg(d.key());
                if (!e.var.isEmpty()) out[e.var] << label;
                if (!e.var2.isEmpty()) out[e.var2] << label;
            }
        }
    }
    return out;
}

QComboBox *vmMakeOpCombo(const QString &cur) {
    auto *c = new QComboBox;
    for (int i = 0; i < 6; i++) c->addItem(QString::fromLatin1(kVmOps[i]));
    c->setCurrentIndex(qMax(0, c->findText(cur.isEmpty() ? QStringLiteral("==") : cur)));
    return c;
}
QString vmUsers(const QStringList &l) {
    if (l.isEmpty()) return QString::fromUtf8("ninguém mais");
    if (l.size() <= 6) return l.join(QStringLiteral(", "));
    return l.mid(0, 6).join(QStringLiteral(", ")) + QString::fromUtf8(" ... (+%1)").arg(l.size() - 6);
}
} // namespace

QMap<QString, QList<VarMonEntry>> &TrainersPage::varsWorkFor(const QString &tid) {
    auto it = vmWork.find(tid);
    if (it == vmWork.end()) it = vmWork.insert(tid, vmDisk.value(tid));
    return it.value();
}

const QMap<QString, QList<VarMonEntry>> &TrainersPage::varsViewFor(const QString &tid) const {
    static const QMap<QString, QList<VarMonEntry>> empty;
    auto w = vmWork.constFind(tid);
    if (w != vmWork.constEnd()) return w.value();
    auto d = vmDisk.constFind(tid);
    if (d != vmDisk.constEnd()) return d.value();
    return empty;
}

bool TrainersPage::varsDirty(const QString &tid) const {
    auto w = vmWork.constFind(tid);
    if (w == vmWork.constEnd()) return false;
    return vmTrainerJson(w.value()) != vmTrainerJson(vmDisk.value(tid));
}

VarMonEntry *TrainersPage::varsEdit(int k) {
    if (currentId.isEmpty()) return nullptr;
    QList<VarMonEntry> &l = varsWorkFor(currentId)[selectedDifficulty()];
    return (k >= 0 && k < l.size()) ? &l[k] : nullptr;
}

void TrainersPage::varsLoadInfo() {
    vmVarsPath = vmVarsFile(projectDir);
    vmNewDefined.clear();
    vmExisting.clear();
    QString t;
    bool crlf = false;
    if (!vmReadText(vmVarsPath, &t, &crlf)) return;
    vmNewDefined = vmDefinedNames(t);
    vmExisting = vmExistingVars(t);
}

bool TrainersPage::varsEnsureLoaded() {
    if (vmLoadedDir == projectDir) return vmLoadedOk;
    VmData d;
    QString err;
    vmLoadedOk = vmLoadFile(projectDir, &d, &err);
    vmDisk = vmLoadedOk ? d : VmData();
    vmErr = err;
    vmWork.clear();
    varsLoadInfo();
    vmLoadedDir = projectDir;
    if (!vmLoadedOk) logError(QStringLiteral("Variações: ") + err);
    else logInfo(QString::fromUtf8("Variações: %1 trainer(s) com variações; %2 das 25 vars novas definidas; %3 vars do jogo")
                     .arg(vmDisk.size()).arg(vmNewDefined.size()).arg(vmExisting.size()));
    return vmLoadedOk;
}

QString TrainersPage::varsTitleFor(int k) {
    const VarMonEntry e = varsViewFor(currentId).value(selectedDifficulty()).value(k);
    QList<PartyMon> *mons = currentMons();
    QString team = QString::fromUtf8("(inexistente)");
    if (mons && e.replaces >= 0 && e.replaces < mons->size())
        team = mons->at(e.replaces).species.trimmed().isEmpty() ? QStringLiteral("?") : mons->at(e.replaces).species.trimmed();
    QString s = QString::fromUtf8("⚡#%1  %2  —  ").arg(k + 1).arg(vmMonTitle(e.mon));
    s += (e.var.isEmpty() ? QStringLiteral("?") : e.var) + QStringLiteral(" ") + e.op + QStringLiteral(" ") +
         QString::number(e.value);
    if (!e.var2.isEmpty())
        s += QString::fromUtf8(" E ") + e.var2 + QStringLiteral(" ") + e.op2 + QStringLiteral(" ") + QString::number(e.value2);
    s += QString::fromUtf8("  →  substitui #%1 %2").arg(e.replaces + 1).arg(team);
    return s;
}

QComboBox *TrainersPage::varsMakeVarCombo(const QString &cur, bool allowNone) {
    auto *cb = new QComboBox;
    cb->setMaxVisibleItems(8);
    cb->setStyleSheet(QStringLiteral("QComboBox { combobox-popup: 0; }"));
    cb->addItem(allowNone ? QString::fromUtf8("(nenhuma)") : QString::fromUtf8("(escolha a var)"), QString());
    for (const QString &n : vmNewDefined) cb->addItem(n, n);
    const bool showEx = vmShowEx && vmShowEx->isChecked();
    if (showEx || vmExisting.contains(cur))
        for (const QString &n : vmExisting) cb->addItem(n + QString::fromUtf8("  (do jogo)"), n);
    int ix = cb->findData(cur);
    if (ix < 0 && !cur.isEmpty()) {
        cb->addItem(cur, cur);
        ix = cb->count() - 1;
    }
    cb->setCurrentIndex(ix < 0 ? 0 : ix);
    return cb;
}

QWidget *TrainersPage::buildVarsTab() {
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    vmHint = new QLabel;
    vmHint->setWordWrap(true);
    vmHint->setTextFormat(Qt::RichText);
    v->addWidget(vmHint);
    vmInfo = new QLabel;
    vmInfo->setWordWrap(true);
    vmInfo->setTextFormat(Qt::RichText);
    v->addWidget(vmInfo);
    vmCreateBtn = new QPushButton(QString::fromUtf8("Criar as 25 vars (VAR_TRAINER_MON_01..25)"));
    vmCreateBtn->setVisible(false);
    v->addWidget(vmCreateBtn, 0, Qt::AlignLeft);
    vmShowEx = new QCheckBox;
    v->addWidget(vmShowEx);
    vmSlotBox = new QGroupBox(QString::fromUtf8("Ferramentas por Pokémon do time (copiar / colar variações)"));
    auto *slayout = new QVBoxLayout(vmSlotBox);
    auto *srow = new QHBoxLayout;
    srow->addWidget(new QLabel(QString::fromUtf8("Pokémon do time")));
    vmSlotCombo = new QComboBox;
    srow->addWidget(vmSlotCombo, 1);
    slayout->addLayout(srow);
    vmSlotInfo = new QLabel;
    slayout->addWidget(vmSlotInfo);
    auto *brow = new QHBoxLayout;
    vmCopySlotBtn = new QPushButton;
    vmPasteSlotBtn = new QPushButton;
    brow->addWidget(vmCopySlotBtn);
    brow->addWidget(vmPasteSlotBtn);
    brow->addStretch(1);
    slayout->addLayout(brow);
    v->addWidget(vmSlotBox);
    connect(vmSlotCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        vmSlot = vmSlotCombo->currentData().toInt();
        varsSlotLabels();
    });
    connect(vmCopySlotBtn, &QPushButton::clicked, this, [this]() { varsCopySlot(); });
    connect(vmPasteSlotBtn, &QPushButton::clicked, this, [this]() { varsPasteSlot(); });
    auto *row = new QHBoxLayout;
    vmSaveBtn = new QPushButton(QString::fromUtf8("💾 Salvar variações (JSON + .h)"));
    row->addWidget(vmSaveBtn);
    row->addStretch(1);
    v->addLayout(row);
    vmCards = new QVBoxLayout;
    vmCards->setSpacing(6);
    v->addLayout(vmCards);
    vmAddBtn = new QPushButton(QString::fromUtf8("+ Nova variação"));
    v->addWidget(vmAddBtn, 0, Qt::AlignLeft);
    v->addStretch(1);
    scroll->setWidget(w);
    vmRoot = scroll;

    connect(vmShowEx, &QCheckBox::toggled, this, [this](bool) { varsRefresh(); });
    connect(vmAddBtn, &QPushButton::clicked, this, [this]() { varsAdd(); });
    connect(vmSaveBtn, &QPushButton::clicked, this, [this]() { varsSave(); });
    vmSaveBtn->setVisible(false); // grava pelo 💾 Salvar trainer
    connect(vmCreateBtn, &QPushButton::clicked, this, [this]() {
        if (QMessageBox::question(this, QString::fromUtf8("Criar vars"),
                                  QString::fromUtf8("Criar as 25 vars novas VAR_TRAINER_MON_01..25 em vars.h e aumentar VARS_END?\n"
                                                    "(cria .bak; saves antigos podem quebrar)")) != QMessageBox::Yes)
            return;
        QStringList log;
        QString err;
        const bool ok = vmCreateVars(projectDir, &log, &err);
        for (const QString &l : log) logInfo(l);
        if (!ok) {
            logError(err);
            setStatus(err, true);
            return;
        }
        setStatus(log.isEmpty() ? QString::fromUtf8("Vars criadas.") : log.last());
        varsLoadInfo();
        varsRefresh();
    });
    return scroll;
}

void TrainersPage::varsRefresh() {
    if (!vmCards || !tabs || tabs->currentWidget() != vmRoot) return;
    for (QWidget *w : vmWidgets) {
        vmCards->removeWidget(w);
        w->hide();
        w->deleteLater();
    }
    vmWidgets.clear();
    const bool ok = varsEnsureLoaded();
    QString info;
    if (!ok)
        info += QStringLiteral("<span style='color:#c33'>") + vmErr.toHtmlEscaped() +
                QString::fromUtf8(" Edição e gravação bloqueadas para não perder dados.</span><br>");
    const bool missing = vmNewDefined.size() < kVmN;
    if (missing)
        info += QString::fromUtf8("<span style='color:#c33'>As 25 vars novas ainda não existem (%1/25).</span>").arg(vmNewDefined.size());
    vmInfo->setText(info);
    vmInfo->setVisible(!info.isEmpty());
    vmCreateBtn->setVisible(missing);
    vmShowEx->setText(QString::fromUtf8("mostrar também vars já existentes do jogo (%1) - só leitura, nunca alteradas").arg(vmExisting.size()));

    QList<PartyMon> *mons = currentMons();
    const QString diff = selectedDifficulty();
    const QString key = currentId + QLatin1Char('|') + diff;
    if (key != vmOpenKey) {
        vmOpenKey = key;
        vmOpen.clear();
    }
    const bool can = ok && !currentId.isEmpty() && mons;
    vmAddBtn->setEnabled(can);
    varsSlotUpdate(can);
    vmSaveBtn->setEnabled(can);
    if (currentId.isEmpty() || !mons) {
        vmHint->setText(currentId.isEmpty() ? QString::fromUtf8("Selecione um trainer na lista.")
                                            : QString::fromUtf8("Este trainer não tem bloco desta dificuldade."));
        return;
    }
    const int id = diffGroup->checkedId();
    const QString label = (id >= 0 && id <= 2) ? QString::fromUtf8(kDiffLabels[id]) : QString::fromUtf8("Médio");
    QString hint = QString::fromUtf8("Time <b>%1</b>. Cada variação é um Pokémon <b>completo</b> que entra no lugar de um slot do "
                                     "time quando a condição bate. A <b>primeira</b> que bater (na ordem abaixo) vale; nenhuma "
                                     "batendo = Pokémon normal do time. Vars começam em 0. Grava em trainer_var_mons.json e "
                                     "src/data/trainer_var_mons.h (independente do .party).").arg(label);
    if (varsDirty(currentId))
        hint += QString::fromUtf8("<br><b style='color:#c60'>Variações deste trainer com alterações não salvas.</b>");
    vmHint->setText(hint);

    const QMap<QString, QStringList> usage = vmUsageOf(vmDisk, vmWork);
    const QList<VarMonEntry> list = varsViewFor(currentId).value(diff);
    if (list.isEmpty()) {
        auto *none = new QLabel(QString::fromUtf8("Nenhuma variação neste time."));
        vmCards->addWidget(none);
        vmWidgets << none;
    }
    for (int k = 0; k < list.size(); k++) {
        QWidget *card = varsBuildCard(k, usage);
        vmCards->addWidget(card);
        vmWidgets << card;
    }
}

QWidget *TrainersPage::varsBuildCard(int k, const QMap<QString, QStringList> &usage) {
    const VarMonEntry e = varsViewFor(currentId).value(selectedDifficulty()).value(k);
    auto *box = new QFrame;
    box->setFrameShape(QFrame::StyledPanel);
    box->setObjectName(QStringLiteral("vmBox"));
    box->setStyleSheet(QStringLiteral("QFrame#vmBox{border-left:4px solid %1;}")
                           .arg(e.enabled ? QStringLiteral("#2a7") : QStringLiteral("#999")));
    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(6, 4, 6, 6);
    auto *head = new QHBoxLayout;
    auto *arrow = new QToolButton;
    arrow->setAutoRaise(true);
    const bool open = vmOpen.contains(k);
    arrow->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
    auto *pic = new QLabel;
    pic->setFixedSize(32, 32);
    pic->setAlignment(Qt::AlignCenter);
    {
        const QPixmap pm = monPic(e.mon.species);
        if (!pm.isNull()) pic->setPixmap(pm.scaled(32, 32, Qt::KeepAspectRatio, Qt::FastTransformation));
    }
    auto *title = new QLabel(varsTitleFor(k));
    title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    title->setToolTip(varsTitleFor(k));
    QFont f = title->font();
    f.setBold(true);
    title->setFont(f);
    head->addWidget(arrow);
    head->addWidget(pic);
    head->addWidget(title, 1);
    auto addBtn = [head](const QString &text, const QString &tip) {
        auto *b = new QToolButton;
        b->setText(text);
        b->setToolTip(tip);
        head->addWidget(b);
        return b;
    };
    QToolButton *up = addBtn(QString::fromUtf8("↑"), QString::fromUtf8("Subir (a primeira que bater vale)"));
    QToolButton *down = addBtn(QString::fromUtf8("↓"), QString::fromUtf8("Descer"));
    QToolButton *dup = addBtn(QString::fromUtf8("Copiar"),
                              QString::fromUtf8("Copia esta variação: cria uma cópia logo abaixo"));
    QToolButton *del = addBtn(QString::fromUtf8("✕"), QString::fromUtf8("Apagar esta variação"));
    del->setStyleSheet(QStringLiteral("color:#c33;"));
    v->addLayout(head);
    auto *body = new QWidget;
    v->addWidget(body);
    body->setVisible(open);
    if (open) {
        varsFillBody(body, title, k, usage);
        body->setProperty("built", true);
    }
    connect(arrow, &QToolButton::clicked, this, [this, k, arrow, body, title, usage]() {
        const bool on = !body->isVisible();
        body->setVisible(on);
        arrow->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
        if (on) vmOpen.insert(k);
        else vmOpen.remove(k);
        if (on && !body->property("built").toBool()) {
            varsFillBody(body, title, k, usage);
            body->setProperty("built", true);
        }
    });
    connect(up, &QToolButton::clicked, this, [this, k]() {
        QList<VarMonEntry> &l = varsWorkFor(currentId)[selectedDifficulty()];
        if (k <= 0 || k >= l.size()) return;
        std::swap(l[k], l[k - 1]);
        vmOpen.clear();
        varsRefresh();
    });
    connect(down, &QToolButton::clicked, this, [this, k]() {
        QList<VarMonEntry> &l = varsWorkFor(currentId)[selectedDifficulty()];
        if (k < 0 || k + 1 >= l.size()) return;
        std::swap(l[k], l[k + 1]);
        vmOpen.clear();
        varsRefresh();
    });
    connect(dup, &QToolButton::clicked, this, [this, k]() {
        QList<VarMonEntry> &l = varsWorkFor(currentId)[selectedDifficulty()];
        if (k < 0 || k >= l.size()) return;
        const VarMonEntry copy = l.at(k);
        l.insert(k + 1, copy);
        vmOpen.clear();
        varsRefresh();
    });
    connect(del, &QToolButton::clicked, this, [this, k]() {
        QList<VarMonEntry> &l = varsWorkFor(currentId)[selectedDifficulty()];
        if (k < 0 || k >= l.size()) return;
        l.removeAt(k);
        vmOpen.clear();
        varsRefresh();
    });
    return box;
}

void TrainersPage::varsFillBody(QWidget *body, QLabel *title, int k, const QMap<QString, QStringList> &usage) {
    auto *bl = new QVBoxLayout(body);
    bl->setContentsMargins(0, 4, 0, 0);
    const VarMonEntry e = varsViewFor(currentId).value(selectedDifficulty()).value(k);
    const QString self = currentId + QString::fromUtf8(" variação #%1 (%2)").arg(k + 1).arg(selectedDifficulty());
    auto others = [&usage, &self](const QString &name) {
        QStringList l = usage.value(name);
        l.removeAll(self);
        return vmUsers(l);
    };
    auto small = [](const QString &t) {
        auto *l = new QLabel(t);
        l->setWordWrap(true);
        l->setStyleSheet(QStringLiteral("color:#666;font-size:11px;"));
        return l;
    };

    auto *en = new QCheckBox(QString::fromUtf8("ativa (desmarcada não vai para o jogo)"));
    en->setChecked(e.enabled);
    connect(en, &QCheckBox::toggled, this, [this, k](bool on) {
        if (VarMonEntry *p = varsEdit(k)) p->enabled = on;
        varsRefresh();
    });
    bl->addWidget(en);

    // 1) condicao
    bl->addWidget(boldLabel(QString::fromUtf8("1) Condição para aparecer")));
    auto *g = new QGridLayout;
    g->setColumnStretch(0, 1);
    g->addWidget(new QLabel(QStringLiteral("Var A")), 0, 0);
    g->addWidget(new QLabel(QStringLiteral("op")), 0, 1);
    g->addWidget(new QLabel(QStringLiteral("valor")), 0, 2);
    QComboBox *ca = varsMakeVarCombo(e.var, false);
    QComboBox *oa = vmMakeOpCombo(e.op);
    auto *sa = new QSpinBox;
    sa->setRange(0, 65535);
    sa->setValue(e.value);
    g->addWidget(ca, 1, 0);
    g->addWidget(oa, 1, 1);
    g->addWidget(sa, 1, 2);
    g->addWidget(new QLabel(QString::fromUtf8("Var B (opcional - E)")), 2, 0);
    QComboBox *cb = varsMakeVarCombo(e.var2, true);
    QComboBox *ob = vmMakeOpCombo(e.op2);
    auto *sb = new QSpinBox;
    sb->setRange(0, 65535);
    sb->setValue(e.value2);
    ob->setEnabled(!e.var2.isEmpty());
    sb->setEnabled(!e.var2.isEmpty());
    g->addWidget(cb, 3, 0);
    g->addWidget(ob, 3, 1);
    g->addWidget(sb, 3, 2);
    bl->addLayout(g);
    bl->addWidget(small(QString::fromUtf8("A em uso por: ") + others(e.var)));
    if (!e.var2.isEmpty()) bl->addWidget(small(QString::fromUtf8("B em uso por: ") + others(e.var2)));

    connect(ca, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, k, ca](int) {
        if (VarMonEntry *p = varsEdit(k)) p->var = ca->currentData().toString();
        varsRefresh();
    });
    connect(oa, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, k, oa](int) {
        if (VarMonEntry *p = varsEdit(k)) p->op = oa->currentText();
        varsRefresh();
    });
    connect(sa, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, k, title](int val) {
        if (VarMonEntry *p = varsEdit(k)) p->value = val;
        title->setText(varsTitleFor(k));
    });
    connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, k, cb](int) {
        if (VarMonEntry *p = varsEdit(k)) {
            p->var2 = cb->currentData().toString();
            if (p->var2.isEmpty()) {
                p->op2 = QStringLiteral("==");
                p->value2 = 0;
            }
        }
        varsRefresh();
    });
    connect(ob, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, k, ob](int) {
        if (VarMonEntry *p = varsEdit(k)) p->op2 = ob->currentText();
        varsRefresh();
    });
    connect(sb, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, k, title](int val) {
        if (VarMonEntry *p = varsEdit(k)) p->value2 = val;
        title->setText(varsTitleFor(k));
    });

    // 2) qual Pokemon do time
    bl->addWidget(boldLabel(QString::fromUtf8("2) Qual Pokémon do time ele substitui")));
    auto *rrow = new QHBoxLayout;
    auto *rep = new QComboBox;
    QList<PartyMon> *mons = currentMons();
    if (mons)
        for (int j = 0; j < mons->size(); j++)
            rep->addItem(QStringLiteral("#%1 %2").arg(j + 1).arg(vmMonTitle(mons->at(j))), j);
    int rix = rep->findData(e.replaces);
    if (rix < 0) {
        rep->addItem(QString::fromUtf8("#%1 (não existe no time)").arg(e.replaces + 1), e.replaces);
        rix = rep->count() - 1;
    }
    rep->setCurrentIndex(rix);
    auto *cloneBtn = new QPushButton(QString::fromUtf8("copiar dados do #%1").arg(e.replaces + 1));
    rrow->addWidget(rep, 1);
    rrow->addWidget(cloneBtn);
    bl->addLayout(rrow);
    connect(rep, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, k, rep](int) {
        if (VarMonEntry *p = varsEdit(k)) p->replaces = rep->currentData().toInt();
        varsRefresh();
    });
    connect(cloneBtn, &QPushButton::clicked, this, [this, k]() {
        VarMonEntry *p = varsEdit(k);
        QList<PartyMon> *m = currentMons();
        if (!p || !m || p->replaces < 0 || p->replaces >= m->size()) return;
        if (QMessageBox::question(this, QString::fromUtf8("Copiar dados"),
                                  QString::fromUtf8("Substituir os dados desta variação pelos do Pokémon #%1 do time?")
                                      .arg(p->replaces + 1)) != QMessageBox::Yes)
            return;
        p->mon = m->at(p->replaces);
        varsRefresh();
    });

    // 3) o Pokemon da variacao (mesmo editor da aba Time)
    bl->addWidget(boldLabel(QString::fromUtf8("3) Pokémon que aparece")));
    MonChoices ch;
    ch.species = speciesModel;
    ch.items = heldItemModel;
    ch.abilities = abilityModel;
    ch.natures = natureModel;
    ch.balls = ballModel;
    ch.moves = moveModel;
    ch.types = typeModel;
    ch.speciesSet = &speciesSet;
    ch.pic = [this](const QString &s) { return monPic(s); };
    auto *card = new MonCard(k, 1, e.mon, ch, true, false);
    card->changed = [this, k, title](int, const PartyMon &m) {
        if (VarMonEntry *p = varsEdit(k)) p->mon = m;
        title->setText(varsTitleFor(k));
    };
    const QList<QToolButton *> btns = card->findChildren<QToolButton *>();
    for (QToolButton *b : btns) {
        const QString t = b->text();
        if (t == QString::fromUtf8("↑") || t == QString::fromUtf8("↓") || t == QString::fromUtf8("Copiar") ||
            t == QString::fromUtf8("Colar") || t == QString::fromUtf8("✕"))
            b->setVisible(false);
    }
    bl->addWidget(card);
}

void TrainersPage::varsAdd() {
    QList<PartyMon> *mons = currentMons();
    if (!mons || mons->isEmpty()) {
        setStatus(QString::fromUtf8("O time está vazio."), true);
        return;
    }
    if (!varsEnsureLoaded()) {
        setStatus(vmErr, true);
        return;
    }
    if (vmNewDefined.size() < kVmN) {
        setStatus(QString::fromUtf8("Crie as 25 vars primeiro."), true);
        return;
    }
    const QMap<QString, QStringList> usage = vmUsageOf(vmDisk, vmWork);
    QList<VarMonEntry> &l = varsWorkFor(currentId)[selectedDifficulty()];
    VarMonEntry e;
    e.enabled = true;
    e.replaces = 0;
    if (!l.isEmpty()) {
        e.var = l.last().var;
        e.op = l.last().op;
        e.value = l.last().value;
    } else {
        e.var = vmNewDefined.first();
        for (const QString &n : vmNewDefined) {
            if (usage.value(n).isEmpty()) {
                e.var = n;
                break;
            }
        }
        e.op = QStringLiteral(">=");
        e.value = 1;
    }
    e.mon = mons->at(0);
    l.append(e);
    vmOpen.insert(l.size() - 1);
    varsRefresh();
}

void TrainersPage::varsSlotLabels() {
    const QList<VarMonEntry> l = varsViewFor(currentId).value(selectedDifficulty());
    int n = 0;
    for (const VarMonEntry &e : l)
        if (e.replaces == vmSlot) n++;
    vmSlotInfo->setText(QString::fromUtf8("%1 variação(ões) neste Pokémon.").arg(n));
    vmCopySlotBtn->setText(QString::fromUtf8("📋 Copiar variações do #%1").arg(vmSlot + 1));
    vmCopySlotBtn->setEnabled(n > 0);
    vmPasteSlotBtn->setVisible(!vmClipList.isEmpty());
    vmPasteSlotBtn->setText(QString::fromUtf8("📥 Colar %1 variação(ões) de %2 no #%3")
                                .arg(vmClipList.size()).arg(vmClipFrom).arg(vmSlot + 1));
}

void TrainersPage::varsSlotUpdate(bool can) {
    QList<PartyMon> *mons = currentMons();
    const bool show = can && mons && !mons->isEmpty();
    vmSlotBox->setVisible(show);
    if (!show) return;
    if (vmSlot < 0 || vmSlot >= mons->size()) vmSlot = 0;
    {
        QSignalBlocker blocker(vmSlotCombo);
        vmSlotCombo->clear();
        for (int j = 0; j < mons->size(); j++)
            vmSlotCombo->addItem(QStringLiteral("#%1 %2").arg(j + 1).arg(vmMonTitle(mons->at(j))), j);
        vmSlotCombo->setCurrentIndex(vmSlot);
    }
    varsSlotLabels();
}

void TrainersPage::varsCopySlot() {
    const QList<VarMonEntry> l = varsViewFor(currentId).value(selectedDifficulty());
    QList<VarMonEntry> pick;
    for (const VarMonEntry &e : l)
        if (e.replaces == vmSlot) pick << e;
    if (pick.isEmpty()) {
        setStatus(QString::fromUtf8("O Pokémon #%1 não tem variações para copiar.").arg(vmSlot + 1), true);
        return;
    }
    vmClipList = pick;
    vmClipFrom = currentId + QStringLiteral(" #") + QString::number(vmSlot + 1);
    setStatus(QString::fromUtf8("%1 variação(ões) do #%2 de %3 copiada(s). Abra outro trainer e clique em Colar.")
                  .arg(pick.size()).arg(vmSlot + 1).arg(currentId));
    varsSlotLabels();
}

void TrainersPage::varsPasteSlot() {
    if (vmClipList.isEmpty()) return;
    QList<PartyMon> *mons = currentMons();
    if (!mons || vmSlot < 0 || vmSlot >= mons->size()) {
        setStatus(QString::fromUtf8("Esse slot não existe neste time."), true);
        return;
    }
    if (!varsEnsureLoaded()) {
        setStatus(vmErr, true);
        return;
    }
    QList<VarMonEntry> &l = varsWorkFor(currentId)[selectedDifficulty()];
    for (VarMonEntry e : vmClipList) {
        e.replaces = vmSlot;
        l.append(e);
    }
    vmOpen.clear();
    setStatus(QString::fromUtf8("%1 variação(ões) colada(s) no #%2 - clique 💾 Salvar trainer para gravar.")
                  .arg(vmClipList.size()).arg(vmSlot + 1));
    varsRefresh();
}

void TrainersPage::varsSave() {
    if (currentId.isEmpty()) return;
    if (!varsEnsureLoaded()) {
        setStatus(vmErr, true);
        return;
    }
    if (!varsDirty(currentId)) {
        setStatus(QString::fromUtf8("Nenhuma alteração nas variações de %1.").arg(currentId));
        return;
    }
    auto te = entries.constFind(currentId);
    if (te == entries.constEnd()) return;
    QSet<QString> names = vmToSet(vmNewDefined);
    for (const QString &n : vmExisting) names.insert(n);
    VmConsts c = vmMakeConsts(projectDir);
    VmTrainer norm;
    QString err;
    if (!vmValidate(c, te.value(), vmWork.value(currentId), names, &norm, &err)) {
        logWarn(QStringLiteral("Variações: ") + err);
        setStatus(err, true);
        return;
    }
    VmData nd = vmDisk;
    if (norm.isEmpty()) nd.remove(currentId);
    else nd[currentId] = norm;
    const QString hpath = vmHPath(projectDir);
    {
        QString old;
        bool cr = false;
        if (QFileInfo::exists(hpath) && vmReadText(hpath, &old, &cr) && !old.contains(QStringLiteral("AUTO-GERADO"))) {
            err = QString::fromUtf8("%1 existe mas não foi gerado pela ferramenta (sem a marca AUTO-GERADO); não vou sobrescrever.").arg(hpath);
            logError(err);
            setStatus(err, true);
            return;
        }
    }
    QStringList log;
    int rows = 0;
    const QString hdr = vmGenHeader(c, nd, &log, &rows);
    vmBak(vmJsonPath(projectDir));
    vmBak(hpath);
    if (!vmWriteKeep(vmJsonPath(projectDir), QString::fromUtf8(vmToJson(nd)))) {
        err = QString::fromUtf8("Não consegui gravar %1").arg(vmJsonPath(projectDir));
        logError(err);
        setStatus(err, true);
        return;
    }
    if (!vmWriteKeep(hpath, hdr)) {
        err = QString::fromUtf8("Não consegui gravar %1").arg(hpath);
        logError(err);
        setStatus(err, true);
        return;
    }
    vmDisk = nd;
    vmWork.remove(currentId);
    for (const QString &l : log) logWarn(l);
    logInfo(QString::fromUtf8("Variações: trainer_var_mons.json e .h gravados (%1 variação(ões) no .h)").arg(rows));
    setStatus(QString::fromUtf8("Variações de %1 salvas: %2 variação(ões) no .h%3")
                  .arg(currentId).arg(rows).arg(log.isEmpty() ? QString() : QString::fromUtf8(" (veja os avisos no log)")),
              !log.isEmpty());
    varsRefresh();
}

// ---------------- Aba Musica (porta de renderMusic / read_bgm_all / write_bgm do Python) ----------------
namespace {
QString musBgmPath(const QString &dir) {
    return dir + QStringLiteral("/src/data/trainer_battle_music.h");
}

void musFillSongList(QListWidget *w, const QMap<QString, QString> &mp) {
    QMap<QString, QStringList> by;
    for (auto it = mp.constBegin(); it != mp.constEnd(); ++it) by[it.value()] << it.key();
    w->clear();
    for (auto it = by.constBegin(); it != by.constEnd(); ++it) {
        auto *item = new QListWidgetItem(QStringLiteral("%1  (%2)").arg(it.key()).arg(it.value().size()), w);
        item->setData(Qt::UserRole, it.key());
        item->setToolTip(it.value().join(QStringLiteral(", ")));
    }
}
} // namespace

QWidget *TrainersPage::buildMusicTab() {
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *page = new QWidget;
    auto *lay = new QVBoxLayout(page);
    songModel = new QStringListModel(this);

    // ---- Volume ----
    auto *volBox = new QGroupBox(QString::fromUtf8("Volume"));
    auto *volLay = new QHBoxLayout(volBox);
    musVolume = new QSlider(Qt::Horizontal);
    musVolume->setRange(0, 100);
    musVolume->setValue(70);
    musVolume->setMaximumWidth(200);
    auto *volVal = new QLabel(QStringLiteral("70%"));
    volVal->setMinimumWidth(36);
    connect(musVolume, &QSlider::valueChanged, volVal, [volVal](int v) { volVal->setText(QString::number(v) + QLatin1Char('%')); });
    musStop = new QPushButton(QString::fromUtf8("■ Parar"));
    musStop->setEnabled(false);
    musStatus = new QLabel(QString::fromUtf8("parado (prévia de áudio ainda não ligada)"));
    volLay->addWidget(musVolume);
    volLay->addWidget(volVal);
    volLay->addWidget(musStop);
    volLay->addWidget(musStatus, 1);
    lay->addWidget(volBox);

    // ---- Encontro ----
    lay->addWidget(new QLabel(QString::fromUtf8("<b>Música de encontro (campo Music: do .party)</b>")));
    auto *encHint = new QLabel(QString::fromUtf8("Toca quando o trainer te vê. Compartilhada entre as dificuldades."));
    encHint->setWordWrap(true);
    lay->addWidget(encHint);
    musEncCombo = new QComboBox;
    lay->addWidget(musEncCombo);
    musPlayEnc = new QPushButton(QString::fromUtf8("▶ Tocar encontro"));
    musPlayEnc->setEnabled(false);
    lay->addWidget(musPlayEnc, 0, Qt::AlignLeft);

    musEncToggle = new QToolButton;
    musEncToggle->setText(QString::fromUtf8("Nova faixa de encontro (MUS_* própria)"));
    musEncToggle->setCheckable(true);
    musEncToggle->setArrowType(Qt::RightArrow);
    musEncToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    lay->addWidget(musEncToggle);
    musEncBox = new QWidget;
    musEncBox->setVisible(false);
    auto *encBoxLay = new QVBoxLayout(musEncBox);
    auto *encBoxHint = new QLabel(QString::fromUtf8(
        "Substitui o Music: acima só para este trainer. Salva sozinho ao sair do campo. "
        "Vazio = usa o Music: normal. Precisa do hook no C."));
    encBoxHint->setWordWrap(true);
    encBoxLay->addWidget(encBoxHint);
    musEncSong = new QLineEdit;
    musEncSong->setPlaceholderText(QString::fromUtf8("MUS_... (vazio = usa o Music: acima)"));
    auto *encComp = new QCompleter(songModel, this);
    encComp->setCaseSensitivity(Qt::CaseInsensitive);
    encComp->setFilterMode(Qt::MatchContains);
    musEncSong->setCompleter(encComp);
    encBoxLay->addWidget(musEncSong);
    encBoxLay->addWidget(new QLabel(QString::fromUtf8("Músicas de encontro customizadas (clique para usar):")));
    musEncList = new QListWidget;
    musEncList->setMaximumHeight(110);
    encBoxLay->addWidget(musEncList);
    lay->addWidget(musEncBox);

    // ---- Batalha ----
    lay->addSpacing(8);
    lay->addWidget(new QLabel(QString::fromUtf8("<b>Música da BATALHA deste trainer</b>")));
    auto *bgmHint = new QLabel(QString::fromUtf8("Gravada em src/data/trainer_battle_music.h."));
    bgmHint->setWordWrap(true);
    lay->addWidget(bgmHint);
    musBgmSong = new QLineEdit;
    musBgmSong->setPlaceholderText(QString::fromUtf8("MUS_... (vazio = padrão do jogo)"));
    auto *bgmComp = new QCompleter(songModel, this);
    bgmComp->setCaseSensitivity(Qt::CaseInsensitive);
    bgmComp->setFilterMode(Qt::MatchContains);
    musBgmSong->setCompleter(bgmComp);
    lay->addWidget(musBgmSong);
    auto *bgmRow = new QHBoxLayout;
    auto *bgmSave = new QPushButton(QString::fromUtf8("Salvar música de batalha"));
    musPlayBgm = new QPushButton(QString::fromUtf8("▶ Tocar batalha"));
    musPlayBgm->setEnabled(false);
    bgmRow->addWidget(bgmSave);
    bgmRow->addWidget(musPlayBgm);
    bgmRow->addStretch(1);
    lay->addLayout(bgmRow);
    lay->addWidget(new QLabel(QString::fromUtf8("Músicas de batalha customizadas (clique para preencher o campo):")));
    musBgmList = new QListWidget;
    musBgmList->setMaximumHeight(130);
    lay->addWidget(musBgmList);
    lay->addStretch(1);

    scroll->setWidget(page);

    connect(musEncToggle, &QToolButton::toggled, this, [this](bool on) {
        musEncBox->setVisible(on);
        musEncToggle->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
    });
    connect(musEncCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        if (musLoading || musId.isEmpty()) return;
        musicSetHeader(musEncCombo->currentData().toString());
        setStatus(QString::fromUtf8("Music: %1 (em memória; ainda não salvou o .party)")
                      .arg(musEncCombo->currentData().toString().isEmpty() ? QString::fromUtf8("(nenhuma)")
                                                                           : musEncCombo->currentData().toString()));
    });
    // (autosave da música removido: grava no 💾 Salvar trainer)
    connect(bgmSave, &QPushButton::clicked, this, [this]() { musicSave(false, false); });

    musStop->setEnabled(true);
    musPlayEnc->setEnabled(true);
    musPlayBgm->setEnabled(true);
    musStatus->setText(QString::fromUtf8("parado"));
    connect(musStop, &QPushButton::clicked, this, [this]() { musicStop(); });
    connect(musPlayEnc, &QPushButton::clicked, this, [this]() {
        QString s = musEncSong->text().trimmed().toUpper();
        if (s.isEmpty()) {
            const QString m = musEncCombo->currentData().toString().trimmed();
            if (!m.isEmpty()) {
                static const QRegularExpression nonAlnum(QStringLiteral("[^A-Z0-9]+"));
                QString u = m.toUpper();
                u.replace(nonAlnum, QStringLiteral("_"));
                s = musicApproachSong(m);
                if (s.isEmpty()) s = QStringLiteral("MUS_ENCOUNTER_") + u;
            }
        }
        musicPlay(s);
    });
    connect(musPlayBgm, &QPushButton::clicked, this, [this]() { musicPlay(musBgmSong->text().trimmed().toUpper()); });
    connect(musVolume, &QSlider::valueChanged, this, [this](int v) {
        if (musAudio) musAudio->setVolume(v / 100.0);
    });
    connect(musBgmList, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        musBgmSong->setText(it->data(Qt::UserRole).toString());
    });
    connect(musEncList, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        musEncSong->setText(it->data(Qt::UserRole).toString());
    });
    return scroll;
}

// ---------------- Player de MIDI (porta de midiNotes / scheduleNote / playSong do Python) ----------------
namespace {
struct MusNote {
    double s = 0, e = 0;
    int ch = 0, a = 0, v = 0, pg = 0, cv = 100;
};
struct MusEv {
    quint32 t = 0;
    int pr = 0, k = 0, ch = 0, a = 0, v = 0;
};
enum { EvTempo = 0, EvPc, EvVol, EvOff, EvOn };

bool musParseMidi(const QByteArray &d, QVector<MusNote> *out, double *total, QString *err) {
    const uchar *b = reinterpret_cast<const uchar *>(d.constData());
    const int n = d.size();
    int p = 0;
    bool bad = false;
    auto u8 = [&]() -> int { if (p >= n) { bad = true; return 0; } return b[p++]; };
    auto u16 = [&]() -> int { int v = u8() << 8; v |= u8(); return v; };
    auto u32 = [&]() -> quint32 { quint32 v = quint32(u16()) << 16; v |= quint32(u16()); return v; };
    auto vlq = [&]() -> quint32 {
        quint32 v = 0; int c, guard = 0;
        do { c = u8(); v = (v << 7) | quint32(c & 127); } while ((c & 128) && !bad && ++guard < 5);
        return v;
    };
    if (u32() != 0x4d546864u) { *err = QString::fromUtf8("não é um arquivo MIDI"); return false; }
    const quint32 hl = u32();
    u16();
    const int nt = u16();
    const int div = u16();
    p = 8 + int(hl);
    if (bad || div <= 0 || (div & 0x8000)) { *err = QString::fromUtf8("cabeçalho MIDI não suportado"); return false; }

    QVector<MusEv> evs;
    static const int prio[] = {0, 1, 1, 2, 3};
    auto push = [&](quint32 t, int k, int ch, int a, int v) {
        MusEv e; e.t = t; e.k = k; e.ch = ch; e.a = a; e.v = v; e.pr = prio[k];
        evs.append(e);
    };
    for (int k = 0; k < nt && p < n; k++) {
        if (u32() != 0x4d54726bu) break;
        const quint32 len = u32();
        const int end = int(std::min<qint64>(n, qint64(p) + len));
        quint32 t = 0;
        int rs = 0;
        while (p < end && !bad) {
            t += vlq();
            int st = p < n ? b[p] : 0;
            if (st < 0x80) { st = rs; }
            else { p++; if (st < 0xf0) rs = st; }
            if (st == 0) break;
            if (st == 0xff) {
                const int ty = u8();
                const quint32 l = vlq();
                if (ty == 0x51 && p + 2 < n) push(t, EvTempo, 0, 0, (b[p] << 16) | (b[p + 1] << 8) | b[p + 2]);
                p += int(l);
            } else if (st == 0xf0 || st == 0xf7) {
                const quint32 l = vlq();
                p += int(l);
            } else {
                const int hi = st & 0xf0, ch = st & 15;
                const int a = u8();
                if (hi == 0xc0) {
                    push(t, EvPc, ch, a, 0);
                } else if (hi != 0xd0) {
                    const int v = u8();
                    if (hi == 0x90 && v > 0) push(t, EvOn, ch, a, v);
                    else if (hi == 0x80 || hi == 0x90) push(t, EvOff, ch, a, 0);
                    else if (hi == 0xb0 && a == 7) push(t, EvVol, ch, 0, v);
                }
            }
        }
        p = end;
        bad = false;
    }
    std::stable_sort(evs.begin(), evs.end(), [](const MusEv &x, const MusEv &y) {
        return x.t != y.t ? x.t < y.t : x.pr < y.pr;
    });
    double tempo = 500000, sec = 0;
    quint32 lt = 0;
    int prog[16], vol[16];
    for (int i = 0; i < 16; i++) { prog[i] = 0; vol[i] = 100; }
    QHash<int, MusNote> open;
    QVector<MusNote> notes;
    for (const MusEv &e : evs) {
        sec += double(e.t - lt) * tempo / 1e6 / div;
        lt = e.t;
        const int key = e.ch * 128 + e.a;
        if (e.k == EvTempo) tempo = e.v;
        else if (e.k == EvPc) prog[e.ch & 15] = e.a;
        else if (e.k == EvVol) vol[e.ch & 15] = e.v;
        else if (e.k == EvOn) {
            if (open.contains(key)) { MusNote o = open.take(key); o.e = sec; notes.append(o); }
            MusNote nn; nn.s = sec; nn.e = sec + 0.2; nn.ch = e.ch; nn.a = e.a; nn.v = e.v;
            nn.pg = prog[e.ch & 15]; nn.cv = vol[e.ch & 15];
            open.insert(key, nn);
        } else if (e.k == EvOff) {
            if (open.contains(key)) { MusNote o = open.take(key); o.e = sec; notes.append(o); }
        }
    }
    for (const MusNote &o : open) notes.append(o);
    std::sort(notes.begin(), notes.end(), [](const MusNote &x, const MusNote &y) { return x.s < y.s; });
    double tot = 0;
    for (const MusNote &x : notes) tot = std::max(tot, x.e);
    *out = notes;
    *total = tot;
    if (notes.isEmpty()) { *err = QString::fromUtf8("MIDI sem notas"); return false; }
    return true;
}

QVector<float> musRender(const QVector<MusNote> &notes, double total, int sr) {
    const double TWO_PI = 6.283185307179586;
    const int nTot = int((total + 0.5) * sr);
    QVector<float> mix(nTot, 0.f);
    quint32 rng = 12345u;
    for (const MusNote &n : notes) {
        const double amp = (n.v / 127.0) * (n.cv / 127.0) * 0.12;
        if (amp <= 1e-4) continue;
        const int i0 = int(n.s * sr);
        if (i0 >= nTot) continue;
        if (n.ch == 9) {
            if (n.a <= 36) { // bumbo
                const int len = int(0.2 * sr);
                const double a0 = amp * 3;
                double ph = 0;
                for (int i = 0; i < len && i0 + i < nTot; i++) {
                    const double t = double(i) / sr;
                    const double f = t < 0.12 ? 140.0 * std::pow(40.0 / 140.0, t / 0.12) : 40.0;
                    ph += f / sr;
                    const double g = a0 * std::pow(0.001 / a0, std::min(t, 0.15) / 0.15);
                    mix[i0 + i] += float(std::sin(TWO_PI * ph) * g);
                }
            } else { // ruido
                const int len = int(0.1 * sr);
                const double a0 = amp * 1.5;
                for (int i = 0; i < len && i0 + i < nTot; i++) {
                    const double t = double(i) / sr;
                    rng = rng * 1664525u + 1013904223u;
                    const double nz = double(rng >> 8) / 8388608.0 - 1.0;
                    const double g = a0 * std::pow(0.001 / a0, std::min(t / 0.08, 1.0));
                    mix[i0 + i] += float(nz * g);
                }
            }
            continue;
        }
        const double dur = std::max(n.e - n.s, 0.05);
        const double freq = 440.0 * std::pow(2.0, (n.a - 69) / 12.0);
        const int type = (n.pg >> 5) & 3;
        const int len = int((dur + 0.1) * sr);
        const double k = std::log(amp / 1e-4) / 0.08;
        const double inc = freq / sr;
        double ph = 0;
        for (int i = 0; i < len && i0 + i < nTot; i++) {
            const double t = double(i) / sr;
            double env;
            if (t < 0.01) env = amp * t / 0.01;
            else if (t <= dur) env = amp;
            else env = amp * std::exp(-(t - dur) * k);
            ph += inc;
            ph -= std::floor(ph);
            double w;
            switch (type) {
            case 0: w = 4.0 * std::fabs(ph - 0.5) - 1.0; break;
            case 1: w = 2.0 * ph - 1.0; break;
            case 2: w = ph < 0.5 ? 1.0 : -1.0; break;
            default: w = std::sin(TWO_PI * ph); break;
            }
            mix[i0 + i] += float(w * env);
        }
    }
    float peak = 0.f;
    for (float x : mix) peak = std::max(peak, std::fabs(x));
    if (peak > 0.f) {
        const float sc = 0.8f / peak;
        for (float &x : mix) x *= sc;
    }
    return mix;
}

class MusLoopDevice : public QIODevice {
public:
    MusLoopDevice(const QByteArray &d, QObject *parent) : QIODevice(parent), data(d) { open(QIODevice::ReadOnly); }
    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override { return 1 << 20; }
protected:
    qint64 readData(char *out, qint64 len) override {
        if (data.isEmpty()) return 0;
        qint64 done = 0;
        while (done < len) {
            const qint64 chunk = std::min<qint64>(len - done, data.size() - pos);
            memcpy(out + done, data.constData() + pos, size_t(chunk));
            pos += chunk;
            done += chunk;
            if (pos >= data.size()) pos = 0;
        }
        return len;
    }
    qint64 writeData(const char *, qint64) override { return -1; }
private:
    QByteArray data;
    qint64 pos = 0;
};
} // namespace

// Le gTrainerApproachMusicStyles (src/data/trainer_approach_music.h): nome da combo -> MUS_* que o jogo usa
QString TrainersPage::musicApproachSong(const QString &name) {
    QFile f(projectDir + QStringLiteral("/src/data/trainer_approach_music.h"));
    if (!f.open(QIODevice::ReadOnly)) return QString();
    QString t = QString::fromUtf8(f.readAll());
    f.close();
    static const QRegularExpression blockCm(QStringLiteral("/\\*.*?\\*/"), QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression lineCm(QStringLiteral("//[^\\n]*"));
    static const QRegularExpression nonAlnum(QStringLiteral("[^A-Z0-9]+"));
    static const QRegularExpression entry(QStringLiteral("\\[(TRAINER_ENCOUNTER_MUSIC_\\w+)\\]\\s*=\\s*(MUS_\\w+)"));
    t.remove(blockCm);
    t.remove(lineCm);
    QString key = name.trimmed().toUpper();
    key.replace(nonAlnum, QStringLiteral("_"));
    key = QStringLiteral("TRAINER_ENCOUNTER_MUSIC_") + key;
    QRegularExpressionMatchIterator it = entry.globalMatch(t);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        if (m.captured(1) == key) return m.captured(2);
    }
    return QString();
}

QString TrainersPage::musicFindMidi(const QString &song) {
    if (musMidiFor != projectDir) {
        musMidiFor = projectDir;
        musMidi.clear();
        QDirIterator it(projectDir + QStringLiteral("/sound/songs/midi"), QStringList() << QStringLiteral("*.mid"),
                        QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            musMidi.insert(it.fileInfo().completeBaseName().toLower(), it.filePath());
        }
    }
    static const QRegularExpression badRe(QStringLiteral("[^A-Za-z0-9_]"));
    QString key = song;
    key.remove(badRe);
    return musMidi.value(key.toLower());
}

void TrainersPage::musicStop() {
    if (musAudio) {
        musAudio->stop();
        delete musAudio;
        musAudio = nullptr;
    }
    if (musDev) {
        delete musDev;
        musDev = nullptr;
    }
    if (musStatus) musStatus->setText(QString::fromUtf8("parado"));
}

void TrainersPage::musicPlay(const QString &song) {
    musicStop();
    if (song.isEmpty()) {
        musStatus->setText(QString::fromUtf8("sem música definida"));
        return;
    }
    const QString path = musicFindMidi(song);
    if (path.isEmpty()) {
        musStatus->setText(QString::fromUtf8("não achei sound/songs/midi/%1.mid").arg(song.toLower()));
        return;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        musStatus->setText(QString::fromUtf8("não consegui abrir ") + path);
        return;
    }
    QVector<MusNote> notes;
    double total = 0;
    QString err;
    if (!musParseMidi(f.readAll(), &notes, &total, &err)) {
        musStatus->setText(QString::fromUtf8("erro no MIDI: ") + err);
        return;
    }
    if (total > 600) {
        musStatus->setText(QString::fromUtf8("música longa demais (>10 min)"));
        return;
    }
    const QAudioDeviceInfo info = QAudioDeviceInfo::defaultOutputDevice();
    if (info.isNull()) {
        musStatus->setText(QString::fromUtf8("sem dispositivo de áudio (WSLg/PulseAudio?)"));
        return;
    }
    QAudioFormat fmt;
    fmt.setSampleRate(32000);
    fmt.setChannelCount(1);
    fmt.setSampleSize(16);
    fmt.setCodec(QStringLiteral("audio/pcm"));
    fmt.setByteOrder(QAudioFormat::LittleEndian);
    fmt.setSampleType(QAudioFormat::SignedInt);
    if (!info.isFormatSupported(fmt)) fmt = info.nearestFormat(fmt);
    if (fmt.sampleSize() != 16 || fmt.sampleType() != QAudioFormat::SignedInt
        || fmt.byteOrder() != QAudioFormat::LittleEndian || fmt.channelCount() < 1 || fmt.sampleRate() < 8000) {
        musStatus->setText(QString::fromUtf8("formato de áudio do dispositivo não suportado"));
        return;
    }
    musStatus->setText(QString::fromUtf8("carregando %1...").arg(song));
    QCoreApplication::processEvents();

    const QVector<float> mix = musRender(notes, total, fmt.sampleRate());
    const int ch = fmt.channelCount();
    QByteArray pcm;
    pcm.resize(mix.size() * ch * int(sizeof(qint16)));
    qint16 *o = reinterpret_cast<qint16 *>(pcm.data());
    for (float x : mix) {
        const qint16 s = qint16(std::max(-1.f, std::min(1.f, x)) * 32767.f);
        for (int c = 0; c < ch; c++) *o++ = s;
    }
    musDev = new MusLoopDevice(pcm, this);
    musAudio = new QAudioOutput(info, fmt, this);
    musAudio->setVolume(musVolume->value() / 100.0);
    musAudio->start(musDev);
    if (musAudio->error() != QAudio::NoError) {
        musicStop();
        musStatus->setText(QString::fromUtf8("erro ao abrir o áudio (WSLg/PulseAudio?)"));
        return;
    }
    musStatus->setText(QString::fromUtf8("tocando %1 (%2s, em loop)").arg(song).arg(int(total + 0.5)));
}

// ---------------- Aba Falas (porta de parse_script_file / phrases_for / save_phrase do Python) ----------------
namespace {
struct PhCall {
    QString kind, trainer;
    int start = 0;
    QVector<QPair<int, int>> args;
    QStringList argText;
};
struct PhDef {
    bool pory = false;
    int start = 0, end = 0;
    QString raw;
};
struct PhFile {
    qint64 mtime = 0;
    QVector<PhCall> calls;
    QHash<QString, PhDef> defs;
};
struct PhIndex {
    QHash<QString, QPair<QString, PhDef>> defs;
    QHash<QString, int> refs;
    QStringList files;
};
struct PhArgInfo {
    int mode = 0; // 0 nenhum, 1 inline, 2 label, 3 desconhecido
    QString label, text, file, arg;
    int shared = 1;
};
struct PhOcc {
    QString abs, file, kind;
    int start = 0;
    PhArgInfo intro, defeat;
};

QHash<QString, PhFile> phCache;
QString phCacheProject;

const QRegularExpression &phLitRe() {
    static const QRegularExpression re{QLatin1String(R"RX("((?:[^"\\]|\\.)*)")RX")};
    return re;
}
const QRegularExpression &phLitStartRe() {
    static const QRegularExpression re{QLatin1String(R"RX(\A"((?:[^"\\]|\\.)*)")RX")};
    return re;
}

bool phReadFile(const QString &path, QString *text, bool *crlf, bool *invalid) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray b = f.readAll();
    if (crlf) *crlf = b.contains("\r\n");
    QTextCodec::ConverterState st;
    QTextCodec *c = QTextCodec::codecForName("UTF-8");
    QString t = c->toUnicode(b.constData(), b.size(), &st);
    if (invalid) *invalid = st.invalidChars > 0;
    t.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    *text = t;
    return true;
}

bool phWrite(const QString &path, QString text, bool crlf) {
    if (crlf) text.replace(QLatin1Char('\n'), QStringLiteral("\r\n"));
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.write(text.toUtf8());
    return true;
}

void phBak(const QString &path) {
    const QString b = path + QStringLiteral(".bak");
    if (!QFileInfo::exists(b)) QFile::copy(path, b);
}

int phFindClose(const QString &t, int i) {
    int depth = 1, k = i;
    bool inq = false;
    while (k < t.size()) {
        const QChar c = t[k];
        if (inq) {
            if (c == QLatin1Char('\\')) k++;
            else if (c == QLatin1Char('"')) inq = false;
        } else if (c == QLatin1Char('"')) {
            inq = true;
        } else if (c == QLatin1Char('{')) {
            depth++;
        } else if (c == QLatin1Char('}')) {
            depth--;
            if (depth == 0) return k;
        }
        k++;
    }
    return -1;
}

bool phParseCall(const QString &t, int i, QVector<QPair<int, int>> *args) {
    int j = i;
    while (j < t.size() && (t[j] == QLatin1Char(' ') || t[j] == QLatin1Char('\t'))) j++;
    const bool paren = j < t.size() && t[j] == QLatin1Char('(');
    const int base = paren ? 1 : 0;
    int depth = base;
    int k = paren ? j + 1 : j;
    int start = k;
    bool inq = false;
    args->clear();
    auto push = [&](int s, int e) {
        auto ws = [&](QChar c) { return c == QLatin1Char(' ') || c == QLatin1Char('\t') || c == QLatin1Char('\n'); };
        while (s < e && ws(t[s])) s++;
        while (e > s && ws(t[e - 1])) e--;
        args->append(qMakePair(s, e));
    };
    while (k < t.size()) {
        const QChar c = t[k];
        if (inq) {
            if (c == QLatin1Char('\\')) k++;
            else if (c == QLatin1Char('"')) inq = false;
        } else if (c == QLatin1Char('"')) {
            inq = true;
        } else if (paren && c == QLatin1Char('(')) {
            depth++;
        } else if (paren && c == QLatin1Char(')')) {
            depth--;
            if (depth == 0) { push(start, k); return true; }
        } else if (c == QLatin1Char(',') && depth == base) {
            push(start, k);
            start = k + 1;
        } else if (c == QLatin1Char('\n') && !paren) {
            push(start, k);
            return true;
        }
        k++;
    }
    if (!paren) { push(start, k); return true; }
    return false;
}

PhFile phParseText(const QString &t) {
    static const QRegularExpression callRe(QStringLiteral("\\btrainerbattle_(\\w+)"));
    static const QRegularExpression trRe(QStringLiteral("^TRAINER_\\w+$"));
    static const QRegularExpression poryRe(QStringLiteral("\\btext\\s*(?:\\([^)]*\\))?\\s+(\\w+)\\s*\\{"));
    static const QRegularExpression lblRe(QStringLiteral("^(\\w+)::?[ \\t]*$"), QRegularExpression::MultilineOption);
    PhFile pf;
    if (t.contains(QLatin1String("trainerbattle_"))) {
        QRegularExpressionMatchIterator ci = callRe.globalMatch(t);
        while (ci.hasNext()) {
            const QRegularExpressionMatch m = ci.next();
            QVector<QPair<int, int>> args;
            if (!phParseCall(t, m.capturedEnd(), &args) || args.isEmpty()) continue;
            const QString first = t.mid(args[0].first, args[0].second - args[0].first);
            if (!trRe.match(first).hasMatch()) continue;
            PhCall c;
            c.kind = m.captured(1);
            c.trainer = first;
            c.start = m.capturedStart();
            c.args = args;
            for (const auto &a : args) c.argText << t.mid(a.first, a.second - a.first);
            pf.calls.append(c);
        }
    }
    if (t.contains(QLatin1String("text"))) {
        QRegularExpressionMatchIterator ti = poryRe.globalMatch(t);
        while (ti.hasNext()) {
            const QRegularExpressionMatch m = ti.next();
            const int cl = phFindClose(t, m.capturedEnd());
            const int lim = cl > 0 ? cl : t.size();
            QRegularExpressionMatchIterator li = phLitRe().globalMatch(t, m.capturedEnd());
            int first = -1, last = -1;
            QString raw;
            while (li.hasNext()) {
                const QRegularExpressionMatch x = li.next();
                if (x.capturedEnd() > lim) break;
                if (first < 0) first = x.capturedStart();
                last = x.capturedEnd();
                raw += x.captured(1);
            }
            if (first >= 0) {
                PhDef d;
                d.pory = true;
                d.start = first;
                d.end = last;
                d.raw = raw;
                pf.defs.insert(m.captured(1), d);
            }
        }
    }
    if (t.contains(QLatin1String(".string"))) {
        QRegularExpressionMatchIterator ni = lblRe.globalMatch(t);
        while (ni.hasNext()) {
            const QRegularExpressionMatch m = ni.next();
            int pos = m.capturedEnd() + 1;
            int first = -1, lastEnd = -1;
            QString raw;
            while (pos < t.size()) {
                int eol = t.indexOf(QLatin1Char('\n'), pos);
                if (eol < 0) eol = t.size();
                const QString line = t.mid(pos, eol - pos);
                if (!line.trimmed().startsWith(QLatin1String(".string"))) break;
                const QRegularExpressionMatch lm = phLitRe().match(line);
                if (!lm.hasMatch()) break;
                if (first < 0) first = pos;
                lastEnd = eol;
                raw += lm.captured(1);
                pos = eol + 1;
                if (lm.captured(1).endsWith(QLatin1Char('$'))) break;
            }
            if (first >= 0) {
                if (raw.endsWith(QLatin1Char('$'))) raw.chop(1);
                PhDef d;
                d.pory = false;
                d.start = first;
                d.end = lastEnd;
                d.raw = raw;
                pf.defs.insert(m.captured(1), d);
            }
        }
    }
    return pf;
}

QStringList phScriptFiles(const QString &projectDir) {
    QStringList out, inc;
    QDirIterator it(projectDir + QStringLiteral("/data"), QStringList() << QStringLiteral("*.pory") << QStringLiteral("*.inc"),
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString p = it.next();
        if (p.endsWith(QLatin1String(".pory"))) out << p;
        else inc << p;
    }
    for (const QString &p : inc)
        if (!QFileInfo::exists(p.left(p.size() - 3) + QStringLiteral("pory"))) out << p;
    out.sort();
    return out;
}

QStringList phRefresh(const QString &projectDir) {
    if (phCacheProject != projectDir) {
        phCache.clear();
        phCacheProject = projectDir;
    }
    const QStringList files = phScriptFiles(projectDir);
    QSet<QString> live;
    for (const QString &p : files) live.insert(p);
    for (auto it = phCache.begin(); it != phCache.end();) {
        if (!live.contains(it.key())) it = phCache.erase(it);
        else ++it;
    }
    for (const QString &p : files) {
        const qint64 mt = QFileInfo(p).lastModified().toMSecsSinceEpoch();
        auto it = phCache.find(p);
        if (it != phCache.end() && it->mtime == mt) continue;
        QString t;
        if (!phReadFile(p, &t, nullptr, nullptr)) continue;
        PhFile pf = phParseText(t);
        pf.mtime = mt;
        phCache.insert(p, pf);
    }
    return files;
}

void phTextIdx(const QString &kind, int *ii, int *di) {
    if (kind.contains(QLatin1String("no_intro"))) { *ii = -1; *di = 1; }
    else { *ii = 1; *di = 2; }
}

PhIndex phBuildIndex(const QString &projectDir) {
    static const QRegularExpression wordRe(QStringLiteral("^\\w+$"));
    PhIndex ix;
    ix.files = phRefresh(projectDir);
    for (const QString &p : ix.files) {
        const auto it = phCache.constFind(p);
        if (it == phCache.constEnd()) continue;
        for (auto d = it->defs.constBegin(); d != it->defs.constEnd(); ++d)
            if (!ix.defs.contains(d.key())) ix.defs.insert(d.key(), qMakePair(p, d.value()));
        for (const PhCall &c : it->calls) {
            int ii, di;
            phTextIdx(c.kind, &ii, &di);
            const int idxs[2] = {ii, di};
            for (int n : idxs) {
                if (n < 0 || n >= c.argText.size()) continue;
                if (wordRe.match(c.argText[n]).hasMatch()) ix.refs[c.argText[n]]++;
            }
        }
    }
    return ix;
}

PhArgInfo phResolve(const PhCall &c, int n, const PhIndex &ix, const QString &projectDir) {
    PhArgInfo r;
    if (n < 0 || n >= c.argText.size()) return r;
    const QString a = c.argText[n];
    const QRegularExpressionMatch m = phLitStartRe().match(a);
    if (m.hasMatch()) {
        r.mode = 1;
        r.text = m.captured(1);
        return r;
    }
    const auto d = ix.defs.constFind(a);
    if (d != ix.defs.constEnd()) {
        r.mode = 2;
        r.label = a;
        r.text = d->second.raw;
        r.shared = ix.refs.value(a, 1);
        r.file = QDir(projectDir).relativeFilePath(d->first);
        return r;
    }
    r.mode = 3;
    r.arg = a.left(60);
    return r;
}

QString phEscLiteral(QString s) {
    s.remove(QLatin1Char('\r'));
    s.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
    QString out;
    for (int i = 0; i < s.size(); i++) {
        if (s[i] == QLatin1Char('"') && (i == 0 || s[i - 1] != QLatin1Char('\\'))) out += QStringLiteral("\\\"");
        else out += s[i];
    }
    return out;
}

QStringList phSegments(const QString &raw) {
    QStringList segs;
    if (raw.isEmpty()) { segs << QString(); return segs; }
    int last = 0;
    for (int p = 2; p < raw.size(); p++) {
        const QChar a = raw[p - 2], b = raw[p - 1];
        if (a == QLatin1Char('\\') && (b == QLatin1Char('n') || b == QLatin1Char('l') || b == QLatin1Char('p'))) {
            segs << raw.mid(last, p - last);
            last = p;
        }
    }
    segs << raw.mid(last);
    return segs;
}

bool phSave(const QString &projectDir, const QString &absFile, int callStart, const QString &trainer,
            bool intro, const QString &rawText, QString *msg) {
    const QString which = intro ? QStringLiteral("intro") : QStringLiteral("derrota");
    QString t;
    bool crlf = false, invalid = false;
    if (!phReadFile(absFile, &t, &crlf, &invalid)) {
        *msg = QString::fromUtf8("Não consegui ler ") + absFile;
        return false;
    }
    if (invalid) {
        *msg = QString::fromUtf8("%1 tem bytes que não são UTF-8; não vou regravar para não corromper.").arg(absFile);
        return false;
    }
    const PhFile pf = phParseText(t);
    const PhCall *call = nullptr;
    for (const PhCall &c : pf.calls) {
        if (c.start == callStart && c.trainer == trainer) { call = &c; break; }
    }
    if (!call) {
        *msg = QString::fromUtf8("Chamada trainerbattle não encontrada (o arquivo mudou?). Clique em Recarregar.");
        return false;
    }
    int ii, di;
    phTextIdx(call->kind, &ii, &di);
    const int n = intro ? ii : di;
    if (n < 0 || n >= call->args.size()) {
        *msg = QString::fromUtf8("Essa chamada não tem o argumento de %1.").arg(which);
        return false;
    }
    const int s = call->args[n].first, e = call->args[n].second;
    const QString arg = call->argText[n];
    const QString nt = phEscLiteral(rawText);
    const QString rel = QDir(projectDir).relativeFilePath(absFile);
    if (phLitStartRe().match(arg).hasMatch()) {
        phBak(absFile);
        if (!phWrite(absFile, t.left(s) + QLatin1Char('"') + nt + QLatin1Char('"') + t.mid(e), crlf)) {
            *msg = QString::fromUtf8("Não consegui gravar ") + absFile;
            return false;
        }
        *msg = QString::fromUtf8("Fala (%1, inline) salva em %2").arg(which, rel);
        return true;
    }
    const PhIndex ix = phBuildIndex(projectDir);
    const auto dIt = ix.defs.constFind(arg);
    if (dIt == ix.defs.constEnd()) {
        *msg = QString::fromUtf8("Label %1 não encontrada em nenhum .pory/.inc.").arg(arg);
        return false;
    }
    const QString dpath = dIt->first;
    QString t2;
    bool crlf2 = false, inv2 = false;
    if (!phReadFile(dpath, &t2, &crlf2, &inv2)) {
        *msg = QString::fromUtf8("Não consegui ler ") + dpath;
        return false;
    }
    if (inv2) {
        *msg = QString::fromUtf8("%1 tem bytes que não são UTF-8; não vou regravar para não corromper.").arg(dpath);
        return false;
    }
    const PhFile pf2 = phParseText(t2);
    if (!pf2.defs.contains(arg)) {
        *msg = QString::fromUtf8("Label %1 mudou de lugar. Clique em Recarregar.").arg(arg);
        return false;
    }
    const PhDef d = pf2.defs.value(arg);
    const QStringList segs = phSegments(nt);
    QString nw;
    if (d.pory) {
        const int ls = d.start > 0 ? t2.lastIndexOf(QLatin1Char('\n'), d.start - 1) + 1 : 0;
        const QString pre = t2.mid(ls, d.start - ls);
        QString indent = pre;
        if (!pre.trimmed().isEmpty()) {
            int w = 0;
            while (w < pre.size() && pre[w].isSpace()) w++;
            indent = pre.left(w) + QLatin1Char('\t');
        }
        QStringList q;
        for (const QString &x : segs) q << QLatin1Char('"') + x + QLatin1Char('"');
        nw = q.join(QLatin1Char('\n') + indent);
    } else {
        QStringList q;
        for (int i = 0; i < segs.size(); i++)
            q << QStringLiteral("\t.string \"") + segs[i] + (i == segs.size() - 1 ? QStringLiteral("$") : QString()) + QLatin1Char('"');
        nw = q.join(QLatin1Char('\n'));
    }
    phBak(dpath);
    if (!phWrite(dpath, t2.left(d.start) + nw + t2.mid(d.end), crlf2)) {
        *msg = QString::fromUtf8("Não consegui gravar ") + dpath;
        return false;
    }
    *msg = QString::fromUtf8("Fala (%1, label %2) salva em %3").arg(which, arg, QDir(projectDir).relativeFilePath(dpath));
    return true;
}
} // namespace

QWidget *TrainersPage::buildPhrasesTab() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    auto *top = new QHBoxLayout;
    phHint = new QLabel(QString::fromUtf8("Use \\n (linha), \\p (nova caixa), \\l. Enter no campo vira \\n."));
    phHint->setWordWrap(true);
    auto *reload = new QPushButton(QString::fromUtf8("Recarregar"));
    top->addWidget(phHint, 1);
    top->addWidget(reload);
    lay->addLayout(top);
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *inner = new QWidget;
    phCards = new QVBoxLayout(inner);
    phCards->addStretch(1);
    scroll->setWidget(inner);
    lay->addWidget(scroll, 1);
    connect(reload, &QPushButton::clicked, this, [this]() { phrasesLoad(currentId); });
    return w;
}

void TrainersPage::phrasesLoad(const QString &id) {
    if (!phCards) return;
    phId = id;
    while (QLayoutItem *it = phCards->takeAt(0)) {
        if (QWidget *wd = it->widget()) {
            wd->hide();
            wd->deleteLater();
        }
        delete it;
    }
    if (id.isEmpty()) {
        phCards->addWidget(new QLabel(QString::fromUtf8("Selecione um trainer.")));
        phCards->addStretch(1);
        return;
    }
    const bool firstScan = phCache.isEmpty() || phCacheProject != projectDir;
    if (firstScan) {
        setStatus(QString::fromUtf8("Lendo scripts em data/ (só a primeira vez demora)..."));
        if (statusLabel) statusLabel->repaint();
        QApplication::setOverrideCursor(Qt::WaitCursor);
    }
    const PhIndex ix = phBuildIndex(projectDir);
    if (firstScan) QApplication::restoreOverrideCursor();

    QList<PhOcc> occ;
    for (const QString &p : ix.files) {
        const auto it = phCache.constFind(p);
        if (it == phCache.constEnd()) continue;
        for (const PhCall &c : it->calls) {
            if (c.trainer != id) continue;
            int ii, di;
            phTextIdx(c.kind, &ii, &di);
            PhOcc o;
            o.abs = p;
            o.file = QDir(projectDir).relativeFilePath(p);
            o.kind = c.kind;
            o.start = c.start;
            o.intro = phResolve(c, ii, ix, projectDir);
            o.defeat = phResolve(c, di, ix, projectDir);
            occ.append(o);
        }
    }

    if (occ.isEmpty()) {
        auto *l = new QLabel(QString::fromUtf8("Nenhuma chamada trainerbattle_* com %1 encontrada em data/**/*.pory|.inc.").arg(id));
        l->setWordWrap(true);
        phCards->addWidget(l);
        phCards->addStretch(1);
        setStatus(QString::fromUtf8("Falas: nenhuma chamada de %1 nos scripts.").arg(id), true);
        return;
    }

    for (const PhOcc &o : occ) {
        auto *box = new QGroupBox(QStringLiteral("%1 · trainerbattle_%2").arg(o.file, o.kind));
        auto *bl = new QVBoxLayout(box);
        const struct { const PhArgInfo *a; bool intro; QString title; } rows[2] = {
            {&o.intro, true, QString::fromUtf8("Frase de batalha (intro)")},
            {&o.defeat, false, QString::fromUtf8("Frase de derrota")}};
        for (const auto &r : rows) {
            const PhArgInfo &a = *r.a;
            if (a.mode == 0) continue;
            if (a.mode == 3) {
                bl->addWidget(new QLabel(QString::fromUtf8("%1: <i>não editável (argumento: %2)</i>").arg(r.title, a.arg.toHtmlEscaped())));
                continue;
            }
            QString info = QStringLiteral("<b>%1</b> ").arg(r.title);
            if (a.mode == 2) {
                info += QStringLiteral("<small>%1 (%2)").arg(a.label.toHtmlEscaped(), a.file.toHtmlEscaped());
                if (a.shared > 1) info += QString::fromUtf8(" ⚠ label usada em %1 lugares").arg(a.shared);
                info += QStringLiteral("</small>");
            } else {
                info += QString::fromUtf8("<small>inline no script</small>");
            }
            bl->addWidget(new QLabel(info));
            auto *edit = new QPlainTextEdit;
            edit->setPlainText(a.text);
            edit->setFixedHeight(90);
            bl->addWidget(edit);
            auto *save = new QPushButton(QString::fromUtf8("Salvar ") + r.title);
            bl->addWidget(save, 0, Qt::AlignLeft);
            const QString absFile = o.abs;
            const int start = o.start;
            const bool intro = r.intro;
            connect(save, &QPushButton::clicked, this, [this, edit, absFile, start, intro, id]() {
                QString msg;
                const bool ok = phSave(projectDir, absFile, start, id, intro, edit->toPlainText(), &msg);
                if (ok) phrasesLoad(phId);
                setStatus(msg, !ok);
            });
        }
        phCards->addWidget(box);
    }
    phCards->addStretch(1);
    setStatus(QString::fromUtf8("Falas: %1 chamada(s) de %2 em data/**/*.pory|.inc").arg(occ.size()).arg(id));
}

void TrainersPage::musicReadFile() {
    bgmMap.clear();
    bgmEnc.clear();
    QFile f(musBgmPath(projectDir));
    if (!f.open(QIODevice::ReadOnly)) return;
    const QString t = QString::fromUtf8(f.readAll());
    auto parse = [&t](const QString &name, QMap<QString, QString> &out) {
        const QRegularExpression head(name + QStringLiteral("\\[\\]\\s*=\\s*\\{"));
        const QRegularExpressionMatch m = head.match(t);
        if (!m.hasMatch()) return;
        const int s = m.capturedEnd();
        const int e = t.indexOf(QStringLiteral("\n};"), s);
        if (e < 0) return;
        const QString body = t.mid(s, e - s);
        const QRegularExpression ent(QStringLiteral("\\[(TRAINER_\\w+)\\]\\s*=\\s*(MUS_\\w+)"));
        QRegularExpressionMatchIterator it = ent.globalMatch(body);
        while (it.hasNext()) {
            const QRegularExpressionMatch x = it.next();
            out.insert(x.captured(1), x.captured(2));
        }
    };
    parse(QStringLiteral("sTrainerBattleMusicOverride"), bgmMap);
    parse(QStringLiteral("sTrainerEncounterMusicOverride"), bgmEnc);
}

bool TrainersPage::musicWriteFile(QString *err) {
    const QString path = musBgmPath(projectDir);
    if (QFileInfo::exists(path)) {
        QFile old(path);
        if (old.open(QIODevice::ReadOnly)) {
            const QString cur = QString::fromUtf8(old.readAll());
            old.close();
            if (!cur.contains(QStringLiteral("AUTO-GERADO"))) {
                *err = QString::fromUtf8("%1 existe mas não foi gerado pela ferramenta (sem a marca AUTO-GERADO); não vou sobrescrever.").arg(path);
                return false;
            }
        }
    }
    auto tbl = [](const QString &name, const QMap<QString, QString> &mp) {
        QString body;
        for (auto it = mp.constBegin(); it != mp.constEnd(); ++it)
            body += QStringLiteral("    [%1] = %2,\n").arg(it.key(), it.value());
        if (body.isEmpty()) body = QStringLiteral("    0,\n");
        return QStringLiteral("static const u16 %1[] =\n{\n%2};\n\n").arg(name, body);
    };
    auto getter = [](const QString &fn, const QString &name) {
        return QStringLiteral("static inline u16 %1(u16 trainerId)\n{\n"
                              "    return trainerId < ARRAY_COUNT(%2) ? %2[trainerId] : 0;\n}\n\n").arg(fn, name);
    };
    const QString txt =
        QStringLiteral("// AUTO-GERADO por trainer_tool_web.py - nao edite a mao (use a aba Musica).\n"
                       "// getters retornam 0 se o trainer nao tem musica propria\n"
                       "#ifndef GUARD_TRAINER_BATTLE_MUSIC_H\n#define GUARD_TRAINER_BATTLE_MUSIC_H\n\n"
                       "#include \"constants/opponents.h\"\n#include \"constants/songs.h\"\n\n")
        + tbl(QStringLiteral("sTrainerBattleMusicOverride"), bgmMap)
        + getter(QStringLiteral("GetTrainerBattleMusicOverride"), QStringLiteral("sTrainerBattleMusicOverride"))
        + tbl(QStringLiteral("sTrainerEncounterMusicOverride"), bgmEnc)
        + getter(QStringLiteral("GetTrainerEncounterMusicOverride"), QStringLiteral("sTrainerEncounterMusicOverride"))
        + QStringLiteral("#endif // GUARD_TRAINER_BATTLE_MUSIC_H\n");
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        *err = QString::fromUtf8("Não consegui gravar %1").arg(path);
        return false;
    }
    f.write(txt.toUtf8());
    return true;
}

void TrainersPage::musicSetHeader(const QString &value) {
    auto it = entries.find(musId);
    if (it == entries.end()) return;
    const QString v = value.trimmed();
    for (auto b = it->blocks.begin(); b != it->blocks.end(); ++b) {
        bool found = false;
        for (int i = 0; i < b->header.size(); i++) {
            if (b->header[i].first.compare(QLatin1String("Music"), Qt::CaseInsensitive) != 0) continue;
            found = true;
            if (v.isEmpty()) {
                b->header.removeAt(i);
                i--;
            } else {
                b->header[i].second = v;
            }
        }
        if (!found && !v.isEmpty() && b.key() == QLatin1String("Normal"))
            b->header.append(qMakePair(QStringLiteral("Music"), v));
    }
}

void TrainersPage::musicSave(bool enc, bool quiet) {
    if (musId.isEmpty()) return;
    QLineEdit *ed = enc ? musEncSong : musBgmSong;
    const QString song = ed->text().trimmed().toUpper();
    ed->setText(song);
    static const QRegularExpression okRe(QStringLiteral("^MUS_\\w+$"));
    if (!song.isEmpty() && !okRe.match(song).hasMatch()) {
        setStatus(QString::fromUtf8("A música deve começar com MUS_ (ex: MUS_SUPERNOVA_THEME)."), true);
        return;
    }
    QMap<QString, QString> &mp = enc ? bgmEnc : bgmMap;
    if (song == mp.value(musId)) {
        if (!quiet) setStatus(QString::fromUtf8("Essa música já estava salva."));
        return;
    }
    const QMap<QString, QString> old = mp;
    if (song.isEmpty()) mp.remove(musId);
    else mp.insert(musId, song);
    QString err;
    if (!musicWriteFile(&err)) {
        mp = old;
        setStatus(err, true);
        return;
    }
    musFillSongList(musBgmList, bgmMap);
    musFillSongList(musEncList, bgmEnc);
    QString msg = QString::fromUtf8("Música de %1 de %2: %3 (gravado em src/data/trainer_battle_music.h)")
                      .arg(enc ? QString::fromUtf8("encontro") : QString::fromUtf8("batalha"), musId,
                           song.isEmpty() ? QString::fromUtf8("(padrão)") : song);
    const bool unknown = !song.isEmpty() && !songModel->stringList().contains(song);
    if (unknown) msg += QString::fromUtf8(" — aviso: %1 não está em songs.h; o build falha se não existir").arg(song);
    setStatus(msg, unknown);
}

void TrainersPage::musicLoadFor(const QString &id) {
    if (!musEncCombo) return;
    musLoading = true;
    if (id != musId) musicStop();
    musId = id;

    if (musListsFor != projectDir) {
        musListsFor = projectDir;
        songModel->setStringList(TrainerParty::scanConstants(projectDir, QStringLiteral("MUS_"), {QStringLiteral("songs")}));
        const QString pre = QStringLiteral("TRAINER_ENCOUNTER_MUSIC_");
        static const QRegularExpression badRe(QStringLiteral("_(COUNT|START|END|LAST|FIRST|MAX)$"));
        musEncNames.clear();
        for (const QString &c : TrainerParty::scanConstants(projectDir, pre, {QStringLiteral("trainers")})) {
            if (!c.startsWith(pre) || badRe.match(c).hasMatch()) continue;
            musEncNames << TrainerParty::constTitle(c.mid(pre.size()));
        }
    }
    musicReadFile();

    QString current;
    auto it = entries.constFind(id);
    if (it != entries.constEnd()) {
        if (const PartyBlock *b = it->mainBlock()) current = b->get(QStringLiteral("Music")).trimmed();
    }
    musEncCombo->clear();
    musEncCombo->addItem(QString::fromUtf8("(nenhuma)"), QString());
    for (const QString &n : musEncNames) musEncCombo->addItem(n, n);
    if (!current.isEmpty() && musEncCombo->findData(current) < 0) musEncCombo->addItem(current, current);
    musEncCombo->setCurrentIndex(qMax(0, musEncCombo->findData(current)));

    musEncSong->setText(bgmEnc.value(id));
    musBgmSong->setText(bgmMap.value(id));
    musFillSongList(musBgmList, bgmMap);
    musFillSongList(musEncList, bgmEnc);
    musEncToggle->setChecked(bgmEnc.contains(id));
    musLoading = false;
}

// O botao Colar so aparece se a area de transferencia tiver um Pokemon valido (especie que existe no projeto)
void TrainersPage::updatePasteAvailable() {
    clipHasMon = false;
    clipMon = PartyMon();
    QString t = QGuiApplication::clipboard()->text();
    if (!t.isEmpty() && t.size() < 5000) {
        t.remove(QLatin1Char('\r'));
        QStringList group;
        for (const QString &l : t.split(QLatin1Char('\n'))) {
            const QString s = l.trimmed();
            if (s.startsWith(QLatin1String("==="))) continue;
            if (s.isEmpty()) {
                if (!group.isEmpty()) break;
                continue;
            }
            group << s;
        }
        if (!group.isEmpty()) {
            const PartyMon m = TrainerParty::parseMonLines(group);
            const QString sc = TrainerParty::speciesConst(m.species);
            const bool known = speciesSet.isEmpty() ? group.size() >= 2 : speciesSet.contains(sc);
            if (!sc.isEmpty() && known) {
                clipHasMon = true;
                clipMon = m;
            }
        }
    }
    if (pasteMonBtn) pasteMonBtn->setVisible(clipHasMon && currentMons());
    for (QWidget *w : monCards) static_cast<MonCard *>(w)->setPasteVisible(clipHasMon);
}

// ===== Salvar trainer: edicao ao vivo, dirty, aviso e gravacao =====
void TrainersPage::setHdr(const QString &key, const QString &val, bool removeIfEmpty, bool allBlocks) {
    if (genLock > 0 || currentId.isEmpty()) return;
    auto it = entries.find(currentId);
    if (it == entries.end()) return;
    const QString v = val.trimmed();
    const QString cur = selectedDifficulty();
    for (auto b = it->blocks.begin(); b != it->blocks.end(); ++b) {
        if (!allBlocks && b.key() != cur) continue;
        bool found = false;
        for (int i = 0; i < b->header.size(); i++) {
            if (b->header[i].first.compare(key, Qt::CaseInsensitive) != 0) continue;
            found = true;
            if (v.isEmpty() && removeIfEmpty) {
                b->header.removeAt(i);
                i--;
            } else {
                b->header[i].second = v;
            }
        }
        const bool target = allBlocks ? (b.key() == QLatin1String("Normal")) : true;
        if (!found && !v.isEmpty() && target) b->header.append(qMakePair(key, v));
    }
}

void TrainersPage::commitItems() {
    QStringList v;
    for (QComboBox *c : itemCombo) {
        const QString s = c->currentText().trimmed();
        if (!s.isEmpty()) v << s;
    }
    setHdr(QStringLiteral("Items"), v.join(QStringLiteral(" / ")), true, false);
}

bool TrainersPage::musicPending(const QString &id) const {
    if (!musEncSong || !musBgmSong || id.isEmpty() || musId != id) return false;
    return musEncSong->text().trimmed().toUpper() != bgmEnc.value(id)
        || musBgmSong->text().trimmed().toUpper() != bgmMap.value(id);
}

bool TrainersPage::trainerDirty(const QString &id) const {
    auto a = entries.constFind(id);
    auto b = savedEntries.constFind(id);
    if (a == entries.constEnd() || b == savedEntries.constEnd()) return false;
    return TrainerParty::trainerLines(a.value()) != TrainerParty::trainerLines(b.value());
}

bool TrainersPage::anyDirty(const QString &id) const {
    return trainerDirty(id) || varsDirty(id) || musicPending(id);
}

void TrainersPage::discardChanges(const QString &id) {
    auto s = savedEntries.constFind(id);
    if (s != savedEntries.constEnd()) entries[id] = s.value();
    vmWork.remove(id);
    if (id == currentId) {
        musicLoadFor(id);
        showTrainer(id);
    }
}

void TrainersPage::refreshDirtyUi() {
    if (!saveBtn || !isVisible()) return;
    const bool d = !currentId.isEmpty() && anyDirty(currentId);
    const QString t = d ? QString::fromUtf8("💾 Salvar trainer  ●") : QString::fromUtf8("💾 Salvar trainer");
    if (saveBtn->text() != t) saveBtn->setText(t);
}

bool TrainersPage::confirmLeave() {
    if (currentId.isEmpty() || !anyDirty(currentId)) return true;
    QMessageBox box(this);
    box.setIcon(QMessageBox::Question);
    box.setWindowTitle(QString::fromUtf8("Alterações não salvas"));
    box.setText(QString::fromUtf8("%1 tem alterações não salvas.").arg(currentId));
    QPushButton *bSave = box.addButton(QString::fromUtf8("Salvar"), QMessageBox::AcceptRole);
    QPushButton *bDiscard = box.addButton(QString::fromUtf8("Não salvar"), QMessageBox::DestructiveRole);
    box.addButton(QString::fromUtf8("Cancelar"), QMessageBox::RejectRole);
    box.setDefaultButton(bSave);
    box.exec();
    if (box.clickedButton() == bSave) return saveTrainer();
    if (box.clickedButton() == bDiscard) {
        discardChanges(currentId);
        return true;
    }
    return false;
}

bool TrainersPage::saveTrainer() {
    if (currentId.isEmpty()) return true;
    const QString id = currentId;
    auto it = entries.find(id);
    if (it == entries.end()) return true;

    static const QRegularExpression okRe(QStringLiteral("^MUS_\\w+$"));
    for (QLineEdit *ed : {musEncSong, musBgmSong}) {
        if (!ed) continue;
        const QString s = ed->text().trimmed().toUpper();
        if (!s.isEmpty() && !okRe.match(s).hasMatch()) {
            setStatus(QString::fromUtf8("A música deve começar com MUS_ (ex: MUS_SUPERNOVA_THEME). Nada foi salvo."), true);
            return false;
        }
    }

    QStringList done;
    if (trainerDirty(id)) {
        QString err;
        if (!TrainerParty::saveTrainer(projectDir, it.value(), &err)) {
            logError(err);
            setStatus(err + QString::fromUtf8(" Nada foi salvo."), true);
            return false;
        }
        savedEntries[id] = it.value();
        QStringList w;
        const QList<TrainerEntry> fresh = TrainerParty::loadAll(projectDir, &w);
        auto refreshLines = [&fresh](QMap<QString, TrainerEntry> &m) {
            for (const TrainerEntry &fe : fresh) {
                auto t = m.find(fe.id);
                if (t == m.end() || t->file != fe.file) continue;
                for (auto bk = fe.blocks.constBegin(); bk != fe.blocks.constEnd(); ++bk) {
                    auto tb = t->blocks.find(bk.key());
                    if (tb != t->blocks.end()) {
                        tb->startLine = bk->startLine;
                        tb->endLine = bk->endLine;
                    }
                }
            }
        };
        refreshLines(entries);
        refreshLines(savedEntries);
        done << QStringLiteral(".party");
    }
    if (musicPending(id)) {
        musicSave(true, true);
        musicSave(false, true);
        if (musicPending(id)) {
            const QString m = QString::fromUtf8("%1: a música não gravou (veja a mensagem de erro e o log).").arg(id);
            logError(m);
            setStatus(done.isEmpty() ? m : QString::fromUtf8(".party salvo, mas ") + m, true);
            return false;
        }
        done << QString::fromUtf8("música");
    }
    if (varsDirty(id)) {
        varsSave();
        if (varsDirty(id)) {
            if (!done.isEmpty())
                logInfo(QString::fromUtf8("%1: %2 salvo; as variações não (veja a mensagem na aba Variações).").arg(id, done.join(QStringLiteral(", "))));
            return false; // varsSave ja mostrou o motivo
        }
        done << QString::fromUtf8("variações");
    }
    refreshDirtyUi();
    if (done.isEmpty()) {
        setStatus(QString::fromUtf8("Nada para salvar em %1.").arg(id));
    } else {
        const QString m = QString::fromUtf8("%1 salvo: %2.").arg(id, done.join(QStringLiteral(", ")));
        logInfo(m);
        setStatus(m);
    }
    return true;
}

// ===== + Novo: ID validado ao vivo, constante em opponents.h, bloco inicial no .party =====
void TrainersPage::newTrainer(const QString &dupFrom) {
    if (!loaded || projectDir.isEmpty()) return;
    const QString partyRel = QStringLiteral("src/data/trainers.party");
    if (!QFileInfo::exists(projectDir + QLatin1Char('/') + partyRel)) {
        setStatus(QString::fromUtf8("Não achei %1.").arg(partyRel), true);
        return;
    }
    const TrainerParty::OppInfo opp = TrainerParty::readOpponents(projectDir);

    QDialog dlg(this);
    dlg.setWindowTitle(dupFrom.isEmpty() ? QString::fromUtf8("Novo trainer") : QString::fromUtf8("Duplicar trainer"));
    auto *lay = new QVBoxLayout(&dlg);
    lay->addWidget(new QLabel(dupFrom.isEmpty() ? QString::fromUtf8("ID do novo trainer (ex: TRAINER_FOO_1):")
                                                : QString::fromUtf8("ID da cópia de %1:").arg(dupFrom)));
    QString defId = QStringLiteral("TRAINER_");
    if (!dupFrom.isEmpty()) {
        // ID da copia: numero final +1 (mantem zeros a esquerda); sem numero no final, acrescenta _1.
        // Pula IDs ja usados (bloco no .party, alias ou define que nao e slot orfao).
        static const QRegularExpression numEnd(QStringLiteral("^(.*?)(\\d+)$"));
        const QRegularExpressionMatch nm = numEnd.match(dupFrom);
        QString base;
        int width = 0;
        qlonglong num = 1;
        if (nm.hasMatch()) {
            base = nm.captured(1);
            width = nm.captured(2).size();
            num = nm.captured(2).toLongLong() + 1;
        } else {
            base = dupFrom + QLatin1Char('_');
        }
        auto taken = [&](const QString &c) {
            return entries.contains(c) || opp.alias.contains(c) || (opp.anyName.contains(c) && !opp.nums.contains(c));
        };
        QString cand = base + QString::number(num).rightJustified(width, QLatin1Char('0'));
        for (int guard = 0; guard < 5000 && taken(cand); guard++) {
            num++;
            cand = base + QString::number(num).rightJustified(width, QLatin1Char('0'));
        }
        defId = cand;
    }
    auto *ed = new QLineEdit(defId);
    ed->setMinimumWidth(420);
    lay->addWidget(ed);
    auto *msg = new QLabel;
    msg->setWordWrap(true);
    msg->setMinimumHeight(56);
    msg->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    lay->addWidget(msg);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QPushButton *okBtn = bb->button(QDialogButtonBox::Ok);
    okBtn->setText(dupFrom.isEmpty() ? QString::fromUtf8("Criar") : QString::fromUtf8("Duplicar"));
    lay->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    auto validate = [&]() {
        const QString id = ed->text().trimmed();
        QString text, color;
        bool ok = false;
        auto bad = [&](const QString &t) { text = t; color = QStringLiteral("#e53935"); };
        auto good = [&](const QString &t) { text = t; color = QStringLiteral("#43a047"); ok = true; };
        QString sug = id.toUpper();
        sug.replace(QRegularExpression(QStringLiteral("[^A-Z0-9_]+")), QStringLiteral("_"));
        while (sug.startsWith(QLatin1Char('_'))) sug.remove(0, 1);
        while (sug.endsWith(QLatin1Char('_'))) sug.chop(1);
        if (!sug.startsWith(QLatin1String("TRAINER_"))) sug = QStringLiteral("TRAINER_") + sug;

        QString badChars;
        for (const QChar c : id) {
            const ushort u = c.unicode();
            const bool okc = (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u == '_';
            if (!okc && !badChars.contains(c)) badChars += c;
        }
        if (id.isEmpty() || id == QLatin1String("TRAINER_")) {
            text = QString::fromUtf8("Digite o ID. Use MAIÚSCULAS, números e _ (ex: TRAINER_FOO_1).");
        } else if (!id.startsWith(QLatin1String("TRAINER_"))) {
            bad(QString::fromUtf8("Formato inválido: tem que começar com TRAINER_. Sugestão: %1").arg(sug));
        } else if (!badChars.isEmpty()) {
            bad(QString::fromUtf8("Formato inválido: caractere(s) não permitido(s): %1 — use só MAIÚSCULAS, números e _. Sugestão: %2")
                    .arg(badChars, sug));
        } else if (id.startsWith(QLatin1String("TRAINER_CLASS_")) || id.startsWith(QLatin1String("TRAINER_PIC_"))
                   || id.startsWith(QLatin1String("TRAINER_FLAG"))) {
            bad(QString::fromUtf8("Prefixo reservado (TRAINER_CLASS_, TRAINER_PIC_ e TRAINER_FLAG são de outras constantes). Escolha outro ID."));
        } else if (entries.contains(id)) {
            bad(QString::fromUtf8("Já usado: %1 já existe em %2.").arg(id, entries.value(id).file));
        } else if (!opp.ok) {
            bad(opp.error);
        } else if (opp.alias.contains(id)) {
            bad(QString::fromUtf8("Já usado: %1 é um alias de %2 em opponents.h.").arg(id, opp.alias.value(id)));
        } else if (opp.anyName.contains(id)) {
            if (opp.nums.contains(id))
                good(QString::fromUtf8("OK: a constante já existe em opponents.h (valor %1) sem bloco no .party; vou reaproveitar esse slot.")
                         .arg(opp.nums.value(id)));
            else
                bad(QString::fromUtf8("Já usado: %1 aparece em opponents*.h mas não como #define numérico de opponents.h (outro arquivo ou só comentário). Escolha outro ID.").arg(id));
        } else if (opp.freeSlots.isEmpty() && opp.maxCount > 0 && opp.count + 1 > opp.maxCount) {
            bad(QString::fromUtf8("Sem slot livre: %1 = %2 já está no máximo (MAX = %3). Libere um slot (excluir trainer) ou aumente o MAX em opponents.h (gasta espaço do saveblock).")
                    .arg(opp.cname).arg(opp.count).arg(opp.maxCount));
        } else if (!opp.freeSlots.isEmpty()) {
            good(QString::fromUtf8("OK: ID livre. Vai usar o slot livre %1 (restam %2 depois deste).")
                     .arg(opp.freeSlots.first()).arg(opp.freeSlots.size() - 1));
        } else {
            good(QString::fromUtf8("OK: ID livre. Vai ser o número %1 e %2 sobe para %3.")
                     .arg(opp.count).arg(opp.cname).arg(opp.count + 1));
        }
        msg->setText(text);
        msg->setStyleSheet(color.isEmpty() ? QString() : QStringLiteral("color:%1; font-weight:bold;").arg(color));
        okBtn->setEnabled(ok);
    };
    connect(ed, &QLineEdit::textChanged, &dlg, [&](const QString &) { validate(); });
    validate();
    ed->setCursorPosition(ed->text().size());
    if (dlg.exec() != QDialog::Accepted) return;

    const QString id = ed->text().trimmed();
    if (!confirmLeave()) return;

    if (!dupFrom.isEmpty()) {
        auto sit0 = entries.constFind(dupFrom);
        if (sit0 == entries.constEnd() || !sit0->blocks.contains(QStringLiteral("Normal"))) {
            setStatus(QString::fromUtf8("Trainer de origem %1 não encontrado ou sem bloco Normal. Nada foi criado.").arg(dupFrom), true);
            return;
        }
    }

    QString info, err;
    if (!TrainerParty::registerTrainerConst(projectDir, id, &info, &err)) {
        logError(err);
        setStatus(err + QString::fromUtf8(" Nada foi criado."), true);
        return;
    }

    TrainerEntry ne;
    if (!dupFrom.isEmpty()) {
        ne = entries.value(dupFrom); // copia do que esta em memoria (ja salvo, apos o aviso)
        ne.id = id;
    } else {
        QString cls = QStringLiteral("Pkmn Trainer 1");
        const QStringList classes = TrainerParty::classConstants(projectDir);
        if (!classes.isEmpty() && !classes.contains(cls)) cls = classes.first();
        const QStringList pics = TrainerParty::picFiles(projectDir, QStringLiteral("front_pics"));
        const QString picName = pics.contains(QLatin1String("hiker")) || pics.isEmpty() ? QStringLiteral("hiker") : pics.first();

        ne.id = id;
        ne.file = partyRel;
        PartyBlock nb;
        nb.difficulty = QStringLiteral("Normal");
        nb.header.append(qMakePair(QStringLiteral("Name"), QString()));
        nb.header.append(qMakePair(QStringLiteral("Class"), cls));
        nb.header.append(qMakePair(QStringLiteral("Pic"), TrainerParty::constTitle(picName.toUpper())));
        nb.header.append(qMakePair(QStringLiteral("Gender"), QStringLiteral("Male")));
        nb.header.append(qMakePair(QStringLiteral("Music"), QStringLiteral("Male")));
        PartyMon pm;
        pm.species = QStringLiteral("Abra");
        pm.level = QStringLiteral("5");
        nb.mons.append(pm);
        ne.blocks.insert(QStringLiteral("Normal"), nb);
    }

    if (!TrainerParty::saveTrainer(projectDir, ne, &err)) {
        const QString m = QString::fromUtf8("A constante %1 foi registrada (%2), mas o bloco não gravou no .party: %3 O slot fica órfão e pode ser reaproveitado criando o mesmo ID de novo.")
                              .arg(id, info, err);
        logError(m);
        setStatus(m, true);
        return;
    }

    currentId.clear();
    lastIndex = QPersistentModelIndex();
    rebuildList();

    QModelIndex found;
    for (int r = 0; r < model->rowCount() && !found.isValid(); r++) {
        QStandardItem *p = model->item(r);
        for (int c = 0; p && c < p->rowCount(); c++) {
            QStandardItem *ch = p->child(c);
            if (ch && ch->data(NameRole).toString() == id) {
                found = ch->index();
                break;
            }
        }
    }
    const QModelIndex pi = found.isValid() ? proxy->mapFromSource(found) : QModelIndex();
    if (pi.isValid()) {
        if (QTreeView *tv = qobject_cast<QTreeView *>(tree)) tv->expand(pi.parent());
        tree->setCurrentIndex(pi);
        tree->scrollTo(pi);
    } else {
        showTrainer(id); // escondido pelo filtro de busca: mostra mesmo assim
    }
    const QString done = dupFrom.isEmpty()
        ? QString::fromUtf8("%1 criado em %2 (%3). Troque Name, Class e Pic na aba Geral e salve; o Pic inicial é só um espaço reservado.")
              .arg(id, partyRel, info)
        : QString::fromUtf8("%1 duplicado de %2 em %3 (%4). As variações e a música própria do original não foram copiadas.")
              .arg(id, dupFrom, ne.file, info);
    logInfo(done);
    setStatus(done);
}
