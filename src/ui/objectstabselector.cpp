#include "objectstabselector.h"
#include "config.h"
#include <QPainter>

ObjectsTabSelector::ObjectsTabSelector(int numColumns, int numRows)
    : SelectablePixmapItem(CellSize, CellSize), numColumns(numColumns),
      numRows(qBound(MinRows, numRows > 0 ? numRows : projectConfig.objectsImageRows, MaxRows))
{
    buildBase();
    setAcceptedMouseButtons(Qt::LeftButton);
    select(0, 0);
}

void ObjectsTabSelector::buildBase() {
    // Fundo: ladrilho preto e branco (quadrados de 8x8, continuo entre as celulas).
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
}

void ObjectsTabSelector::setRows(int rows) {
    rows = qBound(MinRows, rows, MaxRows);
    if (rows == this->numRows) return;
    prepareGeometryChange();
    this->numRows = rows;
    buildBase();
    select(0, 0);
}

void ObjectsTabSelector::setOverlay(const QImage &image) {
    this->overlay = image;
    draw();
}

void ObjectsTabSelector::draw() {
    QPixmap pm = this->basePixmap;
    if (!this->overlay.isNull()) {
        QPainter p(&pm);
        p.drawImage(0, 0, this->overlay);
        p.end();
    }
    setPixmap(pm);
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
