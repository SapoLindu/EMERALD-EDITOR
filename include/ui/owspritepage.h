#pragma once
#ifndef OWSPRITEPAGE_H
#define OWSPRITEPAGE_H

#include <QColor>
#include <QImage>
#include <QMap>
#include <QPair>
#include <QString>
#include <QVector>
#include <QWidget>

class QLabel;
class QLineEdit;
class QListWidget;
class QCheckBox;
class QComboBox;
class QGridLayout;
class QPushButton;
class QTimer;

// Editor de sprites overworld (nativo). Etapa 1: grupos (tabelas de animacao),
// lista de IDs e informacoes. Le os .h do projeto, igual ao add_ow_sprite_web.py.
class OwSpritePage : public QWidget {
    Q_OBJECT
public:
    explicit OwSpritePage(QWidget *parent = nullptr);
    void loadProject(const QString &dir); // so le de novo se mudou o projeto
    bool confirmLeave() { return true; }

signals:
    void backClicked();

private:
    struct OwEntry {
        QString id, structName, width, height, images, paletteTag, file;
    };
    void scan();
    void fillGroups();
    void fillIds();
    void showEntry(const OwEntry *e);
    void loadVisual(const OwEntry *e);
    void buildFrames();
    void renderVisual();
    void stepFrame(int d);
    void setPaletteSwatches();
    void ensureCache();
    QString cacheMatch(const QString &needle, const QString &pattern);

    QString projectDir;
    QMap<QString, QVector<OwEntry>> tables;
    QString currentTable;
    QString currentId;
    int dupCount = 0;
    QLineEdit *groupSearch = nullptr;
    QLineEdit *idSearch = nullptr;
    QListWidget *groupList = nullptr;
    QListWidget *idList = nullptr;
    QLabel *statusLabel = nullptr;
    QLabel *idHeader = nullptr;
    QLabel *infoLabel = nullptr;

    // visualizador (etapa 2)
    QVector<QPair<QString, QString>> srcCache;
    bool srcCacheReady = false;
    QImage srcImg;
    QVector<QRgb> palRgb;
    QVector<QImage> frames;
    int frameIdx = 0, frameW = 0, frameH = 0;
    QColor solidColor = QColor(0x44, 0x44, 0x44);
    QLabel *vizTitle = nullptr;
    QLabel *canvas = nullptr;
    QLabel *frameLabel = nullptr;
    QLabel *zinfo = nullptr;
    QLabel *srcLabel = nullptr;
    QPushButton *prevBtn = nullptr;
    QPushButton *nextBtn = nullptr;
    QListWidget *thumbs = nullptr;
    QComboBox *zoomBox = nullptr;
    QComboBox *bgBox = nullptr;
    QCheckBox *transCheck = nullptr;
    QCheckBox *gridCheck = nullptr;
    QCheckBox *mirrorCheck = nullptr;
    QCheckBox *animCheck = nullptr;
    QWidget *palWidget = nullptr;
    QGridLayout *palGrid = nullptr;
    QTimer *animTimer = nullptr;
    // menu Overworld (etapa 1: formulario "+ Add OW" - so UI e validacao, ainda nao grava)
    QWidget *buildOwMenu();
    void refreshOwAddForm();
    void ensureOamChecked();
    void updateAddNameInfo();
    void chooseAddPng();
    void autoDetectAddType();
    void updateAddPreview();
    void validateAddForm();
    void removeSelectedOw();
    void openResizeDialog();
    QString addNameProblem(const QString &raw, QString *nameOut, bool *changedOut) const;
    QPushButton *owAddToggle = nullptr;
    QPushButton *owResizeBtn = nullptr;
    QPushButton *owRemoveBtn = nullptr;
    QWidget *addForm = nullptr;
    QLineEdit *addName = nullptr;
    QLabel *addNameInfo = nullptr;
    QComboBox *addTable = nullptr;
    QComboBox *addType = nullptr;
    QComboBox *addPalSlot = nullptr;
    QLineEdit *addReflect = nullptr;
    QPushButton *addPngBtn = nullptr;
    QLabel *addPngPath = nullptr;
    QLabel *addPngInfo = nullptr;
    QComboBox *addLayout = nullptr;
    QComboBox *addOrder = nullptr;
    QLabel *addPreviewText = nullptr;
    QLabel *addPreviewPix = nullptr;
    QPushButton *addSubmit = nullptr;
    QLabel *addMsg = nullptr;
    QImage addImg;
    QString addPngFile;
    QString addLastDir;
    bool addOamChecked = false;
    bool addOamOk[5] = {true, true, true, true, true};
};

#endif // OWSPRITEPAGE_H
