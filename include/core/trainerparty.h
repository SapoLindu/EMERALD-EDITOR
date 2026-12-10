#pragma once
#ifndef TRAINERPARTY_H
#define TRAINERPARTY_H

#include <QString>
#include <QSet>
#include <QStringList>
#include <QList>
#include <QMap>
#include <QPair>
#include <QPixmap>

struct PartyMon {
    QString nick;
    QString species;
    QString gender;
    QString item;
    QString level;
    QStringList moves;
    QString ability;
    QString nature;
    QString ball;
    QString happiness;
    QString shiny;
    QString dynamax;        // Dynamax Level
    QString gmax;           // Gigantamax
    QString tera;           // Tera Type
    QMap<QString, int> ivs; // chaves: HP Atk Def SpA SpD Spe
    QMap<QString, int> evs;
    QStringList extra;      // linhas nao reconhecidas (preservadas)
};

struct PartyBlock {
    QString difficulty = QStringLiteral("Normal");
    QList<QPair<QString, QString>> header;
    QList<PartyMon> mons;
    int startLine = 0;
    int endLine = 0;
    bool locked = false;   // comentario ou #if no meio do bloco: salvar bloqueado
    QStringList tail;      // linhas depois da ultima linha util (preservadas ao gravar)
    QString get(const QString &key) const;
};

struct TrainerEntry {
    QString id;
    QString file; // relativo a raiz do projeto, ex: src/data/trainers.party
    QMap<QString, PartyBlock> blocks; // por dificuldade
    const PartyBlock *mainBlock() const;
    QString name() const;
    QString className() const;
    QString pic() const;
};

namespace TrainerParty {
    // Le todos os src/data/*.party (menos battle_partners). Avisos vao para 'warnings'.
    QList<TrainerEntry> loadAll(const QString &projectDir, QStringList *warnings);
    // "Rocket Grunt M Frlg" -> "rocket_grunt_m_frlg"
    QString picFileName(const QString &picName);
    // Carrega o sprite com a paleta certa (indice 0 transparente). Se falhar, devolve pixmap nulo e preenche 'warning'.
    QPixmap loadPic(const QString &projectDir, const QString &picName, QString *warning,
                    bool keepBackground = false);
}

// Um trecho a inserir para criar uma classe nova (porta de find_class_hits do Python)
struct ClassHit {
    QString file;          // relativo ao projeto
    int line = 0;          // 0-based
    QStringList oldLines;  // bloco da classe de referencia (vazio no enum)
    QStringList newLines;  // o que sera inserido
    bool exists = false;   // ja existe no arquivo
    bool before = false;   // true = insere antes de 'line' (enum); false = depois do bloco
};

namespace TrainerParty {
    // Classes de gTrainerClasses (src/battle_main.c), no formato do .party: "Black Belt Frlg"
    QStringList classConstants(const QString &projectDir);
    // Nomes (sem .png) em graphics/trainers/<subdir>, ex: "front_pics" ou "back_pics"
    QStringList picFiles(const QString &projectDir, const QString &subdir);
    // "SUPER_POTION" -> "Super Potion" (igual ao .title() do Python)
    QString constTitle(const QString &name);
    // Porta de scan_consts com varias dicas de nome de arquivo (ordem do arquivo, sem repetir)
    QStringList scanConstants(const QString &projectDir, const QString &prefix, const QStringList &hints);
    const QStringList &statNames(); // HP Atk Def SpA SpD Spe
    PartyMon parseMonLines(const QStringList &lines);  // porta de parse_mon
    QStringList serializeMon(const PartyMon &m);       // porta de ser_mon
    QStringList trainerLines(const TrainerEntry &e);  // blocos do trainer como iriam para o .party (Normal, Easy, Hard)
    bool saveTrainer(const QString &projectDir, const TrainerEntry &e, QString *err); // grava so os blocos desse trainer
    // opponents.h: contagem, defines numericos, slots livres (porta de opp_defs / free_slots)
    struct OppInfo {
        bool ok = false;
        QString error;
        int count = 0;
        int maxCount = 0;
        QString cname;                 // TRAINERS_COUNT_EMERALD ou TRAINERS_COUNT
        QMap<QString, int> nums;       // defines numericos de opponents.h
        QMap<QString, QString> alias;  // define -> outro TRAINER_*
        QSet<QString> anyName;         // todo TRAINER_* que aparece em include/constants/opponents*.h
        QList<int> freeSlots;          // buracos abaixo de count
    };
    OppInfo readOpponents(const QString &projectDir);
    // porta de register_trainer_const: reaproveita slot livre, senao sobe o count (respeitando o MAX)
    bool registerTrainerConst(const QString &projectDir, const QString &tid, QString *info, QString *err);
    QString speciesConst(const QString &species);      // "Mr. Mime" -> SPECIES_MR_MIME
    QPixmap monFrontPic(const QString &projectDir, const QString &species); // porta de mon_png (nulo se nao achar)
    void clearCaches();
    // Opcoes de Starting Status (sem os usados nos .party; a pagina junta esses)
    QStringList startingStatuses(const QString &projectDir);
    // Itens com .battleUsage em src/data/items.h. Se nao achar, todos os ITEM_* e fallbackAll = true
    QStringList battleItems(const QString &projectDir, bool *fallbackAll);
    // Nome exibido da classe: vazio = nome em maiusculas; max 12; sem aspas/barra
    bool classDisplayName(const QString &name, const QString &disp, QString *out, QString *error);
    QList<ClassHit> findClassHits(const QString &projectDir, const QString &ref, const QString &name,
                                  const QString &disp, QString *newConst, QString *error);
    // Grava os trechos (com .bak). So grava se TODOS os arquivos baterem com a previa.
    bool applyClassHits(const QString &projectDir, const QList<ClassHit> &hits, const QString &newConst,
                        QStringList *log);
}

#endif // TRAINERPARTY_H
