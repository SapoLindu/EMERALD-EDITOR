#pragma once
#ifndef POKEMONPAGE_H
#define POKEMONPAGE_H

#include <QImage>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include "speciesdata.h"

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QStringListModel;
class QTabWidget;
class SpriteEditorTab;

#include <QTimer>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QSet>
class PokemonPage : public QWidget {
    Q_OBJECT
public:
    explicit PokemonPage(QWidget *parent = nullptr);
    // Carrega so se ainda nao carregou este projeto. Use Recarregar para reler os .h.
    void loadProject(const QString &projectDir);
    bool confirmLeave(); // Salvar / Não salvar / Cancelar se houver alteração; false = cancelar

signals:
    void backClicked();

private:
    struct SpritePane {
        QLabel *label = nullptr;
        QLabel *info = nullptr;
        QPushButton *prev = nullptr;
        QPushButton *next = nullptr;
        QPushButton *importBtn = nullptr;
        QPushButton *exportFrame = nullptr;
        QPushButton *exportSheet = nullptr;
        QPushButton *edit = nullptr;
        QRadioButton *pal[2] = {nullptr, nullptr};
        int frame = 0;   // quadro selecionado
        int frames = 1;  // quantos quadros a folha tem
        int cellW = 0;   // largura de um quadro na tela (px)
    };

    void rebuildAll();
    void fillTypeCombos();
    void refreshList();
    void showSpecies(const QString &id);
    void clearDetails();
    void updateTotal();
    bool isDirty() const;
    bool saveCurrent();
    void refreshDirtyUi();
    void setStatus(const QString &msg, bool warning = false);
    void setSpin(QSpinBox *sp, const SpeciesField &f, int maxv);

    // sprites: which 0 = frente, 1 = costas
    QString spritePath(int which) const;
    QImage currentSheet(int which, QString *err);
    QVector<QRgb> currentPalette(int which, const QImage &sheet);
    QStringList spriteUsers(const QString &rel) const;
    void renderSprite(int which);
    void stepFrame(int which, int delta);
    void importSprite(int which);
    void exportSprite(int which, bool wholeSheet);
    void openEditor(int which);
    SpriteEditorTab *editorFor(const QString &rel) const;

    QString projectDir;
    bool loaded = false;
    QMap<QString, SpeciesInfo> entries; // em edicao
    QMap<QString, SpeciesInfo> saved;   // como esta gravado
    QMap<QString, QImage> pendingSprites; // PNG (relativo) -> folha Indexed8 ainda nao gravada
    QStringList fileOrder;
    QString currentId;
    QString lastDir;
    QStringList typeConsts;
    int genLock = 0;
    // desfazer/refazer (Ctrl+Z / Ctrl+Y)
    struct UndoSnap { SpeciesInfo info; QImage front, back, icon; };
    QMap<QString, QList<UndoSnap>> undoStack, redoStack;
    QMap<QString, UndoSnap> undoLast;
    qint64 undoLastPush = 0;
    QString undoLastId;
    UndoSnap undoSnapNow() const;
    void undoTrack();
    void undoApply(bool redo);

