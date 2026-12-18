#include "objectstabselector.h"
#include <QPainter>

ObjectsTabSelector::ObjectsTabSelector(int numColumns, int numRows)
    : SelectablePixmapItem(CellSize, CellSize), numColumns(numColumns), numRows(numRows)
{
    // Fundo: ladrilho preto e branco (quadrados de 8x8, contínuo entre as células).
    this->basePixmap = QPixmap(numColumns * CellSize, numRows * CellSize);
    QPainter painter(&this->basePixmap);
    const int sq = CellSize / 2;
    for (int y = 0; y < numRows * 2; y++) {
        for (int x = 0; x < numColumns * 2; x++) {
            painter.fillRect(x * sq, y * sq, sq, sq, ((x + y) % 2) ? Qt::black : Qt::white);
        }
    }
    painter.end();
    setPixmap(this->basePixmap);
    setAcceptedMouseButtons(Qt::LeftButton);
    select(0, 0);
}

void ObjectsTabSelector::draw() {
    setPixmap(this->basePixmap);
    drawSelection();
}

// Igual ao seletor do tileset, mas com um contorno amarelo (sem preenchimento),
// porque o contorno preto/branco some no fundo xadrez.
void ObjectsTabSelector::drawSelectionRect(const QPoint &origin, const QSize &dimensions, Qt::PenStyle style) {
    SelectablePixmapItem::drawSelectionRect(origin, dimensions, style);

    QRect rect(origin.x() * CellSize, origin.y() * CellSize, dimensions.width() * CellSize, dimensions.height() * CellSize);
    QPixmap pixmap = this->pixmap();
    if (!rect.intersects(pixmap.rect()))
        return;
    QPainter painter(&pixmap);
    painter.setPen(QColor(255, 210, 0));
    painter.drawRect(rect - QMargins(0, 0, 1, 1));
    painter.end();
    setPixmap(pixmap);
}
