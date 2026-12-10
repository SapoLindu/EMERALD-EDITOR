#include "pokemonpage.h"

#include "log.h"
#include "spriteeditortab.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QGridLayout>
#include <QDoubleSpinBox>
#include <QCompleter>
#include <QFile>
#include <QRegularExpression>
#include <QStringListModel>
#include <QHBoxLayout>
#include <QGroupBox>
#include <functional>
#include <utility>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QCheckBox>
#include <QBoxLayout>
#include <QPointer>
#include <QLocale>
#include <QPlainTextEdit>
#include <QTextDocument>
#include <QFontDatabase>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QMessageBox>
#include <cstring>
#include <QPainter>
#include <QTimer>
#include <QDir>
#include <QFile>
#include <QSignalBlocker>
#include <QKeyEvent>
#include <QApplication>
#include <QDateTime>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QSplitter>
#include <QSettings>
#include <QToolButton>
#include <QEvent>
#include <QSizePolicy>
#include <functional>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <climits>
#include <cstring>
#include <functional>

namespace {

struct GenLock {
    int &r;
    explicit GenLock(int &x) : r(x) { ++r; }
    ~GenLock() { --r; }
};

// ---- previa do follower (andando) ----
class FollowerPreview : public QWidget {
public:
    explicit FollowerPreview(QWidget *parent = nullptr) : QWidget(parent) {
        auto *v = new QVBoxLayout(this);
        v->setContentsMargins(0, 0, 0, 0);
        view = new QLabel;
        view->setAlignment(Qt::AlignCenter);
        view->setWordWrap(true);
        view->setMinimumSize(120, 120);
        v->addWidget(view, 1);
        auto *r1 = new QHBoxLayout;
        side = new QComboBox;
        side->addItem(QString::fromUtf8("↓ Frente"));
        side->addItem(QString::fromUtf8("↑ Costas"));
        side->addItem(QString::fromUtf8("← Esquerda"));
        side->addItem(QString::fromUtf8("→ Direita"));
        walk = new QCheckBox(QString::fromUtf8("Andando"));
        walk->setChecked(true);
        shinyChk = new QCheckBox(QStringLiteral("Shiny"));
        r1->addWidget(side);
        r1->addWidget(walk);
        r1->addWidget(shinyChk);
        r1->addStretch(1);
        v->addLayout(r1);
        auto *r2 = new QHBoxLayout;
        zoom = new QComboBox;
        for (int z : {2, 3, 4, 6}) zoom->addItem(QString::fromUtf8("%1×").arg(z), z);
        zoom->setCurrentIndex(1);
        bg = new QComboBox;
        bg->addItem(QStringLiteral("Grama"), QColor(120, 180, 90));
        bg->addItem(QStringLiteral("Claro"), QColor(236, 240, 244));
        bg->addItem(QStringLiteral("Escuro"), QColor(40, 40, 48));
        r2->addWidget(new QLabel(QStringLiteral("Zoom")));
        r2->addWidget(zoom);
        r2->addWidget(new QLabel(QStringLiteral("Fundo")));
        r2->addWidget(bg);
        r2->addStretch(1);
        v->addLayout(r2);
        timer = new QTimer(this);
        timer->setInterval(100); // 6 ticks de 1/60 s por quadro
        connect(timer, &QTimer::timeout, this, [this]() { step = (step + 1) % 4; draw(); });
        timer->start();
        auto redraw = [this](int) { draw(); };
        connect(side, QOverload<int>::of(&QComboBox::currentIndexChanged), this, redraw);
        connect(zoom, QOverload<int>::of(&QComboBox::currentIndexChanged), this, redraw);
        connect(bg, QOverload<int>::of(&QComboBox::currentIndexChanged), this, redraw);
        connect(walk, &QCheckBox::toggled, this, [this](bool) { draw(); });
        connect(shinyChk, &QCheckBox::toggled, this, [this](bool) { draw(); });
    }
    void setData(const QImage &sheet, const QVector<QRgb> &pn, const QVector<QRgb> &ps, const QString &message) {
        sh = sheet;
        palN = pn;
        palS = ps;
        msg = message;
        shinyChk->setEnabled(!palS.isEmpty());
        draw();
    }

private:
    void draw() {
        if (sh.isNull() || sh.format() != QImage::Format_Indexed8 || sh.height() <= 0) {
            view->setPixmap(QPixmap());
            view->setText(msg.isEmpty() ? QString::fromUtf8("—") : msg);
            return;
        }
        const int fs = sh.height();
        const int n = sh.width() / fs;
        if (n < 6) {
            view->setPixmap(QPixmap());
            view->setText(QString::fromUtf8("A folha precisa ter ao menos 6 quadros (%1 encontrados).").arg(n));
            return;
        }
        int base = 0;
        bool flip = false;
        switch (side->currentIndex()) {
        case 0: base = 0; break;
        case 1: base = 2; break;
        case 2: base = 4; break;
        default:
            if (n >= 8) base = 6; // folha assimetrica: leste proprio
            else { base = 4; flip = true; }
        }
        static const int seq[4] = {0, 1, 1, 0};
        int f = base + (walk->isChecked() ? seq[step] : 0);
        if (f >= n) f = base;
        QVector<QRgb> pal = (shinyChk->isChecked() && !palS.isEmpty()) ? palS : palN;
        if (pal.isEmpty()) pal = sh.colorTable();
        QImage fr(fs, fs, QImage::Format_ARGB32);
        fr.fill(bg->currentData().value<QColor>());
        for (int y = 0; y < fs; y++) {
            for (int x = 0; x < fs; x++) {
                const int idx = sh.pixelIndex(x + f * fs, y);
                if (idx == 0) continue;
                fr.setPixel(x, y, pal.value(idx, qRgb(255, 0, 255)) | 0xFF000000u);
            }
        }
        if (flip) fr = fr.mirrored(true, false);
        const int z = zoom->currentData().toInt();
        view->setText(QString());
        view->setPixmap(QPixmap::fromImage(fr.scaled(fs * z, fs * z, Qt::IgnoreAspectRatio, Qt::FastTransformation)));
    }
    QLabel *view = nullptr;
    QComboBox *side = nullptr;
    QComboBox *zoom = nullptr;
    QComboBox *bg = nullptr;
    QCheckBox *walk = nullptr;
    QCheckBox *shinyChk = nullptr;
    QTimer *timer = nullptr;
    QImage sh;
    QVector<QRgb> palN, palS;
    QString msg;
    int step = 0;
};

const char *const kStatLabels[6] = {"hp", "attack", "def", "speed", "spatk", "spdef"};
const int kFrameGap = 8;

// QLabel que avisa onde o usuario clicou (sem Q_OBJECT: nao precisa de sinal)
class FrameLabel : public QLabel {
public:
    std::function<void(const QPoint &)> onClick;
protected:
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton && onClick) onClick(e->pos());
        QLabel::mousePressEvent(e);
    }
};

QString typeTitle(const QString &c) {
    if (c == QLatin1String("TYPE_NONE")) return QStringLiteral("None");
    QString s = c;
    if (s.startsWith(QLatin1String("TYPE_"))) s = s.mid(5);
    const QStringList parts = s.toLower().split(QLatin1Char('_'));
    QStringList out;
    for (QString p : parts) {
        if (p.isEmpty()) continue;
        p[0] = p[0].toUpper();
        out << p;
    }
    return out.join(QStringLiteral(" "));
}

void setTypeCombo(QComboBox *cb, const QString &c) {
    if (c.isEmpty()) {
        cb->setCurrentIndex(-1);
        return;
    }
    int i = cb->findData(c);
    if (i < 0) {
        cb->addItem(typeTitle(c), c);
        i = cb->count() - 1;
    }
    cb->setCurrentIndex(i);
}

} // namespace

// layout responsivo: chama fn quando o widget observado muda de tamanho
class PpResizeWatch : public QObject {
public:
    PpResizeWatch(QObject *parent, std::function<void()> f) : QObject(parent), fn(std::move(f)) {}
    bool eventFilter(QObject *, QEvent *e) override {
        if (e->type() == QEvent::Resize) fn();
        return false;
    }
private:
    std::function<void()> fn;
};

// Ctrl+Z / Ctrl+Y na aba Pokemon (fora das abas do editor de sprite)
static int ppUndoKind(QKeyEvent *k) {
    const Qt::KeyboardModifiers m = k->modifiers();
    if (!m.testFlag(Qt::ControlModifier) || m.testFlag(Qt::AltModifier) || m.testFlag(Qt::MetaModifier)) return 0;
    const bool sh = m.testFlag(Qt::ShiftModifier);
    if (k->key() == Qt::Key_Z && !sh) return 1;
    if ((k->key() == Qt::Key_Y && !sh) || (k->key() == Qt::Key_Z && sh)) return 2;
    return 0;
}

class PpUndoKeys : public QObject {
public:
    PpUndoKeys(QWidget *page, std::function<void(bool)> f) : QObject(page), pg(page), fn(std::move(f)) {}
    bool eventFilter(QObject *o, QEvent *e) override {
        if (e->type() != QEvent::ShortcutOverride && e->type() != QEvent::KeyPress) return false;
        auto *w = qobject_cast<QWidget *>(o);
        if (!w || !pg->isVisible() || (w != pg && !pg->isAncestorOf(w))) return false;
        auto *k = static_cast<QKeyEvent *>(e);
        const int kind = ppUndoKind(k);
        if (!kind) return false;
        if (auto *le = qobject_cast<QLineEdit *>(w)) {
            QWidget *par = le->parentWidget();
            const bool inner = par && (qobject_cast<QAbstractSpinBox *>(par) || qobject_cast<QComboBox *>(par));
            if (!inner && (kind == 1 ? le->isUndoAvailable() : le->isRedoAvailable())) return false; // desfaz letras
        }
        if (auto *pe = qobject_cast<QPlainTextEdit *>(w)) {
            if (kind == 1 ? pe->document()->isUndoAvailable() : pe->document()->isRedoAvailable()) return false; // desfaz letras
        }
        if (e->type() == QEvent::ShortcutOverride) { e->accept(); return true; }
        fn(kind == 2);
        return true;
    }
private:
    QWidget *pg;
    std::function<void(bool)> fn;
};

PokemonPage::PokemonPage(QWidget *parent) : QWidget(parent) {
    // ---- lista lateral ----
    searchEdit = new QLineEdit;
    searchEdit->setPlaceholderText(QString::fromUtf8("Pesquisar (nome, ID, número)…"));
    searchEdit->setClearButtonEnabled(true);
    sortCombo = new QComboBox;
    sortCombo->addItem(QString::fromUtf8("Ordenar por: Nome"));
    sortCombo->addItem(QString::fromUtf8("Ordenar por: Pokédex"));
    sortCombo->addItem(QString::fromUtf8("Ordenar por: Índice (ID)"));
    list = new QListWidget;
    list->setUniformItemSizes(true);

    auto *left = new QWidget(this);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    auto *newSpBtn = new QPushButton(QString::fromUtf8("+ Nova espécie"));
    newSpBtn->setToolTip(QString::fromUtf8("Cria uma espécie nova copiando outra como base"));
    leftLayout->addWidget(newSpBtn);
    connect(newSpBtn, &QPushButton::clicked, this, [this]() { createSpecies(); });
    leftLayout->addWidget(searchEdit);
    leftLayout->addWidget(sortCombo);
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

    idLabel = new QLabel;
    idLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    nameEdit = new QLineEdit;
    nameEdit->setReadOnly(true);
    nameEdit->setMaximumWidth(260);
    nameEdit->setToolTip(QString::fromUtf8("A edição do nome vem na etapa 3."));
    auto *nameRow = new QHBoxLayout;
    nameRow->addWidget(new QLabel(QString::fromUtf8("Nome da espécie:")));
    nameRow->addWidget(nameEdit);
    nameRow->addStretch(1);

    // ---- coluna Pokémon ----
    auto *statsBox = new QGroupBox(QString::fromUtf8("Pokémon"));
    auto *g = new QGridLayout(statsBox);
    int row = 0;
    auto addHeader = [&](const QString &text) {
        auto *h = new QLabel(text);
        h->setStyleSheet(QStringLiteral("font-weight: bold; border-bottom: 1px solid palette(mid); padding: 4px 0 2px 0;"));
        g->addWidget(h, row, 0, 1, 2);
        row++;
    };
    auto addRow = [&](const QString &label, QWidget *w) {
        g->addWidget(new QLabel(label), row, 0);
        g->addWidget(w, row, 1);
        row++;
    };
    addHeader(QString::fromUtf8("Status"));
    for (int i = 0; i < 6; i++) {
        statSpin[i] = new QSpinBox;
        statSpin[i]->setRange(0, 255);
        addRow(QString::fromLatin1(kStatLabels[i]), statSpin[i]);
    }
    totalLabel = new QLabel(QString::fromUtf8("—"));
    QFont bf = totalLabel->font();
    bf.setBold(true);
    totalLabel->setFont(bf);
    addRow(QStringLiteral("baseStatTotal"), totalLabel);
    g->setRowMinimumHeight(row++, 10);
    addHeader(QString::fromUtf8("Tipos"));
    type1Combo = new QComboBox;
    type2Combo = new QComboBox;
    addRow(QStringLiteral("type1"), type1Combo);
    addRow(QStringLiteral("type2"), type2Combo);
    g->setRowMinimumHeight(row++, 10);
    addHeader(QString::fromUtf8("Captura e experiência"));
    catchSpin = new QSpinBox;
    catchSpin->setRange(0, 255);
    expSpin = new QSpinBox;
    expSpin->setRange(0, 65535);
    addRow(QStringLiteral("catchRate"), catchSpin);
    addRow(QStringLiteral("baseExp"), expSpin);

    // ---- etapa 2a: campos so de leitura ----
    auto addRo = [&](const QString &key) {
        auto *w = new QLineEdit;
        w->setReadOnly(true);
        w->setToolTip(QString::fromUtf8("Somente leitura nesta etapa; a edição vem na próxima."));
        roFields.insert(key, w);
        addRow(key, w);
    };
    auto addCx = [&](const QString &key, const QStringList &opts) {
        auto *cb = new QComboBox;
        for (const QString &o : opts) cb->addItem(o, o);
        cxCombos.insert(key, cb);
        addRow(key, cb);
        connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, key, cb](int) {
            if (genLock > 0 || currentId.isEmpty()) return;
            auto it = entries.find(currentId);
            if (it == entries.end()) return;
            auto f = it->cx.find(key);
            if (f == it->cx.end() || !f->editable) return;
            f->value = cb->currentData().toString();
            refreshDirtyUi();
        });
    };
    auto addCxEdit = [&](const QString &key, const QString &prefix) {
        auto *cb = new QComboBox;
        cb->setEditable(true);
        cb->setInsertPolicy(QComboBox::NoInsert);
        cb->setMinimumContentsLength(26);
        cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        cxCombos.insert(key, cb);
        addRow(key, cb);
        auto commit = [this, key, cb, prefix]() {
            if (genLock > 0 || currentId.isEmpty()) return;
            auto it = entries.find(currentId);
            if (it == entries.end()) return;
            auto f = it->cx.find(key);
            if (f == it->cx.end() || !f->editable) return;
            const QString t = cb->currentText().trimmed().toUpper();
            if (t == f->value) return;
            if (cb->findData(t) < 0) {
                setStatus(QString::fromUtf8("%1: \"%2\" não existe na lista de %3*.").arg(key, t, prefix), true);
                QSignalBlocker blk(cb);
                cb->setCurrentIndex(cb->findData(f->value));
                return;
            }
            f->value = t;
            refreshDirtyUi();
        };
        connect(cb, QOverload<int>::of(&QComboBox::activated), this, [commit](int) { commit(); });
        connect(cb->lineEdit(), &QLineEdit::editingFinished, this, [commit]() { commit(); });
    };
    auto addGender = [&]() {
        auto *box = new QWidget;
        auto *vl = new QVBoxLayout(box);
        vl->setContentsMargins(0, 0, 0, 0);
        auto *hl = new QHBoxLayout;
        genderMode = new QComboBox;
        genderMode->addItem(QString::fromUtf8("Porcentagem de fêmea"), QStringLiteral("pct"));
        genderMode->addItem(QStringLiteral("MON_MALE"), QStringLiteral("MON_MALE"));
        genderMode->addItem(QStringLiteral("MON_FEMALE"), QStringLiteral("MON_FEMALE"));
        genderMode->addItem(QStringLiteral("MON_GENDERLESS"), QStringLiteral("MON_GENDERLESS"));
        genderPct = new QDoubleSpinBox;
        genderPct->setRange(0.0, 100.0);
        genderPct->setDecimals(2);
        genderPct->setSingleStep(12.5);
        genderPct->setSuffix(QString::fromUtf8(" % fêmea"));
        genderInfo = new QLabel;
        hl->addWidget(genderMode, 1);
        hl->addWidget(genderPct);
        vl->addLayout(hl);
        vl->addWidget(genderInfo);
        addRow(QStringLiteral("genderRatio"), box);
        connect(genderMode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { genderFromUi(); });
        connect(genderPct, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double) { genderFromUi(); });
    };
    auto addNx = [&](const QString &key, int maxv) {
        auto *sp = new QSpinBox;
        sp->setRange(0, maxv);
        nxSpins.insert(key, sp);
        addRow(key, sp);
        connect(sp, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, key](int v) {
            if (genLock > 0 || currentId.isEmpty()) return;
            auto it = entries.find(currentId);
            if (it == entries.end()) return;
            auto f = it->nx.find(key);
            if (f == it->nx.end() || !f->editable) return;
            f->value = v;
            refreshDirtyUi();
        });
    };
    addHeader(QString::fromUtf8("EVs"));
    addNx(QStringLiteral("evYield_HP"), 3);
    addNx(QStringLiteral("evYield_Attack"), 3);
    addNx(QStringLiteral("evYield_Defense"), 3);
    addNx(QStringLiteral("evYield_SpAttack"), 3);
    addNx(QStringLiteral("evYield_SpDefense"), 3);
    addNx(QStringLiteral("evYield_Speed"), 3);
    addHeader(QString::fromUtf8("Itens"));
    addCxEdit(QStringLiteral("itemCommon"), QStringLiteral("ITEM_"));
    addCxEdit(QStringLiteral("itemRare"), QStringLiteral("ITEM_"));
    addHeader(QString::fromUtf8("Gênero"));
    addGender();
    addHeader(QString::fromUtf8("Ovo"));
    addNx(QStringLiteral("eggCycles"), 255);
    addCx(QStringLiteral("eggGroup1"), QStringList() << QStringLiteral("EGG_GROUP_NONE") << QStringLiteral("EGG_GROUP_MONSTER") << QStringLiteral("EGG_GROUP_WATER_1") << QStringLiteral("EGG_GROUP_BUG") << QStringLiteral("EGG_GROUP_FLYING") << QStringLiteral("EGG_GROUP_FIELD") << QStringLiteral("EGG_GROUP_FAIRY") << QStringLiteral("EGG_GROUP_GRASS") << QStringLiteral("EGG_GROUP_HUMAN_LIKE") << QStringLiteral("EGG_GROUP_WATER_3") << QStringLiteral("EGG_GROUP_MINERAL") << QStringLiteral("EGG_GROUP_AMORPHOUS") << QStringLiteral("EGG_GROUP_WATER_2") << QStringLiteral("EGG_GROUP_DITTO") << QStringLiteral("EGG_GROUP_DRAGON") << QStringLiteral("EGG_GROUP_NO_EGGS_DISCOVERED"));
    addCx(QStringLiteral("eggGroup2"), QStringList() << QStringLiteral("EGG_GROUP_NONE") << QStringLiteral("EGG_GROUP_MONSTER") << QStringLiteral("EGG_GROUP_WATER_1") << QStringLiteral("EGG_GROUP_BUG") << QStringLiteral("EGG_GROUP_FLYING") << QStringLiteral("EGG_GROUP_FIELD") << QStringLiteral("EGG_GROUP_FAIRY") << QStringLiteral("EGG_GROUP_GRASS") << QStringLiteral("EGG_GROUP_HUMAN_LIKE") << QStringLiteral("EGG_GROUP_WATER_3") << QStringLiteral("EGG_GROUP_MINERAL") << QStringLiteral("EGG_GROUP_AMORPHOUS") << QStringLiteral("EGG_GROUP_WATER_2") << QStringLiteral("EGG_GROUP_DITTO") << QStringLiteral("EGG_GROUP_DRAGON") << QStringLiteral("EGG_GROUP_NO_EGGS_DISCOVERED"));
    addHeader(QString::fromUtf8("Crescimento e felicidade"));
    addCx(QStringLiteral("growthRate"), QStringList() << QStringLiteral("GROWTH_MEDIUM_FAST") << QStringLiteral("GROWTH_ERRATIC") << QStringLiteral("GROWTH_FLUCTUATING") << QStringLiteral("GROWTH_MEDIUM_SLOW") << QStringLiteral("GROWTH_FAST") << QStringLiteral("GROWTH_SLOW"));
    addNx(QStringLiteral("friendship"), 255);
    addHeader(QString::fromUtf8("Habilidades"));
    addCxEdit(QStringLiteral("ability1"), QStringLiteral("ABILITY_"));
    addCxEdit(QStringLiteral("ability2"), QStringLiteral("ABILITY_"));
    addCxEdit(QStringLiteral("hiddenAbility"), QStringLiteral("ABILITY_"));
    addHeader(QString::fromUtf8("Evolução"));
    evoHost = new QWidget;
    auto *evoV = new QVBoxLayout(evoHost);
    evoV->setContentsMargins(0, 0, 0, 0);
    g->addWidget(evoHost, row, 0, 1, 2);
    row++;
    addHeader(QString::fromUtf8("Formas (mudança de forma)"));
    formHost = new QWidget;
    auto *formV = new QVBoxLayout(formHost);
    formV->setContentsMargins(0, 0, 0, 0);
    g->addWidget(formHost, row, 0, 1, 2);
    row++;
    addHeader(QString::fromUtf8("Índice na Dex Nacional"));
    dexHost = new QWidget;
    auto *dexV = new QVBoxLayout(dexHost);
    dexV->setContentsMargins(0, 0, 0, 0);
    g->addWidget(dexHost, row, 0, 1, 2);
    row++;
    addHeader(QString::fromUtf8("Golpes por nível"));
    lvlHost = new QWidget;
    auto *lvlV = new QVBoxLayout(lvlHost);
    lvlV->setContentsMargins(0, 0, 0, 0);
    g->addWidget(lvlHost, row, 0, 1, 2);
    row++;
    addHeader(QString::fromUtf8("Compatibilidade de TM/Tutor"));
    tmHost = new QWidget;
    auto *tmV = new QVBoxLayout(tmHost);
    tmV->setContentsMargins(0, 0, 0, 0);
    g->addWidget(tmHost, row, 0, 1, 2);
    row++;
    g->setRowStretch(row, 1);

    // ---- coluna Sprites ----
    auto makePane = [this](int which, const QString &title) -> QWidget * {
        SpritePane &p = pane[which];
        auto *box = new QGroupBox(title);
        auto *v = new QVBoxLayout(box);

        auto *palRow = new QHBoxLayout;
        palRow->addStretch(1);
        palRow->addWidget(new QLabel(QString::fromUtf8("Paleta:")));
        auto *grp = new QButtonGroup(box);
        for (int i = 0; i < 2; i++) {
            p.pal[i] = new QRadioButton(QString::number(i + 1));
            p.pal[i]->setToolTip(i == 0 ? QString::fromUtf8("1 = paleta normal") : QString::fromUtf8("2 = paleta shiny"));
            grp->addButton(p.pal[i]);
            palRow->addWidget(p.pal[i]);
        }
        p.pal[0]->setChecked(true);
        palRow->addStretch(1);
        v->addLayout(palRow);

        auto *fl = new FrameLabel;
        fl->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        fl->setMinimumSize(200, 140);
        fl->onClick = [this, which](const QPoint &pos) {
            SpritePane &q = pane[which];
            if (currentId.isEmpty() || q.cellW <= 0) return;
            const int step = q.cellW + kFrameGap;
            if (pos.x() >= q.frames * step - kFrameGap || pos.y() >= q.cellW) return;
            const int f = qBound(0, pos.x() / step, q.frames - 1);
            if (f != q.frame) {
                q.frame = f;
                renderSprite(which);
            }
        };
        p.label = fl;
        v->addWidget(fl);

        p.prev = new QPushButton(QString::fromUtf8("◀ Anterior"));
        p.next = new QPushButton(QString::fromUtf8("Próximo ▶"));
        p.info = new QLabel;
        p.info->setAlignment(Qt::AlignCenter);
        auto *nav = new QHBoxLayout;
        nav->addWidget(p.prev);
        nav->addWidget(p.info, 1);
        nav->addWidget(p.next);
        v->addLayout(nav);

        p.importBtn = new QPushButton(QString::fromUtf8("Importar…"));
        p.importBtn->setToolTip(QString::fromUtf8("PNG indexado (índices 0 a 15): 64x64 vai para o quadro selecionado; "
                                                  "folha 64x128 (empilhada) ou 128x64 (lado a lado) substitui todos."));
        p.exportFrame = new QPushButton(QString::fromUtf8("Exportar quadro…"));
        p.exportSheet = new QPushButton(QString::fromUtf8("Exportar folha…"));
        p.edit = new QPushButton(QString::fromUtf8("Editar"));
        p.edit->setEnabled(false);
        p.edit->setToolTip(QString::fromUtf8("Abre o sprite numa aba de edição (Ctrl+S salva, Ctrl+Z desfaz)."));
        auto *acts = new QGridLayout;
        acts->addWidget(p.importBtn, 0, 0);
        acts->addWidget(p.edit, 0, 1);
        acts->addWidget(p.exportFrame, 1, 0);
        acts->addWidget(p.exportSheet, 1, 1);
        v->addLayout(acts);
        return box;
    };
    auto *spritesBox = new QWidget;
    auto *sv = new QVBoxLayout(spritesBox);
    sv->setContentsMargins(0, 0, 0, 0);
    sv->addWidget(makePane(0, QString::fromUtf8("Sprite de frente")));
    {
        // "+ Adicionar quadro" so no sprite de frente
        addFrameBtn = new QPushButton(QString::fromUtf8("+ Adicionar quadro"));
        QBoxLayout *pl = nullptr;
        if (pane[0].importBtn && pane[0].importBtn->parentWidget())
            pl = qobject_cast<QBoxLayout *>(pane[0].importBtn->parentWidget()->layout());
        if (pl) pl->addWidget(addFrameBtn);
        else sv->addWidget(addFrameBtn);
        addFrameBtn->setEnabled(false);
        connect(addFrameBtn, &QPushButton::clicked, this, [this]() { addFrontFrame(); });
    }
    sv->addWidget(makePane(1, QString::fromUtf8("Sprite de costas")));
    {
        // posicao na batalha: yOffset + preview com fundo de batalha
        auto *ob = new QGroupBox(QString::fromUtf8("Posição na batalha"));
        auto *ov = new QVBoxLayout(ob);
        auto *orow = new QHBoxLayout;
        orow->addWidget(new QLabel(QStringLiteral("yOffset")));
        ofsSpin = new QSpinBox;
        ofsSpin->setRange(-128, 128);
        ofsSpin->setToolTip(QString::fromUtf8(".backPicYOffset: valor maior desce o sprite"));
        orow->addWidget(ofsSpin);
        orow->addSpacing(10);
        orow->addWidget(new QLabel(QString::fromUtf8("Fundo:")));
        ofsEnv = new QComboBox;
        ofsEnv->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        ofsEnv->setMinimumContentsLength(8);
        orow->addWidget(ofsEnv, 1);
        ov->addLayout(orow);
        ofsNote = new QLabel;
        ofsNote->setWordWrap(true);
        ofsNote->hide();
        ov->addWidget(ofsNote);
        ofsView = new QLabel;
        ofsView->setAlignment(Qt::AlignCenter);
        ofsView->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        ofsView->setFixedHeight(160);
        ov->addWidget(ofsView);
        sv->addWidget(ob);
    {
        // icone da box: 2 quadros, paleta de icone, importar/exportar/editar
        auto *ib = new QGroupBox(QString::fromUtf8("Ícone (box)"));
        auto *iv = new QVBoxLayout(ib);
        auto *irow = new QHBoxLayout;
        irow->addWidget(new QLabel(QStringLiteral("iconPalIndex")));
        iconPalCombo = new QComboBox;
        for (int i = 0; i < 6; i++) iconPalCombo->addItem(QString::number(i), i);
        irow->addWidget(iconPalCombo);
        irow->addStretch(1);
        iv->addLayout(irow);
        iconNote = new QLabel;
        iconNote->setWordWrap(true);
        iconNote->hide();
        iv->addWidget(iconNote);
        auto *vr = new QHBoxLayout;
        iconView = new QLabel;
        iconView->setAlignment(Qt::AlignCenter);
        iconView->setToolTip(QString::fromUtf8("Quadro 1 e quadro 2"));
        iconAnim = new QLabel;
        iconAnim->setAlignment(Qt::AlignCenter);
        iconAnim->setToolTip(QString::fromUtf8("Prévia animada, como na box"));
        vr->addWidget(iconView, 1);
        vr->addWidget(iconAnim);
        iv->addLayout(vr);
        auto *br = new QHBoxLayout;
        iconImportBtn = new QPushButton(QString::fromUtf8("Importar"));
        iconExportBtn = new QPushButton(QString::fromUtf8("Exportar"));
        iconEditBtn = new QPushButton(QString::fromUtf8("Editar"));
        br->addWidget(iconImportBtn);
        br->addWidget(iconExportBtn);
        br->addWidget(iconEditBtn);
        iv->addLayout(br);
        sv->addWidget(ib);

    {
        // follower: sprite overworld andando, importar/exportar/editar
        {
            auto *wb = new QGroupBox(QString::fromUtf8("Follower (overworld)"));
            auto *wv = new QVBoxLayout(wb);
            fwNote = new QLabel;
            fwNote->setWordWrap(true);
            fwNote->hide();
            wv->addWidget(fwNote);
            fwPreview = new FollowerPreview;
            wv->addWidget(fwPreview);
            auto *wbr = new QHBoxLayout;
            fwImportBtn = new QPushButton(QString::fromUtf8("Importar"));
            fwExportBtn = new QPushButton(QString::fromUtf8("Exportar"));
            fwEditBtn = new QPushButton(QString::fromUtf8("Editar"));
            wbr->addWidget(fwImportBtn);
            wbr->addWidget(fwExportBtn);
            wbr->addWidget(fwEditBtn);
            wv->addLayout(wbr);
            sv->addWidget(wb);
            connect(fwImportBtn, &QPushButton::clicked, this, [this]() { importFollower(); });
            connect(fwExportBtn, &QPushButton::clicked, this, [this]() { exportFollower(); });
            connect(fwEditBtn, &QPushButton::clicked, this, [this]() { openFollowerEditor(); });
        }
        // pegada: PNG 16x16 de 1 bit, importar/exportar/editar
        auto *fb = new QGroupBox(QString::fromUtf8("Pegada (Pokédex)"));
        auto *fv = new QVBoxLayout(fb);
        fpNote = new QLabel;
        fpNote->setWordWrap(true);
        fpNote->hide();
        fv->addWidget(fpNote);
        fpView = new QLabel;
        fpView->setAlignment(Qt::AlignCenter);
        fpView->setToolTip(QString::fromUtf8("Índice 1 = pé desenhado na Pokédex; índice 0 = fundo"));
        fv->addWidget(fpView);
        auto *fbr = new QHBoxLayout;
        fpImportBtn = new QPushButton(QString::fromUtf8("Importar"));
        fpExportBtn = new QPushButton(QString::fromUtf8("Exportar"));
        fpEditBtn = new QPushButton(QString::fromUtf8("Editar"));
        fbr->addWidget(fpImportBtn);
        fbr->addWidget(fpExportBtn);
        fbr->addWidget(fpEditBtn);
        fv->addLayout(fbr);
        sv->addWidget(fb);
        connect(fpImportBtn, &QPushButton::clicked, this, [this]() { importFootprint(); });
        connect(fpExportBtn, &QPushButton::clicked, this, [this]() { exportFootprint(); });
        connect(fpEditBtn, &QPushButton::clicked, this, [this]() { openFootprintEditor(); });
    }
    {
        // Pokedex: categoria, altura, peso, descricao
        auto *db = new QGroupBox(QString::fromUtf8("Pokédex"));
        auto *dl = new QGridLayout(db);
        dl->addWidget(new QLabel(QString::fromUtf8("Categoria")), 0, 0);
        dexCat = new QLineEdit;
        dexCat->setPlaceholderText(QString::fromUtf8("ex.: Seed"));
        dl->addWidget(dexCat, 0, 1);
        dexUnits = new QComboBox;
        dexUnits->addItem(QString::fromUtf8("Métrico (m, kg)"), QStringLiteral("met"));
        dexUnits->addItem(QString::fromUtf8("Imperial (pol, lb)"), QStringLiteral("imp"));
        dexUnits->setToolTip(QString::fromUtf8("Só muda a exibição; o arquivo continua em decímetros e hectogramas"));
        dl->addWidget(dexUnits, 0, 2);
        dexHLabel = new QLabel(QString::fromUtf8("Altura (m)"));
        dl->addWidget(dexHLabel, 1, 0);
        dexH = new QDoubleSpinBox;
        dexH->setDecimals(1);
        dexH->setRange(0.0, 6553.5);
        dexH->setSingleStep(0.1);
        dl->addWidget(dexH, 1, 1);
        dexWLabel = new QLabel(QString::fromUtf8("Peso (kg)"));
        dl->addWidget(dexWLabel, 2, 0);
        dexW = new QDoubleSpinBox;
        dexW->setDecimals(1);
        dexW->setRange(0.0, 6553.5);
        dexW->setSingleStep(0.1);
        dl->addWidget(dexW, 2, 1);
        dexH->setKeyboardTracking(false);
        dexW->setKeyboardTracking(false);
        dexHAlt = new QLabel;
        dexWAlt = new QLabel;
        dl->addWidget(dexHAlt, 1, 2);
        dl->addWidget(dexWAlt, 2, 2);
        connect(dexUnits, QOverload<int>::of(&QComboBox::activated), this, [this](int) {
            QSettings().setValue(QStringLiteral("pokemonPage/dexUnits"), dexUnits->currentData().toString());
        });
        connect(dexUnits, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { syncDexNumbers(); });
        dl->addWidget(new QLabel(QString::fromUtf8("Descrição (cada linha aqui = uma linha na Pokédex)")), 3, 0, 1, 2);
        dexDesc = new QPlainTextEdit;
        dexDesc->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        dexDesc->setLineWrapMode(QPlainTextEdit::NoWrap);
        dexDesc->setTabChangesFocus(true);
        dexDesc->setFixedHeight(dexDesc->fontMetrics().lineSpacing() * 6 + 14);
        dl->addWidget(dexDesc, 4, 0, 1, 2);
        dexInfo = new QLabel;
        dexInfo->setWordWrap(true);
        dl->addWidget(dexInfo, 5, 0, 1, 2);
        dexNote = new QLabel;
        dexNote->setWordWrap(true);
        dexNote->hide();
        dl->addWidget(dexNote, 6, 0, 1, 2);
        dl->setColumnStretch(1, 1);
        sv->addWidget(db);
        auto edit = [this](auto fn) {
            if (genLock > 0 || currentId.isEmpty()) return;
            auto it = entries.find(currentId);
            if (it == entries.end() || !it->ofsInit || it->locked) return;
            if (fn(it->pdx)) refreshDirtyUi();
            updateDexInfo();
        };
        connect(dexCat, &QLineEdit::textEdited, this, [this, edit](const QString &t) {
            edit([t](DexText &d) { if (!d.catEd || d.category == t) return false; d.category = t; return true; });
        });
        connect(dexH, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, edit](double v) {
            const int n = dexImperial() ? qRound(v / 3.93701) : qRound(v * 10.0);
            edit([n](DexText &d) { if (!d.hEd || d.height == n) return false; d.height = n; return true; });
            syncDexNumbers();
        });
        connect(dexW, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, edit](double v) {
            const int n = dexImperial() ? qRound(v / 0.220462) : qRound(v * 10.0);
            edit([n](DexText &d) { if (!d.wEd || d.weight == n) return false; d.weight = n; return true; });
            syncDexNumbers();
        });
        connect(dexDesc, &QPlainTextEdit::textChanged, this, [this, edit]() {
            const QString t = dexDesc->toPlainText();
            edit([t](DexText &d) { if (!d.descEd || d.desc == t) return false; d.desc = t; return true; });
        });
    }
        iconTimer = new QTimer(this);
        iconTimer->setInterval(260);
        connect(iconTimer, &QTimer::timeout, this, [this]() {
            iconFrame ^= 1;
            if (iconAnim && !iconPix[iconFrame].isNull()) iconAnim->setPixmap(iconPix[iconFrame]);
        });
        iconTimer->start();
        connect(iconPalCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
            if (genLock > 0 || currentId.isEmpty()) return;
            auto it = entries.find(currentId);
            if (it == entries.end() || !it->ofsInit || !it->ico.palEditable || it->locked) return;
            const int v = iconPalCombo->currentData().toInt();
            if (it->ico.pal == v) return;
            it->ico.pal = v;
            refreshDirtyUi();
            renderIcon();
        });
        connect(iconImportBtn, &QPushButton::clicked, this, [this]() { importIcon(); });
        connect(iconExportBtn, &QPushButton::clicked, this, [this]() { exportIcon(); });
        connect(iconEditBtn, &QPushButton::clicked, this, [this]() { openIconEditor(); });
    }
        ob->installEventFilter(new PpResizeWatch(ob, [this, ob]() {
            const int z = qBound(1, (ob->width() - 24) / 240, 3);
            if (z != ofsZoom) {
                ofsZoom = z;
                ofsView->setFixedHeight(160 * z);
                renderBattlePreview();
            }
        }));
        connect(ofsSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v) {
            if (genLock > 0 || currentId.isEmpty()) return;
            auto it = entries.find(currentId);
            if (it == entries.end() || !it->ofsInit || !it->bofs.editable || it->locked) return;
            if (it->bofs.value == v) return;
            it->bofs.value = v;
            refreshDirtyUi();
            renderBattlePreview();
        });
        connect(ofsEnv, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
            if (ofsEnv->count() > 0) QSettings().setValue(QStringLiteral("pokemonPage/battleEnv"), ofsEnv->currentText());
            renderBattlePreview();
        });
    }
    sv->addStretch(1);

    auto *cols = new QWidget;
    auto *colsLayout = new QHBoxLayout(cols);
    colsLayout->addWidget(statsBox, 1);
    colsLayout->addWidget(spritesBox, 2);
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    {
        // tela estreita: Sprite vai para cima dos campos (frente/costas lado a lado)
        auto apply = [colsLayout, sv, scroll]() {
            const bool narrow = scroll->width() < 820;
            const QBoxLayout::Direction want = narrow ? QBoxLayout::BottomToTop : QBoxLayout::LeftToRight;
            if (colsLayout->direction() != want) {
                colsLayout->setDirection(want);
                sv->setDirection(narrow ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
            }
        };
        scroll->installEventFilter(new PpResizeWatch(scroll, apply));
    }
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(cols);

    statusLabel = new QLabel;
    statusLabel->setWordWrap(true);
    saveBtn = new QPushButton(QString::fromUtf8("💾 Salvar Pokémon"));
    saveBtn->setStyleSheet(QStringLiteral("QPushButton { background:#2e7d32; color:white; font-weight:bold; padding:6px 14px; }"
                                          "QPushButton:hover { background:#388e3c; }"));
    saveBtn->setToolTip(QString::fromUtf8("Grava stats, tipos, catch rate e exp base (.h) e os sprites importados (.png)."));
    auto *barRow = new QHBoxLayout;
    barRow->addWidget(saveBtn);
    barRow->addStretch(1);

    auto *right = new QWidget(this);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->addLayout(top);
    rightLayout->addWidget(idLabel);
    rightLayout->addLayout(nameRow);
    rightLayout->addWidget(scroll, 1);
    rightLayout->addWidget(statusLabel);
    rightLayout->addLayout(barRow);

    auto *mainTab = new QWidget;
    auto *root = new QHBoxLayout(mainTab);
    root->addWidget(left);
    root->addWidget(right, 1);

    // ---- abas: "Pokémon" fixa + uma aba por sprite aberto no editor ----
    tabs = new QTabWidget;
    tabs->setDocumentMode(true);
    tabs->setTabsClosable(true);
    tabs->addTab(mainTab, QString::fromUtf8("Pokémon"));
    tabs->tabBar()->setTabButton(0, QTabBar::RightSide, nullptr);
    tabs->tabBar()->setTabButton(0, QTabBar::LeftSide, nullptr);
    {
        // lista | editor em splitter, com recolher e posicao lembrada
        root->removeWidget(left);
        root->removeWidget(right);
        auto *split = new QSplitter(Qt::Horizontal);
        split->setChildrenCollapsible(false);
        split->addWidget(left);
        split->addWidget(right);
        split->setCollapsible(0, true);
        split->setCollapsible(1, false);
        split->setStretchFactor(0, 0);
        split->setStretchFactor(1, 1);
        root->addWidget(split, 1);
        QSettings st;
        const QByteArray saved = st.value(QStringLiteral("pokemonPage/splitter")).toByteArray();
        if (saved.isEmpty() || !split->restoreState(saved)) split->setSizes(QList<int>() << 300 << 900);

        auto *tog = new QToolButton;
        tog->setAutoRaise(true);
        tog->setToolTip(QString::fromUtf8("Mostrar/ocultar a lista de espécies"));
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
            QSettings().setValue(QStringLiteral("pokemonPage/splitter"), split->saveState());
        });
        connect(split, &QSplitter::splitterMoved, split, [split, upd](int, int) {
            upd();
            QSettings().setValue(QStringLiteral("pokemonPage/splitter"), split->saveState());
        });
        upd();
        top->insertWidget(0, tog);
        if (titleLabel) {
            titleLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            titleLabel->setMinimumWidth(40);
        }
    }
    qApp->installEventFilter(new PpUndoKeys(mainTab, [this](bool redo) { undoApply(redo); }));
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
    connect(backBtn, &QPushButton::clicked, this, &PokemonPage::backClicked);
    connect(reloadBtn, &QPushButton::clicked, this, [this]() {
        if (!confirmLeave()) return;
        rebuildAll();
    });
    connect(saveBtn, &QPushButton::clicked, this, [this]() { saveCurrent(); });
    connect(searchEdit, &QLineEdit::textChanged, this, [this]() { refreshList(); });
    connect(sortCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { refreshList(); });
    connect(list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *cur, QListWidgetItem *prev) {
        if (!cur) return;
        const QString nid = cur->data(Qt::UserRole).toString();
        if (nid == currentId) return;
        if (!currentId.isEmpty() && !confirmLeave()) {
            QSignalBlocker blk(list);
            list->setCurrentItem(prev);
            return;
        }
        showSpecies(nid);
    });
    for (int i = 0; i < 6; i++) {
        connect(statSpin[i], QOverload<int>::of(&QSpinBox::valueChanged), this, [this, i](int v) {
            if (genLock > 0 || currentId.isEmpty()) return;
            auto it = entries.find(currentId);
            if (it == entries.end() || !it->stat[i].editable) return;
            it->stat[i].value = v;
            updateTotal();
            refreshDirtyUi();
        });
    }
    connect(catchSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v) {
        if (genLock > 0 || currentId.isEmpty()) return;
        auto it = entries.find(currentId);
        if (it == entries.end() || !it->catchRate.editable) return;
        it->catchRate.value = v;
        refreshDirtyUi();
    });
    connect(expSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v) {
        if (genLock > 0 || currentId.isEmpty()) return;
        auto it = entries.find(currentId);
        if (it == entries.end() || !it->expYield.editable) return;
        it->expYield.value = v;
        refreshDirtyUi();
    });
    connect(type1Combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        if (genLock > 0 || currentId.isEmpty()) return;
        auto it = entries.find(currentId);
        if (it == entries.end() || !it->typesEditable) return;
        it->type1 = type1Combo->currentData().toString();
        refreshDirtyUi();
    });
    connect(type2Combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        if (genLock > 0 || currentId.isEmpty()) return;
        auto it = entries.find(currentId);
        if (it == entries.end() || !it->typesEditable) return;
        it->type2 = type2Combo->currentData().toString();
        refreshDirtyUi();
    });
    for (int w = 0; w < 2; w++) {
        SpritePane &p = pane[w];
        connect(p.prev, &QPushButton::clicked, this, [this, w]() { stepFrame(w, -1); });
        connect(p.next, &QPushButton::clicked, this, [this, w]() { stepFrame(w, +1); });
        connect(p.importBtn, &QPushButton::clicked, this, [this, w]() { importSprite(w); });
        connect(p.exportFrame, &QPushButton::clicked, this, [this, w]() { exportSprite(w, false); });
        connect(p.exportSheet, &QPushButton::clicked, this, [this, w]() { exportSprite(w, true); });
        connect(p.edit, &QPushButton::clicked, this, [this, w]() { openEditor(w); });
        for (int i = 0; i < 2; i++)
            connect(p.pal[i], &QRadioButton::toggled, this, [this, w](bool on) {
                if (on && genLock == 0) renderSprite(w);
            });
    }
    auto *tm = new QTimer(this);
    tm->setInterval(500);
    connect(tm, &QTimer::timeout, this, [this]() { refreshDirtyUi(); });
    tm->start();

    clearDetails();
}

