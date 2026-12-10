#pragma once
// Aba IA da pagina de Trainers (sem Q_OBJECT: nao precisa mexer no .pro)
#include <QtWidgets>
#include <functional>
#include "trainerparty.h"

class TrainerAiTab : public QWidget {
public:
    std::function<QString()> projectDirFn;
    std::function<QString()> trainerFn;                    // id do trainer atual
    std::function<QString()> difficultyFn;                 // "Normal", "Easy"...
    std::function<PartyBlock *(const QString &)> blockFn;  // bloco da dificuldade (ou nullptr)

    TrainerAiTab() {
        auto *root = new QVBoxLayout(this);
        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
        content = new QWidget;
        auto *v = new QVBoxLayout(content);
        hint = wrapLabel();
        v->addWidget(hint);
        auto *clear = new QPushButton(QString::fromUtf8("Limpar marcações"));
        v->addWidget(clear, 0, Qt::AlignLeft);
        v->addWidget(heading(QStringLiteral("Presets do jogo")));
        builtinLayout = new QVBoxLayout;
        v->addLayout(builtinLayout);
        v->addWidget(heading(QStringLiteral("Meus presets")));
        mineLayout = new QVBoxLayout;
        v->addLayout(mineLayout);
        v->addWidget(heading(QStringLiteral("Opções")));
        flagLayout = new QVBoxLayout;
        v->addLayout(flagLayout);
        v->addStretch();
        scroll->setWidget(content);
        root->addWidget(scroll, 1);
        saveBtn = new QPushButton(QString::fromUtf8("Salvar preset…"));
        saveBtn->setVisible(false);
        root->addWidget(saveBtn, 0, Qt::AlignLeft);

        connect(clear, &QPushButton::clicked, this, [this]() { setTokens(QStringList()); });
        connect(saveBtn, &QPushButton::clicked, this, [this]() { askAndSave(); });
        loadPresets();
        rebuildMine();
    }

    void refresh() {
        loadHeader();
        const QString key = trainerFn() + QLatin1Char('|') + difficultyFn();
        if (key != shownKey) {
            shownKey = key;
            touched = false;
        }
        update_();
    }

    // Salva a combinacao marcada com este nome (sobrescreve se ja existir)
    void savePreset(const QString &name) {
        const QStringList t = tokens();
        if (name.isEmpty() || t.isEmpty()) return;
        bool found = false;
        for (auto &p : mine) {
            if (p.first == name) { p.second = t; found = true; }
        }
        if (!found) mine.append(qMakePair(name, t));
        storePresets();
        rebuildMine();
        update_();
    }

private:
    struct Flag { QString name, value, comment; bool preset; };

    static QString norm(const QString &x) {
        QString s = x.trimmed().toUpper();
        s.replace(QLatin1Char(' '), QLatin1Char('_'));
        if (s.startsWith(QLatin1String("AI_FLAG_"))) s.remove(0, 8);
        return s;
    }

    static QLabel *wrapLabel(const QString &t = QString()) {
        auto *l = new QLabel(t);
        l->setWordWrap(true);
        l->setMinimumWidth(1); // deixa a janela encolher
        return l;
    }

    static QLabel *heading(const QString &t) {
        auto *l = new QLabel(QStringLiteral("<b>%1</b><hr>").arg(t));
        l->setMinimumWidth(1);
        l->setTextFormat(Qt::RichText);
        return l;
    }

    static void emptyLayout(QLayout *l) {
        while (QLayoutItem *it = l->takeAt(0)) {
            if (QWidget *w = it->widget()) {
                w->hide();
                w->deleteLater();
            }
            delete it;
        }
    }

