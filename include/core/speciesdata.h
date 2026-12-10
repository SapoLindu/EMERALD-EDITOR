#pragma once
#ifndef SPECIESDATA_H
#define SPECIESDATA_H

#include <QList>
#include <QMap>
#include <QImage>
#include <QPixmap>
#include <QVector>
#include <QString>
#include <QStringList>

// Um campo numerico de species_info. editable = numero simples em exatamente uma linha do bloco.
struct SpeciesField {
    int value = 0;
    bool editable = false;
    QString text; // texto original do .h (mostra a expressao quando o campo fica travado)
};

// Um campo de lista/texto de species_info (etapa 2c): growthRate, eggGroup1/2, genderRatio
struct SpeciesChoice {
    QString value;
    bool editable = false;
};

// Etapa 3a: evolucoes (.evolutions = EVOLUTION({...}, ...))
struct EvoCondition {
    QString type;      // IF_TIME
    QStringList args;  // TIME_NIGHT
};

struct EvoEntry {
    QString method;    // EVO_LEVEL
    QString param;     // 16, ITEM_FIRE_STONE, 0
    QString species;   // SPECIES_IVYSAUR
    QList<EvoCondition> conds;
    QString guard;
    QStringList pre;   // linhas #if/#else/#endif cruas logo antes desta entrada (etapa 3b)     // condicao do #if em volta ("" = sempre)
};

// etapa 3b: comparacao (guard e so texto de exibicao, fica de fora)
inline bool operator==(const EvoCondition &a, const EvoCondition &b) { return a.type == b.type && a.args == b.args; }
inline bool operator==(const EvoEntry &a, const EvoEntry &b) {
    return a.method == b.method && a.param == b.param && a.species == b.species && a.conds == b.conds && a.pre == b.pre;
}

// etapa 3c-2: tabelas de mudanca de forma (declaradas antes de SpeciesInfo)
struct FormEntry {
    QString method;     // FORM_CHANGE_BATTLE_GIGANTAMAX
    QString species;    // SPECIES_VENUSAUR_GMAX
    QStringList params; // param1..param4, so os escritos
    QString guard;      // #if em volta (texto de exibicao)
    QStringList pre;    // linhas #if/#else/#endif cruas logo antes desta entrada
    QString comment;    // comentario // no fim da linha
};
struct FormTable {
    QString name;              // sVenusaurFormChangeTable
    QList<FormEntry> entries;  // sem o terminador
    QString note;              // "" = lida; senao o motivo
    QString raw;               // texto bruto da tabela
    QString lockNote;          // "" = editavel; senao o motivo de ficar so de leitura
    QStringList tail;          // diretivas entre a ultima entrada e o terminador
    QStringList postTail;      // diretivas depois do terminador
    QString termComment;       // comentario na linha do terminador
};
inline bool operator==(const FormEntry &a, const FormEntry &b) {
    return a.method == b.method && a.species == b.species && a.params == b.params && a.pre == b.pre && a.comment == b.comment;
}
inline bool operator==(const FormTable &a, const FormTable &b) {
    return a.name == b.name && a.entries == b.entries && a.tail == b.tail && a.postTail == b.postTail && a.termComment == b.termComment;
}

// etapa 4c: golpes por nivel
struct LvlMove {
    int level = 0;
    QString move;
};
inline bool operator==(const LvlMove &a, const LvlMove &b) { return a.level == b.level && a.move == b.move; }
struct LvlTable {
    QString name;          // sAlakazamLevelUpLearnset
    QList<LvlMove> moves;  // sem o LEVEL_UP_END
    QString lockNote;      // "" = editavel; senao o motivo
};
inline bool operator==(const LvlTable &a, const LvlTable &b) { return a.name == b.name && a.moves == b.moves; }

// etapa 4d: compatibilidade de TM/Tutor
struct TmTable {
    QString name;          // sAlakazamTeachableLearnset
    QString key;           // ALAKAZAM (chave no JSON)
    QStringList current;   // lista atual em teachable_learnsets.h (somente leitura)
    QStringList custom;    // golpes extras do editor (custom_editor.json)
    QString lockNote;      // "" = editavel; senao o motivo
    QString note;          // aviso informativo
};
inline bool operator==(const TmTable &a, const TmTable &b) { return a.name == b.name && a.custom == b.custom; }