void PokemonPage::setStatus(const QString &msg, bool warning) {
    statusLabel->setStyleSheet(warning ? QStringLiteral("color:#c33;") : QString());
    statusLabel->setText(msg);
}

void PokemonPage::loadProject(const QString &dir) {
    if (loaded && dir == projectDir) return;
    projectDir = dir;
    rebuildAll();
}

void PokemonPage::fillTypeCombos() {
    GenLock gl(genLock);
    type1Combo->clear();
    type2Combo->clear();
    fillListCombos();
    bool hasNone = false;
    for (const QString &c : typeConsts) {
        if (c == QLatin1String("TYPE_NONE")) hasNone = true;
        else type1Combo->addItem(typeTitle(c), c);
        type2Combo->addItem(typeTitle(c), c);
    }
    if (!hasNone) type2Combo->insertItem(0, typeTitle(QStringLiteral("TYPE_NONE")), QStringLiteral("TYPE_NONE"));
}

void PokemonPage::rebuildAll() {
    dexCharsetLoaded = false;
    if (ofsEnv) { QSignalBlocker b(ofsEnv); ofsEnv->clear(); }
    ofsBgCache.clear();
    undoStack.clear(); redoStack.clear(); undoLast.clear(); undoLastPush = 0;
    entries.clear();
    saved.clear();
    formsLoaded = false;
    pendingSprites.clear();
    fpCache.clear();
    fpNotes.clear();
    fwCache.clear();
    fwNotes.clear();
    fileOrder.clear();
    if (lastDir.isEmpty()) lastDir = projectDir;
    clearDetails();
    QStringList warnings;
    const QList<SpeciesInfo> all = SpeciesData::loadAll(projectDir, &warnings);
    for (const SpeciesInfo &e : all) {
        entries.insert(e.id, e);
        saved.insert(e.id, e);
        fileOrder << e.id;
    }
    typeConsts = SpeciesData::typeConstants(projectDir);
    fillTypeCombos();
    loaded = true;
    refreshList();
    for (const QString &w : warnings) logWarn(QStringLiteral("Pokémon: %1").arg(w));
    QString msg = QString::fromUtf8("%1 espécies carregadas.").arg(all.size());
    if (!warnings.isEmpty())
        msg += QString::fromUtf8(" %1 aviso(s), veja o log. Primeiro: %2").arg(warnings.size()).arg(warnings.first());
    setStatus(msg, !warnings.isEmpty());
}

void PokemonPage::refreshList() {
    const QString q = searchEdit->text().trimmed().toLower();
    const int mode = sortCombo->currentIndex();
    QList<const SpeciesInfo *> v;
    for (const QString &id : fileOrder) {
        auto it = entries.constFind(id);
        if (it == entries.constEnd()) continue;
        const SpeciesInfo &e = it.value();
        if (!q.isEmpty()) {
            const QString hay = (e.name + QLatin1Char(' ') + e.id + QLatin1Char(' ') + QString::number(e.index)
                                 + QLatin1Char(' ') + (e.dex >= 0 ? QString::number(e.dex) : QString())).toLower();
            if (!hay.contains(q)) continue;
        }
        v.append(&e);
    }
    std::stable_sort(v.begin(), v.end(), [mode](const SpeciesInfo *a, const SpeciesInfo *b) {
        const int ia = a->index < 0 ? INT_MAX : a->index;
        const int ib = b->index < 0 ? INT_MAX : b->index;
        if (mode == 0) {
            const int c = QString::compare(a->name, b->name, Qt::CaseInsensitive);
            if (c != 0) return c < 0;
            return ia < ib;
        }
        if (mode == 1) {
            const int da = a->dex < 0 ? INT_MAX : a->dex;
            const int db = b->dex < 0 ? INT_MAX : b->dex;
            if (da != db) return da < db;
            return ia < ib;
        }
        return ia < ib;
    });

    QSignalBlocker blk(list);
    list->clear();
    QListWidgetItem *sel = nullptr;
    for (const SpeciesInfo *p : v) {
        const QString shortId = p->id.mid(8);
        QString text;
        if (mode == 0) {
            text = QStringLiteral("%1  (%2)").arg(p->name, shortId);
        } else if (mode == 1) {
            const QString d = p->dex >= 0 ? QStringLiteral("%1").arg(p->dex, 4, 10, QLatin1Char('0')) : QStringLiteral("----");
            text = QStringLiteral("#%1  %2  (%3)").arg(d, p->name, shortId);
        } else {
            text = QStringLiteral("%1  %2  (%3)").arg(p->index).arg(p->name, shortId);
        }
        auto *item = new QListWidgetItem(text);
        item->setData(Qt::UserRole, p->id);
        item->setToolTip(QStringLiteral("%1\n%2").arg(p->id, p->file));
        list->addItem(item);
        if (p->id == currentId) sel = item;
    }
    if (sel) {
        list->setCurrentItem(sel);
        list->scrollToItem(sel);
    }
}

void PokemonPage::setSpin(QSpinBox *sp, const SpeciesField &f, int maxv) {
    sp->setRange(f.editable ? 0 : -1, maxv);
    sp->setSpecialValueText(f.editable ? QString() : (f.text.isEmpty() ? QString::fromUtf8("—") : f.text));
    sp->setValue(f.editable ? f.value : -1);
    sp->setEnabled(f.editable);
    sp->setToolTip(f.editable ? QString()
                              : QString::fromUtf8("Valor é uma expressão ou aparece em mais de uma linha (#if): edite no .h."));
}

void PokemonPage::clearDetails() {
    {
        GenLock gl(genLock);
        currentId.clear();
        titleLabel->setText(QString::fromUtf8("Selecione um Pokémon na lista"));
        idLabel->clear();
        nameEdit->clear();
        const SpeciesField none;
        for (int i = 0; i < 6; i++) setSpin(statSpin[i], none, 255);
        setSpin(catchSpin, none, 255);
        setSpin(expSpin, none, 65535);
        for (QLineEdit *w : roFields) w->setText(QString::fromUtf8("—"));
        for (QSpinBox *w : nxSpins) setSpin(w, none, 255);
        for (QComboBox *w : cxCombos) { w->setCurrentIndex(-1); w->setEnabled(false); }
        if (genderMode) { genderMode->setCurrentIndex(-1); genderMode->setEnabled(false); genderPct->setEnabled(false); genderInfo->clear(); }
        totalLabel->setText(QString::fromUtf8("—"));
        type1Combo->setCurrentIndex(-1);
        rebuildEvoEditor(nullptr);
        rebuildFormEditor(QString());
        type2Combo->setCurrentIndex(-1);
        type1Combo->setEnabled(false);
        type2Combo->setEnabled(false);
        for (int w = 0; w < 2; w++) {
            pane[w].frame = 0;
            pane[w].pal[0]->setChecked(true);
        }
        statusLabel->clear();
    }
    renderSprite(0);
    renderSprite(1);
}

// ---- etapa 2a: campos so de leitura ----
static QStringList splitArgs(const QString &v) {
    int a = v.indexOf(QLatin1Char('{'));
    int b = v.lastIndexOf(QLatin1Char('}'));
    if (a < 0) {
        a = v.indexOf(QLatin1Char('('));
        b = v.lastIndexOf(QLatin1Char(')'));
    }
    QStringList out;
    if (a < 0 || b <= a) return out;
    const QStringList parts = v.mid(a + 1, b - a - 1).split(QLatin1Char(','));
    for (const QString &p : parts) out << p.trimmed();
    return out;
}

static QString genderText(const QString &v) {
    if (v.isEmpty()) return QString::fromUtf8("— (ausente)");
    if (v.contains(QLatin1String("MON_GENDERLESS"))) return QString::fromUtf8("sem gênero   [MON_GENDERLESS]");
    if (v.contains(QLatin1String("MON_FEMALE"))) return QString::fromUtf8("100% fêmea   [MON_FEMALE]");
    if (v.contains(QLatin1String("MON_MALE"))) return QString::fromUtf8("100% macho   [MON_MALE]");
    const int a = v.indexOf(QLatin1Char('('));
    const int b = v.lastIndexOf(QLatin1Char(')'));
    bool ok = false;
    const double d = (a >= 0 && b > a) ? v.mid(a + 1, b - a - 1).toDouble(&ok) : 0.0;
    if (!ok) return v;
    return QString::number(d, 'g', 4) + QString::fromUtf8("% fêmea / ") + QString::number(100.0 - d, 'g', 4)
           + QString::fromUtf8("% macho   [") + v + QString::fromUtf8("]");
}

static QString extraText(const SpeciesInfo &e, const QString &key) {
    const QString dash = QString::fromUtf8("— (ausente)");
    if (key == QLatin1String("genderRatio")) return genderText(e.extra.value(key));
    if (key.startsWith(QLatin1String("evYield_"))) return e.extra.value(key, QStringLiteral("0"));
    QString src;
    int idx = -1;
    if (key == QLatin1String("ability1")) { src = QStringLiteral("abilities"); idx = 0; }
    else if (key == QLatin1String("ability2")) { src = QStringLiteral("abilities"); idx = 1; }
    else if (key == QLatin1String("hiddenAbility")) { src = QStringLiteral("abilities"); idx = 2; }
    else if (key == QLatin1String("eggGroup1")) { src = QStringLiteral("eggGroups"); idx = 0; }
    else if (key == QLatin1String("eggGroup2")) { src = QStringLiteral("eggGroups"); idx = 1; }
    if (idx >= 0) {
        const QStringList l = splitArgs(e.extra.value(src));
        return idx < l.size() ? l.at(idx) : dash;
    }
    const QString v = e.extra.value(key);
    return v.isEmpty() ? dash : v;
}

// ---- etapa 2c: combos (growthRate, eggGroups) e genderRatio editaveis ----
static QString genderInfoText(const QString &mode, double pct) {
    if (mode == QLatin1String("MON_GENDERLESS")) return QString::fromUtf8("sem gênero");
    if (mode == QLatin1String("MON_FEMALE")) return QString::fromUtf8("100% fêmea");
    if (mode == QLatin1String("MON_MALE")) return QString::fromUtf8("100% macho");
    return QString::number(pct, 'g', 6) + QString::fromUtf8("% fêmea / ") + QString::number(100.0 - pct, 'g', 6) + QString::fromUtf8("% macho");
}

void PokemonPage::fillCx(const SpeciesInfo &e) {
    for (auto cb = cxCombos.constBegin(); cb != cxCombos.constEnd(); ++cb) {
        const SpeciesChoice c = e.cx.value(cb.key());
        QComboBox *w = cb.value();
        int i = w->findData(c.value);
        if (i < 0 && !c.value.isEmpty()) {
            w->addItem(c.value, c.value);
            i = w->count() - 1;
        }
        w->setCurrentIndex(i);
        w->setEnabled(c.editable);
        w->setToolTip(c.editable ? QString()
                                 : QString::fromUtf8("Valor fora do padrão (expressão, #if ou ausente): edite no .h."));
    }
    if (!genderMode) return;
    const SpeciesChoice c = e.cx.value(QStringLiteral("genderRatio"));
    const QString pre = QStringLiteral("PERCENT_FEMALE(");
    QString mode = c.value;
    double pct = 0.0;
    if (c.value.startsWith(pre) && c.value.endsWith(QLatin1Char(')'))) {
        bool ok = false;
        pct = c.value.mid(pre.size(), c.value.size() - pre.size() - 1).trimmed().toDouble(&ok);
        mode = QStringLiteral("pct");
    }
    genderMode->setEnabled(c.editable);
    genderPct->setEnabled(c.editable && mode == QLatin1String("pct"));
    genderMode->setCurrentIndex(c.editable ? genderMode->findData(mode) : -1);
    genderPct->setValue(pct);
    genderInfo->setText(c.editable ? genderInfoText(mode, pct)
                                   : (c.value.isEmpty() ? QString::fromUtf8("— (ausente)") : c.value));
}

void PokemonPage::genderFromUi() {
    if (genLock > 0 || currentId.isEmpty() || !genderMode) return;
    auto it = entries.find(currentId);
    if (it == entries.end()) return;
    auto f = it->cx.find(QStringLiteral("genderRatio"));
    if (f == it->cx.end() || !f->editable) return;
    const QString m = genderMode->currentData().toString();
    const bool pctMode = (m == QLatin1String("pct"));
    genderPct->setEnabled(pctMode);
    f->value = pctMode ? QStringLiteral("PERCENT_FEMALE(") + QString::number(genderPct->value(), 'g', 6) + QLatin1Char(')') : m;
    genderInfo->setText(genderInfoText(m, genderPct->value()));
    refreshDirtyUi();
}

// ---- etapa 2d: listas de itens e habilidades (lidas dos enums do projeto) ----
void PokemonPage::fillListCombos() {
    auto fill = [this](const QString &file, const QString &prefix, const QStringList &keys) {
        const QStringList names = SpeciesData::enumConstants(projectDir, file, prefix);
        for (const QString &k : keys) {
            QComboBox *cb = cxCombos.value(k, nullptr);
            if (!cb) continue;
            QSignalBlocker blk(cb);
            cb->clear();
            for (const QString &n : names) cb->addItem(n, n);
            if (cb->completer()) {
                cb->completer()->setCaseSensitivity(Qt::CaseInsensitive);
                cb->completer()->setFilterMode(Qt::MatchContains);
                cb->completer()->setCompletionMode(QCompleter::PopupCompletion);
            }
        }
    };
    fill(QStringLiteral("include/constants/items.h"), QStringLiteral("ITEM_"),
         QStringList() << QStringLiteral("itemCommon") << QStringLiteral("itemRare"));
    fill(QStringLiteral("include/constants/abilities.h"), QStringLiteral("ABILITY_"),
         QStringList() << QStringLiteral("ability1") << QStringLiteral("ability2") << QStringLiteral("hiddenAbility"));
}