    static QString explain(const QString &name) {
        static const QHash<QString, const char *> d = {
            {"CHECK_BAD_MOVE", "A IA evita golpes que vão falhar ou não fazer efeito na situação atual."},
            {"TRY_TO_FAINT", "A IA dá prioridade a nocautear o seu Pokémon quando consegue."},
            {"CHECK_VIABILITY", "A IA avalia o dano e o efeito dos golpes para escolher o melhor do momento."},
            {"FORCE_SETUP_FIRST_TURN", "No primeiro turno, prioriza golpes de preparação (aumentar atributos etc.) acima de tudo."},
            {"RISKY", "Joga de forma arriscada: prefere dano a precisão, usa explosões etc."},
            {"TRY_TO_2HKO", "Dá pontos a golpes que nocauteiam em um ou em dois acertos."},
            {"PREFER_BATON_PASS", "Prefere aumentar os próprios atributos e passá-los com Baton Pass."},
            {"DOUBLE_BATTLE", "Cuida do comportamento com o parceiro em batalha dupla. O jogo já liga sozinho nas duplas."},
            {"HP_AWARE", "Escolhe certos efeitos de golpe conforme o HP que resta dos dois lados."},
            {"POWERFUL_STATUS", "Prefere golpes que criam efeitos de campo ou de lado, mesmo podendo nocautear."},
            {"NEGATE_UNAWARE", "Desvantagem: a IA NÃO percebe efeitos que anulam outros (Wonder Room, Mold Breaker etc.)."},
            {"WILL_SUICIDE", "A IA aceita usar golpes que nocauteiam o próprio Pokémon (Explosion, Self-Destruct, Final Gambit)."},
            {"PREFER_STATUS_MOVES", "Dá pontos extras a golpes de status. Use junto com CHECK_BAD_MOVE."},
            {"STALL", "Enrola a batalha: prefere dano indireto, prender o alvo etc. (incompleta no jogo)."},
            {"SMART_SWITCHING", "Troca de Pokémon com bem mais critério. Já inclui SMART_MON_CHOICES."},
            {"ACE_POKEMON", "O último Pokémon do time é o principal: só entra quando não sobrar outro."},
            {"OMNISCIENT", "A IA conhece todos os seus golpes, habilidades e itens."},
            {"SMART_MON_CHOICES", "Escolhe melhor qual Pokémon mandar na troca e depois de um nocaute."},
            {"CONSERVATIVE", "Calcula o dano dos golpes sempre pelo valor mais baixo possível."},
            {"SEQUENCE_SWITCHING", "Manda os Pokémon na ordem do time e nunca troca no meio da batalha."},
            {"DOUBLE_ACE_POKEMON", "Os dois últimos Pokémon do time são os principais e só entram por último."},
            {"WEIGH_ABILITY_PREDICTION", "Tenta adivinhar a sua habilidade pela nota (aiRating) das possíveis."},
            {"PREFER_HIGHEST_DAMAGE_MOVE", "Dá pontos ao golpe de maior dano, ignorando precisão e efeitos."},
            {"PREDICT_SWITCH", "Tenta prever quando você vai trocar e quem vai entrar. Combina com OMNISCIENT."},
            {"PREDICT_INCOMING_MON", "Se prevê uma troca, escolhe o golpe contra quem vai entrar. Precisa de PREDICT_SWITCH."},
            {"PP_STALL_PREVENTION", "Lembra das suas trocas para um Pokémon imune ao golpe, para não gastar PP à toa."},
            {"PREDICT_MOVE", "Tenta prever o seu golpe. Combina com OMNISCIENT."},
            {"SMART_TERA", "Decide melhor quando terastalizar (o padrão é usar sempre que puder)."},
            {"ASSUME_STAB", "A IA conhece só os seus golpes do mesmo tipo do Pokémon (STAB)."},
            {"ASSUME_STATUS_MOVES", "Tem chance de saber alguns golpes sem dano, além de Fake Out e Super Fang."},
            {"ATTACKS_PARTNER", "Só em duplas: a IA pode atacar o próprio parceiro de propósito."},
            {"KNOW_OPPONENT_PARTY", "Sabe as espécies do seu time, mas não golpes, itens ou habilidades não vistos."},
            {"RANDOMIZE_SWITCHIN", "Sorteia entre os candidatos de troca igualmente bons, em vez de pegar o último."},
            {"RANDOMIZE_PARTY_INDICES", "Embaralha a ordem do time, inclusive o primeiro Pokémon."},
            {"ABILITY_OMNISCIENCE", "A IA sabe a habilidade do seu Pokémon."},
            {"ITEM_OMNISCIENCE", "A IA sabe o item do seu Pokémon."},
            {"MOVE_OMNISCIENCE", "A IA sabe os golpes do seu Pokémon."},
            {"DYNAMIC_FUNC", "Para batalhas especiais com função de IA própria, definida por script (setdynamicaifunc)."},
            {"ROAMING", "Uso interno do jogo para Pokémon errantes. Não é para trainers comuns."},
            {"SAFARI", "Uso interno do jogo na Safari Zone. Não é para trainers comuns."},
            {"FIRST_BATTLE", "Uso interno do jogo na primeira batalha. Não é para trainers comuns."},
            {"BASIC_TRAINER", "Trainer básico: não erra à toa, busca o nocaute e avalia os golpes."},
            {"SMART_TRAINER", "Trainer esperto: o básico, mais conhecer o seu time e trocar bem."},
            {"PREDICTION", "Tenta prever as suas trocas e os seus golpes."},
            {"ASSUMPTIONS", "Faz suposições sobre o seu time sem saber tudo."},
        };
        const char *s = d.value(name, nullptr);
        return s ? QString::fromUtf8(s) : QString();
    }