// posicao na batalha: .backPicYOffset
struct PicOfs {
    int value = 0;
    bool editable = false;
    int branch = -1;   // -1 = numero simples; 0 = ramo GBA (antes do ':'); 1 = ramo normal
    QString text;      // expressao original
    QString note;      // aviso ou motivo do bloqueio
};
inline bool operator==(const PicOfs &a, const PicOfs &b) { return a.value == b.value && a.editable == b.editable && a.branch == b.branch; }

// animacao de quadros do sprite de frente (.frontAnimFrames)
struct FrontAnim {
    QString kind;        // single = sAnims_SingleFramePlaceHolder; f0 = ANIM_FRAMES so com quadro 0; two = ja usa quadro 1; other
    bool want2 = false;  // pendente: passar a usar os 2 quadros
    QString note;
};
inline bool operator==(const FrontAnim &a, const FrontAnim &b) { return a.kind == b.kind && a.want2 == b.want2; }

// icone da box (.iconSprite / .iconPalIndex)
struct IconInfo {
    QString png;              // PNG relativo a raiz ("" = nao achado)
    int pal = 0;              // iconPalIndex (0-5)
    bool palEditable = false;
    int branch = -1;          // -1 = numero simples; 0/1 = ramo do ternario P_GBA_STYLE_SPECIES_ICONS
    QString note;
};
inline bool operator==(const IconInfo &a, const IconInfo &b) { return a.png == b.png && a.pal == b.pal && a.palEditable == b.palEditable; }

// Pokedex: categoryName, height, weight, description
struct DexText {
    QString category; bool catEd = false;
    int height = 0;   bool hEd = false;    // decimetros
    int weight = 0;   bool wEd = false;    // hectogramas
    QString desc;     bool descEd = false; // linhas separadas por '\n'
    QString note;
};
inline bool operator==(const DexText &a, const DexText &b) {
    return a.category == b.category && a.height == b.height && a.weight == b.weight && a.desc == b.desc
        && a.catEd == b.catEd && a.hEd == b.hEd && a.wEd == b.wEd && a.descEd == b.descEd;
}

struct SpeciesInfo {
    enum { HP, ATK, DEF, SPE, SPA, SPD, NSTATS }; // mesma ordem do .h
    QString id;    // SPECIES_BULBASAUR
    QString file;  // relativo a raiz do projeto
    QString name;
    int index = -1; // valor no enum Species (somente leitura)
    int dex = -1;   // posicao em NationalDexOrder
    QString dexSym;
    LvlTable lvl;            // etapa 4c: copia editavel dos golpes por nivel
    bool lvlInit = false;
    TmTable tm;              // etapa 4d: compatibilidade de TM/Tutor
    bool tmInit = false;
    PicOfs bofs; bool ofsInit = false; FrontAnim fanim; IconInfo ico; QString fpPng; QString fwPng, fwPalN, fwPalS; DexText pdx; // posicao na batalha (.backPicYOffset)  // etapa 4a: constante NATIONAL_DEX_* de .natDexNum (editavel)
    SpeciesField stat[NSTATS];
    SpeciesField catchRate;
    SpeciesField expYield;
    QList<EvoEntry> evos;  // etapa 3a: caixas de evolucao
    QString evoNote;       // "" = bloco lido com sucesso; senao o motivo
    QString evoRaw;
    QStringList evoTail;        // linhas #if/#endif depois da ultima entrada (etapa 3b)
    bool evoTrailComma = false;
    FormTable ftab;            // etapa 3c-2: copia editavel da tabela de formas desta especie
    bool ftabInit = false; // havia virgula depois da ultima entrada        // texto bruto do bloco .evolutions
    QMap<QString, SpeciesField> nx; // numericos extras editaveis (etapa 2b): EVs, eggCycles, friendship
    QMap<QString, SpeciesChoice> cx; // etapa 2c: growthRate, eggGroup1/2, genderRatio
    QMap<QString, QString> extra; // valor bruto (1a ocorrencia) dos campos so lidos
    QString type1, type2; // constantes TYPE_*; type2 = TYPE_NONE quando so ha um tipo
    bool typesEditable = false;
    bool locked = false;
    QString lockedReason;
    QString frontPng, backPng, palNormal, palShiny; // relativos a raiz do projeto ("" = nao achado)