// ---- etapa 3a: caixas de evolucao (somente leitura) ----
static QString evoMethodText(const EvoEntry &en) {
    static const QMap<QString, QString> names = {
        {QStringLiteral("EVO_NONE"), QString::fromUtf8("Nenhuma (só bloqueia forma regional)")},
        {QStringLiteral("EVO_LEVEL"), QString::fromUtf8("Nível")},
        {QStringLiteral("EVO_TRADE"), QString::fromUtf8("Troca")},
        {QStringLiteral("EVO_ITEM"), QString::fromUtf8("Usar item")},
        {QStringLiteral("EVO_SPLIT_FROM_EVO"), QString::fromUtf8("Cópia gerada por outra evolução")},
        {QStringLiteral("EVO_SCRIPT_TRIGGER"), QString::fromUtf8("Gatilho de script")},
        {QStringLiteral("EVO_LEVEL_BATTLE_ONLY"), QString::fromUtf8("Nível (só em batalha)")},
        {QStringLiteral("EVO_BATTLE_END"), QString::fromUtf8("Fim da batalha")},
        {QStringLiteral("EVO_SPIN"), QString::fromUtf8("Girar no mapa")},
    };
    const QString base = names.value(en.method, en.method);
    const QString p = en.param;
    if (en.method == QLatin1String("EVO_LEVEL"))
        return p == QLatin1String("0") ? QString::fromUtf8("Subir de nível (qualquer nível)") : QString::fromUtf8("Nível %1").arg(p);
    if (en.method == QLatin1String("EVO_LEVEL_BATTLE_ONLY"))
        return p == QLatin1String("0") ? base : QString::fromUtf8("Nível %1 (só em batalha)").arg(p);
    if (p.isEmpty() || p == QLatin1String("0")) return base;
    return base + QString::fromUtf8(": ") + p;
}

static QString evoArgText(const QString &a) {
    static const QMap<QString, QString> m = {
        {QStringLiteral("TIME_MORNING"), QString::fromUtf8("Manhã")},
        {QStringLiteral("TIME_DAY"), QString::fromUtf8("Dia")},
        {QStringLiteral("TIME_EVENING"), QString::fromUtf8("Tarde")},
        {QStringLiteral("TIME_NIGHT"), QString::fromUtf8("Noite")},
        {QStringLiteral("MON_MALE"), QString::fromUtf8("Macho")},
        {QStringLiteral("MON_FEMALE"), QString::fromUtf8("Fêmea")},
        {QStringLiteral("MON_GENDERLESS"), QString::fromUtf8("Sem gênero")},
    };
    return m.value(a, a);
}

static QString evoCondText(const EvoCondition &c) {
    static const QMap<QString, QString> names = {
        {QStringLiteral("IF_GENDER"), QString::fromUtf8("Sexo")},
        {QStringLiteral("IF_TIME"), QString::fromUtf8("Horário")},
        {QStringLiteral("IF_NOT_TIME"), QString::fromUtf8("Fora do horário")},
        {QStringLiteral("IF_MIN_FRIENDSHIP"), QString::fromUtf8("Felicidade mínima")},
        {QStringLiteral("IF_ATK_GT_DEF"), QString::fromUtf8("Ataque maior que Defesa")},
        {QStringLiteral("IF_ATK_EQ_DEF"), QString::fromUtf8("Ataque igual à Defesa")},
        {QStringLiteral("IF_ATK_LT_DEF"), QString::fromUtf8("Ataque menor que Defesa")},
        {QStringLiteral("IF_HOLD_ITEM"), QString::fromUtf8("Segurando o item")},
        {QStringLiteral("IF_PID_UPPER_MODULO_10_GT"), QString::fromUtf8("PID alto (resto de 10) maior que")},
        {QStringLiteral("IF_PID_UPPER_MODULO_10_EQ"), QString::fromUtf8("PID alto (resto de 10) igual a")},
        {QStringLiteral("IF_PID_UPPER_MODULO_10_LT"), QString::fromUtf8("PID alto (resto de 10) menor que")},
        {QStringLiteral("IF_MIN_BEAUTY"), QString::fromUtf8("Beleza mínima")},
        {QStringLiteral("IF_MIN_COOLNESS"), QString::fromUtf8("Cool mínimo")},
        {QStringLiteral("IF_MIN_SMARTNESS"), QString::fromUtf8("Esperteza mínima")},
        {QStringLiteral("IF_MIN_TOUGHNESS"), QString::fromUtf8("Dureza mínima")},
        {QStringLiteral("IF_MIN_CUTENESS"), QString::fromUtf8("Fofura mínima")},
        {QStringLiteral("IF_SPECIES_IN_PARTY"), QString::fromUtf8("Espécie no time")},
        {QStringLiteral("IF_IN_MAP"), QString::fromUtf8("No mapa")},
        {QStringLiteral("IF_IN_MAPSEC"), QString::fromUtf8("Na área (mapsec)")},
        {QStringLiteral("IF_KNOWS_MOVE"), QString::fromUtf8("Sabe o golpe")},
        {QStringLiteral("IF_TRADE_PARTNER_SPECIES"), QString::fromUtf8("Trocado por (espécie)")},
        {QStringLiteral("IF_TYPE_IN_PARTY"), QString::fromUtf8("Tipo no time")},
        {QStringLiteral("IF_WEATHER"), QString::fromUtf8("Clima")},
        {QStringLiteral("IF_KNOWS_MOVE_TYPE"), QString::fromUtf8("Sabe golpe do tipo")},
        {QStringLiteral("IF_NATURE"), QString::fromUtf8("Natureza")},
        {QStringLiteral("IF_AMPED_NATURE"), QString::fromUtf8("Natureza agitada (Amped)")},
        {QStringLiteral("IF_LOW_KEY_NATURE"), QString::fromUtf8("Natureza calma (Low Key)")},
        {QStringLiteral("IF_RECOIL_DAMAGE_GE"), QString::fromUtf8("Dano de recuo de pelo menos")},
        {QStringLiteral("IF_CURRENT_DAMAGE_GE"), QString::fromUtf8("HP perdido de pelo menos")},
        {QStringLiteral("IF_CRITICAL_HITS_GE"), QString::fromUtf8("Críticos em uma batalha, no mínimo")},
        {QStringLiteral("IF_USED_MOVE_X_TIMES"), QString::fromUtf8("Usou o golpe X vezes")},
        {QStringLiteral("IF_DEFEAT_X_WITH_ITEMS"), QString::fromUtf8("Derrotar X com item")},
        {QStringLiteral("IF_PID_MODULO_100_GT"), QString::fromUtf8("PID (resto de 100) maior que")},
        {QStringLiteral("IF_PID_MODULO_100_EQ"), QString::fromUtf8("PID (resto de 100) igual a")},
        {QStringLiteral("IF_PID_MODULO_100_LT"), QString::fromUtf8("PID (resto de 100) menor que")},
        {QStringLiteral("IF_MIN_OVERWORLD_STEPS"), QString::fromUtf8("Passos mínimos no mapa")},
        {QStringLiteral("IF_BAG_ITEM_COUNT"), QString::fromUtf8("Itens na bolsa (consome)")},
        {QStringLiteral("IF_REGION"), QString::fromUtf8("Na região")},
        {QStringLiteral("IF_NOT_REGION"), QString::fromUtf8("Fora da região")},
    };
    QStringList a;
    for (const QString &x : c.args) a << evoArgText(x);
    const QString name = names.value(c.type, c.type);
    if (a.isEmpty()) return name;
    return name + QString::fromUtf8(": ") + a.join(QString::fromUtf8(" / "));
}

void PokemonPage::rebuildEvoBoxes(const SpeciesInfo *e) {
    if (!evoHost) return;
    auto *v = static_cast<QVBoxLayout *>(evoHost->layout());
    while (QLayoutItem *it = v->takeAt(0)) {
        if (QWidget *w = it->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete it;
    }
    if (!e) return;
    auto addBox = [&](const QString &title, const QString &text, bool mono) {
        auto *box = new QGroupBox(title);
        auto *bl = new QVBoxLayout(box);
        auto *lb = new QLabel(text);
        lb->setWordWrap(true);
        lb->setTextInteractionFlags(Qt::TextSelectableByMouse);
        if (mono) lb->setStyleSheet(QStringLiteral("font-family: monospace;"));
        bl->addWidget(lb);
        v->addWidget(box);
    };
    if (!e->evoNote.isEmpty()) {
        addBox(QString::fromUtf8("Bloco fora do padrão (somente leitura)"), e->evoNote + QLatin1Char('\n') + e->evoRaw, true);
        return;
    }
    if (e->evos.isEmpty()) {
        auto *lb = new QLabel(QString::fromUtf8("Sem evolução."));
        v->addWidget(lb);
        return;
    }
    int n = 0;
    for (const EvoEntry &en : e->evos) {
        n++;
        auto sit = entries.constFind(en.species);
        const QString sp = sit != entries.constEnd() ? QStringLiteral("%1 (%2)").arg(en.species, sit->name) : en.species;
        QStringList lines;
        lines << QString::fromUtf8("Método: ") + evoMethodText(en);
        for (const EvoCondition &c : en.conds) lines << QString::fromUtf8("• ") + evoCondText(c);
        if (!en.guard.isEmpty()) lines << QString::fromUtf8("Só se: ") + en.guard;
        addBox(QString::fromUtf8("%1  →  %2").arg(n).arg(sp), lines.join(QLatin1Char('\n')), false);
    }
}

// ---- etapa 3b: edicao das evolucoes ----
enum { EAK_TEXT, EAK_NUM, EAK_ITEM, EAK_MOVE, EAK_TYPE, EAK_SPECIES, EAK_MAP, EAK_MAPSEC, EAK_REGION, EAK_WEATHER, EAK_TIME, EAK_GENDER };

static QStringList evoMethodList() {
    return QStringList() << QStringLiteral("EVO_LEVEL") << QStringLiteral("EVO_TRADE") << QStringLiteral("EVO_ITEM")
                         << QStringLiteral("EVO_LEVEL_BATTLE_ONLY") << QStringLiteral("EVO_BATTLE_END") << QStringLiteral("EVO_SPIN")
                         << QStringLiteral("EVO_SCRIPT_TRIGGER") << QStringLiteral("EVO_SPLIT_FROM_EVO") << QStringLiteral("EVO_NONE");
}

static QString evoMethodLabel(const QString &m) {
    static const QMap<QString, QString> n = {
        {QStringLiteral("EVO_LEVEL"), QString::fromUtf8("Nível")},
        {QStringLiteral("EVO_TRADE"), QString::fromUtf8("Troca")},
        {QStringLiteral("EVO_ITEM"), QString::fromUtf8("Usar item")},
        {QStringLiteral("EVO_LEVEL_BATTLE_ONLY"), QString::fromUtf8("Nível (só em batalha)")},
        {QStringLiteral("EVO_BATTLE_END"), QString::fromUtf8("Fim da batalha")},
        {QStringLiteral("EVO_SPIN"), QString::fromUtf8("Girar no mapa")},
        {QStringLiteral("EVO_SCRIPT_TRIGGER"), QString::fromUtf8("Gatilho de script")},
        {QStringLiteral("EVO_SPLIT_FROM_EVO"), QString::fromUtf8("Cópia gerada por outra evolução")},
        {QStringLiteral("EVO_NONE"), QString::fromUtf8("Nenhuma (só bloqueia forma regional)")},
    };
    return n.value(m, m);
}

static QStringList evoCondList() {
    return QStringList()
        << QStringLiteral("IF_MIN_FRIENDSHIP") << QStringLiteral("IF_TIME") << QStringLiteral("IF_NOT_TIME") << QStringLiteral("IF_GENDER")
        << QStringLiteral("IF_HOLD_ITEM") << QStringLiteral("IF_KNOWS_MOVE") << QStringLiteral("IF_KNOWS_MOVE_TYPE")
        << QStringLiteral("IF_SPECIES_IN_PARTY") << QStringLiteral("IF_TYPE_IN_PARTY") << QStringLiteral("IF_TRADE_PARTNER_SPECIES")
        << QStringLiteral("IF_IN_MAP") << QStringLiteral("IF_IN_MAPSEC") << QStringLiteral("IF_WEATHER")
        << QStringLiteral("IF_REGION") << QStringLiteral("IF_NOT_REGION") << QStringLiteral("IF_NATURE")
        << QStringLiteral("IF_AMPED_NATURE") << QStringLiteral("IF_LOW_KEY_NATURE")
        << QStringLiteral("IF_ATK_GT_DEF") << QStringLiteral("IF_ATK_EQ_DEF") << QStringLiteral("IF_ATK_LT_DEF")
        << QStringLiteral("IF_MIN_BEAUTY") << QStringLiteral("IF_MIN_COOLNESS") << QStringLiteral("IF_MIN_SMARTNESS")
        << QStringLiteral("IF_MIN_TOUGHNESS") << QStringLiteral("IF_MIN_CUTENESS")
        << QStringLiteral("IF_CRITICAL_HITS_GE") << QStringLiteral("IF_RECOIL_DAMAGE_GE") << QStringLiteral("IF_CURRENT_DAMAGE_GE")
        << QStringLiteral("IF_USED_MOVE_X_TIMES") << QStringLiteral("IF_DEFEAT_X_WITH_ITEMS") << QStringLiteral("IF_BAG_ITEM_COUNT")
        << QStringLiteral("IF_MIN_OVERWORLD_STEPS")
        << QStringLiteral("IF_PID_UPPER_MODULO_10_GT") << QStringLiteral("IF_PID_UPPER_MODULO_10_EQ") << QStringLiteral("IF_PID_UPPER_MODULO_10_LT")
        << QStringLiteral("IF_PID_MODULO_100_GT") << QStringLiteral("IF_PID_MODULO_100_EQ") << QStringLiteral("IF_PID_MODULO_100_LT");
}

static QList<int> evoCondKinds(const QString &t, int nargs) {
    static const QStringList nums = QStringList()
        << QStringLiteral("IF_MIN_FRIENDSHIP") << QStringLiteral("IF_MIN_BEAUTY") << QStringLiteral("IF_MIN_COOLNESS")
        << QStringLiteral("IF_MIN_SMARTNESS") << QStringLiteral("IF_MIN_TOUGHNESS") << QStringLiteral("IF_MIN_CUTENESS")
        << QStringLiteral("IF_CRITICAL_HITS_GE") << QStringLiteral("IF_RECOIL_DAMAGE_GE") << QStringLiteral("IF_CURRENT_DAMAGE_GE")
        << QStringLiteral("IF_MIN_OVERWORLD_STEPS")
        << QStringLiteral("IF_PID_UPPER_MODULO_10_GT") << QStringLiteral("IF_PID_UPPER_MODULO_10_EQ") << QStringLiteral("IF_PID_UPPER_MODULO_10_LT")
        << QStringLiteral("IF_PID_MODULO_100_GT") << QStringLiteral("IF_PID_MODULO_100_EQ") << QStringLiteral("IF_PID_MODULO_100_LT");
    static const QStringList none = QStringList()
        << QStringLiteral("IF_AMPED_NATURE") << QStringLiteral("IF_LOW_KEY_NATURE")
        << QStringLiteral("IF_ATK_GT_DEF") << QStringLiteral("IF_ATK_EQ_DEF") << QStringLiteral("IF_ATK_LT_DEF");
    QList<int> k;
    if (t == QLatin1String("IF_GENDER")) k << EAK_GENDER;
    else if (t == QLatin1String("IF_TIME") || t == QLatin1String("IF_NOT_TIME")) k << EAK_TIME;
    else if (t == QLatin1String("IF_HOLD_ITEM")) k << EAK_ITEM;
    else if (t == QLatin1String("IF_SPECIES_IN_PARTY") || t == QLatin1String("IF_TRADE_PARTNER_SPECIES")) k << EAK_SPECIES;
    else if (t == QLatin1String("IF_IN_MAP")) k << EAK_MAP;
    else if (t == QLatin1String("IF_IN_MAPSEC")) k << EAK_MAPSEC;
    else if (t == QLatin1String("IF_KNOWS_MOVE")) k << EAK_MOVE;
    else if (t == QLatin1String("IF_TYPE_IN_PARTY") || t == QLatin1String("IF_KNOWS_MOVE_TYPE")) k << EAK_TYPE;
    else if (t == QLatin1String("IF_WEATHER")) k << EAK_WEATHER;
    else if (t == QLatin1String("IF_REGION") || t == QLatin1String("IF_NOT_REGION")) k << EAK_REGION;
    else if (t == QLatin1String("IF_USED_MOVE_X_TIMES")) k << EAK_MOVE << EAK_NUM;
    else if (t == QLatin1String("IF_BAG_ITEM_COUNT")) k << EAK_ITEM << EAK_NUM;
    else if (t == QLatin1String("IF_DEFEAT_X_WITH_ITEMS")) k << EAK_SPECIES << EAK_ITEM << EAK_NUM;
    else if (t == QLatin1String("IF_NATURE")) k << EAK_TEXT;
    else if (none.contains(t)) {}
    else if (nums.contains(t)) k << EAK_NUM;
    else for (int i = 0; i < nargs; i++) k << EAK_TEXT;
    return k;
}

static bool evoKindSource(int kind, QString *file, QString *prefix) {
    switch (kind) {
    case EAK_ITEM: *file = QStringLiteral("include/constants/items.h"); *prefix = QStringLiteral("ITEM_"); return true;
    case EAK_MOVE: *file = QStringLiteral("include/constants/moves.h"); *prefix = QStringLiteral("MOVE_"); return true;
    case EAK_TYPE: *file = QStringLiteral("@types"); *prefix = QStringLiteral("TYPE_"); return true;
    case EAK_SPECIES: *file = QStringLiteral("include/constants/species.h"); *prefix = QStringLiteral("SPECIES_"); return true;
    case EAK_MAP: *file = QStringLiteral("include/constants/map_groups.h"); *prefix = QStringLiteral("MAP_"); return true;
    case EAK_MAPSEC: *file = QStringLiteral("include/constants/region_map_sections.h"); *prefix = QStringLiteral("MAPSEC_"); return true;
    case EAK_REGION: *file = QStringLiteral("include/constants/regions.h"); *prefix = QStringLiteral("REGION_"); return true;
    case EAK_WEATHER: *file = QStringLiteral("include/constants/weather.h"); *prefix = QStringLiteral("WEATHER_"); return true;
    default: return false;
    }
}

QStringListModel *PokemonPage::evoModel(const QString &file, const QString &prefix) {
    const QString key = projectDir + QLatin1Char('|') + file + QLatin1Char('|') + prefix;
    QStringListModel *m = evoModels.value(key, nullptr);
    if (m) return m;
    m = new QStringListModel(this);
    if (file == QLatin1String("@types")) m->setStringList(typeConsts);
    else m->setStringList(SpeciesData::enumConstants(projectDir, file, prefix));
    evoModels.insert(key, m);
    return m;
}

void PokemonPage::rebuildEvoEditor(const SpeciesInfo *e) {
    if (!e || !e->evoNote.isEmpty() || e->locked) { rebuildEvoBoxes(e); return; }
    if (!evoHost) return;
    auto *v = static_cast<QVBoxLayout *>(evoHost->layout());
    while (QLayoutItem *it = v->takeAt(0)) {
        if (QWidget *w = it->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete it;
    }
    auto ent = [this](int i) -> EvoEntry * {
        auto it = entries.find(currentId);
        if (it == entries.end() || i < 0 || i >= it->evos.size()) return nullptr;
        return &it->evos[i];
    };
    auto redo = [this]() {
        auto it = entries.constFind(currentId);
        if (it != entries.constEnd()) rebuildEvoEditor(&it.value());
        refreshDirtyUi();
    };
    auto makeEnum = [this](const QString &file, const QString &prefix, const QString &value) -> QComboBox * {
        auto *cb = new QComboBox;
        cb->setModel(evoModel(file, prefix));
        cb->setEditable(true);
        cb->setInsertPolicy(QComboBox::NoInsert);
        cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        cb->setMinimumContentsLength(22);
        if (cb->completer()) {
            cb->completer()->setCaseSensitivity(Qt::CaseInsensitive);
            cb->completer()->setFilterMode(Qt::MatchContains);
            cb->completer()->setCompletionMode(QCompleter::PopupCompletion);
        }
        const int i = cb->findText(value);
        if (i >= 0) cb->setCurrentIndex(i);
        else { cb->setCurrentIndex(-1); cb->setEditText(value); }
        return cb;
    };
    auto defArg = [this](int kind) -> QString {
        QString f, p;
        if (evoKindSource(kind, &f, &p)) return evoModel(f, p)->stringList().value(0);
        if (kind == EAK_NUM) return QStringLiteral("0");
        if (kind == EAK_TIME) return QStringLiteral("TIME_DAY");
        if (kind == EAK_GENDER) return QStringLiteral("MON_MALE");
        return QString();
    };
    auto makeArg = [this, &makeEnum](int kind, const QString &val, const std::function<void(const QString &)> &setter) -> QWidget * {
        QString f, p;
        if (evoKindSource(kind, &f, &p)) {
            QComboBox *cb = makeEnum(f, p, val);
            connect(cb, &QComboBox::currentTextChanged, this, [setter](const QString &t) { setter(t.trimmed()); });
            return cb;
        }
        if (kind == EAK_TIME || kind == EAK_GENDER) {
            QStringList cs;
            if (kind == EAK_TIME)
                cs << QStringLiteral("TIME_MORNING") << QStringLiteral("TIME_DAY") << QStringLiteral("TIME_EVENING") << QStringLiteral("TIME_NIGHT");
            else
                cs << QStringLiteral("MON_MALE") << QStringLiteral("MON_FEMALE") << QStringLiteral("MON_GENDERLESS");
            auto *cb = new QComboBox;
            for (const QString &c : cs) cb->addItem(evoArgText(c), c);
            int i = cb->findData(val);
            if (i < 0) { cb->addItem(val, val); i = cb->count() - 1; }
            cb->setCurrentIndex(i);
            connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [cb, setter](int) { setter(cb->currentData().toString()); });
            return cb;
        }
        if (kind == EAK_NUM) {
            bool ok = false;
            const int nv = val.toInt(&ok);
            if (ok) {
                auto *sp = new QSpinBox;
                sp->setRange(0, 65535);
                sp->setValue(nv);
                connect(sp, QOverload<int>::of(&QSpinBox::valueChanged), this, [setter](int x) { setter(QString::number(x)); });
                return sp;
            }
        }
        auto *le = new QLineEdit(val);
        connect(le, &QLineEdit::textChanged, this, [setter](const QString &t) { setter(t.trimmed()); });
        return le;
    };

    const int n = e->evos.size();
    if (n == 0) v->addWidget(new QLabel(QString::fromUtf8("Sem evolução.")));
    for (int i = 0; i < n; i++) {
        const EvoEntry en = e->evos.at(i);
        auto *box = new QGroupBox(QString::fromUtf8("Evolução %1").arg(i + 1));
        auto *bl = new QVBoxLayout(box);

        // metodo + argumento
        auto *r1 = new QHBoxLayout;
        r1->addWidget(new QLabel(QString::fromUtf8("Método:")));
        auto *mc = new QComboBox;
        for (const QString &m : evoMethodList()) mc->addItem(evoMethodLabel(m), m);
        int mi = mc->findData(en.method);
        if (mi < 0) { mc->addItem(en.method, en.method); mi = mc->count() - 1; }
        mc->setCurrentIndex(mi);
        connect(mc, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, i, mc, ent, redo](int) {
            EvoEntry *x = ent(i);
            if (!x) return;
            const QString m = mc->currentData().toString();
            if (m == x->method) return;
            x->method = m;
            if (m == QLatin1String("EVO_LEVEL") || m == QLatin1String("EVO_LEVEL_BATTLE_ONLY")) x->param = QStringLiteral("16");
            else if (m == QLatin1String("EVO_ITEM")) x->param = QStringLiteral("ITEM_NONE");
            else x->param = QStringLiteral("0");
            redo();
        });
        r1->addWidget(mc);
        r1->addWidget(new QLabel(QString::fromUtf8("Argumento:")));
        QWidget *pw = nullptr;
        {
            bool isNum = false;
            const int pv = en.param.toInt(&isNum);
            if ((en.method == QLatin1String("EVO_LEVEL") || en.method == QLatin1String("EVO_LEVEL_BATTLE_ONLY")) && isNum) {
                auto *sp = new QSpinBox;
                sp->setRange(0, 255);
                sp->setValue(pv);
                connect(sp, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, i, ent](int val) {
                    if (EvoEntry *x = ent(i)) { x->param = QString::number(val); refreshDirtyUi(); }
                });
                pw = sp;
            } else if (en.method == QLatin1String("EVO_ITEM")) {
                QComboBox *cb = makeEnum(QStringLiteral("include/constants/items.h"), QStringLiteral("ITEM_"), en.param);
                connect(cb, &QComboBox::currentTextChanged, this, [this, i, ent](const QString &t) {
                    if (EvoEntry *x = ent(i)) { x->param = t.trimmed(); refreshDirtyUi(); }
                });
                pw = cb;
            } else {
                auto *le = new QLineEdit(en.param);
                connect(le, &QLineEdit::textChanged, this, [this, i, ent](const QString &t) {
                    if (EvoEntry *x = ent(i)) { x->param = t.trimmed(); refreshDirtyUi(); }
                });
                pw = le;
            }
        }
        r1->addWidget(pw, 1);
        bl->addLayout(r1);

        // especie resultante
        auto *r2 = new QHBoxLayout;
        r2->addWidget(new QLabel(QString::fromUtf8("Espécie:")));
        QComboBox *sc = makeEnum(QStringLiteral("include/constants/species.h"), QStringLiteral("SPECIES_"), en.species);
        auto sit = entries.constFind(en.species);
        auto *nameLb = new QLabel(sit != entries.constEnd() ? sit->name : QString());
        connect(sc, &QComboBox::currentTextChanged, this, [this, i, ent, nameLb](const QString &t) {
            EvoEntry *x = ent(i);
            if (!x) return;
            x->species = t.trimmed();
            auto s = entries.constFind(x->species);
            nameLb->setText(s != entries.constEnd() ? s->name : QString());
            refreshDirtyUi();
        });
        r2->addWidget(sc);
        r2->addWidget(nameLb, 1);
        bl->addLayout(r2);

        // condicoes
        for (int j = 0; j < en.conds.size(); j++) {
            const EvoCondition c = en.conds.at(j);
            auto *row = new QHBoxLayout;
            row->addWidget(new QLabel(QString::fromUtf8("Condição:")));
            auto *tc = new QComboBox;
            for (const QString &t : evoCondList()) {
                EvoCondition tmp;
                tmp.type = t;
                tc->addItem(evoCondText(tmp), t);
            }
            int ti = tc->findData(c.type);
            if (ti < 0) { tc->addItem(c.type, c.type); ti = tc->count() - 1; }
            tc->setCurrentIndex(ti);
            connect(tc, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, i, j, tc, ent, redo, defArg](int) {
                EvoEntry *x = ent(i);
                if (!x || j >= x->conds.size()) return;
                const QString t = tc->currentData().toString();
                if (t == x->conds[j].type) return;
                x->conds[j].type = t;
                x->conds[j].args.clear();
                const QList<int> ks = evoCondKinds(t, 0);
                for (int k : ks) x->conds[j].args << defArg(k);
                redo();
            });
            row->addWidget(tc);
            const QList<int> kinds = evoCondKinds(c.type, c.args.size());
            for (int a = 0; a < kinds.size(); a++) {
                QWidget *aw = makeArg(kinds.at(a), c.args.value(a), [this, i, j, a, ent](const QString &s) {
                    EvoEntry *x = ent(i);
                    if (!x || j >= x->conds.size()) return;
                    while (x->conds[j].args.size() <= a) x->conds[j].args << QString();
                    x->conds[j].args[a] = s;
                    refreshDirtyUi();
                });
                row->addWidget(aw, 1);
            }
            auto *rm = new QPushButton(QString::fromUtf8("✕"));
            rm->setToolTip(QString::fromUtf8("Remover esta condição"));
            connect(rm, &QPushButton::clicked, this, [this, i, j, ent, redo]() {
                EvoEntry *x = ent(i);
                if (!x || j >= x->conds.size()) return;
                x->conds.removeAt(j);
                redo();
            });
            row->addWidget(rm);
            bl->addLayout(row);
        }

        if (!en.guard.isEmpty()) {
            auto *gl = new QLabel(QString::fromUtf8("Só se: ") + en.guard);
            gl->setWordWrap(true);
            bl->addWidget(gl);
        }

        // botoes da caixa
        auto *r3 = new QHBoxLayout;
        auto *addC = new QPushButton(QString::fromUtf8("+ Condição"));
        connect(addC, &QPushButton::clicked, this, [this, i, ent, redo]() {
            EvoEntry *x = ent(i);
            if (!x) return;
            EvoCondition nc;
            nc.type = QStringLiteral("IF_TIME");
            nc.args << QStringLiteral("TIME_DAY");
            x->conds << nc;
            redo();
        });
        r3->addWidget(addC);
        auto *up = new QPushButton(QString::fromUtf8("▲"));
        auto *dn = new QPushButton(QString::fromUtf8("▼"));
        const bool canUp = i > 0 && e->evos.at(i).pre.isEmpty() && e->evos.at(i - 1).pre.isEmpty();
        const bool canDn = i + 1 < n && e->evos.at(i).pre.isEmpty() && e->evos.at(i + 1).pre.isEmpty();
        up->setEnabled(canUp);
        dn->setEnabled(canDn);
        up->setToolTip(QString::fromUtf8("Subir (indisponível ao lado de #if)"));
        dn->setToolTip(QString::fromUtf8("Descer (indisponível ao lado de #if)"));
        connect(up, &QPushButton::clicked, this, [this, i, redo]() {
            auto it = entries.find(currentId);
            if (it == entries.end() || i < 1 || i >= it->evos.size()) return;
            std::swap(it->evos[i], it->evos[i - 1]);
            redo();
        });
        connect(dn, &QPushButton::clicked, this, [this, i, redo]() {
            auto it = entries.find(currentId);
            if (it == entries.end() || i < 0 || i + 1 >= it->evos.size()) return;
            std::swap(it->evos[i], it->evos[i + 1]);
            redo();
        });
        r3->addWidget(up);
        r3->addWidget(dn);
        r3->addStretch(1);
        auto *rmE = new QPushButton(QString::fromUtf8("Remover evolução"));
        connect(rmE, &QPushButton::clicked, this, [this, i, redo]() {
            auto it = entries.find(currentId);
            if (it == entries.end() || i < 0 || i >= it->evos.size()) return;
            const QStringList pre = it->evos.at(i).pre;
            it->evos.removeAt(i);
            if (!pre.isEmpty()) {
                if (i < it->evos.size()) it->evos[i].pre = pre + it->evos.at(i).pre;
                else it->evoTail = pre + it->evoTail;
            }
            redo();
        });
        r3->addWidget(rmE);
        bl->addLayout(r3);
        v->addWidget(box);
    }

    auto *addE = new QPushButton(QString::fromUtf8("+ Nova evolução"));
    connect(addE, &QPushButton::clicked, this, [this, redo]() {
        auto it = entries.find(currentId);
        if (it == entries.end()) return;
        EvoEntry ne;
        ne.method = QStringLiteral("EVO_LEVEL");
        ne.param = QStringLiteral("16");
        ne.pre = it->evoTail; // a nova evolucao fica depois de #endif, fora dos #if existentes
        it->evoTail.clear();
        it->evos << ne;
        redo();
    });
    v->addWidget(addE);
    // popup dos combos: lista com rolagem em vez de abrir todos os itens de uma vez
    evoHost->setStyleSheet(QStringLiteral("QComboBox { combobox-popup: 0; }"));
    const QList<QComboBox *> evoCbs = evoHost->findChildren<QComboBox *>();
    for (QComboBox *cb : evoCbs) cb->setMaxVisibleItems(12);
}

