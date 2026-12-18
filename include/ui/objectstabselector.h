#ifndef OBJECTSTABSELECTOR_H
#define OBJECTSTABSELECTOR_H

#include "selectablepixmapitem.h"

// Área de objetos da "UI RPG Maker". Por enquanto é só visual: uma grade de
// células 16x16 com fundo xadrez preto e branco e seleção igual à dos tilesets.
class ObjectsTabSelector : public SelectablePixmapItem {
    Q_OBJECT
public:
    static constexpr int CellSize = 16;
    static constexpr int Columns = 8;      // largura da área
    static constexpr int Rows = 16;        // altura total (a janela mostra 9)
    static constexpr int VisibleRows = 9;

    explicit ObjectsTabSelector(int numColumns = Columns, int numRows = Rows);
    void draw() override;

protected:
    void drawSelectionRect(const QPoint &origin, const QSize &dimensions, Qt::PenStyle style = Qt::SolidLine) override;

private:
    QPixmap basePixmap;
    int numColumns;
    int numRows;
};

#endif // OBJECTSTABSELECTOR_H