    bool sameNx(const SpeciesInfo &o) const {
        for (auto it = nx.constBegin(); it != nx.constEnd(); ++it) {
            auto jt = o.nx.constFind(it.key());
            if (jt == o.nx.constEnd() || jt.value().value != it.value().value) return false;
        }
        return true;
    }

    bool sameCx(const SpeciesInfo &o) const {
        for (auto it = cx.constBegin(); it != cx.constEnd(); ++it) {
            auto jt = o.cx.constFind(it.key());
            if (jt == o.cx.constEnd() || jt.value().value != it.value().value) return false;
        }
        return true;
    }

    bool sameForm(const SpeciesInfo &o) const { return ftab == o.ftab; }
    bool sameEvo(const SpeciesInfo &o) const { return evos == o.evos && evoTail == o.evoTail; }
    bool sameEditable(const SpeciesInfo &o) const {
        for (int i = 0; i < NSTATS; i++)
            if (stat[i].value != o.stat[i].value) return false;
        return catchRate.value == o.catchRate.value && expYield.value == o.expYield.value
            && type1 == o.type1 && type2 == o.type2 && sameNx(o) && sameCx(o) && sameEvo(o) && sameForm(o) && dexSym == o.dexSym && lvl == o.lvl && tm == o.tm && bofs == o.bofs && fanim == o.fanim && ico == o.ico && pdx == o.pdx;
    }
};

// etapa 3c-1: tabelas de mudanca de forma (src/data/pokemon/form_change_tables.h)
struct FormEntryOld3c1 {
    QString method;     // FORM_CHANGE_BATTLE_GIGANTAMAX
    QString species;    // SPECIES_VENUSAUR_GMAX
    QStringList params; // param1..param4, so os escritos
    QString guard;      // #if em volta (texto de exibicao)
};
struct FormTableOld3c1 {
    QString name;              // sVenusaurFormChangeTable
    QList<FormEntry> entries;  // sem o terminador
    QString note;              // "" = lida; senao o motivo
    QString raw;               // texto bruto da tabela
};