// ---- etapa 3c-1: tabela de formas (somente leitura) ----
static QString formMethodText(const QString &m) {
    static const QMap<QString, QString> n = {
        {QStringLiteral("FORM_CHANGE_ITEM_HOLD"), QString::fromUtf8("Dar ou tirar item")},
        {QStringLiteral("FORM_CHANGE_ITEM_USE"), QString::fromUtf8("Usar item no Pokémon")},
        {QStringLiteral("FORM_CHANGE_MOVE"), QString::fromUtf8("Aprender ou esquecer golpe")},
        {QStringLiteral("FORM_CHANGE_WITHDRAW"), QString::fromUtf8("Retirar do PC ou Creche")},
        {QStringLiteral("FORM_CHANGE_FAINT"), QString::fromUtf8("Desmaiar")},
        {QStringLiteral("FORM_CHANGE_BEGIN_BATTLE"), QString::fromUtf8("Início da batalha")},
        {QStringLiteral("FORM_CHANGE_END_BATTLE"), QString::fromUtf8("Fim da batalha")},
        {QStringLiteral("FORM_CHANGE_END_BATTLE_ENVIRONMENT"), QString::fromUtf8("Fim da batalha (por ambiente)")},
        {QStringLiteral("FORM_CHANGE_BATTLE_SWITCH_OUT"), QString::fromUtf8("Sair da batalha (troca)")},
        {QStringLiteral("FORM_CHANGE_BATTLE_SWITCH_IN"), QString::fromUtf8("Entrar na batalha (troca)")},
        {QStringLiteral("FORM_CHANGE_BATTLE_HP_PERCENT_TURN_END"), QString::fromUtf8("HP% no fim do turno")},
        {QStringLiteral("FORM_CHANGE_BATTLE_HP_PERCENT_SEND_OUT"), QString::fromUtf8("HP% ao entrar na batalha")},
        {QStringLiteral("FORM_CHANGE_BATTLE_HP_PERCENT_DURING_MOVE"), QString::fromUtf8("HP% ao usar golpe")},
        {QStringLiteral("FORM_CHANGE_BATTLE_MEGA_EVOLUTION_ITEM"), QString::fromUtf8("Mega Evolução (item)")},
        {QStringLiteral("FORM_CHANGE_BATTLE_MEGA_EVOLUTION_MOVE"), QString::fromUtf8("Mega Evolução (golpe)")},
        {QStringLiteral("FORM_CHANGE_BATTLE_PRIMAL_REVERSION"), QString::fromUtf8("Reversão Primal")},
        {QStringLiteral("FORM_CHANGE_BATTLE_WEATHER"), QString::fromUtf8("Clima na batalha")},
        {QStringLiteral("FORM_CHANGE_BATTLE_TURN_END"), QString::fromUtf8("Fim do turno")},
        {QStringLiteral("FORM_CHANGE_BATTLE_ULTRA_BURST"), QString::fromUtf8("Ultra Burst")},
        {QStringLiteral("FORM_CHANGE_BATTLE_GIGANTAMAX"), QString::fromUtf8("Gigantamax")},
        {QStringLiteral("FORM_CHANGE_TIME_OF_DAY"), QString::fromUtf8("Hora do dia (no mapa)")},
        {QStringLiteral("FORM_CHANGE_ITEM_USE_MULTICHOICE"), QString::fromUtf8("Item com escolha (ex.: Catálogo do Rotom)")},
        {QStringLiteral("FORM_CHANGE_STATUS"), QString::fromUtf8("Ficar com um status")},
        {QStringLiteral("FORM_CHANGE_BATTLE_HIT_BY_MOVE_CATEGORY"), QString::fromUtf8("Ser atingido por categoria de golpe")},
        {QStringLiteral("FORM_CHANGE_BATTLE_HIT_BY_CONFUSION_SELF_DMG"), QString::fromUtf8("Se ferir na confusão")},
        {QStringLiteral("FORM_CHANGE_BATTLE_TERASTALLIZATION"), QString::fromUtf8("Terastalizar")},
        {QStringLiteral("FORM_CHANGE_DAYS_PASSED"), QString::fromUtf8("Dias passados (à meia-noite)")},
        {QStringLiteral("FORM_CHANGE_BATTLE_BEFORE_MOVE"), QString::fromUtf8("Antes de usar um golpe")},
        {QStringLiteral("FORM_CHANGE_BATTLE_AFTER_MOVE"), QString::fromUtf8("Depois de usar um golpe")},
        {QStringLiteral("FORM_CHANGE_BATTLE_BOND"), QString::fromUtf8("Laço de batalha (Battle Bond)")},
        {QStringLiteral("FORM_CHANGE_BATTLE_BEFORE_MOVE_CATEGORY"), QString::fromUtf8("Antes de usar categoria de golpe")},
        {QStringLiteral("FORM_CHANGE_OVERWORLD_WEATHER"), QString::fromUtf8("Clima no mapa")},
        {QStringLiteral("FORM_CHANGE_DEPOSIT"), QString::fromUtf8("Guardar no PC ou Creche")},
        {QStringLiteral("FORM_CHANGE_BEGIN_WILD_ENCOUNTER"), QString::fromUtf8("Início de encontro selvagem")},
    };
    return n.value(m, m);
}

static QStringList formParamLabels(const QString &m) {
    const QString k = m.mid(12); // sem "FORM_CHANGE_"
    QStringList l;
    const QString ab = QString::fromUtf8("Habilidade");
    const QString abOpt = QString::fromUtf8("Habilidade (opcional)");
    if (k == QLatin1String("ITEM_HOLD")) l << QString::fromUtf8("Item") << abOpt;
    else if (k == QLatin1String("ITEM_USE")) l << QString::fromUtf8("Item usado") << QString::fromUtf8("Horário (Dia/Noite/0)") << QString::fromUtf8("Status (opcional)");
    else if (k == QLatin1String("MOVE")) l << QString::fromUtf8("Golpe") << QString::fromUtf8("Quando");
    else if (k == QLatin1String("BEGIN_BATTLE") || k == QLatin1String("END_BATTLE"))
        l << QString::fromUtf8("Item segurado (opcional)") << QString::fromUtf8("Golpe substituído (opcional)") << QString::fromUtf8("Golpe novo (opcional)");
    else if (k == QLatin1String("END_BATTLE_ENVIRONMENT")) l << QString::fromUtf8("Ambiente");
    else if (k == QLatin1String("BATTLE_SWITCH_OUT")) l << abOpt;
    else if (k == QLatin1String("BATTLE_SWITCH_IN") || k == QLatin1String("BATTLE_TURN_END") || k == QLatin1String("BATTLE_BOND")
             || k == QLatin1String("BATTLE_HIT_BY_CONFUSION_SELF_DMG")) l << ab;
    else if (k == QLatin1String("BATTLE_HP_PERCENT_TURN_END") || k == QLatin1String("BATTLE_HP_PERCENT_SEND_OUT"))
        l << ab << QString::fromUtf8("Comparação") << QString::fromUtf8("HP (%)") << QString::fromUtf8("Nível mínimo (opcional)");
    else if (k == QLatin1String("BATTLE_HP_PERCENT_DURING_MOVE"))
        l << ab << QString::fromUtf8("Comparação") << QString::fromUtf8("HP (%)") << QString::fromUtf8("Golpe usado");
    else if (k == QLatin1String("BATTLE_MEGA_EVOLUTION_ITEM") || k == QLatin1String("BATTLE_PRIMAL_REVERSION") || k == QLatin1String("BATTLE_ULTRA_BURST"))
        l << QString::fromUtf8("Item");
    else if (k == QLatin1String("BATTLE_MEGA_EVOLUTION_MOVE") || k == QLatin1String("BATTLE_AFTER_MOVE")) l << QString::fromUtf8("Golpe");
    else if (k == QLatin1String("BATTLE_WEATHER")) l << QString::fromUtf8("Clima") << QString::fromUtf8("Habilidade que reverte (opcional)");
    else if (k == QLatin1String("TIME_OF_DAY")) l << QString::fromUtf8("Horário");
    else if (k == QLatin1String("ITEM_USE_MULTICHOICE")) l << QString::fromUtf8("Item") << QString::fromUtf8("Escolha nº");
    else if (k == QLatin1String("STATUS")) l << QString::fromUtf8("Status");
    else if (k == QLatin1String("BATTLE_HIT_BY_MOVE_CATEGORY")) l << ab << QString::fromUtf8("Categoria do golpe");
    else if (k == QLatin1String("BATTLE_TERASTALLIZATION")) l << QString::fromUtf8("Tipo Tera");
    else if (k == QLatin1String("DAYS_PASSED")) l << QString::fromUtf8("Dias");
    else if (k == QLatin1String("BATTLE_BEFORE_MOVE")) l << QString::fromUtf8("Golpe") << abOpt;
    else if (k == QLatin1String("BATTLE_BEFORE_MOVE_CATEGORY")) l << QString::fromUtf8("Categoria do golpe") << abOpt;
    else if (k == QLatin1String("OVERWORLD_WEATHER")) l << QString::fromUtf8("Clima");
    return l;
}

static QString formArgText(const QString &a) {
    static const QMap<QString, QString> m = {
        {QStringLiteral("HP_HIGHER_THAN"), QString::fromUtf8("HP maior que")},
        {QStringLiteral("HP_LOWER_EQ_THAN"), QString::fromUtf8("HP menor ou igual a")},
        {QStringLiteral("WHEN_LEARNED"), QString::fromUtf8("Ao aprender")},
        {QStringLiteral("WHEN_FORGOTTEN"), QString::fromUtf8("Ao esquecer")},
        {QStringLiteral("DAY"), QString::fromUtf8("Dia")},
        {QStringLiteral("NIGHT"), QString::fromUtf8("Noite")},
    };
    return m.value(a, a);
}

void PokemonPage::ensureForms() {
    if (formsLoaded) return;
    formsLoaded = true;
    formTables = SpeciesData::loadFormTables(projectDir);
    speciesForm.clear();
    static const QRegularExpression spRe(QStringLiteral("^\\s*\\[(SPECIES_\\w+)\\]\\s*="));
    static const QRegularExpression ftRe(QStringLiteral("^\\s*\\.formChangeTable\\s*=\\s*(s\\w+FormChangeTable)\\s*,"));
    QStringList doneFiles;
    for (auto it = entries.constBegin(); it != entries.constEnd(); ++it) {
        const QString f = it->file;
        if (f.isEmpty() || doneFiles.contains(f)) continue;
        doneFiles << f;
        QFile fh(projectDir + QLatin1Char('/') + f);
        if (!fh.open(QIODevice::ReadOnly)) continue;
        const QStringList ls = QString::fromUtf8(fh.readAll()).split(QLatin1Char('\n'));
        QString cur;
        for (const QString &l : ls) {
            const QRegularExpressionMatch m1 = spRe.match(l);
            if (m1.hasMatch()) { cur = m1.captured(1); continue; }
            const QRegularExpressionMatch m2 = ftRe.match(l);
            if (m2.hasMatch() && !cur.isEmpty()) speciesForm.insert(cur, m2.captured(1));
        }
    }
}

void PokemonPage::rebuildFormBoxes(const QString &id) {
    if (!formHost) return;
    auto *v = static_cast<QVBoxLayout *>(formHost->layout());
    while (QLayoutItem *it = v->takeAt(0)) {
        if (QWidget *w = it->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete it;
    }
    if (id.isEmpty() || projectDir.isEmpty()) return;
    ensureForms();
    auto addLabel = [&](const QString &text) {
        auto *lb = new QLabel(text);
        lb->setWordWrap(true);
        lb->setTextInteractionFlags(Qt::TextSelectableByMouse);
        v->addWidget(lb);
    };
    const QString tn = speciesForm.value(id);
    if (tn.isEmpty()) {
        addLabel(QString::fromUtf8("Sem tabela de formas (a espécie não tem .formChangeTable, ou ele vem de macro)."));
        return;
    }
    auto tit = formTables.constFind(tn);
    if (tit == formTables.constEnd()) {
        addLabel(QString::fromUtf8("Tabela %1 não encontrada em form_change_tables.h.").arg(tn));
        return;
    }
    QStringList users;
    for (auto it = speciesForm.constBegin(); it != speciesForm.constEnd(); ++it) {
        if (it.value() != tn) continue;
        auto s = entries.constFind(it.key());
        users << (s != entries.constEnd() ? s->name : it.key());
    }
    QString usedBy = users.mid(0, 14).join(QStringLiteral(", "));
    if (users.size() > 14) usedBy += QString::fromUtf8(" … (+%1)").arg(users.size() - 14);
    addLabel(QString::fromUtf8("Tabela %1  •  usada por %2 espécie(s): %3")
                 .arg(tn, QString::number(users.size()), usedBy));
    auto addBox = [&](const QString &title, const QString &text, bool mono) {
        auto *box = new QGroupBox(title);
        auto *bl = new QVBoxLayout(box);
        auto *lb = new QLabel(text);
        lb->setWordWrap(true);
        lb->setTextInteractionFlags(Qt::TextSelectableByMouse);
        if (mono) lb->setStyleSheet(QStringLiteral("font-family: monospace;"));
        bl->addWidget(lb);
        v->addWidget(box);
    };
    const FormTable &t = tit.value();
    if (!t.note.isEmpty()) {
        addBox(QString::fromUtf8("Tabela fora do padrão (somente leitura)"), t.note + QLatin1Char('\n') + t.raw, true);
        return;
    }
    if (t.entries.isEmpty()) {
        addLabel(QString::fromUtf8("Tabela vazia (só o terminador)."));
        return;
    }
    int n = 0;
    for (const FormEntry &en : t.entries) {
        n++;
        auto sit = entries.constFind(en.species);
        const QString sp = sit != entries.constEnd() ? QStringLiteral("%1 (%2)").arg(en.species, sit->name) : en.species;
        QStringList lines;
        lines << QString::fromUtf8("Quando: ") + formMethodText(en.method);
        const QStringList labels = formParamLabels(en.method);
        for (int i = 0; i < en.params.size(); i++) {
            const QString label = i < labels.size() ? labels.at(i) : QString::fromUtf8("Parâmetro %1").arg(i + 1);
            lines << QString::fromUtf8("• ") + label + QString::fromUtf8(": ") + formArgText(en.params.at(i));
        }
        if (!en.guard.isEmpty()) lines << QString::fromUtf8("Só se: ") + en.guard;
        addBox(QString::fromUtf8("%1  →  %2").arg(n).arg(sp), lines.join(QLatin1Char('\n')), false);
    }
    addLabel(QString::fromUtf8("Somente leitura por enquanto. A tabela é compartilhada por todas as espécies listadas acima."));
}

// ---- etapa 3c-2: edicao da tabela de formas ----
enum { FK_TEXT, FK_NUM, FK_ITEM, FK_MOVE, FK_ABILITY, FK_TYPE, FK_OWWEATHER, FK_ENV, FK_CAT, FK_CMP, FK_TIME, FK_WHEN };

// etapa 3d-1: regras de volta (fim da batalha / derrotado, sem parametros) ficam ocultas
static bool isReturnEntry(const FormEntry &e) {
    return e.params.isEmpty()
        && (e.method == QLatin1String("FORM_CHANGE_END_BATTLE") || e.method == QLatin1String("FORM_CHANGE_FAINT"));
}

static QStringList formMethodList() {
    static const char *const s[] = {
        "ITEM_HOLD", "ITEM_USE", "MOVE", "WITHDRAW", "FAINT", "BEGIN_BATTLE", "END_BATTLE", "END_BATTLE_ENVIRONMENT",
        "BATTLE_SWITCH_OUT", "BATTLE_SWITCH_IN", "BATTLE_HP_PERCENT_TURN_END", "BATTLE_HP_PERCENT_SEND_OUT",
        "BATTLE_HP_PERCENT_DURING_MOVE", "BATTLE_MEGA_EVOLUTION_ITEM", "BATTLE_MEGA_EVOLUTION_MOVE",
        "BATTLE_PRIMAL_REVERSION", "BATTLE_WEATHER", "BATTLE_TURN_END", "BATTLE_ULTRA_BURST", "BATTLE_GIGANTAMAX",
        "TIME_OF_DAY", "ITEM_USE_MULTICHOICE", "STATUS", "BATTLE_HIT_BY_MOVE_CATEGORY", "BATTLE_HIT_BY_CONFUSION_SELF_DMG",
        "BATTLE_TERASTALLIZATION", "DAYS_PASSED", "BATTLE_BEFORE_MOVE", "BATTLE_AFTER_MOVE", "BATTLE_BOND",
        "BATTLE_BEFORE_MOVE_CATEGORY", "OVERWORLD_WEATHER", "DEPOSIT", "BEGIN_WILD_ENCOUNTER"};
    QStringList l;
    for (const char *x : s) l << QStringLiteral("FORM_CHANGE_") + QString::fromLatin1(x);
    return l;
}

static QList<int> formParamKinds(const QString &m, int *minP, bool *known) {
    const QString k = m.mid(12);
    QList<int> l;
    int mn = 0;
    bool kn = true;
    if (k == QLatin1String("ITEM_HOLD")) { l << FK_ITEM << FK_ABILITY; mn = 1; }
    else if (k == QLatin1String("ITEM_USE")) { l << FK_ITEM << FK_TIME << FK_TEXT; mn = 1; }
    else if (k == QLatin1String("MOVE")) { l << FK_MOVE << FK_WHEN; mn = 2; }
    else if (k == QLatin1String("WITHDRAW") || k == QLatin1String("FAINT") || k == QLatin1String("BATTLE_GIGANTAMAX")
             || k == QLatin1String("DEPOSIT") || k == QLatin1String("BEGIN_WILD_ENCOUNTER")) {}
    else if (k == QLatin1String("BEGIN_BATTLE") || k == QLatin1String("END_BATTLE")) { l << FK_ITEM << FK_MOVE << FK_MOVE; }
    else if (k == QLatin1String("END_BATTLE_ENVIRONMENT")) { l << FK_ENV; mn = 1; }
    else if (k == QLatin1String("BATTLE_SWITCH_OUT")) { l << FK_ABILITY; }
    else if (k == QLatin1String("BATTLE_SWITCH_IN") || k == QLatin1String("BATTLE_TURN_END") || k == QLatin1String("BATTLE_BOND")
             || k == QLatin1String("BATTLE_HIT_BY_CONFUSION_SELF_DMG")) { l << FK_ABILITY; mn = 1; }
    else if (k == QLatin1String("BATTLE_HP_PERCENT_TURN_END") || k == QLatin1String("BATTLE_HP_PERCENT_SEND_OUT")) { l << FK_ABILITY << FK_CMP << FK_NUM << FK_NUM; mn = 3; }
    else if (k == QLatin1String("BATTLE_HP_PERCENT_DURING_MOVE")) { l << FK_ABILITY << FK_CMP << FK_NUM << FK_MOVE; mn = 4; }
    else if (k == QLatin1String("BATTLE_MEGA_EVOLUTION_ITEM") || k == QLatin1String("BATTLE_PRIMAL_REVERSION")
             || k == QLatin1String("BATTLE_ULTRA_BURST")) { l << FK_ITEM; mn = 1; }
    else if (k == QLatin1String("BATTLE_MEGA_EVOLUTION_MOVE") || k == QLatin1String("BATTLE_AFTER_MOVE")) { l << FK_MOVE; mn = 1; }
    else if (k == QLatin1String("BATTLE_WEATHER")) { l << FK_TEXT << FK_ABILITY; mn = 1; }
    else if (k == QLatin1String("TIME_OF_DAY")) { l << FK_TIME; mn = 1; }
    else if (k == QLatin1String("ITEM_USE_MULTICHOICE")) { l << FK_ITEM << FK_NUM; mn = 2; }
    else if (k == QLatin1String("STATUS")) { l << FK_TEXT; mn = 1; }
    else if (k == QLatin1String("BATTLE_HIT_BY_MOVE_CATEGORY")) { l << FK_ABILITY << FK_CAT; mn = 2; }
    else if (k == QLatin1String("BATTLE_TERASTALLIZATION")) { l << FK_TYPE; mn = 1; }
    else if (k == QLatin1String("DAYS_PASSED")) { l << FK_NUM; mn = 1; }
    else if (k == QLatin1String("BATTLE_BEFORE_MOVE")) { l << FK_MOVE << FK_ABILITY; mn = 1; }
    else if (k == QLatin1String("BATTLE_BEFORE_MOVE_CATEGORY")) { l << FK_CAT << FK_ABILITY; mn = 1; }
    else if (k == QLatin1String("OVERWORLD_WEATHER")) { l << FK_OWWEATHER; mn = 1; }
    else kn = false;
    if (minP) *minP = mn;
    if (known) *known = kn;
    return l;
}

static bool formKindSource(int kind, QString *file, QString *prefix) {
    switch (kind) {
    case FK_ITEM: *file = QStringLiteral("include/constants/items.h"); *prefix = QStringLiteral("ITEM_"); return true;
    case FK_MOVE: *file = QStringLiteral("include/constants/moves.h"); *prefix = QStringLiteral("MOVE_"); return true;
    case FK_ABILITY: *file = QStringLiteral("include/constants/abilities.h"); *prefix = QStringLiteral("ABILITY_"); return true;
    case FK_TYPE: *file = QStringLiteral("@types"); *prefix = QStringLiteral("TYPE_"); return true;
    case FK_OWWEATHER: *file = QStringLiteral("include/constants/weather.h"); *prefix = QStringLiteral("WEATHER_"); return true;
    case FK_ENV: *file = QStringLiteral("include/constants/battle.h"); *prefix = QStringLiteral("BATTLE_ENVIRONMENT_"); return true;
    case FK_CAT: *file = QStringLiteral("include/constants/pokemon.h"); *prefix = QStringLiteral("DAMAGE_CATEGORY_"); return true;
    default: return false;
    }
}

void PokemonPage::initSpeciesForm(const QString &id) {
    auto it = entries.find(id);
    auto sv = saved.find(id);
    if (it == entries.end() || sv == saved.end() || it->ftabInit) return;
    ensureForms();
    const QString tn = speciesForm.value(id);
    FormTable t;
    if (!tn.isEmpty() && formTables.contains(tn)) t = formTables.value(tn);
    it->ftab = t;
    it->ftabInit = true;
    sv->ftab = t;
    sv->ftabInit = true;
}

void PokemonPage::propagateForm(const FormTable &t) {
    formTables.insert(t.name, t);
    for (auto it = entries.begin(); it != entries.end(); ++it) {
        if (it.key() == currentId || !it->ftabInit || it->ftab.name != t.name) continue;
        auto sv = saved.find(it.key());
        if (sv == saved.end()) continue;
        if (it->ftab == sv->ftab) it->ftab = t;
        sv->ftab = t;
    }
}

#include <QDialog>
#include <QDialogButtonBox>
#include <QTableWidget>
#include <QLineEdit>
#include <QHeaderView>
#include <QFormLayout>
#include <algorithm>

// ---- etapa 3d-2: criar forma para uma especie que ainda nao tem tabela ----
// ---- criar especie nova ----
#include <QCheckBox>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>

// ---- arquivo proprio para fakemons ----
// "fakemons" -> src/data/pokemon/species_info/fakemons_families.h (o sufixo _families e
// acrescentado porque e assim que o editor reconhece os arquivos de especies)
static QString newFamilyRel(const QString &text) {
    QString n = text.trimmed();
    if (n.endsWith(QLatin1String(".h"), Qt::CaseInsensitive)) n.chop(2);
    static const QRegularExpression okRe(QStringLiteral("^\\w+$"));
    if (n.isEmpty() || n.size() > 40 || !okRe.match(n).hasMatch()) return QString();
    if (!n.endsWith(QLatin1String("_families"))) n += QStringLiteral("_families");
    return QStringLiteral("src/data/pokemon/species_info/") + n + QStringLiteral(".h");
}

struct NewFamilyState {
    bool createdFile = false, incChanged = false;
    QString filePath, incPath;
    QByteArray incOld;
};

static void newFamilyUndo(const NewFamilyState &st) {
    if (st.incChanged) {
        QSaveFile f(st.incPath);
        if (f.open(QIODevice::WriteOnly)) { f.write(st.incOld); f.commit(); }
    }
    if (st.createdFile) QFile::remove(st.filePath);
}

// cria o .h (se nao existir) e inclui em species_info.h depois do ultimo *_families.h
static bool newFamilyPrepare(const QString &projectDir, const QString &destRel, NewFamilyState *st, QString *err) {
    auto fail = [&](const QString &m) {
        *err = m + QString::fromUtf8(" Nada foi gravado.");
        newFamilyUndo(*st);
        return false;
    };
    st->filePath = projectDir + QLatin1Char('/') + destRel;
    if (!QFile::exists(st->filePath)) {
        QSaveFile f(st->filePath);
        if (!f.open(QIODevice::WriteOnly)) return fail(QString::fromUtf8("Não consegui criar %1.").arg(destRel));
        f.write("// Fakemons criados pelo editor.\n\n");
        if (!f.commit()) return fail(QString::fromUtf8("Não consegui gravar %1.").arg(destRel));
        st->createdFile = true;
    }
    st->incPath = projectDir + QStringLiteral("/src/data/pokemon/species_info.h");
    QFile in(st->incPath);
    if (!in.open(QIODevice::ReadOnly)) return fail(QString::fromUtf8("Não consegui ler species_info.h."));
    const QByteArray rawInc = in.readAll();
    in.close();
    const QString fname = destRel.section(QLatin1Char('/'), -1);
    const QString text = QString::fromUtf8(rawInc);
    if (text.contains(QStringLiteral("\"species_info/") + fname + QLatin1Char('"'))) return true;   // ja incluido
    QStringList ls = text.split(QLatin1Char('\n'));
    static const QRegularExpression incRe(QStringLiteral("^\\s*#\\s*include\\s+\"species_info/\\w+_families\\.h\"\\s*$"));
    int at = -1;
    for (int i = 0; i < ls.size(); i++)
        if (incRe.match(ls.at(i)).hasMatch()) at = i;
    if (at < 0) return fail(QString::fromUtf8("Não achei os #include species_info/*_families.h em species_info.h."));
    const QString ln = ls.at(at);
    int k = 0;
    while (k < ln.size() && (ln.at(k) == QLatin1Char(' ') || ln.at(k) == QLatin1Char('\t'))) k++;
    const QString cr = ln.endsWith(QLatin1Char('\r')) ? QStringLiteral("\r") : QString();
    ls.insert(at + 1, ln.left(k) + QStringLiteral("#include \"species_info/") + fname + QStringLiteral("\"") + cr);
    QFile::remove(st->incPath + QStringLiteral(".prev"));
    QFile::copy(st->incPath, st->incPath + QStringLiteral(".prev"));
    QSaveFile out(st->incPath);
    if (!out.open(QIODevice::WriteOnly)) return fail(QString::fromUtf8("Não consegui gravar species_info.h."));
    out.write(ls.join(QLatin1Char('\n')).toUtf8());
    if (!out.commit()) return fail(QString::fromUtf8("Não consegui gravar species_info.h."));
    st->incOld = rawInc;
    st->incChanged = true;
    return true;
}

void PokemonPage::createSpecies() {
    if (projectDir.isEmpty()) { setStatus(QString::fromUtf8("Abra um projeto primeiro."), true); return; }
    if (!confirmLeave()) return;

    QDialog dlg(this);
    dlg.setWindowTitle(QString::fromUtf8("Nova espécie"));
    auto *lay = new QVBoxLayout(&dlg);
    auto *intro = new QLabel(QString::fromUtf8(
        "Cria a espécie como cópia de uma base: stats, tipos, habilidades, animação e os sprites de frente, costas e ícone "
        "(copiados para graphics/pokemon/<id>/). Evoluções e formas começam vazias, a Dex Nacional começa em NONE e os golpes "
        "usam as tabelas da base (editar os golpes dela também muda os da base). Depois de criar, edite tudo pelos grupos."));
    intro->setWordWrap(true);
    lay->addWidget(intro);

    auto *fl = new QFormLayout;
    auto *nameEd = new QLineEdit;
    nameEd->setPlaceholderText(QString::fromUtf8("ex.: Flamito"));
    fl->addRow(QString::fromUtf8("Nome:"), nameEd);
    auto *idEd = new QLineEdit;
    idEd->setPlaceholderText(QStringLiteral("SPECIES_FLAMITO"));
    fl->addRow(QStringLiteral("ID:"), idEd);

    auto *fileCb = new QComboBox;
    {
        QDir d(projectDir + QStringLiteral("/src/data/pokemon/species_info"));
        const QStringList fs = d.entryList(QStringList() << QStringLiteral("*_families.h"), QDir::Files, QDir::Name);
        for (const QString &f : fs) fileCb->addItem(f, QStringLiteral("src/data/pokemon/species_info/") + f);
        if (fileCb->count() > 0) fileCb->setCurrentIndex(fileCb->count() - 1);
    }
    fl->addRow(QString::fromUtf8("Arquivo:"), fileCb);
    auto *newFileCk = new QCheckBox(QString::fromUtf8("Gerar arquivo novo (para fakemons)"));
    auto *newFileEd = new QLineEdit;
    newFileEd->setPlaceholderText(QString::fromUtf8("ex.: fakemons"));
    newFileEd->setEnabled(false);
    auto *newFilePv = new QLabel;
    newFilePv->setWordWrap(true);
    fl->addRow(newFileCk);
    fl->addRow(QString::fromUtf8("Nome do .h:"), newFileEd);
    fl->addRow(QString(), newFilePv);
    auto refreshNewFile = [&]() {
        const bool on = newFileCk->isChecked();
        newFileEd->setEnabled(on);
        fileCb->setEnabled(!on);
        const QString r = newFamilyRel(newFileEd->text());
        if (!on) newFilePv->setText(QString());
        else if (r.isEmpty()) newFilePv->setText(QString::fromUtf8("Use letras, números e _."));
        else newFilePv->setText(QString::fromUtf8("Será gravado em %1 (criado se não existir e incluído em species_info.h).").arg(r.section(QLatin1Char('/'), -1)));
    };
    connect(newFileCk, &QCheckBox::toggled, &dlg, [&](bool) { refreshNewFile(); });
    connect(newFileEd, &QLineEdit::textChanged, &dlg, [&](const QString &) { refreshNewFile(); });

    auto *baseCb = new QComboBox;
    baseCb->setModel(evoModel(QStringLiteral("include/constants/species.h"), QStringLiteral("SPECIES_")));
    baseCb->setEditable(true);
    baseCb->setInsertPolicy(QComboBox::NoInsert);
    baseCb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    baseCb->setMinimumContentsLength(24);
    if (baseCb->completer()) {
        baseCb->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        baseCb->completer()->setFilterMode(Qt::MatchContains);
        baseCb->completer()->setCompletionMode(QCompleter::PopupCompletion);
    }
    baseCb->setCurrentIndex(-1);
    baseCb->setEditText(currentId);
    fl->addRow(QString::fromUtf8("Copiar base de:"), baseCb);
    lay->addLayout(fl);

    bool idTouched = false;
    auto toId = [](const QString &n) {
        const QString d = n.normalized(QString::NormalizationForm_D);
        QString o;
        for (const QChar c : d) {
            if (c.category() == QChar::Mark_NonSpacing) continue;
            const QChar u = c.toUpper();
            if ((u >= QLatin1Char('A') && u <= QLatin1Char('Z')) || (u >= QLatin1Char('0') && u <= QLatin1Char('9'))) o += u;
            else if (!o.isEmpty() && !o.endsWith(QLatin1Char('_'))) o += QLatin1Char('_');
        }
        while (o.endsWith(QLatin1Char('_'))) o.chop(1);
        return o.isEmpty() ? QString() : QStringLiteral("SPECIES_") + o;
    };
    connect(nameEd, &QLineEdit::textEdited, &dlg, [&](const QString &t) { if (!idTouched) idEd->setText(toId(t)); });
    connect(idEd, &QLineEdit::textEdited, &dlg, [&](const QString &) { idTouched = true; });

    auto *errLb = new QLabel;
    errLb->setWordWrap(true);
    lay->addWidget(errLb);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bb->button(QDialogButtonBox::Ok)->setText(QString::fromUtf8("Criar"));
    lay->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, &dlg, [&]() {
        static const QRegularExpression idRe(QStringLiteral("^SPECIES_[A-Z0-9_]+$"));
        const QString id = idEd->text().trimmed().toUpper();
        const QString base = baseCb->currentText().trimmed();
        if (nameEd->text().trimmed().isEmpty()) { errLb->setText(QString::fromUtf8("Digite o nome.")); return; }
        if (!idRe.match(id).hasMatch()) { errLb->setText(QString::fromUtf8("ID inválido: use SPECIES_ e letras maiúsculas, números e _.")); return; }
        if (entries.contains(id)) { errLb->setText(QString::fromUtf8("Já existe uma espécie com esse ID.")); return; }
        if (!entries.contains(base)) { errLb->setText(QString::fromUtf8("Escolha uma base válida.")); return; }
        if (newFileCk->isChecked()) {
            if (newFamilyRel(newFileEd->text()).isEmpty()) { errLb->setText(QString::fromUtf8("Nome do arquivo inválido: use letras, números e _.")); return; }
        } else if (fileCb->count() == 0) { errLb->setText(QString::fromUtf8("Não achei arquivos *_families.h.")); return; }
        dlg.accept();
    });
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return;

    const QString newId = idEd->text().trimmed().toUpper();
    const QString newName = nameEd->text().trimmed();
    const QString base = baseCb->currentText().trimmed();
    const bool genFile = newFileCk->isChecked();
    const QString destFile = genFile ? newFamilyRel(newFileEd->text()) : fileCb->currentData().toString();
    const auto bit = entries.constFind(base);
    if (bit == entries.constEnd()) return;
    QString err;
    NewFamilyState nfs;
    if (genFile && !newFamilyPrepare(projectDir, destFile, &nfs, &err)) {
        logError(err);
        setStatus(err, true);
        return;
    }
    if (!SpeciesData::createSpecies(projectDir, base, bit->file, newId, newName, destFile, &err)) {
        if (genFile) newFamilyUndo(nfs);
        logError(err);
        setStatus(err, true);
        return;
    }
    searchEdit->clear();
    const QString pd = projectDir;
    loadProject(pd);
    if (entries.contains(newId)) {
        showSpecies(newId);
        setStatus(QString::fromUtf8("Espécie criada: %1 (cópia de %2, em %3). Rode make no jogo para compilar.").arg(newId, base, destFile));
    } else {
        setStatus(QString::fromUtf8("Espécie gravada em %1, mas não apareceu na lista. Clique em Recarregar.").arg(destFile), true);
    }
}

