#ifndef OBJECTSTABSELECTOR_H
#define OBJECTSTABSELECTOR_H

#include "selectablepixmapitem.h"
#include <QImage>

// Área de objetos da "UI RPG Maker". Por enquanto é só visual: uma grade de
// células 16x16 com fundo xadrez preto e branco e seleção igual à dos tilesets.
class ObjectsTabSelector : public SelectablePixmapItem {
    Q_OBJECT
public:
    static constexpr int CellSize = 16;
    static constexpr int Columns = 8;      // largura da área
    static constexpr int Rows = 16;        // altura total (a janela mostra 9)
    static constexpr int VisibleRows = 9;
    static constexpr int MinRows = 9;
    static constexpr int MaxRows = 128;

    // numRows <= 0: usa projectConfig.objectsImageRows
    explicit ObjectsTabSelector(int numColumns = Columns, int numRows = 0);
    void draw() override;
    int rows() const { return this->numRows; }
    // Muda a altura da imagem (cada linha = 8 tiles 16x16).
    void setRows(int rows);
    // Imagem (RGBA, Columns*16 x rows*16) desenhada por cima do fundo xadrez.
    void setOverlay(const QImage &image);

protected:
    void drawSelectionRect(const QPoint &origin, const QSize &dimensions, Qt::PenStyle style = Qt::SolidLine) override;

private:
    void buildBase();
    QPixmap basePixmap;
    QImage overlay;
    int numColumns;
    int numRows;
};

#endif // OBJECTSTABSELECTOR_H