    // Opcoes simples que um preset do jogo contem (abre presets dentro de presets)
    QStringList expand(const QString &name, int depth = 0) const {
        static const QRegularExpression rx(QStringLiteral("AI_FLAG_(\\w+)"));
        QStringList out;
        for (const Flag &f : flags) {
            if (f.name != name || !f.preset || depth > 5) continue;
            QRegularExpressionMatchIterator it = rx.globalMatch(f.value);
            while (it.hasNext()) {
                const QString n = it.next().captured(1);
                const QStringList sub = expand(n, depth + 1);
                if (sub.isEmpty()) out << n;
                else out << sub;
            }
        }
        out.removeDuplicates();
        return out;
    }

    void loadHeader() {
        const QString path = projectDirFn() + QStringLiteral("/include/constants/battle_ai.h");
        const QString stamp = path + QFileInfo(path).lastModified().toString(Qt::ISODate);
        if (stamp == headerStamp) return;
        headerStamp = stamp;
        flags.clear();
        QFile file(path);
        if (file.open(QIODevice::ReadOnly)) {
            static const QRegularExpression rx(QStringLiteral("^\\s*#define\\s+AI_FLAG_(\\w+)\\s+(.+?)\\s*(?://\\s*(.*))?$"));
            static const QRegularExpression bit(QStringLiteral("^AI_FLAG\\(\\d+\\)$"));
            for (const QString &line : QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'))) {
                const QRegularExpressionMatch m = rx.match(line.trimmed());
                if (m.hasMatch())
                    flags.append({m.captured(1), m.captured(2), m.captured(3), !bit.match(m.captured(2)).hasMatch()});
            }
        }
        rebuildFlags();
        rebuildMine();
    }

    void rebuildFlags() {
        emptyLayout(builtinLayout);
        emptyLayout(flagLayout);
        checks.clear();
        notes.clear();
        for (const Flag &f : flags) {
            auto *box = new QWidget;
            auto *l = new QVBoxLayout(box);
            l->setContentsMargins(0, 0, 0, 4);
            l->setSpacing(0);
            auto *cb = new QCheckBox(f.name);
            QFont bold = cb->font();
            bold.setBold(true);
            cb->setFont(bold);
            cb->setMinimumWidth(1);
            l->addWidget(cb);
            QString text = explain(f.name);
            if (text.isEmpty()) text = f.comment.isEmpty() ? QString::fromUtf8("(sem descrição)") : f.comment;
            if (f.preset) text += QString::fromUtf8("\nContém: ") + expand(f.name).join(QStringLiteral(", "));
            auto *desc = wrapLabel(text);
            desc->setIndent(22);
            l->addWidget(desc);
            auto *note = wrapLabel();
            note->setIndent(22);
            note->setStyleSheet(QStringLiteral("color:#4a9;"));
            note->hide();
            l->addWidget(note);
            (f.preset ? builtinLayout : flagLayout)->addWidget(box);
            checks.insert(f.name, cb);
            notes.insert(f.name, note);
            const QString name = f.name;
            connect(cb, &QCheckBox::clicked, this, [this, name](bool on) {
                QStringList t = tokens();
                t.removeAll(name);
                if (on) t << name;
                setTokens(t);
            });
        }
    }