void PokemonPage::createFormFor(const QString &baseId) {
    const auto bit = entries.constFind(baseId);
    if (bit == entries.constEnd() || projectDir.isEmpty()) return;
    const QString baseFile = bit->file;
    const QString baseName = bit->name;

    struct FormKind { const char *label; const char *method; int pkind; bool temp; };
    static const FormKind kinds[] = {
        {"Mega Evolução (por item)", "FORM_CHANGE_BATTLE_MEGA_EVOLUTION_ITEM", FK_ITEM, true},
        {"Mega Evolução (por golpe)", "FORM_CHANGE_BATTLE_MEGA_EVOLUTION_MOVE", FK_MOVE, true},
        {"Reversão Primal (item)", "FORM_CHANGE_BATTLE_PRIMAL_REVERSION", FK_ITEM, true},
        {"Ultra Burst (item)", "FORM_CHANGE_BATTLE_ULTRA_BURST", FK_ITEM, true},
        {"Gigantamax", "FORM_CHANGE_BATTLE_GIGANTAMAX", -1, true},
        {"Por item segurado", "FORM_CHANGE_ITEM_HOLD", FK_ITEM, false},
        {"Por item usado", "FORM_CHANGE_ITEM_USE", FK_ITEM, false},
    };
    const int nk = int(sizeof(kinds) / sizeof(kinds[0]));

    auto mk = [this](const QString &file, const QString &prefix) -> QComboBox * {
        auto *cb = new QComboBox;
        cb->setModel(evoModel(file, prefix));
        cb->setEditable(true);
        cb->setInsertPolicy(QComboBox::NoInsert);
        cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        cb->setMinimumContentsLength(24);
        if (cb->completer()) {
            cb->completer()->setCaseSensitivity(Qt::CaseInsensitive);
            cb->completer()->setFilterMode(Qt::MatchContains);
            cb->completer()->setCompletionMode(QCompleter::PopupCompletion);
        }
        cb->setCurrentIndex(-1);
        cb->setEditText(QString());
        return cb;
    };

    QDialog dlg(this);
    dlg.setWindowTitle(QString::fromUtf8("Criar forma"));
    auto *lay = new QVBoxLayout(&dlg);
    auto *intro = new QLabel(QString::fromUtf8("Cria a tabela de formas de %1 (%2) e liga as espécies. "
                                              "Se o destino for Mega, Primal, Ultra ou Gigantamax, as regras de volta "
                                              "(derrotado e fim da batalha) são criadas sozinhas.").arg(baseName, baseId));
    intro->setWordWrap(true);
    lay->addWidget(intro);

    auto *fl = new QFormLayout;
    auto *kc = new QComboBox;
    for (int i = 0; i < nk; i++) kc->addItem(QString::fromUtf8(kinds[i].label));
    fl->addRow(QString::fromUtf8("Tipo:"), kc);
    QComboBox *destCb = mk(QStringLiteral("include/constants/species.h"), QStringLiteral("SPECIES_"));
    fl->addRow(QString::fromUtf8("Espécie de destino:"), destCb);
    auto *itemLb = new QLabel(QString::fromUtf8("Item:"));
    QComboBox *itemCb = mk(QStringLiteral("include/constants/items.h"), QStringLiteral("ITEM_"));
    fl->addRow(itemLb, itemCb);
    auto *moveLb = new QLabel(QString::fromUtf8("Golpe:"));
    QComboBox *moveCb = mk(QStringLiteral("include/constants/moves.h"), QStringLiteral("MOVE_"));
    fl->addRow(moveLb, moveCb);
    lay->addLayout(fl);

    auto syncKind = [=]() {
        const int pk = kinds[kc->currentIndex()].pkind;
        itemLb->setVisible(pk == FK_ITEM);
        itemCb->setVisible(pk == FK_ITEM);
        moveLb->setVisible(pk == FK_MOVE);
        moveCb->setVisible(pk == FK_MOVE);
    };
    connect(kc, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [syncKind](int) { syncKind(); });
    syncKind();

    auto *errLb = new QLabel;
    errLb->setWordWrap(true);
    lay->addWidget(errLb);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bb->button(QDialogButtonBox::Ok)->setText(QString::fromUtf8("Criar"));
    lay->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, &dlg, [&]() {
        const FormKind &k = kinds[kc->currentIndex()];
        const QString dest = destCb->currentText().trimmed();
        if (dest.isEmpty() || !entries.contains(dest)) { errLb->setText(QString::fromUtf8("Escolha uma espécie de destino válida.")); return; }
        if (dest == baseId) { errLb->setText(QString::fromUtf8("O destino precisa ser outra espécie.")); return; }
        if (k.pkind == FK_ITEM && !itemCb->currentText().trimmed().startsWith(QLatin1String("ITEM_"))) { errLb->setText(QString::fromUtf8("Escolha um item.")); return; }
        if (k.pkind == FK_MOVE && !moveCb->currentText().trimmed().startsWith(QLatin1String("MOVE_"))) { errLb->setText(QString::fromUtf8("Escolha um golpe.")); return; }
        dlg.accept();
    });
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return;

    const FormKind &k = kinds[kc->currentIndex()];
    const QString dest = destCb->currentText().trimmed();
    QStringList params;
    if (k.pkind == FK_ITEM) params << itemCb->currentText().trimmed();
    else if (k.pkind == FK_MOVE) params << moveCb->currentText().trimmed();
    const auto dit = entries.constFind(dest);
    if (dit == entries.constEnd()) return;
    const QString destFile = dit->file;

    QString err;
    if (!SpeciesData::createFormTable(projectDir, baseId, baseFile, dest, destFile, QString::fromLatin1(k.method), params, k.temp, &err)) {
        logError(err);
        setStatus(err, true);
        return;
    }
    formsLoaded = false;
    ensureForms();
    const QStringList ids = {baseId, dest};
    for (const QString &sid : ids) {
        auto it = entries.find(sid);
        auto sv = saved.find(sid);
        if (it != entries.end() && sv != saved.end()) {
            it->ftabInit = false;
            sv->ftabInit = false;
        }
    }
    setStatus(QString::fromUtf8("Forma criada: %1 → %2.").arg(baseId, dest), false);
    rebuildFormEditor(currentId);
    refreshDirtyUi();
}

void PokemonPage::rebuildFormEditor(const QString &id) {
    if (!formHost) return;
    auto *v = static_cast<QVBoxLayout *>(formHost->layout());
    while (QLayoutItem *it = v->takeAt(0)) {
        if (QWidget *w = it->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete it;
    }
    if (id.isEmpty() || projectDir.isEmpty()) return;
    ensureForms();
    initSpeciesForm(id);
    auto eit = entries.constFind(id);
    if (eit == entries.constEnd()) return;
    const FormTable t = eit->ftab;
    const bool lockedSp = eit->locked;
    if (t.name.isEmpty() || !t.note.isEmpty() || !t.lockNote.isEmpty() || lockedSp) {
        rebuildFormBoxes(id);
        if (speciesForm.value(id).isEmpty() && !lockedSp && !projectDir.isEmpty()) {
            auto *cf = new QPushButton(QString::fromUtf8("+ Criar forma"));
            connect(cf, &QPushButton::clicked, this, [this, id]() { createFormFor(id); });
            v->addWidget(cf);
        }
        if (!t.name.isEmpty() && (!t.lockNote.isEmpty() || lockedSp)) {
            auto *lb = new QLabel(QString::fromUtf8("Somente leitura: ")
                                  + (lockedSp ? QString::fromUtf8("espécie bloqueada para edição.") : t.lockNote));
            lb->setWordWrap(true);
            v->addWidget(lb);
        }
        return;
    }

    QStringList users;
    for (auto it = speciesForm.constBegin(); it != speciesForm.constEnd(); ++it) {
        if (it.value() != t.name) continue;
        auto s = entries.constFind(it.key());
        users << (s != entries.constEnd() ? s->name : it.key());
    }
    QString usedBy = users.mid(0, 14).join(QStringLiteral(", "));
    if (users.size() > 14) usedBy += QString::fromUtf8(" … (+%1)").arg(users.size() - 14);
    auto *info = new QLabel(QString::fromUtf8("Tabela %1  •  usada por %2 espécie(s): %3").arg(t.name, QString::number(users.size()), usedBy));
    info->setWordWrap(true);
    info->setTextInteractionFlags(Qt::TextSelectableByMouse);
    v->addWidget(info);
    if (users.size() > 1) {
        auto *warn = new QLabel(QString::fromUtf8("Atenção: esta tabela é compartilhada. Editar aqui muda todas as espécies acima."));
        warn->setWordWrap(true);
        v->addWidget(warn);
    }

    auto ent = [this](int i) -> FormEntry * {
        auto it = entries.find(currentId);
        if (it == entries.end() || i < 0 || i >= it->ftab.entries.size()) return nullptr;
        return &it->ftab.entries[i];
    };
    auto redo = [this]() {
        rebuildFormEditor(currentId);
        refreshDirtyUi();
    };
    auto makeEnum = [this](const QString &file, const QString &prefix, const QString &value) -> QComboBox * {
        auto *cb = new QComboBox;
        cb->setModel(evoModel(file, prefix));
        cb->setEditable(true);
        cb->setInsertPolicy(QComboBox::NoInsert);
        cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        cb->setMinimumContentsLength(22);
        if (cb->completer()) {
            cb->completer()->setCaseSensitivity(Qt::CaseInsensitive);
            cb->completer()->setFilterMode(Qt::MatchContains);
            cb->completer()->setCompletionMode(QCompleter::PopupCompletion);
        }
        const int i = cb->findText(value);
        if (i >= 0) cb->setCurrentIndex(i);
        else { cb->setCurrentIndex(-1); cb->setEditText(value); }
        return cb;
    };
    auto defParam = [this](const QString &method, int idx, int kind) -> QString {
        QString f, p;
        if (formKindSource(kind, &f, &p)) return evoModel(f, p)->stringList().value(0);
        if (kind == FK_NUM) return QStringLiteral("0");
        if (kind == FK_CMP) return QStringLiteral("HP_HIGHER_THAN");
        if (kind == FK_TIME) return QStringLiteral("DAY");
        if (kind == FK_WHEN) return QStringLiteral("WHEN_LEARNED");
        if (method == QLatin1String("FORM_CHANGE_BATTLE_WEATHER") && idx == 0) return QStringLiteral("B_WEATHER_RAIN");
        if (method == QLatin1String("FORM_CHANGE_STATUS") && idx == 0) return QStringLiteral("STATUS1_BURN");
        return QString();
    };
    auto makeParam = [this, &makeEnum](int kind, const QString &val, const std::function<void(const QString &)> &setter) -> QWidget * {
        QString f, p;
        if (formKindSource(kind, &f, &p)) {
            QComboBox *cb = makeEnum(f, p, val);
            connect(cb, &QComboBox::currentTextChanged, this, [setter](const QString &t2) { setter(t2.trimmed()); });
            return cb;
        }
        if (kind == FK_CMP || kind == FK_TIME || kind == FK_WHEN) {
            QStringList cs;
            if (kind == FK_CMP) cs << QStringLiteral("HP_HIGHER_THAN") << QStringLiteral("HP_LOWER_EQ_THAN");
            else if (kind == FK_TIME) cs << QStringLiteral("DAY") << QStringLiteral("NIGHT") << QStringLiteral("0");
            else cs << QStringLiteral("WHEN_LEARNED") << QStringLiteral("WHEN_FORGOTTEN");
            auto *cb = new QComboBox;
            for (const QString &c : cs) cb->addItem(c == QLatin1String("0") ? QString::fromUtf8("Nenhum (0)") : formArgText(c), c);
            int i = cb->findData(val);
            if (i < 0) { cb->addItem(val, val); i = cb->count() - 1; }
            cb->setCurrentIndex(i);
            connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [cb, setter](int) { setter(cb->currentData().toString()); });
            return cb;
        }
        if (kind == FK_NUM) {
            bool ok = false;
            const int nv = val.toInt(&ok);
            if (ok) {
                auto *sp = new QSpinBox;
                sp->setRange(0, 65535);
                sp->setValue(nv);
                connect(sp, QOverload<int>::of(&QSpinBox::valueChanged), this, [setter](int x) { setter(QString::number(x)); });
                return sp;
            }
        }
        auto *le = new QLineEdit(val);
        connect(le, &QLineEdit::textChanged, this, [setter](const QString &t2) { setter(t2.trimmed()); });
        return le;
    };

    const int n = t.entries.size();
    int visibleN = 0;
    for (const FormEntry &e0 : t.entries) if (!isReturnEntry(e0)) visibleN++;
    const int hiddenN = n - visibleN;
    if (visibleN == 0) v->addWidget(new QLabel(QString::fromUtf8("Nenhuma forma editável nesta tabela.")));
    for (int i = 0; i < n; i++) {
        const FormEntry en = t.entries.at(i);
        if (isReturnEntry(en)) continue;
        auto *box = new QGroupBox(QString::fromUtf8("Forma %1").arg(i + 1));
        auto *bl = new QVBoxLayout(box);

        auto *r1 = new QHBoxLayout;
        r1->addWidget(new QLabel(QString::fromUtf8("Quando:")));
        auto *mc = new QComboBox;
        const QStringList methods = formMethodList();
        for (const QString &m : methods) {
            if (m == QLatin1String("FORM_CHANGE_END_BATTLE") || m == QLatin1String("FORM_CHANGE_FAINT")) continue;
            mc->addItem(formMethodText(m), m);
        }
        int mi = mc->findData(en.method);
        if (mi < 0) { mc->addItem(en.method, en.method); mi = mc->count() - 1; }
        mc->setCurrentIndex(mi);
        connect(mc, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, i, mc, ent, redo, defParam](int) {
            FormEntry *x = ent(i);
            if (!x) return;
            const QString m = mc->currentData().toString();
            if (m == x->method) return;
            x->method = m;
            int mn = 0;
            bool kn = false;
            const QList<int> ks = formParamKinds(m, &mn, &kn);
            x->params.clear();
            for (int k = 0; k < mn && k < ks.size(); k++) x->params << defParam(m, k, ks.at(k));
            redo();
        });
        r1->addWidget(mc, 1);
        bl->addLayout(r1);

        auto *r2 = new QHBoxLayout;
        r2->addWidget(new QLabel(QString::fromUtf8("Espécie:")));
        QComboBox *sc = makeEnum(QStringLiteral("include/constants/species.h"), QStringLiteral("SPECIES_"), en.species);
        auto sit = entries.constFind(en.species);
        auto *nameLb = new QLabel(sit != entries.constEnd() ? sit->name : QString());
        connect(sc, &QComboBox::currentTextChanged, this, [this, i, ent, nameLb](const QString &t2) {
            FormEntry *x = ent(i);
            if (!x) return;
            x->species = t2.trimmed();
            auto s = entries.constFind(x->species);
            nameLb->setText(s != entries.constEnd() ? s->name : QString());
            refreshDirtyUi();
        });
        r2->addWidget(sc);
        r2->addWidget(nameLb, 1);
        bl->addLayout(r2);

        int minP = 0;
        bool known = false;
        const QList<int> kinds = formParamKinds(en.method, &minP, &known);
        const QStringList labels = formParamLabels(en.method);
        for (int a = 0; a < en.params.size(); a++) {
            auto *row = new QHBoxLayout;
            const QString lab = a < labels.size() ? labels.at(a) : QString::fromUtf8("Parâmetro %1").arg(a + 1);
            row->addWidget(new QLabel(lab + QStringLiteral(":")));
            QWidget *aw = makeParam(kinds.value(a, FK_TEXT), en.params.at(a), [this, i, a, ent](const QString &s) {
                FormEntry *x = ent(i);
                if (!x || a >= x->params.size()) return;
                x->params[a] = s;
                refreshDirtyUi();
            });
            row->addWidget(aw, 1);
            if (a == en.params.size() - 1 && a >= minP) {
                auto *rm = new QPushButton(QString::fromUtf8("✕"));
                rm->setToolTip(QString::fromUtf8("Remover este parâmetro opcional"));
                connect(rm, &QPushButton::clicked, this, [this, i, ent, redo]() {
                    FormEntry *x = ent(i);
                    if (!x || x->params.isEmpty()) return;
                    x->params.removeLast();
                    redo();
                });
                row->addWidget(rm);
            }
            bl->addLayout(row);
        }
        if (!en.guard.isEmpty()) {
            auto *gl = new QLabel(QString::fromUtf8("Só se: ") + en.guard);
            gl->setWordWrap(true);
            bl->addWidget(gl);
        }
        if (!en.comment.isEmpty()) {
            auto *cl = new QLabel(QString::fromUtf8("Comentário no .h: ") + en.comment);
            cl->setWordWrap(true);
            bl->addWidget(cl);
        }

        auto *r3 = new QHBoxLayout;
        const int maxP = known ? kinds.size() : 4;
        if (en.params.size() < maxP) {
            auto *addP = new QPushButton(QString::fromUtf8("+ Parâmetro"));
            connect(addP, &QPushButton::clicked, this, [this, i, ent, redo, defParam]() {
                FormEntry *x = ent(i);
                if (!x) return;
                int mn = 0;
                bool kn = false;
                const QList<int> ks = formParamKinds(x->method, &mn, &kn);
                const int idx = x->params.size();
                x->params << defParam(x->method, idx, ks.value(idx, FK_TEXT));
                redo();
            });
            r3->addWidget(addP);
        }
        auto *up = new QPushButton(QString::fromUtf8("▲"));
        auto *dn = new QPushButton(QString::fromUtf8("▼"));
        up->setEnabled(i > 0 && t.entries.at(i).pre.isEmpty() && t.entries.at(i - 1).pre.isEmpty());
        dn->setEnabled(i + 1 < n && t.entries.at(i).pre.isEmpty() && t.entries.at(i + 1).pre.isEmpty());
        up->setToolTip(QString::fromUtf8("Subir (indisponível ao lado de #if)"));
        dn->setToolTip(QString::fromUtf8("Descer (indisponível ao lado de #if)"));
        connect(up, &QPushButton::clicked, this, [this, i, redo]() {
            auto it = entries.find(currentId);
            if (it == entries.end() || i < 1 || i >= it->ftab.entries.size()) return;
            std::swap(it->ftab.entries[i], it->ftab.entries[i - 1]);
            redo();
        });
        connect(dn, &QPushButton::clicked, this, [this, i, redo]() {
            auto it = entries.find(currentId);
            if (it == entries.end() || i < 0 || i + 1 >= it->ftab.entries.size()) return;
            std::swap(it->ftab.entries[i], it->ftab.entries[i + 1]);
            redo();
        });
        r3->addWidget(up);
        r3->addWidget(dn);
        r3->addStretch(1);
        auto *rmE = new QPushButton(QString::fromUtf8("Remover forma"));
        connect(rmE, &QPushButton::clicked, this, [this, i, redo]() {
            auto it = entries.find(currentId);
            if (it == entries.end() || i < 0 || i >= it->ftab.entries.size()) return;
            const QStringList pre = it->ftab.entries.at(i).pre;
            it->ftab.entries.removeAt(i);
            if (!pre.isEmpty()) {
                if (i < it->ftab.entries.size()) it->ftab.entries[i].pre = pre + it->ftab.entries.at(i).pre;
                else it->ftab.tail = pre + it->ftab.tail;
            }
            redo();
        });
        r3->addWidget(rmE);
        bl->addLayout(r3);
        v->addWidget(box);
    }

    if (hiddenN > 0) {
        auto *hl = new QLabel(QString::fromUtf8("%1 regra(s) de volta automática(s) oculta(s) (fim da batalha / derrotado).").arg(hiddenN));
        hl->setWordWrap(true);
        v->addWidget(hl);
    }
    auto *addF = new QPushButton(QString::fromUtf8("+ Nova forma"));
    connect(addF, &QPushButton::clicked, this, [this, redo]() {
        auto it = entries.find(currentId);
        if (it == entries.end()) return;
        FormEntry ne;
        // novaFormaPadrao: tipo que nao e regra de volta oculta (END_BATTLE/FAINT sem parametros some da tela)
        ne.method = QStringLiteral("FORM_CHANGE_ITEM_HOLD");
        {
            const QStringList its = evoModel(QStringLiteral("include/constants/items.h"), QStringLiteral("ITEM_"))->stringList();
            QString firstItem;
            for (const QString &s0 : its) {
                if (s0 != QLatin1String("ITEM_NONE")) { firstItem = s0; break; }
            }
            ne.params << (firstItem.isEmpty() ? QStringLiteral("ITEM_NONE") : firstItem);
        }
        ne.pre = it->ftab.tail; // a nova entrada fica depois de #endif, fora dos #if existentes
        it->ftab.tail.clear();
        it->ftab.entries << ne;
        redo();
    });
    v->addWidget(addF);

    formHost->setStyleSheet(QStringLiteral("QComboBox { combobox-popup: 0; }"));
    const QList<QComboBox *> formCbs = formHost->findChildren<QComboBox *>();
    for (QComboBox *cb : formCbs) cb->setMaxVisibleItems(12);
}

// ---- etapa 4a: indice na Dex Nacional ----
QString PokemonPage::dexConflict(const QString &id) const {
    auto eit = entries.constFind(id);
    if (eit == entries.constEnd() || eit->dexSym.isEmpty()) return QString();
    auto sv = saved.constFind(id);
    if (sv != saved.constEnd() && sv->dexSym == eit->dexSym) return QString(); // nao mexeu
    const QMap<QString, int> dm = SpeciesData::natDexMap(projectDir);
    const int n = dm.value(eit->dexSym, -1);
    if (n < 0) return QString::fromUtf8("A constante %1 não existe na lista da Dex Nacional.").arg(eit->dexSym);
    if (n == 0) return QString();
    QStringList users;
    for (auto it = entries.constBegin(); it != entries.constEnd(); ++it) {
        const QString &o = it.key();
        if (o == id || it->dex != n) continue;
        if (o.startsWith(id + QLatin1Char('_')) || id.startsWith(o + QLatin1Char('_'))) continue; // mesma familia de formas
        users << it->name + QStringLiteral(" (") + o + QStringLiteral(")");
    }
    if (users.isEmpty()) return QString();
    return QString::fromUtf8("O índice %1 (%2) já é usado por: %3.").arg(n).arg(eit->dexSym, users.mid(0, 6).join(QStringLiteral(", ")));
}

// ---- etapa 4c: golpes por nivel ----
void PokemonPage::initSpeciesLvl(const QString &id) {
    auto it = entries.find(id);
    auto sv = saved.find(id);
    if (it == entries.end() || sv == saved.end() || it->lvlInit) return;
    LvlTable t;
    SpeciesData::loadLevelTable(projectDir, id, it->file, &t);
    it->lvl = t;
    it->lvlInit = true;
    sv->lvl = t;
    sv->lvlInit = true;
}

