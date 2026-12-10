#pragma once
#ifndef TRAINERSPAGE_H
#define TRAINERSPAGE_H

#include <QWidget>
#include <QPersistentModelIndex>
#include <QString>
#include <QMap>
#include <QSet>
#include <QHash>
#include <QModelIndex>

#include "trainerparty.h"

class MapTree;
class MapListToolBar;
class FilterChildrenProxyModel;
class QStandardItemModel;
class QLabel;
class QComboBox;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QCheckBox;
class QToolButton;
class QButtonGroup;
class QTabWidget;
class QListWidget;
class QVBoxLayout;
class QStringListModel;
class QSlider;
class QAudioOutput;
class QIODevice;
class QSpinBox;

class TrainerAiTab;
class TrainerImageTab;

// Uma variacao: Pokemon completo que substitui o slot 'replaces' do time quando a condicao (var op value [E var2 op2 value2]) bate
struct VarMonEntry {
    bool enabled = true;
    int replaces = 0;
    QString var;
    QString op = QStringLiteral("==");
    int value = 0;
    QString var2;
    QString op2 = QStringLiteral("==");
    int value2 = 0;
    PartyMon mon;
};

class TrainersPage : public QWidget {
    Q_OBJECT
public:
    explicit TrainersPage(QWidget *parent = nullptr);
    // Carrega so se ainda nao carregou este projeto. Use o botao Recarregar para reler os .party.
    void loadProject(const QString &projectDir);
    bool confirmLeave(); // Salvar / Não salvar / Cancelar se houver alteração; false = cancelar

signals:
    void backClicked();

private:
    QWidget *buildGeneralTab();
    void rebuildList();
    void clearDetails();
    void onItemChosen(const QModelIndex &index);
    void showTrainer(const QString &id);
    void fillGeneral(const TrainerEntry &e);
    void showTeam();
    void updatePreview(const QString &picText, bool logWarning);
    QString selectedDifficulty() const;
    void onDiffToggled(int i, bool on); // clique no checkbox: cria (copia do Medio) ou remove o bloco da dificuldade
    void loadChoices();
    QWidget *buildTeamTab();
    void rebuildTeam();
    QList<PartyMon> *currentMons();
    void updatePasteAvailable();
    QWidget *buildMusicTab();
    void musicLoadFor(const QString &id);
    void musicReadFile();
    bool musicWriteFile(QString *err);
    void musicSetHeader(const QString &value);
    void musicSave(bool enc, bool quiet);
    QWidget *buildPhrasesTab();
    void phrasesLoad(const QString &id);
    void musicPlay(const QString &song);
    void musicStop();
    QString musicApproachSong(const QString &name);
    QString musicFindMidi(const QString &song);
    QWidget *buildIoTab();
    void importShowdown();
    void exportShowdown();
    void pasteMonAt(int at);
    QPixmap monPic(const QString &species);
    QWidget *buildNewClassBox();
    void fillItems();
    void previewNewClass();
    void applyNewClass();
    void setStatus(const QString &msg, bool warning = false);
    // aba Variacoes
    QWidget *buildVarsTab();
    void varsRefresh();
    bool varsEnsureLoaded();
    void varsLoadInfo();
    bool varsDirty(const QString &tid) const;
    QMap<QString, QList<VarMonEntry>> &varsWorkFor(const QString &tid);
    const QMap<QString, QList<VarMonEntry>> &varsViewFor(const QString &tid) const;
    VarMonEntry *varsEdit(int k);
    QString varsTitleFor(int k);
    QComboBox *varsMakeVarCombo(const QString &cur, bool allowNone);
    QWidget *varsBuildCard(int k, const QMap<QString, QStringList> &usage);
    void varsFillBody(QWidget *body, QLabel *title, int k, const QMap<QString, QStringList> &usage);
    void varsAdd();
    void varsSave();
    void varsCopySlot();
    void varsPasteSlot();
    void varsSlotUpdate(bool can);
    void varsSlotLabels();

    QString projectDir;
    bool loaded = false;
    QMap<QString, TrainerEntry> entries;
    QString currentId;
    QMap<QString, TrainerEntry> savedEntries; // copia do que esta gravado no disco
    int genLock = 0;                          // >0 enquanto a pagina preenche widgets (nao conta como edicao)
    QPersistentModelIndex lastIndex;          // ultimo trainer mostrado (para cancelar a troca)
    QPushButton *saveBtn = nullptr;
    QPushButton *dupBtn = nullptr;
    QPushButton *delBtn = nullptr;
    void setHdr(const QString &key, const QString &val, bool removeIfEmpty, bool allBlocks);
    void commitItems();
    bool musicPending(const QString &id) const;
    bool trainerDirty(const QString &id) const;
    bool anyDirty(const QString &id) const;
    void discardChanges(const QString &id);
    void refreshDirtyUi();
    bool saveTrainer();
    void newTrainer(const QString &dupFrom = QString()); // dupFrom vazio = trainer novo; senao duplica esse
    QPushButton *newBtn = nullptr;
    QSet<QString> knownClassKeys; // classes que existem em gTrainerClasses

    QStandardItemModel *model = nullptr;
    FilterChildrenProxyModel *proxy = nullptr;
    MapTree *tree = nullptr;
    MapListToolBar *toolbar = nullptr;

