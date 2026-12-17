#pragma once
#ifndef OBJECTEDITOR_H
#define OBJECTEDITOR_H

// Etapa 4 (Modo Objetos): janela de edicao das fatias. Salva SOMENTE o arquivo lateral objects_*.json.
#include <QMainWindow>
#include <QWidget>
#include <QImage>
#include <QHash>
#include <QList>
#include <QRect>
#include <functional>
#include <QSet>
#include <QString>
#include "objectlibrary.h"

class Editor;
class QLabel;
class QSpinBox;
class QPushButton;
class QRadioButton;
class QCheckBox;

struct ObjectBrush {
    int tileId = 0;
    bool xflip = false;
    bool yflip = false;
    int palette = 0;
};

// Uma area de camada: grade de celulas 16x16 editaveis.
class ObjectGridWidget : public QWidget {
    Q_OBJECT
public:
    enum Tool { PaintTile, SelectCells };
    ObjectGridWidget(int layerNum, QWidget *parent = nullptr);
    void bind(ObjectLayer *layer, std::function<QImage(const LayerSlice&)> renderer);
    void setTool(Tool tool) { m_tool = tool; }
    void setBrush(const ObjectBrush &brush) { m_brush = brush; }
    void refreshLayout();
    int layerNum() const { return m_layerNum; }
    bool hasSelection() const { return m_selValid; }
    QRect selection() const { return m_sel; }
    void setSelection(const QRect &r);
    void clearSelection();
    QSize sizeHint() const override;
signals:
    void beginEdit();
    void edited();
    void selectionChanged(int layerNum);
    void tilePicked(Tile tile);
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    bool event(QEvent *e) override;
private:
    static constexpr int kScale = 3;
    static constexpr int kCell = 16 * kScale + 2;
    QPoint cellCoord(const QPoint &pos, bool clamp) const;
    void paintAt(const QPoint &pos);

    int m_layerNum;
    ObjectLayer *m_layer = nullptr;
    std::function<QImage(const LayerSlice&)> m_renderer;
    Tool m_tool = PaintTile;
    ObjectBrush m_brush;
    bool m_selValid = false;
    QRect m_sel;
    QPoint m_anchor;
    bool m_dragSelecting = false;
    bool m_painting = false;
    int m_lastPaint = -1;
};

// Seletor de tiles 8x8 (primario + secundario).
class TilePickerWidget : public QWidget {
    Q_OBJECT
public:
    explicit TilePickerWidget(QWidget *parent = nullptr);
    void setTiles(const QList<int> &ids, const QList<QImage> &images);
    void setSelectedTile(int tileId);
    int selectedTile() const { return m_selected; }
    QSize sizeHint() const override;
signals:
    void tileSelected(int tileId);
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
private:
    static constexpr int kCols = 16;
    static constexpr int kCell = 8 * 3 + 1;
    QList<int> m_ids;
    QList<QImage> m_images;
    int m_selected = 0;
};

class ObjectEditor : public QMainWindow {
    Q_OBJECT
public:
    explicit ObjectEditor(Editor *editor, QWidget *parent = nullptr);
    void refresh();          // chamada ao abrir / botao Atualizar
    void openPrepareDialog(bool activation); // Etapa 9: modo de alocacao, limpeza e limites
    void onLayoutChanged();  // chamada quando o mapa/tileset muda
protected:
    void showEvent(QShowEvent *) override;
    void closeEvent(QCloseEvent *) override;
    void hideEvent(QHideEvent *) override;
private:
    // dados / arquivo
    bool currentPair(QString *primary, QString *secondary) const;
    QString libraryPath() const;
    void ensureLoaded();
    bool saveLibrary(bool askOnError);
    void importFromTileset();
    // edicao
    void pushUndo();
    void undo();
    void redo();
    void markDirty();
    void afterModelReplaced();
    void copySelection(bool cut);
    void clearSelectionCells();
    void pasteClipboard();
    ObjectGridWidget *currentGrid() const;
    // ui
    void buildUi();
    void rebuildPicker();
    void updateBrush();
    void updateTitle();
    void updateAllGrids();
    void updatePropsUi();
    void onSelectionChanged(int layerNum);
    void updateMapBrush();
    void applyMapTool();
    void applyProp(int which, int value);
    void onSizeChanged(int layerNum);
    QImage renderSlice(const LayerSlice &slice);
    QImage renderTile(int tileId, int palette, bool xflip, bool yflip, const QList<QList<QRgb>> &palettes) const;

    Editor *m_editor;
    ObjectLibrary m_lib;
    QString m_pairKey;
    QString m_savePath;
    bool m_loaded = false;
    bool m_dirty = false;
    QSet<QString> m_promptedPairs; // Etapa 9: pares ja perguntados nesta sessao
    QList<ObjectLibrary> m_undo;
    QList<ObjectLibrary> m_redo;
    QHash<quint64, QImage> m_cache;

    struct Clip { int w = 0, h = 0; QList<ObjectCell> cells; bool valid = false; } m_clip;
    int m_curLayer = 0;
    bool m_updatingUi = false;
    ObjectBrush m_brush;

    ObjectGridWidget *m_grids[3];
    QSpinBox *m_colsSpin[3];
    QSpinBox *m_rowsSpin[3];
    QLabel *m_titles[3];
    QLabel *m_summary;
    TilePickerWidget *m_picker;
    QSpinBox *m_paletteSpin;
    QCheckBox *m_flipH;
    QCheckBox *m_flipV;
    QLabel *m_brushPreview;
    QRadioButton *m_toolPaint;
    QRadioButton *m_toolSelect;
    QLabel *m_cellInfo;
    QSpinBox *m_propSpin[3];
    QCheckBox *m_independent;
    int m_propShift[3] = {0, 0, 0};
    // etapa 5: pintura no mapa
    QRadioButton *m_mapOff;
    QRadioButton *m_mapPaint;
    QRadioButton *m_mapErase;
    QRadioButton *m_mapLayer[3];
    QLabel *m_mapBrushInfo = nullptr;
};

#endif // OBJECTEDITOR_H