void PokemonPage::propagateLvl(const LvlTable &t) {
    for (auto it = entries.begin(); it != entries.end(); ++it) {
        if (it.key() == currentId || !it->lvlInit || it->lvl.name != t.name) continue;
        auto sv = saved.find(it.key());
        if (sv == saved.end()) continue;
        if (it->lvl == sv->lvl) it->lvl = t;
        sv->lvl = t;
    }
}

void PokemonPage::rebuildLvlEditor(const QString &id) {
    if (!lvlHost) return;
    auto *v = static_cast<QVBoxLayout *>(lvlHost->layout());
    while (QLayoutItem *li = v->takeAt(0)) {
        if (QWidget *w = li->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete li;
    }
    if (id.isEmpty() || projectDir.isEmpty() || !entries.contains(id)) return;
    initSpeciesLvl(id);
    auto eit = entries.constFind(id);
    if (eit == entries.constEnd()) return;
    const LvlTable t = eit->lvl;
    if (eit->locked || t.name.isEmpty() || !t.lockNote.isEmpty()) {
        auto *lb = new QLabel(QString::fromUtf8("Somente leitura: ") + (eit->locked ? QString::fromUtf8("espécie bloqueada para edição.") : t.lockNote));
        lb->setWordWrap(true);
        v->addWidget(lb);
        return;
    }
    auto *info = new QLabel(QString::fromUtf8("Tabela %1  •  %2 golpe(s). Formas que usam a mesma tabela também mudam. "
                                              "Nível \"Ao evoluir\" = aprende ao evoluir. A lista é ordenada por nível ao salvar.")
                                .arg(t.name).arg(t.moves.size()));
    info->setWordWrap(true);
    info->setTextInteractionFlags(Qt::TextSelectableByMouse);
    v->addWidget(info);

    auto lt = [this]() -> LvlTable * {
        auto it = entries.find(currentId);
        return it == entries.end() ? nullptr : &it->lvl;
    };
    auto redo = [this]() {
        rebuildLvlEditor(currentId);
        refreshDirtyUi();
    };
    QStringListModel *mm = evoModel(QStringLiteral("include/constants/moves.h"), QStringLiteral("MOVE_"));

    const int n = t.moves.size();
    auto *tw = new QTableWidget(n, 3);
    tw->setHorizontalHeaderLabels(QStringList() << QString::fromUtf8("Nível") << QString::fromUtf8("Golpe") << QString());
    tw->verticalHeader()->setVisible(false);
    tw->verticalHeader()->setDefaultSectionSize(32);
    tw->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    tw->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    tw->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    tw->setColumnWidth(0, 120);
    tw->setColumnWidth(2, 44);
    tw->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tw->setSelectionMode(QAbstractItemView::NoSelection);
    tw->setFocusPolicy(Qt::NoFocus);
    const int visRows = qBound(1, n, 12);
    tw->setFixedHeight(tw->horizontalHeader()->sizeHint().height() + visRows * 32 + 6);
    for (int i = 0; i < n; i++) {
        auto *sp = new QSpinBox;
        sp->setRange(0, 100);
        sp->setSpecialValueText(QString::fromUtf8("Ao evoluir"));
        sp->setValue(t.moves.at(i).level);
        connect(sp, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, i, lt](int x) {
            LvlTable *p = lt();
            if (!p || i >= p->moves.size()) return;
            p->moves[i].level = x;
            refreshDirtyUi();
        });
        tw->setCellWidget(i, 0, sp);

        auto *cb = new QComboBox;
        cb->setModel(mm);
        cb->setEditable(true);
        cb->setInsertPolicy(QComboBox::NoInsert);
        cb->setMaxVisibleItems(12);
        if (cb->completer()) {
            cb->completer()->setCaseSensitivity(Qt::CaseInsensitive);
            cb->completer()->setFilterMode(Qt::MatchContains);
            cb->completer()->setCompletionMode(QCompleter::PopupCompletion);
        }
        const int ci = cb->findText(t.moves.at(i).move);
        if (ci >= 0) cb->setCurrentIndex(ci);
        else { cb->setCurrentIndex(-1); cb->setEditText(t.moves.at(i).move); }
        connect(cb, &QComboBox::currentTextChanged, this, [this, i, lt](const QString &s) {
            LvlTable *p = lt();
            if (!p || i >= p->moves.size()) return;
            p->moves[i].move = s.trimmed();
            refreshDirtyUi();
        });
        tw->setCellWidget(i, 1, cb);

        auto *rm = new QPushButton(QString::fromUtf8("✕"));
        rm->setToolTip(QString::fromUtf8("Remover este golpe"));
        connect(rm, &QPushButton::clicked, this, [i, lt, redo]() {
            LvlTable *p = lt();
            if (!p || i >= p->moves.size()) return;
            p->moves.removeAt(i);
            redo();
        });
        tw->setCellWidget(i, 2, rm);
    }
    v->addWidget(tw);

    auto *bar = new QWidget;
    auto *bl = new QHBoxLayout(bar);
    bl->setContentsMargins(0, 0, 0, 0);
    auto *addB = new QPushButton(QString::fromUtf8("+ Adicionar golpe"));
    connect(addB, &QPushButton::clicked, this, [mm, lt, redo]() {
        LvlTable *p = lt();
        if (!p) return;
        LvlMove nm;
        nm.level = p->moves.isEmpty() || p->moves.last().level < 1 ? 1 : p->moves.last().level;
        const QStringList all = mm->stringList();
        for (const QString &s : all) {
            if (s != QLatin1String("MOVE_NONE")) { nm.move = s; break; }
        }
        if (nm.move.isEmpty()) nm.move = QStringLiteral("MOVE_POUND");
        p->moves << nm;
        redo();
    });
    auto *sortB = new QPushButton(QString::fromUtf8("Ordenar por nível agora"));
    connect(sortB, &QPushButton::clicked, this, [lt, redo]() {
        LvlTable *p = lt();
        if (!p) return;
        std::stable_sort(p->moves.begin(), p->moves.end(), [](const LvlMove &a, const LvlMove &b) { return a.level < b.level; });
        redo();
    });
    bl->addWidget(addB);
    bl->addWidget(sortB);
    bl->addStretch(1);
    v->addWidget(bar);
    lvlHost->setStyleSheet(QStringLiteral("QComboBox { combobox-popup: 0; }"));
}

// ---- etapa 4d: compatibilidade de TM/Tutor ----
void PokemonPage::initSpeciesTm(const QString &id) {
    auto it = entries.find(id);
    auto sv = saved.find(id);
    if (it == entries.end() || sv == saved.end() || it->tmInit) return;
    TmTable t;
    SpeciesData::loadTmTable(projectDir, id, it->file, &t);
    it->tm = t;
    it->tmInit = true;
    sv->tm = t;
    sv->tmInit = true;
}

void PokemonPage::propagateTm(const TmTable &t) {
    for (auto it = entries.begin(); it != entries.end(); ++it) {
        if (it.key() == currentId || !it->tmInit || it->tm.name != t.name) continue;
        auto sv = saved.find(it.key());
        if (sv == saved.end()) continue;
        if (it->tm == sv->tm) it->tm = t;
        sv->tm = t;
    }
}

void PokemonPage::rebuildTmEditor(const QString &id) {
    if (!tmHost) return;
    auto *v = static_cast<QVBoxLayout *>(tmHost->layout());
    while (QLayoutItem *li = v->takeAt(0)) {
        if (QWidget *w = li->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete li;
    }
    if (id.isEmpty() || projectDir.isEmpty() || !entries.contains(id)) return;
    initSpeciesTm(id);
    auto eit = entries.constFind(id);
    if (eit == entries.constEnd()) return;
    const TmTable t = eit->tm;
    if (eit->locked || t.name.isEmpty() || !t.lockNote.isEmpty()) {
        auto *lb = new QLabel(QString::fromUtf8("Somente leitura: ") + (eit->locked ? QString::fromUtf8("espécie bloqueada para edição.") : t.lockNote));
        lb->setWordWrap(true);
        v->addWidget(lb);
        return;
    }

    struct Row { QString move; bool custom; bool pending; };
    QList<Row> rows;
    for (const QString &m : t.current) rows << Row{m, t.custom.contains(m), false};
    for (const QString &m : t.custom) {
        if (!t.current.contains(m)) rows << Row{m, true, true};
    }

    QString infoT = QString::fromUtf8("Tabela %1  •  %2 golpe(s) na lista do jogo, %3 adicionado(s) pelo editor. "
                                      "Golpes \"Oficiais\" vêm dos JSONs do projeto e não podem ser removidos. "
                                      "Só TMs, HMs e tutores contam. Formas que usam a mesma tabela também mudam. "
                                      "Golpes novos entram na lista do jogo depois do próximo make.")
                        .arg(t.name).arg(t.current.size()).arg(t.custom.size());
    if (!t.note.isEmpty()) infoT += QStringLiteral("\n") + t.note;
    auto *info = new QLabel(infoT);
    info->setWordWrap(true);
    info->setTextInteractionFlags(Qt::TextSelectableByMouse);
    v->addWidget(info);

    auto lt = [this]() -> TmTable * {
        auto it = entries.find(currentId);
        return it == entries.end() ? nullptr : &it->tm;
    };
    auto redo = [this]() {
        rebuildTmEditor(currentId);
        refreshDirtyUi();
    };

    auto *fl = new QLineEdit;
    fl->setPlaceholderText(QString::fromUtf8("Filtrar golpes…"));
    fl->setClearButtonEnabled(true);
    v->addWidget(fl);

    const int n = rows.size();
    auto *tw = new QTableWidget(n, 3);
    tw->setHorizontalHeaderLabels(QStringList() << QString::fromUtf8("Golpe") << QString::fromUtf8("Origem") << QString());
    tw->verticalHeader()->setVisible(false);
    tw->verticalHeader()->setDefaultSectionSize(30);
    tw->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    tw->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tw->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    tw->setColumnWidth(2, 44);
    tw->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tw->setSelectionMode(QAbstractItemView::NoSelection);
    tw->setFocusPolicy(Qt::NoFocus);
    tw->setFixedHeight(tw->horizontalHeader()->sizeHint().height() + qBound(1, n, 12) * 30 + 6);
    for (int i = 0; i < n; i++) {
        const Row &r = rows.at(i);
        auto *a = new QTableWidgetItem(r.move);
        a->setFlags(Qt::ItemIsEnabled);
        tw->setItem(i, 0, a);
        QString o = r.custom ? QString::fromUtf8("Adicionado") : QString::fromUtf8("Oficial");
        if (r.pending) o += QString::fromUtf8(" (após o make)");
        auto *b = new QTableWidgetItem(o);
        b->setFlags(Qt::ItemIsEnabled);
        tw->setItem(i, 1, b);
        if (r.custom) {
            auto *rm = new QPushButton(QString::fromUtf8("✕"));
            rm->setToolTip(QString::fromUtf8("Remover este golpe adicionado"));
            const QString mv = r.move;
            connect(rm, &QPushButton::clicked, this, [mv, lt, redo]() {
                TmTable *p = lt();
                if (!p) return;
                p->custom.removeAll(mv);
                redo();
            });
            tw->setCellWidget(i, 2, rm);
        }
    }
    connect(fl, &QLineEdit::textChanged, tw, [tw](const QString &s) {
        const QString q = s.trimmed();
        for (int i = 0; i < tw->rowCount(); i++) {
            QTableWidgetItem *it = tw->item(i, 0);
            tw->setRowHidden(i, !q.isEmpty() && it && !it->text().contains(q, Qt::CaseInsensitive));
        }
    });
    v->addWidget(tw);

    QStringList avail;
    {
        const QStringList cand = SpeciesData::tmCandidates(projectDir);
        for (const QString &m : cand) {
            bool used = false;
            for (const Row &r : rows) {
                if (r.move == m) { used = true; break; }
            }
            if (!used) avail << m;
        }
    }
    auto *bar = new QWidget;
    auto *bl = new QHBoxLayout(bar);
    bl->setContentsMargins(0, 0, 0, 0);
    auto *cb = new QComboBox;
    cb->setModel(new QStringListModel(avail, cb));
    cb->setEditable(true);
    cb->setInsertPolicy(QComboBox::NoInsert);
    cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    cb->setMinimumContentsLength(26);
    cb->setMaxVisibleItems(12);
    if (cb->completer()) {
        cb->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        cb->completer()->setFilterMode(Qt::MatchContains);
        cb->completer()->setCompletionMode(QCompleter::PopupCompletion);
    }
    cb->setCurrentIndex(-1);
    cb->setEditText(QString());
    auto *addB = new QPushButton(QString::fromUtf8("+ Adicionar à lista"));
    connect(addB, &QPushButton::clicked, this, [this, cb, lt, redo, avail]() {
        const QString m = cb->currentText().trimmed();
        if (!avail.contains(m)) {
            setStatus(QString::fromUtf8("Escolha um golpe da lista (só TMs, HMs e tutores que ainda não estão na compatibilidade)."), true);
            return;
        }
        TmTable *p = lt();
        if (!p) return;
        if (!p->custom.contains(m)) p->custom << m;
        redo();
    });
    bl->addWidget(cb, 1);
    bl->addWidget(addB);
    v->addWidget(bar);
    tmHost->setStyleSheet(QStringLiteral("QComboBox { combobox-popup: 0; }"));
}

void PokemonPage::rebuildDexEditor(const QString &id) {
    if (!dexHost) return;
    // dexOrfaos: widgets dentro de layouts aninhados nao eram apagados e ficavam na tela
    {
        const QList<QWidget *> dexOrfaos = dexHost->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly);
        for (QWidget *w0 : dexOrfaos) {
            w0->hide();
            w0->deleteLater();
        }
    }
    auto *v = static_cast<QVBoxLayout *>(dexHost->layout());
    while (QLayoutItem *li = v->takeAt(0)) {
        if (QWidget *w = li->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete li;
    }
    auto eit = entries.find(id);
    if (id.isEmpty() || eit == entries.end() || projectDir.isEmpty()) return;
    if (eit->locked) {
        v->addWidget(new QLabel(QString::fromUtf8("Somente leitura: espécie bloqueada para edição.")));
        return;
    }
    if (eit->dexSym.isEmpty()) {
        auto *lb = new QLabel(QString::fromUtf8("Somente leitura: o .natDexNum desta espécie não é uma constante simples (vem de macro ou não existe)."));
        lb->setWordWrap(true);
        v->addWidget(lb);
        return;
    }
    const QMap<QString, int> dm = SpeciesData::natDexMap(projectDir);
    QList<QPair<int, QString>> ord;
    for (auto it = dm.constBegin(); it != dm.constEnd(); ++it) ord << qMakePair(it.value(), it.key());
    std::sort(ord.begin(), ord.end());

    auto *hint = new QLabel(QString::fromUtf8("Só dá para escolher entre as constantes que já existem. Formas (Mega, regionais etc.) repetem o número da espécie base de propósito."));
    hint->setWordWrap(true);
    v->addWidget(hint);

    auto *row = new QHBoxLayout;
    auto *cb = new QComboBox;
    for (const auto &p : ord) cb->addItem(p.second);
    cb->setEditable(true);
    cb->setInsertPolicy(QComboBox::NoInsert);
    cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    cb->setMinimumContentsLength(28);
    dexHost->setStyleSheet(QStringLiteral("QComboBox { combobox-popup: 0; }"));
    cb->setMaxVisibleItems(12);
    if (cb->completer()) {
        cb->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        cb->completer()->setFilterMode(Qt::MatchContains);
        cb->completer()->setCompletionMode(QCompleter::PopupCompletion);
    }
    const int ci = cb->findText(eit->dexSym);
    if (ci >= 0) cb->setCurrentIndex(ci);
    else { cb->setCurrentIndex(-1); cb->setEditText(eit->dexSym); }
    auto *numLb = new QLabel;
    row->addWidget(cb, 1);
    row->addWidget(numLb);
    v->addLayout(row);
    auto *errLb = new QLabel;
    errLb->setWordWrap(true);
    errLb->setStyleSheet(QStringLiteral("color: #d33;"));
    v->addWidget(errLb);
    bool hmUnc = false;
    const QMap<QString, int> hm = SpeciesData::hoennDexMap(projectDir, &hmUnc);
    auto *regLb = new QLabel;
    regLb->setWordWrap(true);
    v->addWidget(regLb);

    auto refresh = [this, id, numLb, errLb, regLb, hm, hmUnc]() {
        auto it = entries.constFind(id);
        if (it == entries.constEnd()) return;
        numLb->setText(QString::fromUtf8("Nº %1").arg(it->dex >= 0 ? QString::number(it->dex) : QStringLiteral("?")));
        const QString c = dexConflict(id);
        errLb->setText(c);
        errLb->setVisible(!c.isEmpty());
        {
            const int hn = hm.value(it->dexSym, -1);
            QString rt;
            if (hm.isEmpty()) rt = QString::fromUtf8("Dex Regional (Hoenn): indisponível (não consegui ler a lista em pokedex.h).");
            else if (hn > 0) rt = QString::fromUtf8("Dex Regional (Hoenn, somente leitura): Nº %1").arg(hn);
            else rt = QString::fromUtf8("Dex Regional (Hoenn): fora da lista com as configs atuais.");
            if (!hm.isEmpty() && hmUnc) rt += QString::fromUtf8(" (aproximado: não consegui resolver todas as configs)");
            regLb->setText(rt);
        }
    };
    refresh();
    connect(cb, &QComboBox::currentTextChanged, this, [this, id, dm, refresh](const QString &t) {
        auto it = entries.find(id);
        if (it == entries.end()) return;
        const QString sym = t.trimmed();
        if (sym == it->dexSym) return;
        it->dexSym = sym;
        it->dex = dm.value(sym, -1);
        refresh();
        refreshDirtyUi();
    });
}

// ---- desfazer/refazer ----
PokemonPage::UndoSnap PokemonPage::undoSnapNow() const {
    UndoSnap s;
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd()) return s;
    s.info = *it;
    if (!it->frontPng.isEmpty()) s.front = pendingSprites.value(it->frontPng);
    if (!it->backPng.isEmpty()) s.back = pendingSprites.value(it->backPng);
    if (!it->ico.png.isEmpty()) s.icon = pendingSprites.value(it->ico.png);
    return s;
}

void PokemonPage::undoTrack() {
    if (genLock > 0 || currentId.isEmpty() || !entries.contains(currentId)) return;
    const UndoSnap now = undoSnapNow();
    auto lit = undoLast.find(currentId);
    if (lit == undoLast.end()) { undoLast.insert(currentId, now); return; }
    const SpeciesInfo &a = lit->info;
    const SpeciesInfo &b = now.info;
    // carga preguicosa das tabelas nao e edicao
    if (a.lvlInit != b.lvlInit || a.tmInit != b.tmInit || a.ftabInit != b.ftabInit || a.ofsInit != b.ofsInit) { *lit = now; return; }
    const bool same = (a.sameEditable(b));
    const bool newImg = (!now.front.isNull() && now.front != lit->front) || (!now.back.isNull() && now.back != lit->back) || (!now.icon.isNull() && now.icon != lit->icon);
    if (same && !newImg) { *lit = now; return; } // nada mudou, ou sprite foi gravado em disco
    const qint64 t = QDateTime::currentMSecsSinceEpoch();
    if (!(undoLastId == currentId && t - undoLastPush < 700)) {
        QList<UndoSnap> &st = undoStack[currentId];
        st.append(*lit);
        if (st.size() > 100) st.removeFirst();
        redoStack[currentId].clear();
    }
    undoLastPush = t;   // mudancas seguidas viram um passo so
    undoLastId = currentId;
    *lit = now;
}

void PokemonPage::undoApply(bool redo) {
    if (genLock > 0 || currentId.isEmpty() || !entries.contains(currentId)) return;
    undoTrack();
    QList<UndoSnap> &from = redo ? redoStack[currentId] : undoStack[currentId];
    QList<UndoSnap> &to = redo ? undoStack[currentId] : redoStack[currentId];
    if (from.isEmpty()) {
        setStatus(redo ? QString::fromUtf8("Nada para refazer.") : QString::fromUtf8("Nada para desfazer."));
        return;
    }
    to.append(undoSnapNow());
    const UndoSnap s = from.takeLast();
    const int left = from.size();
    SpeciesInfo &cur = entries[currentId];
    cur = s.info;
    if (!cur.frontPng.isEmpty()) {
        if (s.front.isNull()) pendingSprites.remove(cur.frontPng);
        else pendingSprites[cur.frontPng] = s.front;
    }
    if (!cur.backPng.isEmpty()) {
        if (s.back.isNull()) pendingSprites.remove(cur.backPng);
        else pendingSprites[cur.backPng] = s.back;
    }
    if (!cur.ico.png.isEmpty()) {
        if (s.icon.isNull()) pendingSprites.remove(cur.ico.png);
        else pendingSprites[cur.ico.png] = s.icon;
    }
    undoLast[currentId] = s;
    undoLastPush = 0;
    const QString id = currentId;
    showSpecies(id);
    setStatus(redo ? QString::fromUtf8("Refeito (%1 para refazer).").arg(left)
                   : QString::fromUtf8("Desfeito (%1 para desfazer).").arg(left));
}

// ---- posicao na batalha (.backPicYOffset) ----
void PokemonPage::initSpeciesOfs(const QString &id) {
    auto it = entries.find(id);
    auto sv = saved.find(id);
    if (it == entries.end() || sv == saved.end() || it->ofsInit) return;
    PicOfs o;
    SpeciesData::loadPicOfs(projectDir, id, it->file, &o);
    it->bofs = o;
    it->ofsInit = true;
    sv->bofs = o;
    sv->ofsInit = true;
    FrontAnim fa;
    SpeciesData::loadFrontAnim(projectDir, id, it->file, &fa);
    it->fanim = fa;
    sv->fanim = fa;
    IconInfo ic;
    SpeciesData::loadIconInfo(projectDir, id, it->file, &ic);
    it->ico = ic;
    sv->ico = ic;
    DexText dx;
    SpeciesData::loadDexText(projectDir, id, it->file, &dx);
    it->pdx = dx;
    sv->pdx = dx;
}

void PokemonPage::syncOfsUi() {
    if (!ofsSpin) return;
    if (ofsEnv && ofsEnv->count() == 0 && !projectDir.isEmpty()) {
        QSignalBlocker blk(ofsEnv);
        QDir d(projectDir + QStringLiteral("/graphics/battle_environment"));
        const QStringList dirs = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const QString &n : dirs) {
            if (QFile::exists(d.filePath(n + QStringLiteral("/tiles.png"))) && QFile::exists(d.filePath(n + QStringLiteral("/map.bin")))
                && QFile::exists(d.filePath(n + QStringLiteral("/palette.pal"))))
                ofsEnv->addItem(n);
        }
        int ix = ofsEnv->findText(QSettings().value(QStringLiteral("pokemonPage/battleEnv"), QStringLiteral("tall_grass")).toString());
        if (ix < 0) ix = ofsEnv->findText(QStringLiteral("tall_grass"));
        if (ix >= 0) ofsEnv->setCurrentIndex(ix);
    }
    QSignalBlocker blk(ofsSpin);
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd() || !it->ofsInit) {
        ofsSpin->setValue(0);
        ofsSpin->setEnabled(false);
        ofsNote->hide();
        return;
    }
    ofsSpin->setValue(it->bofs.value);
    ofsSpin->setEnabled(it->bofs.editable && !it->locked);
    QString n = it->bofs.note;
    if (it->locked) n = QString::fromUtf8("Somente leitura: espécie bloqueada para edição.");
    else if (!it->bofs.editable && !n.isEmpty()) n = QString::fromUtf8("Somente leitura: ") + n;
    ofsNote->setText(n);
    ofsNote->setVisible(!n.isEmpty());
}

QImage PokemonPage::battleBg(const QString &env) {
    auto c = ofsBgCache.constFind(env);
    if (c != ofsBgCache.constEnd()) return c.value();
    QImage img(240, 160, QImage::Format_RGB32);
    img.fill(QColor(120, 176, 120));
    const QString base = projectDir + QStringLiteral("/graphics/battle_environment/") + env + QLatin1Char('/');
    QString err;
    const QImage tiles = SpeciesData::loadIndexed(base + QStringLiteral("tiles.png"), &err);
    const QVector<QRgb> pal = SpeciesData::loadPalette(base + QStringLiteral("palette.pal"));
    QFile mf(base + QStringLiteral("map.bin"));
    if (!tiles.isNull() && tiles.format() == QImage::Format_Indexed8 && !pal.isEmpty() && mf.open(QIODevice::ReadOnly)) {
        const QByteArray mb = mf.readAll();
        const int cnt = mb.size() / 2;
        auto ent = [&mb](int i) { return int(uchar(mb.at(2 * i))) | (int(uchar(mb.at(2 * i + 1))) << 8); };
        const int tpr = tiles.width() / 8;
        const int ntiles = tpr * (tiles.height() / 8);
        // a paleta do .pal comeca no menor slot de paleta que o mapa usa
        int minPal = 15;
        for (int ty = 0; ty < 14; ty++)
            for (int tx = 0; tx < 30; tx++) {
                const int i = ty * 32 + tx;
                if (i < cnt) minPal = qMin(minPal, ent(i) >> 12);
            }
        const QRgb back = pal.value(0);
        img.fill(back);
        for (int ty = 0; ty < 14; ty++) {
            for (int tx = 0; tx < 30; tx++) {
                const int i = ty * 32 + tx;
                if (i >= cnt) continue;
                const int e = ent(i);
                const int t = e & 0x3FF;
                if (t >= ntiles || tpr <= 0) continue;
                const bool hf = e & 0x400, vf = e & 0x800;
                const int pb = ((e >> 12) - minPal) * 16;
                const int sx = (t % tpr) * 8, sy = (t / tpr) * 8;
                for (int y = 0; y < 8; y++) {
                    for (int x = 0; x < 8; x++) {
                        const int idx = tiles.pixelIndex(sx + (hf ? 7 - x : x), sy + (vf ? 7 - y : y)) & 15;
                        if (idx == 0) continue;
                        img.setPixel(tx * 8 + x, ty * 8 + y, pal.value(pb + idx, back));
                    }
                }
            }
        }
    }
    ofsBgCache.insert(env, img);
    return img;
}

void PokemonPage::renderBattlePreview() {
    if (!ofsView) return;
    QImage scr;
    const QString env = (ofsEnv && ofsEnv->count() > 0) ? ofsEnv->currentText() : QString();
    if (!env.isEmpty() && !projectDir.isEmpty()) {
        scr = battleBg(env).copy();
    } else {
        scr = QImage(240, 160, QImage::Format_RGB32);
        scr.fill(QColor(120, 176, 120));
    }
    auto it = entries.constFind(currentId);
    if (it != entries.constEnd()) {
        QString err;
        const QImage sheet = currentSheet(1, &err);
        if (!sheet.isNull() && sheet.format() == QImage::Format_Indexed8) {
            const QVector<QRgb> pal = currentPalette(1, sheet);
            const int yo = it->ofsInit ? it->bofs.value : 0;
            const int left = 72 - 32, top = 80 + yo - 32;   // jogador: centro (72, 80 + yOffset)
            const int w = qMin(64, sheet.width()), h = qMin(64, sheet.height());
            for (int y = 0; y < h; y++) {
                for (int x = 0; x < w; x++) {
                    const int idx = sheet.pixelIndex(x, y);
                    if (idx == 0) continue;
                    const int X = left + x, Y = top + y;
                    if (X < 0 || X >= 240 || Y < 0 || Y >= 112) continue;   // a caixa de texto cobre o resto
                    scr.setPixel(X, Y, pal.value(idx, qRgb(255, 0, 255)));
                }
            }
        }
    }
    QPainter p(&scr);
    p.fillRect(0, 112, 240, 48, QColor(40, 56, 72));
    p.setPen(QColor(200, 208, 224));
    p.drawRect(2, 114, 235, 43);
    p.end();
    ofsView->setPixmap(QPixmap::fromImage(scr.scaled(240 * ofsZoom, 160 * ofsZoom, Qt::IgnoreAspectRatio, Qt::FastTransformation)));
}

// ---- adicionar quadro ao sprite de frente ----
void PokemonPage::updateAddFrameBtn() {
    if (!addFrameBtn) return;
    auto it = entries.constFind(currentId);
    QString why;
    if (it == entries.constEnd()) {
        why = QString::fromUtf8("Nenhuma espécie aberta.");
    } else if (it->locked) {
        why = QString::fromUtf8("Espécie bloqueada para edição.");
    } else if (it->frontPng.isEmpty()) {
        why = QString::fromUtf8("Esta espécie não tem sprite de frente.");
    } else {
        QString err;
        const QImage s = currentSheet(0, &err);
        if (s.isNull() || s.format() != QImage::Format_Indexed8) why = QString::fromUtf8("Não consegui ler o sprite de frente.");
        else if (s.height() != s.width()) why = QString::fromUtf8("Este sprite já tem 2 quadros (o máximo).");
    }
    addFrameBtn->setEnabled(why.isEmpty());
    addFrameBtn->setToolTip(why.isEmpty() ? QString::fromUtf8("Cria o quadro 2 como cópia do quadro 1") : why);
}