    void rebuildMine() {
        emptyLayout(mineLayout);
        useButtons.clear();
        if (mine.isEmpty())
            mineLayout->addWidget(wrapLabel(QString::fromUtf8("Nenhum ainda. Marque as opções e clique em Salvar preset, embaixo.")));
        for (int i = 0; i < mine.size(); i++) {
            auto *box = new QWidget;
            auto *l = new QVBoxLayout(box);
            l->setContentsMargins(0, 0, 0, 4);
            l->setSpacing(1);
            auto *row = new QHBoxLayout;
            auto *name = wrapLabel();
            name->setTextFormat(Qt::PlainText);
            name->setText(mine.at(i).first);
            QFont bold = name->font();
            bold.setBold(true);
            name->setFont(bold);
            row->addWidget(name, 1);
            auto *use = new QPushButton(QStringLiteral("Usar"));
            auto *del = new QPushButton(QStringLiteral("Excluir"));
            row->addWidget(use);
            row->addWidget(del);
            l->addLayout(row);
            auto *what = wrapLabel(QString::fromUtf8("Contém: ") + mine.at(i).second.join(QStringLiteral(", ")));
            what->setTextFormat(Qt::PlainText);
            l->addWidget(what);
            mineLayout->addWidget(box);
            useButtons << use;
            connect(use, &QPushButton::clicked, this, [this, i]() { setTokens(mine.at(i).second); });
            connect(del, &QPushButton::clicked, this, [this, i]() {
                if (QMessageBox::question(this, QStringLiteral("Excluir preset"),
                                          QStringLiteral("Excluir o preset \"%1\"?").arg(mine.at(i).first))
                    != QMessageBox::Yes)
                    return;
                mine.removeAt(i);
                storePresets();
                rebuildMine();
                update_();
            });
        }
    }

    static QString aiLine(const PartyBlock *b) {
        if (!b) return QString();
        for (const auto &kv : b->header) {
            if (kv.first.compare(QLatin1String("AI"), Qt::CaseInsensitive) == 0) return kv.second;
        }
        return QString();
    }

    QStringList tokens() const {
        QStringList t;
        for (const QString &x : aiLine(blockFn(difficultyFn())).split(QLatin1Char('/'))) {
            if (!x.trimmed().isEmpty()) t << norm(x);
        }
        t.removeDuplicates();
        return t;
    }

    // Grava as marcacoes no bloco em memoria
    void setTokens(const QStringList &t) {
        PartyBlock *b = blockFn(difficultyFn());
        if (!b) return;
        QStringList words;
        for (const QString &n : t) words << TrainerParty::constTitle(n);
        const QString value = words.join(QStringLiteral(" / "));
        int at = -1;
        for (int i = 0; i < b->header.size(); i++) {
            if (b->header.at(i).first.compare(QLatin1String("AI"), Qt::CaseInsensitive) == 0) at = i;
        }
        if (value.isEmpty()) {
            if (at >= 0) b->header.removeAt(at);
        } else if (at >= 0) {
            b->header[at].second = value;
        } else {
            b->header.append(qMakePair(QStringLiteral("AI"), value));
        }
        touched = true;
        update_();
    }

    static bool sameSet(QStringList a, QStringList b) {
        a.sort();
        b.sort();
        return a == b;
    }