    QPushButton *backButton = nullptr;
    QPushButton *reloadButton = nullptr;
    QLabel *titleLabel = nullptr;
    QLabel *statusLabel = nullptr;

    QCheckBox *diffCheck[3] = {nullptr, nullptr, nullptr};
    QToolButton *diffButton[3] = {nullptr, nullptr, nullptr};
    QButtonGroup *diffGroup = nullptr;

    QTabWidget *tabs = nullptr;
    TrainerAiTab *aiTab = nullptr;
    TrainerImageTab *imageTab = nullptr;

    // aba Geral
    QLineEdit *nameEdit = nullptr;
    QComboBox *classCombo = nullptr;
    QComboBox *picCombo = nullptr;
    QComboBox *backPicCombo = nullptr;
    QComboBox *genderCombo = nullptr;
    QComboBox *battleTypeCombo = nullptr;
    QComboBox *mugshotCombo = nullptr;
    QComboBox *multiPartyCombo = nullptr;
    QLabel *previewLabel = nullptr;
    QLabel *extraLabel = nullptr;
    QComboBox *statusCombo = nullptr;
    QLabel *diffSectionLabel = nullptr;
    QComboBox *itemCombo[4] = {nullptr, nullptr, nullptr, nullptr};

    // nova classe (secao recolhida)
    QToolButton *newClassToggle = nullptr;
    QWidget *newClassBox = nullptr;
    QLineEdit *newClassName = nullptr;
    QLineEdit *newClassDisp = nullptr;
    QComboBox *newClassRef = nullptr;
    QPushButton *newClassPreviewBtn = nullptr;
    QPushButton *newClassApplyBtn = nullptr;
    QLabel *newClassInfo = nullptr;
    QListWidget *newClassHits = nullptr;
    QList<ClassHit> classHits;
    QString classHitsConst;

    // aba Time
    QLabel *teamHint = nullptr;
    QVBoxLayout *cardsLayout = nullptr;
    QPushButton *addMonBtn = nullptr;
    QPushButton *pasteMonBtn = nullptr;
    QList<QWidget *> monCards;
    QSet<int> openCards;
    QString openKey;
    QStringListModel *speciesModel = nullptr;
    QStringListModel *heldItemModel = nullptr;
    QStringListModel *abilityModel = nullptr;
    QStringListModel *natureModel = nullptr;
    QStringListModel *ballModel = nullptr;
    QStringListModel *moveModel = nullptr;
    QStringListModel *typeModel = nullptr;
    QSet<QString> speciesSet;
    QHash<QString, QPixmap> monPicCache;
    // aba Musica
    QComboBox *musEncCombo = nullptr;
    QLineEdit *musEncSong = nullptr;
    QLineEdit *musBgmSong = nullptr;
    QToolButton *musEncToggle = nullptr;
    QWidget *musEncBox = nullptr;
    QListWidget *musEncList = nullptr;
    QListWidget *musBgmList = nullptr;
    QSlider *musVolume = nullptr;
    QPushButton *musStop = nullptr;
    QPushButton *musPlayEnc = nullptr;
    QPushButton *musPlayBgm = nullptr;
    QLabel *musStatus = nullptr;
    QStringListModel *songModel = nullptr;
    QStringList musEncNames;
    QString musListsFor;
    // aba Falas
    QVBoxLayout *phCards = nullptr;
    QLabel *phHint = nullptr;
    QString phId;
    QAudioOutput *musAudio = nullptr;
    QIODevice *musDev = nullptr;
    QHash<QString, QString> musMidi;
    QString musMidiFor;
    QString musId;
    bool musLoading = false;
    QMap<QString, QString> bgmMap;
    QMap<QString, QString> bgmEnc;
    bool clipHasMon = false;
    PartyMon clipMon;
    QPlainTextEdit *ioText = nullptr;
    QSpinBox *ioLevel = nullptr;
    QComboBox *ioMode = nullptr;
    // aba Variacoes
    QWidget *vmRoot = nullptr;
    QVBoxLayout *vmCards = nullptr;
    QLabel *vmHint = nullptr;
    QLabel *vmInfo = nullptr;
    QPushButton *vmAddBtn = nullptr;
    QPushButton *vmSaveBtn = nullptr;
    QWidget *vmSlotBox = nullptr;
    QComboBox *vmSlotCombo = nullptr;
    QLabel *vmSlotInfo = nullptr;
    QPushButton *vmCopySlotBtn = nullptr;
    QPushButton *vmPasteSlotBtn = nullptr;
    int vmSlot = 0;
    QList<VarMonEntry> vmClipList;
    QString vmClipFrom;
    QPushButton *vmCreateBtn = nullptr;
    QCheckBox *vmShowEx = nullptr;
    QList<QWidget *> vmWidgets;
    QSet<int> vmOpen;
    QString vmOpenKey;
    QString vmLoadedDir;
    QString vmErr;
    bool vmLoadedOk = false;
    QString vmVarsPath;
    QStringList vmNewDefined;
    QStringList vmExisting;
    QMap<QString, QMap<QString, QList<VarMonEntry>>> vmDisk;
    QMap<QString, QMap<QString, QList<VarMonEntry>>> vmWork;
};

#endif // TRAINERSPAGE_H