namespace SpeciesData {
    // Le src/data/pokemon/species_info/gen_*_families.h (ordem do arquivo). Avisos vao para 'warnings'.
    QList<SpeciesInfo> loadAll(const QString &projectDir, QStringList *warnings);
    // TYPE_* de include/constants/pokemon.h, na ordem do enum (inclui TYPE_NONE)
    QStringList typeConstants(const QString &projectDir);
    // Constantes de um enum (ITEM_*, ABILITY_*) na ordem do arquivo, sem repetir
    QStringList enumConstants(const QString &projectDir, const QString &relFile, const QString &prefix);
    // etapa 3c-1: nome da tabela -> tabela (form_change_tables.h)
    QMap<QString, FormTable> loadFormTables(const QString &projectDir);
    // etapa 4a: Dex Nacional
    QMap<QString, int> natDexMap(const QString &projectDir); // NATIONAL_DEX_X -> numero
    // etapa 4b: Dex Regional de Hoenn (NATIONAL_DEX_X -> numero; somente leitura)
    QMap<QString, int> hoennDexMap(const QString &projectDir, bool *uncertain);
    bool saveDexNum(const QString &projectDir, const QString &id, const QString &file,
                    const QString &oldSym, const QString &newSym, QString *err);
    // etapa 4d: compatibilidade de TM/Tutor (porymoves_files/custom_editor.json)
    QStringList tmCandidates(const QString &projectDir);
    void loadTmTable(const QString &projectDir, const QString &id, const QString &file, TmTable *out);
    bool saveTmCustom(const QString &projectDir, const QString &key, const QStringList &oldC, const QStringList &newC, QString *err);
    // posicao na batalha (.backPicYOffset)
    void loadPicOfs(const QString &projectDir, const QString &id, const QString &file, PicOfs *out);
    bool savePicOfs(const QString &projectDir, const QString &id, const QString &file, const PicOfs &oldO, const PicOfs &newO, QString *err);
    // animacao de quadros do sprite de frente
    void loadFrontAnim(const QString &projectDir, const QString &id, const QString &file, FrontAnim *out);
    bool saveFrontAnim(const QString &projectDir, const QString &id, const QString &file, const FrontAnim &oldA, const FrontAnim &newA, QString *err);
    // icone da box
    void loadIconInfo(const QString &projectDir, const QString &id, const QString &file, IconInfo *out);
    bool saveIconPal(const QString &projectDir, const QString &id, const QString &file, const IconInfo &oldI, const IconInfo &newI, QString *err);
    // Pokedex
    void loadDexText(const QString &projectDir, const QString &id, const QString &file, DexText *out);
    bool saveDexText(const QString &projectDir, const QString &id, const QString &file, const DexText &oldD, const DexText &newD, QString *err);
    // etapa 4c: golpes por nivel (gen_9.h)
    void loadLevelTable(const QString &projectDir, const QString &id, const QString &file, LvlTable *out);
    bool saveLevelTable(const QString &projectDir, const LvlTable &oldT, const LvlTable &newT, QString *err);
    // etapa 3c-2: regrava o miolo de uma tabela em form_change_tables.h (confere que o arquivo ainda e igual a oldT)
    bool saveFormTable(const QString &projectDir, const FormTable &oldT, const FormTable &newT, QString *err);
    // etapa 3d-2: cria tabela de formas (e lista da familia) para uma especie que ainda nao tem
    // criar especie nova (copia de uma base)
    bool createSpecies(const QString &projectDir, const QString &baseId, const QString &baseFile,
                       const QString &newId, const QString &newName, const QString &destFile, QString *err);
    bool createFormTable(const QString &projectDir, const QString &baseId, const QString &baseFile,
                         const QString &destId, const QString &destFile, const QString &method,
                         const QStringList &params, bool forceTemp, QString *err);
    // Grava so os campos numericos editaveis e o .types do bloco dessa especie (troca so os digitos da linha)
    bool save(const QString &projectDir, const SpeciesInfo &e, QString *err);
    // PNG indexado + paleta JASC -> pixmap com xadrez de transparencia atras. cropTop: so o primeiro quadro (anim_front)
    QPixmap renderSprite(const QString &pngPath, const QString &palPath, int zoom, bool cropTop);
    // PNG indexado -> imagem Indexed8 cujos pixels sao os INDICES de cor. Erro se nao for indexado.
    QImage loadIndexed(const QString &path, QString *err);
    int maxPixelIndex(const QImage &idx);
    // .pal JASC -> 16 cores (vazio se nao conseguir ler)
    QVector<QRgb> loadPalette(const QString &palPath);
    // Todos os quadros (largura x largura) lado a lado sobre xadrez; 'selected' ganha moldura laranja
    QPixmap renderFrames(const QImage &idx, const QVector<QRgb> &pal16, int zoom, int selected, int gap);
    // Grava PNG indexado de 4 bits (indices 0..15) com a paleta embutida
    bool writeIndexedPng(const QString &path, const QImage &idx, const QVector<QRgb> &pal16, QString *err);
    bool writeFootprintPng(const QString &path, const QImage &idx, const QVector<QRgb> &pal, QString *err);
    QImage loadFootprint(const QString &path, QString *err);
    QString loadFootprintPng(const QString &projectDir, const QString &id, const QString &file, QString *note);
    bool loadFollowerInfo(const QString &projectDir, const QString &id, const QString &file,
                          QString *png, QString *palN, QString *palS, QString *note);
}

#endif // SPECIESDATA_H
