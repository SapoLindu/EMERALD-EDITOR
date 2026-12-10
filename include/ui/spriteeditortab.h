#pragma once
#ifndef SPRITEEDITORTAB_H
#define SPRITEEDITORTAB_H

#include <QImage>
#include <QPoint>
#include <QString>
#include <QVector>
#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QScrollArea;
class QToolButton;
class SpriteCanvas;
class PaletteView;
class SpriteColorField;

// Aba de edicao de um sprite indexado (16 cores).
// Esquerdo pinta, direito pega a cor do desenho.
class SpriteEditorTab : public QWidget {
    Q_OBJECT
public:
    SpriteEditorTab(const QString &projectDir, const QString &relPath, const QImage &sheet,
                    const QVector<QRgb> &viewPal, const QVector<QRgb> &filePal,
                    const QString &palRel, const QString &normalPalRel, QWidget *parent = nullptr);
    ~SpriteEditorTab() override;
    QString relPath() const { return rel; }
    QImage currentImage() const { return img; }
    bool isModified() const { return img != savedImg || pal != savedPal; }
    bool save();
    bool maybeClose();
    void reloadPalette(); // outra aba gravou a paleta
    static bool paletteMatches(const QString &fullPath, const QVector<QRgb> &colors);

signals:
    void modifiedChanged(bool modified);
    void saved(const QString &relPath);
    void imageEdited();

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    friend class SpriteCanvas;
    friend class PaletteView;
    friend class SpriteColorField;
    enum Tool { Pencil = 0, Eraser = 1, Select = 2, Fill = 3, Dropper = 4 };
    void pickScreenColor();
    void fillAt(const QPoint &px);
    // Um passo de desfazer: ou um traco (image) ou uma troca de cor (colorIndex >= 0)
    struct Step {
        int colorIndex = -1;
        QRgb color = 0;
        QVector<QRgb> palette; // colorIndex == -2: paleta inteira (a anterior)
        QImage image;
    };

    void setTool(int t);
    public:
    void setZoom(double z);
private:
    void zoomStep(int dir);
    void selectColor(int i);
    void pickAt(const QPoint &px);
    void strokeBegin(const QPoint &px);
    void strokeTo(const QPoint &px);
    void strokeEnd();
    void plot(int x, int y);
    void colorEditBegin();
    void colorEditChange(QRgb c);
    void colorEditEnd();
    void pushUndo(const Step &s);
    void applyStep(QVector<Step> &from, QVector<Step> &to);
    void afterChange();
    void syncColorEditor(bool movePicker);
    void hoverAt(const QPoint &px);
    void paletteHover(int i);
    void updateStatus();
    void showMessage(const QString &m, bool warning);
    void applyPalette(const QVector<QRgb> &np, const QString &msg);
    void copyPalette();
    void pastePalette();
    void importPal();
    void exportPal();
    void toggleShiny();
    void updateShinyBtn();
    int cursorRegion() const;
    void copyImage();
    void pasteImage();
    void selectBegin(const QPoint &px);
    void selectTo(const QPoint &px);
    void selectEnd();
    void clearSelection();

    QString projectDir, rel, palRel, normalPalRel;
    QImage img, savedImg, strokeBefore;
    QVector<QRgb> pal, savedPal, filePal;
    QVector<Step> undoStack, redoStack;
    int tool = Pencil;
    int sel = 1;
    double zoom = 4;
    int grid = 8;
    int strokeIndex = 0;
    QRgb bgRgb = 0xFFFFFFFFu;
    bool bgCustom = false;
    int palHover = -1;
    int editIndex = -1;
    QRgb editBefore = 0;
    bool stroking = false;
    bool lastModified = false;
    QPoint lastPx;
    QPoint anchorPx{-1, -1};
    bool hasAnchor = false;
    bool linePreview = false;
    static QVector<QPoint> linePoints(QPoint a, QPoint b);
    void updateLinePreview(bool shift);
    void commitLine(const QPoint &px);
    QPoint hover{-1, -1};
    QRect selRect;
    QPoint selStart;
    bool selecting = false;

    SpriteCanvas *canvas = nullptr;
    PaletteView *paletteView = nullptr;
    SpriteColorField *colorField = nullptr;
    QScrollArea *scroll = nullptr;
    QComboBox *gridCombo = nullptr;
    QLabel *zoomLabel = nullptr;
    QLabel *colorLabel = nullptr;
    QLabel *statusLabel = nullptr;
    QLabel *msgLabel = nullptr;
    QToolButton *toolBtn[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
    QPushButton *shinyBtn = nullptr;
};

#endif // SPRITEEDITORTAB_H