void PokemonPage::addFrontFrame() {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd()) return;
    if (it->locked) { setStatus(QString::fromUtf8("Espécie bloqueada para edição."), true); return; }
    const QString rel = it->frontPng;
    if (rel.isEmpty()) { setStatus(QString::fromUtf8("Esta espécie não tem sprite de frente."), true); return; }
    if (editorFor(rel)) {
        setStatus(QString::fromUtf8("Feche a aba do editor deste sprite antes de adicionar um quadro."), true);
        return;
    }
    QString err;
    const QImage sheet = currentSheet(0, &err);
    if (sheet.isNull() || sheet.format() != QImage::Format_Indexed8) {
        setStatus(QString::fromUtf8("Não consegui ler o sprite de frente. %1").arg(err), true);
        return;
    }
    if (sheet.height() != sheet.width()) {
        setStatus(QString::fromUtf8("Este sprite já tem 2 quadros (o máximo)."), true);
        updateAddFrameBtn();
        return;
    }
    QStringList others = spriteUsers(rel);
    others.removeAll(currentId);
    if (!others.isEmpty()) {
        const auto r = QMessageBox::question(this, QString::fromUtf8("Sprite compartilhado"),
            QString::fromUtf8("Este PNG também é usado por:\n%1\n\nO quadro novo vale para todas. Continuar?").arg(others.join(QStringLiteral(", "))));
        if (r != QMessageBox::Yes) return;
    }
    const int w = sheet.width(), h = sheet.height();
    QImage out(w, h * 2, QImage::Format_Indexed8);
    out.setColorTable(sheet.colorTable());
    for (int y = 0; y < h; y++) {
        std::memcpy(out.scanLine(y), sheet.constScanLine(y), size_t(w));
        std::memcpy(out.scanLine(y + h), sheet.constScanLine(y), size_t(w));
    }
    pendingSprites[rel] = out;
    QString animMsg;
    {
        auto mit = entries.find(currentId);
        if (mit != entries.end() && mit->ofsInit) {
            const QString kd = mit->fanim.kind;
            if (kd == QLatin1String("single") || kd == QLatin1String("f0")) {
                mit->fanim.want2 = true;
                animMsg = QString::fromUtf8(" A animação (.frontAnimFrames) também passa a usar os 2 quadros.");
            } else if (kd != QLatin1String("two")) {
                animMsg = QString::fromUtf8(" A animação não foi alterada: %1").arg(mit->fanim.note);
            }
        }
    }
    pane[0].frame = 1;
    renderSprite(0);
    refreshDirtyUi();
    setStatus(QString::fromUtf8("Quadro 2 criado como cópia do quadro 1.") + animMsg + QString::fromUtf8(" Clique em Salvar Pokémon para gravar."));
}

// ---- icone da box ----
QVector<QRgb> PokemonPage::iconPalette(int idx) {
    return SpeciesData::loadPalette(projectDir + QStringLiteral("/graphics/pokemon/icon_palettes/pal%1.pal").arg(idx));
}

QImage PokemonPage::iconSheet(QString *err) {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd() || it->ico.png.isEmpty()) {
        if (err) *err = QString::fromUtf8("sem ícone");
        return QImage();
    }
    auto p = pendingSprites.constFind(it->ico.png);
    if (p != pendingSprites.constEnd()) return p.value();
    return SpeciesData::loadIndexed(projectDir + QLatin1Char('/') + it->ico.png, err);
}

void PokemonPage::syncIconUi() {
    if (!iconPalCombo) return;
    auto it = entries.constFind(currentId);
    QSignalBlocker blk(iconPalCombo);
    const bool ok = it != entries.constEnd() && it->ofsInit;
    const bool locked = ok && it->locked;
    iconPalCombo->setCurrentIndex(ok ? qBound(0, it->ico.pal, 5) : 0);
    iconPalCombo->setEnabled(ok && it->ico.palEditable && !locked);
    const bool hasPng = ok && !it->ico.png.isEmpty();
    iconImportBtn->setEnabled(hasPng && !locked);
    iconExportBtn->setEnabled(hasPng);
    iconEditBtn->setEnabled(hasPng && !locked);
    QString n = ok ? it->ico.note : QString();
    if (locked) n = QString::fromUtf8("Somente leitura: espécie bloqueada para edição.");
    iconNote->setText(n);
    iconNote->setVisible(!n.isEmpty());
    syncFollowerUi();
    syncFootprintUi();
    renderIcon();
}

void PokemonPage::renderIcon() {
    if (!iconView) return;
    iconPix[0] = iconPix[1] = QPixmap();
    auto it = entries.constFind(currentId);
    QString why;
    QImage sheet;
    if (it != entries.constEnd() && it->ofsInit && !it->ico.png.isEmpty()) sheet = iconSheet(&why);
    if (sheet.isNull() || sheet.format() != QImage::Format_Indexed8 || sheet.width() <= 0) {
        iconView->setPixmap(QPixmap());
        iconView->setText(why.isEmpty() ? QString::fromUtf8("—") : why);
        iconAnim->clear();
        return;
    }
    QVector<QRgb> pal = iconPalette(it->ico.pal);
    if (pal.isEmpty()) pal = sheet.colorTable();
    const int fw = sheet.width();
    const int fh = qMin(fw, sheet.height());
    const int frames = qBound(1, sheet.height() / qMax(1, fh), 2);
    const QColor bg(168, 200, 232);
    QImage fr[2];
    for (int f = 0; f < 2; f++) {
        fr[f] = QImage(fw, fh, QImage::Format_ARGB32);
        fr[f].fill(bg);
        const int sf = f < frames ? f : 0;
        for (int y = 0; y < fh; y++) {
            for (int x = 0; x < fw; x++) {
                const int idx = sheet.pixelIndex(x, y + sf * fh);
                if (idx == 0) continue;
                fr[f].setPixel(x, y, pal.value(idx, qRgb(255, 0, 255)));
            }
        }
        iconPix[f] = QPixmap::fromImage(fr[f].scaled(fw * 2, fh * 2, Qt::IgnoreAspectRatio, Qt::FastTransformation));
    }
    const int z = 3, gap = 6;
    QImage v(fw * z * 2 + gap, fh * z, QImage::Format_ARGB32);
    v.fill(Qt::transparent);
    QPainter p(&v);
    p.drawImage(QRect(0, 0, fw * z, fh * z), fr[0]);
    p.drawImage(QRect(fw * z + gap, 0, fw * z, fh * z), fr[1]);
    p.end();
    iconView->setText(QString());
    iconView->setPixmap(QPixmap::fromImage(v));
    iconAnim->setPixmap(iconPix[iconFrame & 1]);
    if (frames < 2) iconView->setToolTip(QString::fromUtf8("Este ícone só tem 1 quadro"));
}

void PokemonPage::importIcon() {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd() || it->ico.png.isEmpty() || it->locked) return;
    if (editorFor(it->ico.png)) {
        setStatus(QString::fromUtf8("Feche a aba do editor deste ícone antes de importar."), true);
        return;
    }
    const QString path = QFileDialog::getOpenFileName(this, QString::fromUtf8("Importar ícone (32×64 ou 32×32, PNG indexado)"),
                                                      QString(), QStringLiteral("PNG (*.png)"));
    if (path.isEmpty()) return;
    QString err;
    QImage img = SpeciesData::loadIndexed(path, &err);
    if (img.isNull() || img.format() != QImage::Format_Indexed8) {
        setStatus(QString::fromUtf8("Importar ícone: o PNG precisa ser indexado (paleta). %1").arg(err), true);
        return;
    }
    if (img.width() != 32 || (img.height() != 64 && img.height() != 32)) {
        setStatus(QString::fromUtf8("Importar ícone: tamanho %1×%2; precisa ser 32×64 (2 quadros) ou 32×32.").arg(img.width()).arg(img.height()), true);
        return;
    }
    if (SpeciesData::maxPixelIndex(img) > 15) {
        setStatus(QString::fromUtf8("Importar ícone: usa índice de cor acima de 15; ícones têm 16 cores."), true);
        return;
    }
    if (img.height() == 32) {
        QImage two(32, 64, QImage::Format_Indexed8);
        two.setColorTable(img.colorTable());
        for (int y = 0; y < 32; y++) {
            std::memcpy(two.scanLine(y), img.constScanLine(y), 32);
            std::memcpy(two.scanLine(y + 32), img.constScanLine(y), 32);
        }
        img = two;
    }
    pendingSprites[it->ico.png] = img;
    renderIcon();
    refreshDirtyUi();
    setStatus(QString::fromUtf8("Ícone importado. As cores vêm da paleta de ícone %1 pelos índices. Clique em Salvar Pokémon para gravar.").arg(it->ico.pal));
}

void PokemonPage::exportIcon() {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd() || it->ico.png.isEmpty()) return;
    QString err;
    const QImage sheet = iconSheet(&err);
    if (sheet.isNull()) { setStatus(QString::fromUtf8("Exportar ícone: %1").arg(err), true); return; }
    const QString path = QFileDialog::getSaveFileName(this, QString::fromUtf8("Exportar ícone"),
                                                      QFileInfo(it->ico.png).fileName(), QStringLiteral("PNG (*.png)"));
    if (path.isEmpty()) return;
    QVector<QRgb> pal = iconPalette(it->ico.pal);
    if (pal.isEmpty()) pal = sheet.colorTable();
    while (pal.size() < 16) pal << qRgb(0, 0, 0);
    if (!SpeciesData::writeIndexedPng(path, sheet, pal.mid(0, 16), &err)) { setStatus(QString::fromUtf8("Exportar ícone: %1").arg(err), true); return; }
    setStatus(QString::fromUtf8("Ícone exportado para %1").arg(path));
}

void PokemonPage::openIconEditor() {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd() || it->ico.png.isEmpty()) return;
    const QString rel = it->ico.png;
    if (SpriteEditorTab *ed = editorFor(rel)) {
        tabs->setCurrentWidget(ed);
        return;
    }
    QString err;
    const QImage sheet = iconSheet(&err);
    if (sheet.isNull()) { setStatus(QString::fromUtf8("Editar ícone: %1").arg(err), true); return; }
    if (SpeciesData::maxPixelIndex(sheet) > 15) {
        setStatus(QString::fromUtf8("Editar ícone: o PNG usa índice de cor acima de 15."), true);
        return;
    }
    QVector<QRgb> pal = iconPalette(it->ico.pal);
    if (pal.isEmpty()) pal = sheet.colorTable().mid(0, 16);
    while (pal.size() < 16) pal << qRgb(0, 0, 0);
    // paleta de icone e compartilhada: o editor recebe sem caminho de .pal, entao nao altera cores
    auto *ed = new SpriteEditorTab(projectDir, rel, sheet, pal, pal, QString(), QString());
    const QString title = QStringLiteral("%1 · %2").arg(it->name, QString::fromUtf8("ícone"));
    ed->setProperty("baseTitle", title);
    const int idx = tabs->addTab(ed, title);
    tabs->setCurrentIndex(idx);
    connect(ed, &SpriteEditorTab::modifiedChanged, this, [this, ed](bool m) {
        const int i = tabs->indexOf(ed);
        if (i >= 0) tabs->setTabText(i, ed->property("baseTitle").toString() + (m ? QStringLiteral(" ●") : QString()));
    });
    connect(ed, &SpriteEditorTab::saved, this, [this](const QString &r) {
        pendingSprites.remove(r);
        renderIcon();
        refreshDirtyUi();
        setStatus(QString::fromUtf8("Ícone salvo pelo editor: %1").arg(r));
    });
}

// ---- follower (sprite overworld) ----
QImage PokemonPage::fwSheet(QString *err) {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd() || it->fwPng.isEmpty()) {
        if (err) *err = QString::fromUtf8("sem follower");
        return QImage();
    }
    auto p = pendingSprites.constFind(it->fwPng);
    if (p != pendingSprites.constEnd()) return p.value();
    return SpeciesData::loadIndexed(projectDir + QLatin1Char('/') + it->fwPng, err);
}

void PokemonPage::syncFollowerUi() {
    if (!fwPreview) return;
    auto it = entries.find(currentId);
    const bool ok = it != entries.end() && it->ofsInit;
    QString note;
    if (ok) {
        if (!fwCache.contains(currentId)) {
            QString png, pn, ps, n;
            SpeciesData::loadFollowerInfo(projectDir, currentId, it->file, &png, &pn, &ps, &n);
            fwCache[currentId] = png + QLatin1Char('\t') + pn + QLatin1Char('\t') + ps;
            fwNotes[currentId] = n;
        }
        const QStringList parts = fwCache.value(currentId).split(QLatin1Char('\t'));
        it->fwPng = parts.value(0);
        it->fwPalN = parts.value(1);
        it->fwPalS = parts.value(2);
        note = fwNotes.value(currentId);
    }
    const bool locked = ok && it->locked;
    const bool has = ok && !it->fwPng.isEmpty();
    fwImportBtn->setEnabled(has && !locked);
    fwExportBtn->setEnabled(has);
    fwEditBtn->setEnabled(has && !locked);
    if (locked) note = QString::fromUtf8("Somente leitura: espécie bloqueada para edição.");
    fwNote->setText(note);
    fwNote->setVisible(!note.isEmpty());
    renderFollower();
}

void PokemonPage::renderFollower() {
    if (!fwPreview) return;
    auto *pv = static_cast<FollowerPreview *>(fwPreview);
    auto it = entries.constFind(currentId);
    QString why;
    QImage sheet;
    QVector<QRgb> pn, ps;
    if (it != entries.constEnd() && it->ofsInit && !it->fwPng.isEmpty()) {
        sheet = fwSheet(&why);
        if (!it->fwPalN.isEmpty()) pn = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + it->fwPalN);
        if (!it->fwPalS.isEmpty()) ps = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + it->fwPalS);
    }
    pv->setData(sheet, pn, ps, why);
}

void PokemonPage::importFollower() {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd() || it->fwPng.isEmpty() || it->locked) return;
    if (editorFor(it->fwPng)) {
        setStatus(QString::fromUtf8("Feche a aba do editor deste follower antes de importar."), true);
        return;
    }
    QString err;
    const QImage cur = fwSheet(&err);
    if (cur.isNull()) { setStatus(QString::fromUtf8("Importar follower: %1").arg(err), true); return; }
    const QString path = QFileDialog::getOpenFileName(this, QString::fromUtf8("Importar follower (PNG indexado %1×%2)").arg(cur.width()).arg(cur.height()),
                                                      QString(), QStringLiteral("PNG (*.png)"));
    if (path.isEmpty()) return;
    const QImage img = SpeciesData::loadIndexed(path, &err);
    if (img.isNull()) {
        setStatus(QString::fromUtf8("Importar follower: %1").arg(err), true);
        return;
    }
    if (img.size() != cur.size()) {
        setStatus(QString::fromUtf8("Importar follower: tamanho %1×%2; precisa ser %3×%4 (o tamanho do quadro é fixo no jogo).")
                      .arg(img.width()).arg(img.height()).arg(cur.width()).arg(cur.height()), true);
        return;
    }
    if (SpeciesData::maxPixelIndex(img) > 15) {
        setStatus(QString::fromUtf8("Importar follower: usa índice de cor acima de 15."), true);
        return;
    }
    pendingSprites[it->fwPng] = img;
    renderFollower();
    refreshDirtyUi();
    setStatus(QString::fromUtf8("Follower importado. As cores vêm de overworld_normal.pal pelos índices. Clique em Salvar Pokémon para gravar."));
}

void PokemonPage::exportFollower() {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd() || it->fwPng.isEmpty()) return;
    QString err;
    const QImage sheet = fwSheet(&err);
    if (sheet.isNull()) { setStatus(QString::fromUtf8("Exportar follower: %1").arg(err), true); return; }
    const QString path = QFileDialog::getSaveFileName(this, QString::fromUtf8("Exportar follower"),
                                                      QFileInfo(it->fwPng).fileName(), QStringLiteral("PNG (*.png)"));
    if (path.isEmpty()) return;
    QVector<QRgb> pal;
    if (!it->fwPalN.isEmpty()) pal = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + it->fwPalN);
    if (pal.isEmpty()) pal = sheet.colorTable();
    while (pal.size() < 16) pal << qRgb(0, 0, 0);
    if (!SpeciesData::writeIndexedPng(path, sheet, pal.mid(0, 16), &err)) { setStatus(QString::fromUtf8("Exportar follower: %1").arg(err), true); return; }
    setStatus(QString::fromUtf8("Follower exportado para %1").arg(path));
}

void PokemonPage::openFollowerEditor() {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd() || it->fwPng.isEmpty() || it->locked) return;
    const QString rel = it->fwPng;
    if (SpriteEditorTab *ed0 = editorFor(rel)) {
        tabs->setCurrentWidget(ed0);
        return;
    }
    QString err;
    const QImage sheet = fwSheet(&err);
    if (sheet.isNull()) { setStatus(QString::fromUtf8("Editar follower: %1").arg(err), true); return; }
    if (SpeciesData::maxPixelIndex(sheet) > 15) {
        setStatus(QString::fromUtf8("Editar follower: o PNG usa índice de cor acima de 15."), true);
        return;
    }
    QVector<QRgb> pn, ps;
    if (!it->fwPalN.isEmpty()) pn = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + it->fwPalN);
    if (!it->fwPalS.isEmpty()) ps = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + it->fwPalS);
    QVector<QRgb> pal = pn.isEmpty() ? sheet.colorTable().mid(0, 16) : pn;
    while (pal.size() < 16) pal << qRgb(0, 0, 0);
    // sem caminho de .pal: o editor so mexe nos pixels (as cores vem do overworld_normal.pal)
    auto *ed = new SpriteEditorTab(projectDir, rel, sheet, pal, pal, QString(), QString());
    ed->setZoom(sheet.height() <= 32 ? 6 : 3);
    // painel de previa ao lado das ferramentas
    bool live = false;
    if (auto *rl = qobject_cast<QBoxLayout *>(ed->layout())) {
        QLayout *ml = rl->count() > 1 ? rl->itemAt(1)->layout() : nullptr;
        if (auto *mid = qobject_cast<QBoxLayout *>(ml)) {
            auto *box = new QGroupBox(QString::fromUtf8("Prévia"));
            auto *bl = new QVBoxLayout(box);
            auto *pv = new FollowerPreview;
            bl->addWidget(pv);
            bl->addStretch(1);
            box->setMinimumWidth(230);
            mid->addWidget(box);
            pv->setData(ed->currentImage(), pn, ps, QString());
            QPointer<SpriteEditorTab> guard(ed);
            connect(ed, &SpriteEditorTab::imageEdited, pv, [pv, guard, pn, ps]() {
                if (guard) pv->setData(guard->currentImage(), pn, ps, QString());
            });
            live = true;
        }
    }
    const QString title = QStringLiteral("%1 · %2").arg(it->name, QStringLiteral("follower"));
    ed->setProperty("baseTitle", title);
    const int idx = tabs->addTab(ed, title);
    tabs->setTabToolTip(idx, rel);
    tabs->setCurrentIndex(idx);
    connect(ed, &SpriteEditorTab::modifiedChanged, this, [this, ed](bool m) {
        const int i = tabs->indexOf(ed);
        if (i >= 0) tabs->setTabText(i, ed->property("baseTitle").toString() + (m ? QStringLiteral(" ●") : QString()));
    });
    connect(ed, &SpriteEditorTab::saved, this, [this](const QString &r) {
        pendingSprites.remove(r);
        renderFollower();
        refreshDirtyUi();
        setStatus(QString::fromUtf8("Follower salvo pelo editor: %1").arg(r));
    });
    if (!live) setStatus(QString::fromUtf8("Prévia ao vivo indisponível nesta aba; use a prévia da página da espécie."), true);
}

// ---- pegada (footprint) ----
QImage PokemonPage::fpSheet(QString *err) {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd() || it->fpPng.isEmpty()) {
        if (err) *err = QString::fromUtf8("sem pegada");
        return QImage();
    }
    auto p = pendingSprites.constFind(it->fpPng);
    if (p != pendingSprites.constEnd()) return p.value();
    return SpeciesData::loadFootprint(projectDir + QLatin1Char('/') + it->fpPng, err);
}

void PokemonPage::syncFootprintUi() {
    if (!fpView) return;
    auto it = entries.find(currentId);
    const bool ok = it != entries.end() && it->ofsInit;
    QString note;
    if (ok) {
        if (!fpCache.contains(currentId)) {
            QString n;
            fpCache[currentId] = SpeciesData::loadFootprintPng(projectDir, currentId, it->file, &n);
            fpNotes[currentId] = n;
        }
        it->fpPng = fpCache.value(currentId);
        note = fpNotes.value(currentId);
    }
    const bool locked = ok && it->locked;
    const bool has = ok && !it->fpPng.isEmpty();
    fpImportBtn->setEnabled(has && !locked);
    fpExportBtn->setEnabled(has);
    fpEditBtn->setEnabled(has && !locked);
    if (locked) note = QString::fromUtf8("Somente leitura: espécie bloqueada para edição.");
    fpNote->setText(note);
    fpNote->setVisible(!note.isEmpty());
    renderFootprint();
}

void PokemonPage::renderFootprint() {
    if (!fpView) return;
    QString why;
    QImage sheet;
    auto it = entries.constFind(currentId);
    if (it != entries.constEnd() && it->ofsInit && !it->fpPng.isEmpty()) sheet = fpSheet(&why);
    if (sheet.isNull() || sheet.width() != 16 || sheet.height() != 16) {
        fpView->setPixmap(QPixmap());
        fpView->setText(why.isEmpty() ? QString::fromUtf8("—") : why);
        return;
    }
    QImage v(16, 16, QImage::Format_ARGB32);
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++)
            v.setPixel(x, y, sheet.pixelIndex(x, y) == 0 ? qRgb(236, 240, 244) : qRgb(40, 40, 48));
    fpView->setText(QString());
    fpView->setPixmap(QPixmap::fromImage(v.scaled(128, 128, Qt::IgnoreAspectRatio, Qt::FastTransformation)));
}

void PokemonPage::importFootprint() {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd() || it->fpPng.isEmpty() || it->locked) return;
    if (editorFor(it->fpPng)) {
        setStatus(QString::fromUtf8("Feche a aba do editor desta pegada antes de importar."), true);
        return;
    }
    const QString path = QFileDialog::getOpenFileName(this, QString::fromUtf8("Importar pegada (PNG 16×16, 2 cores)"),
                                                      QString(), QStringLiteral("PNG (*.png)"));
    if (path.isEmpty()) return;
    QString err;
    const QImage img = SpeciesData::loadFootprint(path, &err);
    if (img.isNull()) {
        setStatus(QString::fromUtf8("Importar pegada: %1").arg(err), true);
        return;
    }
    pendingSprites[it->fpPng] = img;
    renderFootprint();
    refreshDirtyUi();
    setStatus(QString::fromUtf8("Pegada importada (índice 1 = pé). Clique em Salvar Pokémon para gravar."));
}

void PokemonPage::exportFootprint() {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd() || it->fpPng.isEmpty()) return;
    QString err;
    const QImage sheet = fpSheet(&err);
    if (sheet.isNull()) { setStatus(QString::fromUtf8("Exportar pegada: %1").arg(err), true); return; }
    const QString path = QFileDialog::getSaveFileName(this, QString::fromUtf8("Exportar pegada"),
                                                      QFileInfo(it->fpPng).fileName(), QStringLiteral("PNG (*.png)"));
    if (path.isEmpty()) return;
    QVector<QRgb> pal = sheet.colorTable();
    while (pal.size() < 2) pal << qRgb(0, 0, 0);
    if (!SpeciesData::writeFootprintPng(path, sheet, pal, &err)) { setStatus(QString::fromUtf8("Exportar pegada: %1").arg(err), true); return; }
    setStatus(QString::fromUtf8("Pegada exportada para %1").arg(path));
}

void PokemonPage::openFootprintEditor() {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd() || it->fpPng.isEmpty() || it->locked) return;
    const QString rel = it->fpPng;
    if (SpriteEditorTab *ed = editorFor(rel)) {
        tabs->setCurrentWidget(ed);
        return;
    }
    QString err;
    QImage sheet = fpSheet(&err);
    if (sheet.isNull()) { setStatus(QString::fromUtf8("Editar pegada: %1").arg(err), true); return; }
    QVector<QRgb> pal = sheet.colorTable().mid(0, 2);
    while (pal.size() < 2) pal << qRgb(0, 0, 0);
    while (pal.size() < 16) pal << qRgb(128, 128, 128);
    sheet.setColorTable(pal);
    auto *ed = new SpriteEditorTab(projectDir, rel, sheet, pal, pal, QString(), QString());
    ed->setZoom(12);
    const QString title = QStringLiteral("%1 · %2").arg(it->name, QString::fromUtf8("pegada"));
    ed->setProperty("baseTitle", title);
    const int idx = tabs->addTab(ed, title);
    tabs->setTabToolTip(idx, rel);
    tabs->setCurrentIndex(idx);
    connect(ed, &SpriteEditorTab::modifiedChanged, this, [this, ed](bool m) {
        const int i = tabs->indexOf(ed);
        if (i >= 0) tabs->setTabText(i, ed->property("baseTitle").toString() + (m ? QStringLiteral(" ●") : QString()));
    });
    connect(ed, &SpriteEditorTab::saved, this, [this](const QString &r) {
        pendingSprites.remove(r);
        renderFootprint();
        refreshDirtyUi();
        setStatus(QString::fromUtf8("Pegada salva pelo editor: %1").arg(r));
    });
}

// ---- Pokedex ----
QString PokemonPage::dexBadChars(const QString &s) {
    if (!dexCharsetLoaded) {
        dexCharsetLoaded = true;
        dexCharset.clear();
        QFile f(projectDir + QStringLiteral("/charmap.txt"));
        if (f.open(QIODevice::ReadOnly)) {
            static const QRegularExpression re(QStringLiteral("^'(.+?)'\\s*="));
            const QStringList lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
            for (const QString &l : lines) {
                const QRegularExpressionMatch m = re.match(l);
                if (!m.hasMatch()) continue;
                const QString c = m.captured(1);
                if (c.size() == 1) dexCharset.insert(c.at(0));
                else if (c == QLatin1String("\\'")) dexCharset.insert(QLatin1Char('\''));
            }
        }
    }
    if (dexCharset.isEmpty()) return QString();   // sem charmap: nao verifica
    QString bad;
    int brace = 0;
    for (const QChar c : s) {
        if (c == QLatin1Char('{')) { brace++; continue; }
        if (c == QLatin1Char('}')) { if (brace > 0) brace--; continue; }
        if (brace > 0 || c == QLatin1Char('\n')) continue;
        if (!dexCharset.contains(c) && !bad.contains(c)) bad += c;
    }
    return bad;
}

void PokemonPage::updateDexInfo() {
    if (!dexInfo) return;
    const QStringList lines = dexDesc->toPlainText().split(QLatin1Char('\n'));
    int longest = 0;
    for (const QString &l : lines) longest = qMax(longest, int(l.size()));
    QStringList warn;
    if (lines.size() > 4) warn << QString::fromUtf8("a Pokédex costuma mostrar até 4 linhas");
    if (longest > 45) warn << QString::fromUtf8("linha com mais de 45 caracteres pode passar da borda");
    const QString bad = dexBadChars(dexCat->text() + dexDesc->toPlainText());
    if (!bad.isEmpty()) warn << QString::fromUtf8("a fonte do jogo não tem: %1").arg(bad);
    QString t = QString::fromUtf8("%1 linha(s) · maior: %2 caracteres").arg(lines.size()).arg(longest);
    if (!warn.isEmpty()) t += QString::fromUtf8("  ⚠ ") + warn.join(QStringLiteral("; "));
    dexInfo->setText(t);
    dexInfo->setStyleSheet(bad.isEmpty() ? QString() : QStringLiteral("color: #e06c6c;"));
}

void PokemonPage::syncDexUi() {
    if (!dexUnitsInit && dexUnits && !projectDir.isEmpty()) {
        dexUnitsInit = true;
        QString u = QSettings().value(QStringLiteral("pokemonPage/dexUnits")).toString();
        if (u.isEmpty()) {
            u = QStringLiteral("met");
            static const QRegularExpression unRe(QStringLiteral("^\\s*#\\s*define\\s+UNITS\\s+UNITS_IMPERIAL\\b"), QRegularExpression::MultilineOption);
            QDir cd(projectDir + QStringLiteral("/include/config"));
            const QStringList hs = cd.entryList(QStringList() << QStringLiteral("*.h"), QDir::Files);
            for (const QString &h : hs) {
                QFile f(cd.filePath(h));
                if (f.open(QIODevice::ReadOnly) && unRe.match(QString::fromUtf8(f.readAll())).hasMatch()) { u = QStringLiteral("imp"); break; }
            }
        }
        QSignalBlocker ub(dexUnits);
        const int ix = dexUnits->findData(u);
        dexUnits->setCurrentIndex(ix < 0 ? 0 : ix);
    }
    if (!dexCat) return;
    auto it = entries.constFind(currentId);
    const bool ok = it != entries.constEnd() && it->ofsInit;
    const bool locked = ok && it->locked;
    QSignalBlocker b1(dexCat), b2(dexH), b3(dexW), b4(dexDesc);
    dexCat->setText(ok ? it->pdx.category : QString());
    dexCat->setEnabled(ok && it->pdx.catEd && !locked);
    // altura: syncDexNumbers()
    dexH->setEnabled(ok && it->pdx.hEd && !locked);
    // peso: syncDexNumbers()
    dexW->setEnabled(ok && it->pdx.wEd && !locked);
    const QString d = ok ? it->pdx.desc : QString();
    if (dexDesc->toPlainText() != d) dexDesc->setPlainText(d);
    dexDesc->setReadOnly(!(ok && it->pdx.descEd && !locked));
    QString n = ok ? it->pdx.note : QString();
    if (locked) n = QString::fromUtf8("Somente leitura: espécie bloqueada para edição.");
    dexNote->setText(n);
    dexNote->setVisible(!n.isEmpty());
    syncDexNumbers();
    updateDexInfo();
}

// ---- unidades da Pokedex ----
bool PokemonPage::dexImperial() const {
    return dexUnits && dexUnits->currentData().toString() == QLatin1String("imp");
}