    QPushButton *backBtn = nullptr;
    QPushButton *reloadBtn = nullptr;
    QPushButton *saveBtn = nullptr;
    QLabel *titleLabel = nullptr;
    QLabel *statusLabel = nullptr;
    QLabel *idLabel = nullptr;
    QLabel *totalLabel = nullptr;
    QLineEdit *searchEdit = nullptr;
    QLineEdit *nameEdit = nullptr;
    QComboBox *sortCombo = nullptr;
    QComboBox *type1Combo = nullptr;
    QComboBox *type2Combo = nullptr;
    QListWidget *list = nullptr;
    QSpinBox *statSpin[6] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    QSpinBox *catchSpin = nullptr;
    QSpinBox *expSpin = nullptr;
    QWidget *evoHost = nullptr; // etapa 3a: caixas de evolucao
    void rebuildEvoBoxes(const SpeciesInfo *e);
    void rebuildEvoEditor(const SpeciesInfo *e);
    // etapa 3c-1: tabela de formas (somente leitura)
    QWidget *formHost = nullptr;
    QMap<QString, FormTable> formTables;
    QMap<QString, QString> speciesForm; // SPECIES_X -> sXFormChangeTable
    bool formsLoaded = false;
    void ensureForms();
    void rebuildFormBoxes(const QString &id);
    void rebuildFormEditor(const QString &id); // etapa 3c-2: tabela de formas editavel
    void initSpeciesForm(const QString &id);
    void propagateForm(const FormTable &t);
    void rebuildDexEditor(const QString &id);        // etapa 4a: indice na Dex Nacional
    QString dexConflict(const QString &id) const;    // "" = sem conflito
    QWidget *dexHost = nullptr;
    void rebuildLvlEditor(const QString &id);   // etapa 4c: golpes por nivel
    void initSpeciesLvl(const QString &id);
    void propagateLvl(const LvlTable &t);
    QWidget *lvlHost = nullptr;
    void rebuildTmEditor(const QString &id);   // etapa 4d: compatibilidade de TM/Tutor
    void initSpeciesTm(const QString &id);
    void propagateTm(const TmTable &t);
    QWidget *tmHost = nullptr;
    // unidades da Pokedex (so exibicao)
    QComboBox *dexUnits = nullptr;
    QLabel *dexHLabel = nullptr;
    QLabel *dexWLabel = nullptr;
    QLabel *dexHAlt = nullptr;
    QLabel *dexWAlt = nullptr;
    bool dexUnitsInit = false;
    bool dexImperial() const;
    void syncDexNumbers();
    // Pokedex
    QLineEdit *dexCat = nullptr;
    QDoubleSpinBox *dexH = nullptr;
    QDoubleSpinBox *dexW = nullptr;
    QPlainTextEdit *dexDesc = nullptr;
    QLabel *dexInfo = nullptr;
    QLabel *dexNote = nullptr;
    QSet<QChar> dexCharset;
    bool dexCharsetLoaded = false;
    QString dexBadChars(const QString &s);
    void syncDexUi();
    void updateDexInfo();
    // icone da box
    QComboBox *iconPalCombo = nullptr;
    QLabel *iconNote = nullptr;
    QLabel *iconView = nullptr;
    QLabel *iconAnim = nullptr;
    QPushButton *iconImportBtn = nullptr;
    QPushButton *iconExportBtn = nullptr;
    QPushButton *iconEditBtn = nullptr;
    QTimer *iconTimer = nullptr;
    int iconFrame = 0;
    QPixmap iconPix[2];
    QImage iconSheet(QString *err);
    QVector<QRgb> iconPalette(int idx);
    void syncIconUi();
    void renderIcon();
    void importIcon();
    void exportIcon();
    void openIconEditor();
    // pegada (footprint 16x16, 1 bit)
    QLabel *fpView = nullptr;
    QLabel *fpNote = nullptr;
    QPushButton *fpImportBtn = nullptr;
    QPushButton *fpExportBtn = nullptr;
    QPushButton *fpEditBtn = nullptr;
    QMap<QString, QString> fpCache;
    QMap<QString, QString> fpNotes;
    QImage fpSheet(QString *err);
    void syncFootprintUi();
    void renderFootprint();
    void importFootprint();
    void exportFootprint();
    void openFootprintEditor();
    // follower (sprite overworld)
    QWidget *fwPreview = nullptr;
    QLabel *fwNote = nullptr;
    QPushButton *fwImportBtn = nullptr;
    QPushButton *fwExportBtn = nullptr;
    QPushButton *fwEditBtn = nullptr;
    QMap<QString, QString> fwCache; // id -> png \t palNormal \t palShiny
    QMap<QString, QString> fwNotes;
    QImage fwSheet(QString *err);
    void syncFollowerUi();
    void renderFollower();
    void importFollower();
    void exportFollower();
    void openFollowerEditor();
    // adicionar quadro ao sprite de frente (maximo 2)
    QPushButton *addFrameBtn = nullptr;
    void addFrontFrame();
    void updateAddFrameBtn();
    // posicao na batalha (.backPicYOffset)
    QSpinBox *ofsSpin = nullptr;
    QLabel *ofsNote = nullptr;
    QLabel *ofsView = nullptr;
    QComboBox *ofsEnv = nullptr;
    QMap<QString, QImage> ofsBgCache;
    int ofsZoom = 1;
    void initSpeciesOfs(const QString &id);
    void syncOfsUi();
    void renderBattlePreview();
    QImage battleBg(const QString &env);
    void createFormFor(const QString &baseId);
    void createSpecies();   // botao + Nova especie // etapa 3d-2: criar forma para especie sem tabela // etapa 3b: caixas editaveis
    QStringListModel *evoModel(const QString &file, const QString &prefix);
    QMap<QString, QStringListModel *> evoModels;
    QMap<QString, QLineEdit *> roFields; // campos so de leitura (etapa 2a)
    QMap<QString, QComboBox *> cxCombos; // combos editaveis (etapa 2c)
    QComboBox *genderMode = nullptr;
    QDoubleSpinBox *genderPct = nullptr;
    QLabel *genderInfo = nullptr;
    void fillCx(const SpeciesInfo &e);
    void fillListCombos();
    void genderFromUi();
    QMap<QString, QSpinBox *> nxSpins;   // numericos editaveis (etapa 2b)
    SpritePane pane[2];
    QTabWidget *tabs = nullptr;
};

#endif // POKEMONPAGE_H