    void update_() {
        PartyBlock *b = blockFn(difficultyFn());
        content->setEnabled(b != nullptr);
        const QStringList t = tokens();
        for (auto it = checks.constBegin(); it != checks.constEnd(); ++it) it.value()->setChecked(t.contains(it.key()));

        QHash<QString, QStringList> from;
        for (const QString &n : t) {
            for (const QString &inner : expand(n)) from[inner] << n;
        }
        for (auto it = notes.constBegin(); it != notes.constEnd(); ++it) {
            const QStringList by = from.value(it.key());
            it.value()->setText(QString::fromUtf8("já incluída pelo preset ") + by.join(QStringLiteral(", ")));
            it.value()->setVisible(!by.isEmpty());
        }

        QString text = b ? QString::fromUtf8("IA deste trainer nesta dificuldade. As mudanças ficam na memória até Recarregar.")
                         : QString::fromUtf8("Selecione um trainer com bloco nesta dificuldade.");
        if (b && t.isEmpty() && difficultyFn() != QLatin1String("Normal")) {
            const QString base = aiLine(blockFn(QStringLiteral("Normal")));
            if (!base.isEmpty()) text += QString::fromUtf8("\nVazio: usa a IA do Médio (%1).").arg(base);
        }
        QStringList unknown;
        for (const QString &n : t) {
            if (!checks.contains(n)) unknown << n;
        }
        if (!unknown.isEmpty())
            text += QString::fromUtf8("\nNão existem no battle_ai.h (mantidas): ") + unknown.join(QStringLiteral(", "));
        if (flags.isEmpty()) text += QString::fromUtf8("\nNão consegui ler include/constants/battle_ai.h.");
        hint->setText(text);

        bool known = t.size() == 1 && !expand(t.first()).isEmpty();
        for (int i = 0; i < mine.size(); i++) {
            const bool same = !t.isEmpty() && sameSet(t, mine.at(i).second);
            known = known || same;
            if (i < useButtons.size()) {
                useButtons.at(i)->setText(same ? QStringLiteral("Em uso") : QStringLiteral("Usar"));
                useButtons.at(i)->setEnabled(!same && b);
            }
        }
        saveBtn->setVisible(b && touched && !t.isEmpty() && !known);
    }

    void askAndSave() {
        bool ok = false;
        const QString name = QInputDialog::getText(this, QStringLiteral("Salvar preset"), QStringLiteral("Nome do preset:"),
                                                   QLineEdit::Normal, QString(), &ok).trimmed();
        if (!ok || name.isEmpty()) return;
        for (const auto &p : mine) {
            if (p.first == name
                && QMessageBox::question(this, QStringLiteral("Salvar preset"),
                                         QString::fromUtf8("Já existe \"%1\". Substituir?").arg(name)) != QMessageBox::Yes)
                return;
        }
        savePreset(name);
    }

    // Fica em ~/.config/pret/porymap_ai_presets.ini e vale para qualquer projeto
    static QString settingsApp() { return QStringLiteral("porymap_ai_presets"); }

    void loadPresets() {
        QSettings s(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("pret"), settingsApp());
        const int n = s.beginReadArray(QStringLiteral("presets"));
        for (int i = 0; i < n; i++) {
            s.setArrayIndex(i);
            mine.append(qMakePair(s.value(QStringLiteral("name")).toString(),
                                  s.value(QStringLiteral("flags")).toString().split(QLatin1Char(' '), Qt::SkipEmptyParts)));
        }
        s.endArray();
    }

    void storePresets() {
        QSettings s(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("pret"), settingsApp());
        s.remove(QStringLiteral("presets"));
        s.beginWriteArray(QStringLiteral("presets"));
        for (int i = 0; i < mine.size(); i++) {
            s.setArrayIndex(i);
            s.setValue(QStringLiteral("name"), mine.at(i).first);
            s.setValue(QStringLiteral("flags"), mine.at(i).second.join(QLatin1Char(' ')));
        }
        s.endArray();
    }

    QList<Flag> flags;
    QList<QPair<QString, QStringList>> mine;
    QHash<QString, QCheckBox *> checks;
    QHash<QString, QLabel *> notes;
    QList<QPushButton *> useButtons;
    QString headerStamp, shownKey;
    bool touched = false;
    QWidget *content = nullptr;
    QLabel *hint = nullptr;
    QVBoxLayout *builtinLayout = nullptr;
    QVBoxLayout *mineLayout = nullptr;
    QVBoxLayout *flagLayout = nullptr;
    QPushButton *saveBtn = nullptr;
};