void PokemonPage::syncDexNumbers() {
    if (!dexH || !dexW) return;
    const bool imp = dexImperial();
    auto it = entries.constFind(currentId);
    const bool ok = it != entries.constEnd() && it->ofsInit;
    const int hdm = ok ? it->pdx.height : 0;
    const int whg = ok ? it->pdx.weight : 0;
    QSignalBlocker b1(dexH), b2(dexW);
    dexHLabel->setText(imp ? QString::fromUtf8("Altura (pol)") : QString::fromUtf8("Altura (m)"));
    dexWLabel->setText(imp ? QString::fromUtf8("Peso (lb)") : QString::fromUtf8("Peso (kg)"));
    if (imp) {
        dexH->setRange(0.0, 6553.5 * 39.3701);
        dexH->setSingleStep(3.93701);
        dexH->setValue(hdm * 3.93701);
        dexW->setRange(0.0, 6553.5 * 2.20462);
        dexW->setSingleStep(0.220462);
        dexW->setValue(whg * 0.220462);
    } else {
        dexH->setRange(0.0, 6553.5);
        dexH->setSingleStep(0.1);
        dexH->setValue(hdm / 10.0);
        dexW->setRange(0.0, 6553.5);
        dexW->setSingleStep(0.1);
        dexW->setValue(whg / 10.0);
    }
    const QLocale loc;
    const double inches = hdm * 3.93701;
    int ft = int(inches / 12.0);
    int in = qRound(inches - ft * 12.0);
    if (in == 12) { ft++; in = 0; }
    const QString ftin = QString::fromUtf8("%1′%2″").arg(ft).arg(in, 2, 10, QLatin1Char('0'));
    if (imp) {
        dexHAlt->setText(QStringLiteral("= ") + ftin + QString::fromUtf8(" · ") + loc.toString(hdm / 10.0, 'f', 1) + QStringLiteral(" m"));
        dexWAlt->setText(QStringLiteral("= ") + loc.toString(whg / 10.0, 'f', 1) + QStringLiteral(" kg"));
    } else {
        dexHAlt->setText(QString::fromUtf8("≈ ") + ftin);
        dexWAlt->setText(QString::fromUtf8("≈ ") + loc.toString(whg * 0.220462, 'f', 1) + QStringLiteral(" lb"));
    }
}

void PokemonPage::showSpecies(const QString &id) {
    auto it = entries.constFind(id);
    if (it == entries.constEnd()) return;
    const SpeciesInfo &e = it.value();
    {
        GenLock gl(genLock);
        currentId = id;
        titleLabel->setText(QStringLiteral("%1  [%2]").arg(id, e.file));
        nameEdit->setText(e.name);
        idLabel->setText(QString::fromUtf8("Índice (ID): %1   |   Pokédex nacional: %2   (somente leitura)")
                             .arg(e.index >= 0 ? QString::number(e.index) : QStringLiteral("?"),
                                  e.dex >= 0 ? QString::number(e.dex) : QStringLiteral("?")));
        for (int i = 0; i < 6; i++) setSpin(statSpin[i], e.stat[i], 255);
        setSpin(catchSpin, e.catchRate, 255);
        setSpin(expSpin, e.expYield, 65535);
        for (auto rf = roFields.constBegin(); rf != roFields.constEnd(); ++rf)
            rf.value()->setText(extraText(e, rf.key()));
        fillCx(e);
        for (auto ns = nxSpins.constBegin(); ns != nxSpins.constEnd(); ++ns)
            setSpin(ns.value(), e.nx.value(ns.key()), ns.key().startsWith(QLatin1String("evYield_")) ? 3 : 255);
        setTypeCombo(type1Combo, e.type1);
        rebuildEvoEditor(&e);
        rebuildFormEditor(id);
        rebuildDexEditor(id);
        rebuildLvlEditor(id);
        rebuildTmEditor(id);
        initSpeciesOfs(id);
        syncOfsUi();
        syncIconUi();
        syncDexUi();
        setTypeCombo(type2Combo, e.type2);
        type1Combo->setEnabled(e.typesEditable);
        type2Combo->setEnabled(e.typesEditable);
        for (int w = 0; w < 2; w++) {
            pane[w].frame = 0;
            pane[w].pal[0]->setChecked(true);
        }
        if (e.locked) setStatus(e.lockedReason, true);
        else statusLabel->clear();
    }
    updateTotal();
    renderSprite(0);
    renderSprite(1);
    refreshDirtyUi();
}

void PokemonPage::updateTotal() {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd()) {
        totalLabel->setText(QString::fromUtf8("—"));
        return;
    }
    bool all = true;
    int sum = 0;
    for (int i = 0; i < 6; i++) {
        if (!it->stat[i].editable) all = false;
        else sum += it->stat[i].value;
    }
    totalLabel->setText(all ? QString::number(sum) : QString::fromUtf8("—"));
}

// ===================== sprites =====================

QString PokemonPage::spritePath(int which) const {
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd()) return QString();
    return which == 0 ? it->frontPng : it->backPng;
}

QImage PokemonPage::currentSheet(int which, QString *err) {
    const QString rel = spritePath(which);
    if (rel.isEmpty()) {
        if (err) *err = QString::fromUtf8("sem sprite em src/data/graphics/pokemon.h");
        return QImage();
    }
    auto p = pendingSprites.constFind(rel);
    if (p != pendingSprites.constEnd()) return p.value();
    return SpeciesData::loadIndexed(projectDir + QLatin1Char('/') + rel, err);
}

QVector<QRgb> PokemonPage::currentPalette(int which, const QImage &sheet) {
    QVector<QRgb> pal;
    auto it = entries.constFind(currentId);
    if (it != entries.constEnd()) {
        const QString rel = pane[which].pal[1]->isChecked() ? it->palShiny : it->palNormal;
        if (!rel.isEmpty()) pal = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + rel);
    }
    if (pal.isEmpty()) pal = sheet.colorTable();
    return pal;
}

QStringList PokemonPage::spriteUsers(const QString &rel) const {
    QStringList out;
    for (auto it = entries.constBegin(); it != entries.constEnd(); ++it)
        if (it->id != currentId && (it->frontPng == rel || it->backPng == rel)) out << it->name;
    return out;
}

void PokemonPage::renderSprite(int which) {
    if (which == 0) QTimer::singleShot(0, this, [this]() { updateAddFrameBtn(); });
    if (which == 1) QTimer::singleShot(0, this, [this]() { renderBattlePreview(); renderIcon(); });
    SpritePane &p = pane[which];
    p.frames = 1;
    p.cellW = 0;
    auto off = [&](const QString &msg) {
        p.label->setPixmap(QPixmap());
        p.label->setText(msg);
        p.info->clear();
        p.prev->setEnabled(false);
        p.next->setEnabled(false);
        p.importBtn->setEnabled(false);
        p.exportFrame->setEnabled(false);
        p.exportSheet->setVisible(false);
        p.edit->setEnabled(false);
    };
    if (currentId.isEmpty()) {
        off(QString());
        return;
    }
    const QString rel = spritePath(which);
    if (rel.isEmpty()) {
        off(QString::fromUtf8("(sem sprite em src/data/graphics/pokemon.h)"));
        return;
    }
    QString err;
    const QImage sheet = currentSheet(which, &err);
    if (sheet.isNull()) {
        off(QString::fromUtf8("(%1)").arg(err));
        return;
    }
    const int fw = qMax(1, sheet.width());
    const int n = qMax(1, sheet.height() / fw);
    const int zoom = n > 1 ? 2 : 3;
    p.frames = n;
    p.cellW = fw * zoom;
    p.frame = qBound(0, p.frame, n - 1);
    p.label->setText(QString());
    p.label->setPixmap(SpeciesData::renderFrames(sheet, currentPalette(which, sheet), zoom, p.frame, kFrameGap));
    p.label->setToolTip(rel);
    const bool pend = pendingSprites.contains(rel);
    p.info->setText(QString::fromUtf8("Quadro %1/%2  ·  %3x%4%5")
                        .arg(p.frame + 1).arg(n).arg(sheet.width()).arg(sheet.height())
                        .arg(pend ? QString::fromUtf8("  (alterado, não salvo)") : QString()));
    p.prev->setEnabled(p.frame > 0);
    p.next->setEnabled(p.frame < n - 1);
    p.importBtn->setEnabled(true);
    p.exportFrame->setEnabled(true);
    p.exportSheet->setVisible(n > 1);
    p.exportSheet->setEnabled(true);
    p.edit->setEnabled(true);
}

void PokemonPage::stepFrame(int which, int delta) {
    SpritePane &p = pane[which];
    p.frame = qBound(0, p.frame + delta, qMax(0, p.frames - 1));
    renderSprite(which);
}

void PokemonPage::importSprite(int which) {
    if (currentId.isEmpty()) return;
    SpritePane &p = pane[which];
    const QString rel = spritePath(which);
    if (rel.isEmpty()) {
        setStatus(QString::fromUtf8("Esta espécie não tem sprite registrado em pokemon.h."), true);
        return;
    }
    QString err;
    const QImage sheet = currentSheet(which, &err);
    if (sheet.isNull()) {
        setStatus(QString::fromUtf8("Importar: %1").arg(err), true);
        return;
    }
    const int fw = sheet.width();
    const int n = qMax(1, sheet.height() / fw);

    if (SpriteEditorTab *ed = editorFor(rel)) {
        tabs->setCurrentWidget(ed);
        setStatus(QString::fromUtf8("Este sprite está aberto numa aba do editor. Salve ou feche a aba antes de importar."), true);
        return;
    }
    const QString file = QFileDialog::getOpenFileName(this, QString::fromUtf8("Importar PNG indexado"), lastDir,
                                                      QStringLiteral("PNG (*.png)"));
    if (file.isEmpty()) return;
    lastDir = QFileInfo(file).absolutePath();

    const QImage in = SpeciesData::loadIndexed(file, &err);
    if (in.isNull()) {
        setStatus(QString::fromUtf8("Importar: %1. Nada foi importado.").arg(err), true);
        return;
    }
    const int mi = SpeciesData::maxPixelIndex(in);
    if (mi > 15) {
        setStatus(QString::fromUtf8("Importar: o PNG usa o índice de cor %1; o máximo é 15 (16 cores). Nada foi importado.").arg(mi), true);
        return;
    }

    QImage out = sheet;
    auto copyRect = [&](int sx, int sy, int dx, int dy) {
        for (int y = 0; y < fw; y++)
            std::memcpy(out.scanLine(dy + y) + dx, in.constScanLine(sy + y) + sx, static_cast<size_t>(fw));
    };
    const int iw = in.width(), ih = in.height();
    QString what;
    if (iw == fw && ih == fw) {
        copyRect(0, 0, 0, p.frame * fw);
        what = QString::fromUtf8("o quadro %1").arg(p.frame + 1);
    } else if (n > 1 && iw == fw && ih == fw * n) {
        for (int k = 0; k < n; k++) copyRect(0, k * fw, 0, k * fw);
        what = QString::fromUtf8("a folha inteira (%1 quadros)").arg(n);
    } else if (n > 1 && iw == fw * n && ih == fw) {
        for (int k = 0; k < n; k++) copyRect(k * fw, 0, 0, k * fw);
        what = QString::fromUtf8("a folha inteira (%1 quadros, convertida de lado a lado para empilhada)").arg(n);
    } else {
        QString ok = QStringLiteral("%1x%1").arg(fw);
        if (n > 1) ok += QStringLiteral(", %1x%2 ou %3x%1").arg(fw).arg(fw * n).arg(fw * n);
        setStatus(QString::fromUtf8("Importar: o PNG é %1x%2; tamanhos aceitos aqui: %3. Nada foi importado.").arg(iw).arg(ih).arg(ok), true);
        return;
    }

    const QStringList users = spriteUsers(rel);
    if (!users.isEmpty()) {
        const QMessageBox::StandardButton r = QMessageBox::question(
            this, QString::fromUtf8("Sprite compartilhado"),
            QString::fromUtf8("Este arquivo também é usado por: %1.\nImportar mesmo assim muda o sprite de todos eles.")
                .arg(users.join(QStringLiteral(", "))),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r != QMessageBox::Yes) return;
    }

    QString note;
    {
        const QVector<QRgb> pal = currentPalette(which, sheet);
        const QVector<QRgb> ct = in.colorTable();
        for (int i = 1; i <= mi && i < ct.size() && i < pal.size(); i++) {
            if ((ct.at(i) & 0xFFFFFFu) != (pal.at(i) & 0xFFFFFFu)) {
                note = QString::fromUtf8(" Aviso: as cores do PNG diferem da paleta %1; só os índices foram usados (importar .pal vem na etapa 2b).")
                           .arg(p.pal[1]->isChecked() ? 2 : 1);
                break;
            }
        }
    }
    pendingSprites[rel] = out;
    renderSprite(which);
    refreshDirtyUi();
    setStatus(QString::fromUtf8("Importado em %1. Clique em Salvar Pokémon para gravar.%2").arg(what, note));
}

void PokemonPage::exportSprite(int which, bool wholeSheet) {
    if (currentId.isEmpty()) return;
    QString err;
    const QImage sheet = currentSheet(which, &err);
    if (sheet.isNull()) {
        setStatus(QString::fromUtf8("Exportar: %1").arg(err), true);
        return;
    }
    SpritePane &p = pane[which];
    QImage part = sheet;
    QString suffix = which == 0 ? QStringLiteral("front") : QStringLiteral("back");
    if (wholeSheet) {
        suffix += QStringLiteral("_folha");
    } else {
        const int fw = sheet.width();
        const int n = qMax(1, sheet.height() / fw);
        const int f = qBound(0, p.frame, n - 1);
        part = sheet.copy(0, f * fw, fw, fw);
        if (n > 1) suffix += QStringLiteral("_frame%1").arg(f + 1);
    }
    const QString base = currentId.startsWith(QLatin1String("SPECIES_")) ? currentId.mid(8).toLower() : currentId.toLower();
    const QString def = QDir(lastDir).filePath(base + QLatin1Char('_') + suffix + QStringLiteral(".png"));
    QString file = QFileDialog::getSaveFileName(this, QString::fromUtf8("Exportar PNG indexado"), def, QStringLiteral("PNG (*.png)"));
    if (file.isEmpty()) return;
    if (!file.endsWith(QLatin1String(".png"), Qt::CaseInsensitive)) file += QStringLiteral(".png");
    lastDir = QFileInfo(file).absolutePath();
    if (!SpeciesData::writeIndexedPng(file, part, currentPalette(which, sheet), &err)) {
        logError(err);
        setStatus(QString::fromUtf8("Exportar: %1").arg(err), true);
        return;
    }
    setStatus(QString::fromUtf8("Exportado: %1").arg(file));
}

// ===================== salvar =====================

bool PokemonPage::isDirty() const {
    if (currentId.isEmpty()) return false;
    auto a = entries.constFind(currentId);
    auto b = saved.constFind(currentId);
    if (a == entries.constEnd() || b == saved.constEnd()) return false;
    if (!a.value().sameEditable(b.value())) return true;
    return pendingSprites.contains(a->frontPng) || pendingSprites.contains(a->backPng) || (!a->ico.png.isEmpty() && pendingSprites.contains(a->ico.png)) || (!a->fpPng.isEmpty() && pendingSprites.contains(a->fpPng)) || (!a->fwPng.isEmpty() && pendingSprites.contains(a->fwPng));
}

void PokemonPage::refreshDirtyUi() {
    undoTrack();
    if (!saveBtn || !isVisible()) return;
    const QString t = isDirty() ? QString::fromUtf8("💾 Salvar Pokémon  ●") : QString::fromUtf8("💾 Salvar Pokémon");
    if (saveBtn->text() != t) saveBtn->setText(t);
}

bool PokemonPage::saveCurrent() {
    if (currentId.isEmpty()) return true;
    auto it = entries.find(currentId);
    if (it == entries.end()) return true;
    if (!isDirty()) {
        setStatus(QString::fromUtf8("Nada para salvar em %1.").arg(currentId));
        return true;
    }
    QStringList done;
    auto sv = saved.constFind(currentId);
    const bool fieldsDirty = sv != saved.constEnd() && !it->sameEditable(sv.value());
    if (fieldsDirty && it->ofsInit && sv->ofsInit && !(sv->bofs == it->bofs)) {
        QString oerr;
        if (!SpeciesData::savePicOfs(projectDir, currentId, it->file, sv->bofs, it->bofs, &oerr)) {
            logError(oerr);
            setStatus(oerr, true);
            return false;
        }
        saved[currentId].bofs = it->bofs;
        done << QString::fromUtf8("posição na batalha (backPicYOffset)");
    }
    if (fieldsDirty && it->ofsInit && sv->ofsInit && !(sv->fanim == it->fanim)) {
        QString aerr;
        if (!SpeciesData::saveFrontAnim(projectDir, currentId, it->file, sv->fanim, it->fanim, &aerr)) {
            logError(aerr);
            setStatus(aerr, true);
            return false;
        }
        saved[currentId].fanim = it->fanim;
        if (it->fanim.want2) done << QString::fromUtf8("animação de 2 quadros (.frontAnimFrames)");
    }
    if (fieldsDirty && it->ofsInit && sv->ofsInit && !(sv->ico == it->ico)) {
        QString ierr;
        if (!SpeciesData::saveIconPal(projectDir, currentId, it->file, sv->ico, it->ico, &ierr)) {
            logError(ierr);
            setStatus(ierr, true);
            return false;
        }
        saved[currentId].ico = it->ico;
        done << QString::fromUtf8("paleta do ícone (iconPalIndex)");
    }
    if (!it->fwPng.isEmpty() && pendingSprites.contains(it->fwPng)) {
        QString werr;
        const QImage wimg = pendingSprites.value(it->fwPng);
        QVector<QRgb> wp;
        if (!it->fwPalN.isEmpty()) wp = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + it->fwPalN);
        if (wp.isEmpty()) wp = wimg.colorTable();
        while (wp.size() < 16) wp << qRgb(0, 0, 0);
        const QString wfull = projectDir + QLatin1Char('/') + it->fwPng;
        QFile::remove(wfull + QStringLiteral(".prev"));
        QFile::copy(wfull, wfull + QStringLiteral(".prev"));
        if (!SpeciesData::writeIndexedPng(wfull, wimg, wp.mid(0, 16), &werr)) {
            logError(werr);
            setStatus(werr, true);
            return false;
        }
        pendingSprites.remove(it->fwPng);
        done << QString::fromUtf8("follower (%1)").arg(it->fwPng);
    }
    if (!it->fpPng.isEmpty() && pendingSprites.contains(it->fpPng)) {
        QString ferr;
        const QImage fimg = pendingSprites.value(it->fpPng);
        QVector<QRgb> fpal = fimg.colorTable();
        while (fpal.size() < 2) fpal << qRgb(0, 0, 0);
        const QString ffull = projectDir + QLatin1Char('/') + it->fpPng;
        QFile::remove(ffull + QStringLiteral(".prev"));
        QFile::copy(ffull, ffull + QStringLiteral(".prev"));
        if (!SpeciesData::writeFootprintPng(ffull, fimg, fpal, &ferr)) {
            logError(ferr);
            setStatus(ferr, true);
            return false;
        }
        pendingSprites.remove(it->fpPng);
        done << QString::fromUtf8("pegada (%1)").arg(it->fpPng);
    }
    if (!it->ico.png.isEmpty() && pendingSprites.contains(it->ico.png)) {
        QString ierr;
        const QImage img = pendingSprites.value(it->ico.png);
        QVector<QRgb> ip = iconPalette(it->ico.pal);
        if (ip.isEmpty()) ip = img.colorTable();
        while (ip.size() < 16) ip << qRgb(0, 0, 0);
        if (!SpeciesData::writeIndexedPng(projectDir + QLatin1Char('/') + it->ico.png, img, ip.mid(0, 16), &ierr)) {
            logError(ierr);
            setStatus(ierr, true);
            return false;
        }
        pendingSprites.remove(it->ico.png);
        done << QString::fromUtf8("ícone (%1)").arg(it->ico.png);
    }
    if (fieldsDirty && it->ofsInit && sv->ofsInit && !(sv->pdx == it->pdx)) {
        const QString bad = dexBadChars(it->pdx.category + it->pdx.desc);
        if (!bad.isEmpty()) {
            const QString m = QString::fromUtf8("Pokédex: a fonte do jogo não tem estes caracteres: %1 (veja charmap.txt). Nada foi gravado.").arg(bad);
            logError(m);
            setStatus(m, true);
            return false;
        }
        QString derr;
        if (!SpeciesData::saveDexText(projectDir, currentId, it->file, sv->pdx, it->pdx, &derr)) {
            logError(derr);
            setStatus(derr, true);
            return false;
        }
        saved[currentId].pdx = it->pdx;
        done << QString::fromUtf8("Pokédex (categoria/altura/peso/descrição)");
    }
    if (fieldsDirty && it->tmInit && sv->tm.name == it->tm.name && !(sv->tm == it->tm)) {
        QString terr;
        if (!SpeciesData::saveTmCustom(projectDir, it->tm.key, sv->tm.custom, it->tm.custom, &terr)) {
            logError(terr);
            setStatus(terr, true);
            return false;
        }
        const TmTable nt = it->tm;
        saved[currentId].tm = nt;
        propagateTm(nt);
        done << QString::fromUtf8("compatibilidade de TM/tutor (custom_editor.json; rode make para regenerar a lista)");
        rebuildTmEditor(currentId);
    }
    if (fieldsDirty && it->lvlInit && sv->lvl.name == it->lvl.name && !(sv->lvl == it->lvl)) {
        LvlTable nt = it->lvl;
        std::stable_sort(nt.moves.begin(), nt.moves.end(), [](const LvlMove &a, const LvlMove &b) { return a.level < b.level; });
        QString lerr;
        if (!SpeciesData::saveLevelTable(projectDir, sv->lvl, nt, &lerr)) {
            logError(lerr);
            setStatus(lerr, true);
            return false;
        }
        it->lvl = nt;
        saved[currentId].lvl = nt;
        propagateLvl(nt);
        done << QString::fromUtf8("golpes por nível (%1) em gen_9.h").arg(nt.name);
        rebuildLvlEditor(currentId);
    }
    if (fieldsDirty && sv->dexSym != it->dexSym) {
        const QString dconf = dexConflict(currentId);
        if (!dconf.isEmpty()) {
            logError(dconf);
            setStatus(dconf, true);
            return false;
        }
        QString derr;
        if (!SpeciesData::saveDexNum(projectDir, currentId, it->file, sv->dexSym, it->dexSym, &derr)) {
            logError(derr);
            setStatus(derr, true);
            return false;
        }
        done << QString::fromUtf8("Dex nacional (%1) em %2").arg(it->dexSym, it->file);
    }
    if (fieldsDirty) {
        QString err;
        if (!SpeciesData::save(projectDir, it.value(), &err)) {
            logError(err);
            setStatus(err, true);
            return false;
        }
        const bool formsChanged = it->ftabInit && sv != saved.constEnd() && !(it->ftab == sv->ftab);
        if (formsChanged) {
            QString ferr;
            if (!SpeciesData::saveFormTable(projectDir, sv->ftab, it->ftab, &ferr)) {
                logError(ferr);
                setStatus(ferr, true);
                return false;
            }
            done << QString::fromUtf8("formas em form_change_tables.h");
        }
        const FormTable savedForm = it->ftab;
        saved[currentId] = it.value();
        if (formsChanged) propagateForm(savedForm);
        done << QString::fromUtf8("stats/tipos em %1").arg(it->file);
    }
    for (int which = 0; which < 2; which++) {
        const QString rel = spritePath(which);
        auto pit = pendingSprites.constFind(rel);
        if (rel.isEmpty() || pit == pendingSprites.constEnd()) continue;
        QVector<QRgb> pal;
        if (!it->palNormal.isEmpty()) pal = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + it->palNormal);
        if (pal.isEmpty()) pal = pit.value().colorTable();
        const QString full = projectDir + QLatin1Char('/') + rel;
        QFile::remove(full + QStringLiteral(".prev"));
        QFile::copy(full, full + QStringLiteral(".prev"));
        QString err;
        if (!SpeciesData::writeIndexedPng(full, pit.value(), pal, &err)) {
            logError(err);
            setStatus(QString::fromUtf8("%1: %2%3").arg(rel, err,
                          done.isEmpty() ? QString() : QString::fromUtf8(" (já salvo: %1)").arg(done.join(QStringLiteral(", ")))), true);
            return false;
        }
        const QStringList users = spriteUsers(rel);
        done << QString::fromUtf8("%1 (%2)%3").arg(which == 0 ? QStringLiteral("sprite de frente") : QStringLiteral("sprite de costas"), rel,
                    users.isEmpty() ? QString() : QString::fromUtf8(", também usado por %1").arg(users.join(QStringLiteral(", "))));
        pendingSprites.remove(rel);
    }
    renderSprite(0);
    renderSprite(1);
    refreshDirtyUi();
    const QString m = QString::fromUtf8("%1 salvo: %2. Cópias anteriores ficaram como .prev.").arg(currentId, done.join(QStringLiteral("; ")));
    logInfo(m);
    setStatus(m);
    return true;
}

bool PokemonPage::confirmLeave() {
    if (currentId.isEmpty() || !isDirty()) return true;
    QMessageBox box(this);
    box.setIcon(QMessageBox::Question);
    box.setWindowTitle(QString::fromUtf8("Alterações não salvas"));
    box.setText(QString::fromUtf8("%1 tem alterações não salvas.").arg(currentId));
    QPushButton *bSave = box.addButton(QString::fromUtf8("Salvar"), QMessageBox::AcceptRole);
    QPushButton *bDiscard = box.addButton(QString::fromUtf8("Não salvar"), QMessageBox::DestructiveRole);
    box.addButton(QString::fromUtf8("Cancelar"), QMessageBox::RejectRole);
    box.setDefaultButton(bSave);
    box.exec();
    if (box.clickedButton() == bSave) return saveCurrent();
    if (box.clickedButton() == bDiscard) {
        const QString id = currentId;
        auto it = entries.constFind(id);
        if (it != entries.constEnd()) {
            pendingSprites.remove(it->frontPng);
            pendingSprites.remove(it->backPng);
            pendingSprites.remove(it->fwPng);
            pendingSprites.remove(it->fpPng);
            pendingSprites.remove(it->ico.png);
        }
        entries[id] = saved.value(id);
        showSpecies(id);
        return true;
    }
    return false;
}

// ===================== editor (abas) =====================

SpriteEditorTab *PokemonPage::editorFor(const QString &rel) const {
    for (int i = 1; i < tabs->count(); i++) {
        auto *ed = qobject_cast<SpriteEditorTab *>(tabs->widget(i));
        if (ed && ed->relPath() == rel) return ed;
    }
    return nullptr;
}

void PokemonPage::openEditor(int which) {
    if (currentId.isEmpty()) return;
    auto it = entries.constFind(currentId);
    if (it == entries.constEnd()) return;
    const QString rel = spritePath(which);
    if (rel.isEmpty()) return;
    if (SpriteEditorTab *ed = editorFor(rel)) {
        tabs->setCurrentWidget(ed);
        return;
    }
    QString err;
    const QImage sheet = currentSheet(which, &err);
    if (sheet.isNull()) {
        setStatus(QString::fromUtf8("Editar: %1").arg(err), true);
        return;
    }
    if (SpeciesData::maxPixelIndex(sheet) > 15) {
        setStatus(QString::fromUtf8("Editar: o PNG usa índice de cor acima de 15; o editor trabalha só com 16 cores."), true);
        return;
    }
    const QStringList users = spriteUsers(rel);
    if (!users.isEmpty()) {
        const QMessageBox::StandardButton r = QMessageBox::question(
            this, QString::fromUtf8("Sprite compartilhado"),
            QString::fromUtf8("Este arquivo também é usado por: %1.\nO que você salvar no editor muda o sprite de todos eles. Abrir mesmo assim?")
                .arg(users.join(QStringLiteral(", "))),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r != QMessageBox::Yes) return;
    }
    QVector<QRgb> filePal;
    if (!it->palNormal.isEmpty()) filePal = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + it->palNormal);
    if (filePal.isEmpty()) filePal = sheet.colorTable().mid(0, 16);
    const QVector<QRgb> viewPal = currentPalette(which, sheet);

    // qual .pal esta na tela (normal ou shiny): e esse que o editor de cor altera
    QString palRel;
    if (!it->palNormal.isEmpty()) {
        const QString shiny = it->palNormal.left(it->palNormal.lastIndexOf(QLatin1Char('/')) + 1) + QStringLiteral("shiny.pal");
        for (const QString &c : {QString(it->palNormal), shiny}) {
            if (SpriteEditorTab::paletteMatches(projectDir + QLatin1Char('/') + c, viewPal)) { palRel = c; break; }
        }
    }
    auto *ed = new SpriteEditorTab(projectDir, rel, sheet, viewPal, filePal, palRel, it->palNormal);
    const QString title = QStringLiteral("%1 · %2").arg(it->name, which == 0 ? QString::fromUtf8("frente") : QString::fromUtf8("costas"));
    ed->setProperty("baseTitle", title);
    const int idx = tabs->addTab(ed, title);
    tabs->setTabToolTip(idx, rel);
    tabs->setCurrentIndex(idx);
    connect(ed, &SpriteEditorTab::modifiedChanged, this, [this, ed](bool m) {
        const int i = tabs->indexOf(ed);
        if (i > 0) tabs->setTabText(i, ed->property("baseTitle").toString() + (m ? QStringLiteral(" *") : QString()));
    });
    connect(ed, &SpriteEditorTab::saved, this, [this](const QString &r) {
        pendingSprites.remove(r);
        for (int i = 1; i < tabs->count(); i++) // outras abas que usam a mesma paleta
            if (auto *other = qobject_cast<SpriteEditorTab *>(tabs->widget(i))) other->reloadPalette();
        renderSprite(0);
        renderSprite(1);
        refreshDirtyUi();
        setStatus(QString::fromUtf8("Sprite salvo pelo editor: %1").arg(r));
    });
}
