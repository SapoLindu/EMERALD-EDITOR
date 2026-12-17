#include "objecteditor.h"
#include "editor.h"
#include "project.h"
#include "tileset.h"
#include "metatile.h"
#include "maplayout.h"
#include "imageproviders.h"
#include "config.h"
#include "layerslice.h"
#include "objectpaint.h"
#include "objectcompiler.h"
#include "objectprepare.h"
#include <QProgressDialog>
#include <QInputDialog>
#include <QApplication>
#include <QButtonGroup>
#include <QDialog>
#include <QPlainTextEdit>
#include <QFontDatabase>

#include <QPainter>
#include <QPaintEvent>
#include <QMouseEvent>
#include <QHelpEvent>
#include <QCloseEvent>
#include <QToolTip>
#include <QLabel>
#include <QSpinBox>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QRadioButton>
#include <QCheckBox>
#include <QScrollArea>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QDockWidget>
#include <QStatusBar>
#include <QMessageBox>
#include <QShortcut>
#include <QFileInfo>
#include <QDir>
#include <algorithm>

// ================================================================ ObjectGridWidget

ObjectGridWidget::ObjectGridWidget(int layerNum, QWidget *parent) : QWidget(parent), m_layerNum(layerNum) {
    setMouseTracking(true);
}

void ObjectGridWidget::bind(ObjectLayer *layer, std::function<QImage(const LayerSlice&)> renderer) {
    m_layer = layer;
    m_renderer = renderer;
    clearSelection();
    refreshLayout();
}

void ObjectGridWidget::refreshLayout() {
    if (m_selValid && m_layer && (m_sel.right() >= m_layer->cols || m_sel.bottom() >= m_layer->rows)) m_selValid = false;
    updateGeometry();
    resize(sizeHint());
    update();
}

QSize ObjectGridWidget::sizeHint() const {
    const int cols = m_layer ? m_layer->cols : 1;
    const int rows = m_layer ? m_layer->rows : 1;
    return QSize(cols * kCell + 1, rows * kCell + 1);
}

void ObjectGridWidget::setSelection(const QRect &r) {
    m_sel = r;
    m_selValid = !r.isEmpty();
    update();
}

void ObjectGridWidget::clearSelection() {
    m_selValid = false;
    update();
}

QPoint ObjectGridWidget::cellCoord(const QPoint &pos, bool clamp) const {
    if (!m_layer) return QPoint(-1, -1);
    int x = pos.x() / kCell;
    int y = pos.y() / kCell;
    if (pos.x() < 0) x = -1;
    if (pos.y() < 0) y = -1;
    if (clamp) {
        x = std::clamp(x, 0, m_layer->cols - 1);
        y = std::clamp(y, 0, m_layer->rows - 1);
    } else if (x < 0 || y < 0 || x >= m_layer->cols || y >= m_layer->rows) {
        return QPoint(-1, -1);
    }
    return QPoint(x, y);
}

void ObjectGridWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), palette().base());
    if (!m_layer) return;
    const QList<int> aliases = m_layer->computeAliases();
    for (int y = 0; y < m_layer->rows; y++) {
        for (int x = 0; x < m_layer->cols; x++) {
            const int idx = y * m_layer->cols + x;
            const ObjectCell &c = m_layer->cells.at(idx);
            const QRect r(x * kCell + 1, y * kCell + 1, 16 * kScale, 16 * kScale);
            p.fillRect(r, ((x + y) & 1) ? QColor(70, 70, 70) : QColor(90, 90, 90));
            if (!c.isEmpty() && m_renderer) p.drawImage(r, m_renderer(c.slice));
            // selos
            QFont f = p.font(); f.setPixelSize(10); f.setBold(true); p.setFont(f);
            if (aliases.at(idx) >= 0) { p.fillRect(QRect(r.right() - 10, r.bottom() - 11, 11, 12), QColor(230, 140, 0)); p.setPen(Qt::black); p.drawText(QRect(r.right() - 10, r.bottom() - 11, 11, 12), Qt::AlignCenter, "="); }
            if (c.independent) { p.fillRect(QRect(r.left(), r.bottom() - 11, 11, 12), QColor(60, 180, 75)); p.setPen(Qt::black); p.drawText(QRect(r.left(), r.bottom() - 11, 11, 12), Qt::AlignCenter, "I"); }
            if (c.hasProps()) { p.fillRect(QRect(r.right() - 10, r.top(), 11, 12), QColor(70, 130, 230)); p.setPen(Qt::white); p.drawText(QRect(r.right() - 10, r.top(), 11, 12), Qt::AlignCenter, "P"); }
        }
    }
    p.setPen(QColor(128, 128, 128, 120));
    for (int c = 0; c <= m_layer->cols; c++) p.drawLine(c * kCell, 0, c * kCell, m_layer->rows * kCell);
    for (int r = 0; r <= m_layer->rows; r++) p.drawLine(0, r * kCell, m_layer->cols * kCell, r * kCell);
    if (m_selValid) {
        p.setPen(QPen(QColor(255, 230, 0), 2));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRect(m_sel.x() * kCell + 1, m_sel.y() * kCell + 1, m_sel.width() * kCell - 1, m_sel.height() * kCell - 1));
    }
}

void ObjectGridWidget::paintAt(const QPoint &pos) {
    const QPoint cell = cellCoord(pos, false);
    if (cell.x() < 0) return;
    const int qx = std::clamp((pos.x() - cell.x() * kCell - 1) / (8 * kScale), 0, 1);
    const int qy = std::clamp((pos.y() - cell.y() * kCell - 1) / (8 * kScale), 0, 1);
    const int token = ((cell.y() * m_layer->cols + cell.x()) << 2) | (qy * 2 + qx);
    if (token == m_lastPaint) return;
    m_lastPaint = token;
    m_layer->at(cell.x(), cell.y()).slice.tiles[qy * 2 + qx] =
        Tile(static_cast<uint16_t>(m_brush.tileId), m_brush.xflip, m_brush.yflip, static_cast<uint16_t>(m_brush.palette));
    emit edited();
}

void ObjectGridWidget::mousePressEvent(QMouseEvent *e) {
    if (!m_layer) return;
    const QPoint cell = cellCoord(e->pos(), false);
    if (cell.x() < 0) return;
    if (e->button() == Qt::RightButton) { // conta-gotas
        const int qx = std::clamp((e->pos().x() - cell.x() * kCell - 1) / (8 * kScale), 0, 1);
        const int qy = std::clamp((e->pos().y() - cell.y() * kCell - 1) / (8 * kScale), 0, 1);
        emit tilePicked(m_layer->at(cell.x(), cell.y()).slice.tiles[qy * 2 + qx]);
        return;
    }
    if (e->button() != Qt::LeftButton) return;
    m_anchor = cell;
    setSelection(QRect(cell, QSize(1, 1)));
    emit selectionChanged(m_layerNum);
    if (m_tool == PaintTile) {
        m_painting = true;
        m_lastPaint = -1;
        emit beginEdit();
        paintAt(e->pos());
    } else {
        m_dragSelecting = true;
    }
}

void ObjectGridWidget::mouseMoveEvent(QMouseEvent *e) {
    if (!m_layer) return;
    if (m_painting && (e->buttons() & Qt::LeftButton)) {
        paintAt(e->pos());
    } else if (m_dragSelecting && (e->buttons() & Qt::LeftButton)) {
        const QPoint cur = cellCoord(e->pos(), true);
        setSelection(QRect(m_anchor, cur).normalized());
        emit selectionChanged(m_layerNum);
    }
}

void ObjectGridWidget::mouseReleaseEvent(QMouseEvent *) {
    m_painting = false;
    m_dragSelecting = false;
    m_lastPaint = -1;
}

bool ObjectGridWidget::event(QEvent *e) {
    if (e->type() == QEvent::ToolTip && m_layer) {
        auto *he = static_cast<QHelpEvent*>(e);
        const QPoint cell = cellCoord(he->pos(), false);
        if (cell.x() >= 0) {
            const ObjectCell &c = m_layer->at(cell.x(), cell.y());
            const QList<int> aliases = m_layer->computeAliases();
            const int a = aliases.at(cell.y() * m_layer->cols + cell.x());
            QString t = tr("Celula (%1,%2)").arg(cell.x()).arg(cell.y());
            if (c.isEmpty()) t += tr("\nVazia");
            else if (a >= 0) t += tr("\nALIAS da celula (%1,%2): o mapa usa a original").arg(a % m_layer->cols).arg(a / m_layer->cols);
            else t += c.independent ? tr("\nOriginal (independente)") : tr("\nOriginal");
            if (c.hasProps()) t += tr("\nBehavior=%1 Terrain=%2 Encounter=%3")
                .arg(c.behavior < 0 ? "-" : QString::number(c.behavior))
                .arg(c.terrain < 0 ? "-" : QString::number(c.terrain))
                .arg(c.encounter < 0 ? "-" : QString::number(c.encounter));
            QToolTip::showText(he->globalPos(), t, this);
        } else {
            QToolTip::hideText();
        }
        return true;
    }
    return QWidget::event(e);
}

// ================================================================ TilePickerWidget

TilePickerWidget::TilePickerWidget(QWidget *parent) : QWidget(parent) {}

void TilePickerWidget::setTiles(const QList<int> &ids, const QList<QImage> &images) {
    m_ids = ids;
    m_images = images;
    updateGeometry();
    resize(sizeHint());
    update();
}

void TilePickerWidget::setSelectedTile(int tileId) { m_selected = tileId; update(); }

QSize TilePickerWidget::sizeHint() const {
    const int rows = qMax(1, (m_ids.length() + kCols - 1) / kCols);
    return QSize(kCols * kCell + 1, rows * kCell + 1);
}

void TilePickerWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), QColor(60, 60, 60));
    for (int i = 0; i < m_ids.length(); i++) {
        const QRect r((i % kCols) * kCell + 1, (i / kCols) * kCell + 1, 8 * 3, 8 * 3);
        p.drawImage(r, m_images.at(i));
        if (m_ids.at(i) == m_selected) {
            p.setPen(QPen(QColor(255, 230, 0), 2));
            p.drawRect(r.adjusted(-1, -1, 0, 0));
        }
    }
}

void TilePickerWidget::mousePressEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton) return;
    const int col = e->pos().x() / kCell;
    const int row = e->pos().y() / kCell;
    if (col >= kCols) return;
    const int i = row * kCols + col;
    if (i < 0 || i >= m_ids.length()) return;
    m_selected = m_ids.at(i);
    update();
    emit tileSelected(m_selected);
}

// ================================================================ ObjectEditor

static void maskRange(uint32_t mask, int *maxValue, int *shift) {
    int s = 0;
    if (mask) while (!((mask >> s) & 1)) s++;
    *shift = s;
    *maxValue = static_cast<int>(mask >> s);
}

ObjectEditor::ObjectEditor(Editor *editor, QWidget *parent) : QMainWindow(parent), m_editor(editor) {
    buildUi();
}

void ObjectEditor::buildUi() {
    resize(1500, 720);
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);

    auto *top = new QHBoxLayout();
    m_summary = new QLabel(central);
    m_summary->setWordWrap(true);
    top->addWidget(m_summary, 1);
    auto *btnImport = new QPushButton(tr("Importar do tileset"), central);
    btnImport->setToolTip(tr("Acrescenta as fatias que existem no tileset e ainda nao estao nas areas."));
    auto *btnRefresh = new QPushButton(tr("Atualizar imagens"), central);
    auto *btnSave = new QPushButton(tr("Salvar (Ctrl+S)"), central);
    auto *btnPrepare = new QPushButton(tr("Preparar tileset / limites..."), central);
    btnPrepare->setToolTip(tr("Modo de alocacao (so no fim / espacos livres / limpar), varredura dos mapas e limite de 512 tiles."));
    connect(btnPrepare, &QPushButton::clicked, this, [this] { openPrepareDialog(false); });
    top->addWidget(btnPrepare);
    top->addWidget(btnImport);
    top->addWidget(btnRefresh);
    top->addWidget(btnSave);
    root->addLayout(top);

    auto *areas = new QHBoxLayout();
    const QString names[3] = { tr("Camada 1 (fundo)"), tr("Camada 2 (meio)"), tr("Camada 3 (topo)") };
    for (int l = 0; l < 3; l++) {
        auto *box = new QGroupBox(names[l], central);
        auto *v = new QVBoxLayout(box);
        auto *sizeRow = new QHBoxLayout();
        sizeRow->addWidget(new QLabel(tr("Largura:"), box));
        m_colsSpin[l] = new QSpinBox(box);
        m_colsSpin[l]->setRange(1, ObjectLayer::kMaxDim);
        sizeRow->addWidget(m_colsSpin[l]);
        sizeRow->addWidget(new QLabel(tr("Altura:"), box));
        m_rowsSpin[l] = new QSpinBox(box);
        m_rowsSpin[l]->setRange(1, ObjectLayer::kMaxDim);
        sizeRow->addWidget(m_rowsSpin[l]);
        sizeRow->addStretch(1);
        v->addLayout(sizeRow);
        m_titles[l] = new QLabel(box);
        v->addWidget(m_titles[l]);
        auto *scroll = new QScrollArea(box);
        m_grids[l] = new ObjectGridWidget(l);
        scroll->setWidget(m_grids[l]);
        scroll->setWidgetResizable(false);
        v->addWidget(scroll, 1);
        areas->addWidget(box, 1);

        connect(m_grids[l], &ObjectGridWidget::beginEdit, this, &ObjectEditor::pushUndo);
        connect(m_grids[l], &ObjectGridWidget::edited, this, [this] { markDirty(); updateAllGrids(); updatePropsUi(); });
        connect(m_grids[l], &ObjectGridWidget::selectionChanged, this, &ObjectEditor::onSelectionChanged);
        connect(m_grids[l], &ObjectGridWidget::tilePicked, this, [this](Tile t) {
            m_updatingUi = true;
            m_paletteSpin->setValue(t.palette);
            m_flipH->setChecked(t.xflip);
            m_flipV->setChecked(t.yflip);
            m_updatingUi = false;
            m_picker->setSelectedTile(t.tileId);
            updateBrush();
        });
        connect(m_colsSpin[l], QOverload<int>::of(&QSpinBox::valueChanged), this, [this, l](int) { onSizeChanged(l); });
        connect(m_rowsSpin[l], QOverload<int>::of(&QSpinBox::valueChanged), this, [this, l](int) { onSizeChanged(l); });
    }
    root->addLayout(areas, 1);
    setCentralWidget(central);

    // ---- painel lateral
    auto *dock = new QDockWidget(tr("Ferramentas"), this);
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    auto *panel = new QWidget(dock);
    auto *pv = new QVBoxLayout(panel);

    m_toolPaint = new QRadioButton(tr("Pintar tile 8x8 (botao direito = conta-gotas)"), panel);
    m_toolSelect = new QRadioButton(tr("Selecionar celulas (copiar/recortar/colar)"), panel);
    m_toolPaint->setChecked(true);
    pv->addWidget(m_toolPaint);
    pv->addWidget(m_toolSelect);

    auto *brushRow = new QHBoxLayout();
    brushRow->addWidget(new QLabel(tr("Paleta:"), panel));
    m_paletteSpin = new QSpinBox(panel);
    m_paletteSpin->setRange(0, 15);
    brushRow->addWidget(m_paletteSpin);
    m_flipH = new QCheckBox(tr("Flip H"), panel);
    m_flipV = new QCheckBox(tr("Flip V"), panel);
    brushRow->addWidget(m_flipH);
    brushRow->addWidget(m_flipV);
    m_brushPreview = new QLabel(panel);
    m_brushPreview->setFixedSize(52, 52);
    m_brushPreview->setFrameShape(QFrame::Box);
    brushRow->addWidget(m_brushPreview);
    pv->addLayout(brushRow);

    m_picker = new TilePickerWidget();
    auto *pickScroll = new QScrollArea(panel);
    pickScroll->setWidget(m_picker);
    pickScroll->setWidgetResizable(false);
    pickScroll->setMinimumWidth(m_picker->sizeHint().width() + 24);
    pv->addWidget(pickScroll, 1);

    auto *props = new QGroupBox(tr("Propriedades da celula selecionada"), panel);
    auto *pg = new QVBoxLayout(props);
    m_cellInfo = new QLabel(props);
    m_cellInfo->setWordWrap(true);
    pg->addWidget(m_cellInfo);
    const QString pnames[3] = { tr("Behavior:"), tr("Terrain:"), tr("Encounter:") };
    for (int i = 0; i < 3; i++) {
        auto *row = new QHBoxLayout();
        row->addWidget(new QLabel(pnames[i], props));
        m_propSpin[i] = new QSpinBox(props);
        m_propSpin[i]->setMinimum(-1);
        m_propSpin[i]->setSpecialValueText(tr("(nenhum)"));
        row->addWidget(m_propSpin[i], 1);
        pg->addLayout(row);
        connect(m_propSpin[i], QOverload<int>::of(&QSpinBox::valueChanged), this, [this, i](int v) { applyProp(i, v); });
    }
    m_independent = new QCheckBox(tr("Independente (quebra o vinculo de alias)"), props);
    pg->addWidget(m_independent);
    connect(m_independent, &QCheckBox::toggled, this, [this](bool on) {
        if (m_updatingUi) return;
        ObjectGridWidget *g = currentGrid();
        if (!g || !g->hasSelection()) return;
        pushUndo();
        ObjectLayer &layer = m_lib.layers[m_curLayer];
        const QRect r = g->selection();
        for (int y = r.top(); y <= r.bottom(); y++) for (int x = r.left(); x <= r.right(); x++) layer.at(x, y).independent = on;
        markDirty(); updateAllGrids(); updatePropsUi();
    });
    pv->addWidget(props);

    auto *mapBox = new QGroupBox(tr("Pintura no mapa (etapa 5 - so em memoria)"), panel);
    auto *mv = new QVBoxLayout(mapBox);
    auto *warn = new QLabel(tr("A pintura de objetos NAO e gravada no tileset nem no mapa ainda. "
                               "Use o lapis normal do mapa (aba Metatiles). Botao direito continua pegando metatile."), mapBox);
    warn->setWordWrap(true);
    mv->addWidget(warn);
    m_mapOff = new QRadioButton(tr("Desligado"), mapBox);
    m_mapPaint = new QRadioButton(tr("Pintar a selecao como pincel"), mapBox);
    m_mapErase = new QRadioButton(tr("Apagar so a camada ativa"), mapBox);
    m_mapOff->setChecked(true);
    mv->addWidget(m_mapOff); mv->addWidget(m_mapPaint); mv->addWidget(m_mapErase);
    auto *layerRow = new QHBoxLayout();
    layerRow->addWidget(new QLabel(tr("Camada ativa no mapa:"), mapBox));
    for (int l = 0; l < 3; l++) {
        m_mapLayer[l] = new QRadioButton(QString::number(l + 1), mapBox);
        layerRow->addWidget(m_mapLayer[l]);
        connect(m_mapLayer[l], &QRadioButton::toggled, this, [this](bool on) { if (on) applyMapTool(); });
    }
    m_mapLayer[0]->setChecked(true);
    layerRow->addStretch(1);
    mv->addLayout(layerRow);
    m_mapBrushInfo = new QLabel(mapBox);
    m_mapBrushInfo->setWordWrap(true);
    mv->addWidget(m_mapBrushInfo);
    auto *btnClearMap = new QPushButton(tr("Limpar pintura de objetos deste mapa"), mapBox);
    mv->addWidget(btnClearMap);
    connect(btnClearMap, &QPushButton::clicked, this, [this] {
        if (m_editor && m_editor->layout && m_editor->layout->hasSliceOverrides()) {
            m_editor->layout->clearSliceOverrides();
            m_editor->updateMapLayerVisibility();
            statusBar()->showMessage(tr("Pintura de objetos removida do mapa (o mapa em si nao foi alterado)."), 6000);
        }
    });
    auto *btnSim = new QPushButton(tr("Simular compilacao do tileset (so relatorio)"), mapBox);
    mv->addWidget(btnSim);
    connect(btnSim, &QPushButton::clicked, this, [this] {
        const CompileReport rep = ObjectCompiler::simulate(m_editor ? m_editor->layout : nullptr, m_editor ? m_editor->project : nullptr);
        QDialog dlg(this);
        dlg.setWindowTitle(tr("Simulacao do compilador de tileset"));
        auto *lay = new QVBoxLayout(&dlg);
        auto *txt = new QPlainTextEdit(&dlg);
        txt->setReadOnly(true);
        txt->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        txt->setPlainText(rep.text());
        lay->addWidget(txt);
        dlg.resize(640, 460);
        dlg.exec();
    });
    auto *btnApply = new QPushButton(tr("Gravar compilacao no tileset e no mapa (com backup)"), mapBox);
    mv->addWidget(btnApply);
    connect(btnApply, &QPushButton::clicked, this, [this] {
        if (!m_editor || !m_editor->layout || !m_editor->project) return;
        const CompileReport rep = ObjectCompiler::simulate(m_editor->layout, m_editor->project);
        QMessageBox box(this);
        box.setIcon(rep.fits() ? QMessageBox::Warning : QMessageBox::Critical);
        box.setWindowTitle(tr("Gravar compilacao"));
        box.setText(rep.fits()
            ? tr("Isto vai ALTERAR arquivos do tileset e o map.bin do projeto (backup automatico em .emerald_backups). Teste primeiro numa COPIA do projeto. Continuar?")
            : tr("Nao da para gravar: veja os erros abaixo."));
        box.setDetailedText(rep.text());
        if (rep.fits()) box.setStandardButtons(QMessageBox::Yes | QMessageBox::Cancel);
        else box.setStandardButtons(QMessageBox::Close);
        if (box.exec() != QMessageBox::Yes) return;
        QString msg;
        const bool ok = ObjectCompiler::apply(m_editor->layout, m_editor->project, &msg);
        m_editor->updateMapLayerVisibility();
        QMessageBox::information(this, ok ? tr("Gravado") : tr("Nao gravado"), msg);
    });
    connect(m_mapOff, &QRadioButton::toggled, this, [this](bool) { applyMapTool(); });
    connect(m_mapPaint, &QRadioButton::toggled, this, [this](bool) { applyMapTool(); });
    connect(m_mapErase, &QRadioButton::toggled, this, [this](bool) { applyMapTool(); });
    pv->addWidget(mapBox);
    dock->setWidget(panel);
    addDockWidget(Qt::RightDockWidgetArea, dock);
    statusBar();

    // ---- sinais gerais
    connect(btnImport, &QPushButton::clicked, this, &ObjectEditor::importFromTileset);
    connect(btnRefresh, &QPushButton::clicked, this, &ObjectEditor::refresh);
    connect(btnSave, &QPushButton::clicked, this, [this] { saveLibrary(true); });
    connect(m_toolPaint, &QRadioButton::toggled, this, [this](bool) {
        for (int l = 0; l < 3; l++) m_grids[l]->setTool(m_toolPaint->isChecked() ? ObjectGridWidget::PaintTile : ObjectGridWidget::SelectCells);
    });
    connect(m_paletteSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) { if (!m_updatingUi) { rebuildPicker(); updateBrush(); } });
    connect(m_flipH, &QCheckBox::toggled, this, [this](bool) { if (!m_updatingUi) updateBrush(); });
    connect(m_flipV, &QCheckBox::toggled, this, [this](bool) { if (!m_updatingUi) updateBrush(); });
    connect(m_picker, &TilePickerWidget::tileSelected, this, [this](int) { updateBrush(); });

    auto sc = [this](const QKeySequence &k, std::function<void()> fn) {
        auto *s = new QShortcut(k, this);
        s->setContext(Qt::WindowShortcut);
        connect(s, &QShortcut::activated, this, [fn] { fn(); });
    };
    sc(QKeySequence::Save, [this] { saveLibrary(true); });
    sc(QKeySequence::Undo, [this] { undo(); });
    sc(QKeySequence::Redo, [this] { redo(); });
    sc(QKeySequence("Ctrl+Shift+Z"), [this] { redo(); });
    sc(QKeySequence::Copy, [this] { copySelection(false); });
    sc(QKeySequence::Cut, [this] { copySelection(true); });
    sc(QKeySequence::Paste, [this] { pasteClipboard(); });
    sc(QKeySequence::Delete, [this] { clearSelectionCells(); });

    int mx, sh;
    maskRange(Metatile::getDefaultAttributesMask(projectConfig.baseGameVersion, Metatile::Attr::Behavior), &mx, &sh);
    m_propSpin[0]->setMaximum(qMax(mx, 0)); m_propShift[0] = sh; m_propSpin[0]->setEnabled(mx > 0);
    maskRange(Metatile::getDefaultAttributesMask(projectConfig.baseGameVersion, Metatile::Attr::TerrainType), &mx, &sh);
    m_propSpin[1]->setMaximum(qMax(mx, 0)); m_propShift[1] = sh; m_propSpin[1]->setEnabled(mx > 0);
    maskRange(Metatile::getDefaultAttributesMask(projectConfig.baseGameVersion, Metatile::Attr::EncounterType), &mx, &sh);
    m_propSpin[2]->setMaximum(qMax(mx, 0)); m_propShift[2] = sh; m_propSpin[2]->setEnabled(mx > 0);
    updateTitle();
}

// ---------------------------------------------------------------- dados / arquivo

bool ObjectEditor::currentPair(QString *primary, QString *secondary) const {
    const Layout *layout = m_editor ? m_editor->layout : nullptr;
    if (!layout || !layout->tileset_primary) return false;
    if (primary) *primary = layout->tileset_primary->name;
    if (secondary) *secondary = layout->tileset_secondary ? layout->tileset_secondary->name : QString();
    return true;
}

QString ObjectEditor::libraryPath() const {
    const Layout *layout = m_editor->layout;
    const Tileset *dirTileset = (layout->tileset_secondary && !layout->tileset_secondary->metatiles_path.isEmpty())
                                ? layout->tileset_secondary : layout->tileset_primary;
    QString safe = layout->tileset_primary->name;
    for (QChar &c : safe) if (!c.isLetterOrNumber() && c != '_') c = '_';
    return QFileInfo(dirTileset->metatiles_path).absolutePath() + "/objects_" + safe + ".json";
}

void ObjectEditor::showEvent(QShowEvent *e) {
    QMainWindow::showEvent(e);
    refresh();
}

void ObjectEditor::onLayoutChanged() {
    if (!m_loaded) return;
    QString p, s;
    if (!currentPair(&p, &s)) return;
    if (p + "|" + s != m_pairKey) ensureLoaded();
    else { m_cache.clear(); rebuildPicker(); updateAllGrids(); }
}

void ObjectEditor::refresh() {
    if (!projectConfig.tripleLayerMetatilesEnabled) {
        m_summary->setText(tr("O Modo Objetos exige Triple Layer Metatiles ativado nas configuracoes do projeto."));
        return;
    }
    QString p, s;
    if (!currentPair(&p, &s)) { m_summary->setText(tr("Nenhum mapa/tileset carregado.")); return; }
    ensureLoaded();
    m_cache.clear();
    rebuildPicker();
    updateBrush();
    updateAllGrids();
    // Etapa 9: aviso de ativacao (uma vez por sessao e por par de tilesets, enquanto nao houver modo definido).
    const QString key = p + "|" + s;
    if (!m_promptedPairs.contains(key) && m_editor && m_editor->layout && !ObjectPrepare::hasModeFile(m_editor->layout)) {
        m_promptedPairs.insert(key);
        openPrepareDialog(true);
    }
}

void ObjectEditor::openPrepareDialog(bool activation) {
    if (!m_editor || !m_editor->layout || !m_editor->project || !m_editor->layout->tileset_primary || !m_editor->layout->tileset_secondary) {
        QMessageBox::information(this, tr("Preparar tileset"), tr("Abra um mapa primeiro."));
        return;
    }
    Layout *layout = m_editor->layout;
    Project *project = m_editor->project;

    QDialog dlg(this);
    dlg.setWindowTitle(activation ? tr("Modo Objetos: como usar o tileset?") : tr("Preparar tileset / limites"));
    auto *lay = new QVBoxLayout(&dlg);
    auto *intro = new QLabel(tr("Tileset primario: <b>%1</b>, secundario: <b>%2</b>.<br>Escolha onde os metatiles novos (gerados ao gravar a compilacao) serao colocados:")
                             .arg(layout->tileset_primary->name, layout->tileset_secondary->name), &dlg);
    intro->setWordWrap(true);
    lay->addWidget(intro);
    auto *rAppend = new QRadioButton(tr("Continuar como esta: acrescentar so no fim do tileset (padrao, mais seguro)"), &dlg);
    auto *rFree = new QRadioButton(tr("Usar so os espacos livres: sobrescreve metatiles que NENHUM mapa usa (exige varredura)"), &dlg);
    auto *rClean = new QRadioButton(tr("Limpar todo o tilemap: ZERA os metatiles do tileset (DESTRUTIVO; mapas antigos ficam vazios)"), &dlg);
    lay->addWidget(rAppend); lay->addWidget(rFree); lay->addWidget(rClean);
    const ObjectPrepare::Mode cur = ObjectPrepare::readMode(layout);
    (cur == ObjectPrepare::FreeSlots ? rFree : cur == ObjectPrepare::Clean ? rClean : rAppend)->setChecked(true);

    auto *cleanBox = new QGroupBox(tr("Quais tilesets limpar (so no modo limpar)"), &dlg);
    auto *cb = new QHBoxLayout(cleanBox);
    auto *chkP = new QCheckBox(tr("Primario (afeta TODOS os mapas que o usam)"), cleanBox);
    auto *chkS = new QCheckBox(tr("Secundario"), cleanBox);
    chkS->setChecked(true);
    cb->addWidget(chkP); cb->addWidget(chkS);
    lay->addWidget(cleanBox);
    cleanBox->setEnabled(rClean->isChecked());
    connect(rClean, &QRadioButton::toggled, cleanBox, &QWidget::setEnabled);

    auto *report = new QPlainTextEdit(&dlg);
    report->setReadOnly(true);
    report->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    report->setMinimumHeight(180);
    lay->addWidget(report);

    auto *row = new QHBoxLayout();
    auto *btnScan = new QPushButton(tr("Varrer mapas"), &dlg);
    auto *btnLimits = new QPushButton(tr("Conferir limite de tiles (512)"), &dlg);
    auto *btnSetLimits = new QPushButton(tr("Ajustar para 512/1024"), &dlg);
    row->addWidget(btnScan); row->addWidget(btnLimits); row->addWidget(btnSetLimits);
    lay->addLayout(row);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    bb->button(QDialogButtonBox::Ok)->setText(tr("Aplicar escolha"));
    lay->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    connect(btnScan, &QPushButton::clicked, &dlg, [&, this] {
        const ObjectPrepare::Mode m = rClean->isChecked() ? ObjectPrepare::Clean : ObjectPrepare::FreeSlots;
        QProgressDialog prog(tr("Varrendo mapas..."), tr("Cancelar"), 0, 100, &dlg);
        prog.setWindowModality(Qt::WindowModal);
        prog.setMinimumDuration(0);
        const FreeScan sc = ObjectPrepare::scan(project, layout, m, [&](int c, int t) {
            prog.setMaximum(qMax(1, t)); prog.setValue(c);
            QApplication::processEvents();
            return !prog.wasCanceled();
        });
        prog.close();
        report->setPlainText(sc.text());
    });
    connect(btnLimits, &QPushButton::clicked, &dlg, [&] { report->setPlainText(ObjectPrepare::checkLimits(project).text()); });
    connect(btnSetLimits, &QPushButton::clicked, &dlg, [&, this] {
        const TileLimits lim = ObjectPrepare::checkLimits(project);
        report->setPlainText(lim.text());
        if (lim.ok && lim.isTarget()) return;
        if (QMessageBox::warning(&dlg, tr("Ajustar limites"),
                tr("Isto edita %1 (backup automatico). O codigo C do jogo tambem precisa suportar 512 tiles por tileset. Continuar?").arg(lim.filePath),
                QMessageBox::Yes | QMessageBox::Cancel) != QMessageBox::Yes) return;
        QString msg;
        ObjectPrepare::applyLimits(project, &msg);
        report->setPlainText(msg);
    });

    if (dlg.exec() != QDialog::Accepted) return;

    const ObjectPrepare::Mode chosen = rClean->isChecked() ? ObjectPrepare::Clean : rFree->isChecked() ? ObjectPrepare::FreeSlots : ObjectPrepare::AppendOnly;
    if (chosen == ObjectPrepare::Clean) {
        if (!chkP->isChecked() && !chkS->isChecked()) { QMessageBox::warning(this, tr("Limpar"), tr("Escolha ao menos um tileset.")); return; }
        if (QMessageBox::warning(this, tr("Limpar tilemap (1/2)"),
                tr("Isto ZERA todos os metatiles do(s) tileset(s) escolhido(s). Todo mapa antigo que os usa vai ficar vazio/quebrado. Um backup dos arquivos do tileset e feito antes, mas teste so numa COPIA do projeto. Continuar?"),
                QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes) return;
        bool okInput = false;
        const QString typed = QInputDialog::getText(this, tr("Limpar tilemap (2/2)"), tr("Confirmacao final: digite LIMPAR para continuar."), QLineEdit::Normal, QString(), &okInput);
        if (!okInput || typed.trimmed() != "LIMPAR") { QMessageBox::information(this, tr("Limpar"), tr("Cancelado. Nada foi alterado.")); return; }
        QString msg;
        const bool ok = ObjectPrepare::cleanMetatiles(layout, project, chkP->isChecked(), chkS->isChecked(), &msg);
        QMessageBox::information(this, ok ? tr("Limpeza feita") : tr("Limpeza falhou"), msg);
        if (!ok) return;
    }
    QString err;
    if (!ObjectPrepare::writeMode(layout, chosen, &err)) {
        QMessageBox::warning(this, tr("Preparar tileset"), tr("Nao consegui salvar o modo: %1").arg(err));
        return;
    }
    statusBar()->showMessage(tr("Modo de alocacao: %1").arg(ObjectPrepare::modeName(chosen)), 6000);
}

void ObjectEditor::ensureLoaded() {
    QString p, s;
    if (!currentPair(&p, &s)) return;
    const QString key = p + "|" + s;
    if (m_loaded && key == m_pairKey) return;
    if (m_loaded && m_dirty) {
        if (saveLibrary(false)) statusBar()->showMessage(tr("Biblioteca anterior salva automaticamente ao trocar de tileset."), 6000);
    }
    m_pairKey = key;
    m_savePath = libraryPath();
    m_cache.clear();
    m_undo.clear(); m_redo.clear();
    m_lib = ObjectLibrary();
    m_lib.primaryName = p; m_lib.secondaryName = s;
    m_dirty = false;
    if (QFileInfo::exists(m_savePath)) {
        QString err;
        if (m_lib.load(m_savePath, &err)) {
            statusBar()->showMessage(tr("Carregado: %1").arg(m_savePath), 8000);
        } else {
            QMessageBox::warning(this, tr("Objetos"), err);
            m_lib = ObjectLibrary(); m_lib.primaryName = p; m_lib.secondaryName = s;
        }
    } else {
        SliceLibrary slices;
        slices.build(m_editor->layout->tileset_primary, m_editor->layout->tileset_secondary);
        for (int l = 0; l < 3; l++) m_lib.layers[l].importSlices(slices.layer(l));
        m_dirty = true;
        statusBar()->showMessage(tr("Sem arquivo de objetos: fatias importadas do tileset (ainda nao salvo)."), 8000);
    }
    m_loaded = true;
    afterModelReplaced();
}

bool ObjectEditor::saveLibrary(bool askOnError) {
    if (!m_loaded) return true;
    QString err;
    if (!m_lib.save(m_savePath, &err)) {
        if (askOnError) QMessageBox::warning(this, tr("Objetos"), err);
        return false;
    }
    m_dirty = false;
    updateTitle();
    statusBar()->showMessage(tr("Salvo em %1").arg(m_savePath), 6000);
    return true;
}

void ObjectEditor::importFromTileset() {
    if (!m_loaded) return;
    SliceLibrary slices;
    slices.build(m_editor->layout->tileset_primary, m_editor->layout->tileset_secondary);
    pushUndo();
    int added = 0;
    for (int l = 0; l < 3; l++) added += m_lib.layers[l].importSlices(slices.layer(l));
    afterModelReplaced();
    if (added) markDirty();
    else { m_undo.removeLast(); }
    statusBar()->showMessage(tr("%1 fatia(s) nova(s) importada(s).").arg(added), 6000);
}

void ObjectEditor::closeEvent(QCloseEvent *e) {
    if (m_loaded && m_dirty) {
        const auto r = QMessageBox::question(this, tr("Objetos"), tr("Ha alteracoes nao salvas. Salvar antes de fechar?"),
                                             QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (r == QMessageBox::Cancel) { e->ignore(); return; }
        if (r == QMessageBox::Save && !saveLibrary(true)) { e->ignore(); return; }
        if (r == QMessageBox::Discard) { m_loaded = false; m_dirty = false; } // recarrega do arquivo na proxima abertura
    }
    QMainWindow::closeEvent(e);
}

// ---------------------------------------------------------------- edicao

void ObjectEditor::pushUndo() {
    m_undo.append(m_lib);
    if (m_undo.length() > 100) m_undo.removeFirst();
    m_redo.clear();
}

void ObjectEditor::undo() {
    if (m_undo.isEmpty()) return;
    m_redo.append(m_lib);
    m_lib = m_undo.takeLast();
    markDirty();
    afterModelReplaced();
}

void ObjectEditor::redo() {
    if (m_redo.isEmpty()) return;
    m_undo.append(m_lib);
    m_lib = m_redo.takeLast();
    markDirty();
    afterModelReplaced();
}

void ObjectEditor::markDirty() {
    m_dirty = true;
    updateTitle();
}

void ObjectEditor::afterModelReplaced() {
    for (int l = 0; l < 3; l++) {
        m_grids[l]->bind(&m_lib.layers[l], [this](const LayerSlice &s) { return renderSlice(s); });
        m_grids[l]->setTool(m_toolPaint->isChecked() ? ObjectGridWidget::PaintTile : ObjectGridWidget::SelectCells);
    }
    m_updatingUi = true;
    for (int l = 0; l < 3; l++) { m_colsSpin[l]->setValue(m_lib.layers[l].cols); m_rowsSpin[l]->setValue(m_lib.layers[l].rows); }
    m_updatingUi = false;
    updateBrush();
    updateAllGrids();
    updatePropsUi();
    updateTitle();
}

ObjectGridWidget *ObjectEditor::currentGrid() const { return m_grids[m_curLayer]; }

void ObjectEditor::onSelectionChanged(int layerNum) {
    m_curLayer = layerNum;
    for (int l = 0; l < 3; l++) if (l != layerNum) m_grids[l]->clearSelection();
    m_mapLayer[layerNum]->setChecked(true); // escolher da camada N sugere pintar na camada N do mapa
    updatePropsUi();
    updateMapBrush();
}

// Pincel do mapa = celulas selecionadas na camada atual desta janela.
void ObjectEditor::updateMapBrush() {
    ObjectPaintState &st = objectPaintState();
    st.brush.clear();
    st.brushW = st.brushH = 0;
    ObjectGridWidget *g = m_grids[m_curLayer];
    if (m_loaded && g->hasSelection()) {
        const QRect r = g->selection();
        const ObjectLayer &layer = m_lib.layers[m_curLayer];
        st.brushW = r.width(); st.brushH = r.height();
        for (int y = r.top(); y <= r.bottom(); y++) for (int x = r.left(); x <= r.right(); x++) st.brush.append(layer.at(x, y).slice);
    }
    if (!m_mapBrushInfo) return;
    if (st.brushW > 0) m_mapBrushInfo->setText(tr("Pincel: %1x%2 celula(s) da camada %3").arg(st.brushW).arg(st.brushH).arg(m_curLayer + 1));
    else m_mapBrushInfo->setText(tr("Pincel vazio: selecione celulas nas areas acima."));
}

void ObjectEditor::applyMapTool() {
    ObjectPaintState &st = objectPaintState();
    st.activeLayer = m_mapLayer[1]->isChecked() ? 1 : (m_mapLayer[2]->isChecked() ? 2 : 0);
    if (!projectConfig.tripleLayerMetatilesEnabled) st.tool = ObjectPaintState::Off;
    else st.tool = m_mapPaint->isChecked() ? ObjectPaintState::Paint : (m_mapErase->isChecked() ? ObjectPaintState::Erase : ObjectPaintState::Off);
    updateMapBrush();
}

void ObjectEditor::hideEvent(QHideEvent *e) {
    QMainWindow::hideEvent(e);
    m_mapOff->setChecked(true); // ferramenta de mapa nunca fica ligada com a janela escondida
}

void ObjectEditor::onSizeChanged(int layerNum) {
    if (m_updatingUi || !m_loaded) return;
    ObjectLayer &layer = m_lib.layers[layerNum];
    const int nc = m_colsSpin[layerNum]->value(), nr = m_rowsSpin[layerNum]->value();
    if (nc == layer.cols && nr == layer.rows) return;
    pushUndo();
    if (!layer.resize(nc, nr, false)) {
        m_undo.removeLast();
        m_updatingUi = true;
        m_colsSpin[layerNum]->setValue(layer.cols);
        m_rowsSpin[layerNum]->setValue(layer.rows);
        m_updatingUi = false;
        statusBar()->showMessage(tr("Nao e possivel reduzir: ha celulas usadas fora do novo tamanho. Apague-as antes."), 8000);
        return;
    }
    m_grids[layerNum]->refreshLayout();
    markDirty();
    updateAllGrids();
}

void ObjectEditor::copySelection(bool cut) {
    ObjectGridWidget *g = currentGrid();
    if (!m_loaded || !g->hasSelection() || !m_toolSelect->isChecked()) return;
    const QRect r = g->selection();
    const ObjectLayer &layer = m_lib.layers[m_curLayer];
    m_clip.w = r.width(); m_clip.h = r.height(); m_clip.cells.clear();
    for (int y = r.top(); y <= r.bottom(); y++) for (int x = r.left(); x <= r.right(); x++) {
        ObjectCell c = layer.at(x, y);
        c.independent = false;
        m_clip.cells.append(c);
    }
    m_clip.valid = true;
    statusBar()->showMessage(tr("%1 celula(s) %2.").arg(r.width() * r.height()).arg(cut ? tr("recortada(s)") : tr("copiada(s)")), 4000);
    if (cut) clearSelectionCells();
}

void ObjectEditor::clearSelectionCells() {
    ObjectGridWidget *g = currentGrid();
    if (!m_loaded || !g->hasSelection() || !m_toolSelect->isChecked()) return;
    pushUndo();
    ObjectLayer &layer = m_lib.layers[m_curLayer];
    const QRect r = g->selection();
    for (int y = r.top(); y <= r.bottom(); y++) for (int x = r.left(); x <= r.right(); x++) layer.at(x, y) = ObjectCell();
    markDirty(); updateAllGrids(); updatePropsUi();
}

void ObjectEditor::pasteClipboard() {
    ObjectGridWidget *g = currentGrid();
    if (!m_loaded || !m_clip.valid || !m_toolSelect->isChecked()) return;
    ObjectLayer &layer = m_lib.layers[m_curLayer];
    const QPoint origin = g->hasSelection() ? g->selection().topLeft() : QPoint(0, 0);
    pushUndo();
    int w = 0, h = 0;
    for (int cy = 0; cy < m_clip.h; cy++) for (int cx = 0; cx < m_clip.w; cx++) {
        const int x = origin.x() + cx, y = origin.y() + cy;
        if (x >= layer.cols || y >= layer.rows) continue; // fora da area: ignora
        layer.at(x, y) = m_clip.cells.at(cy * m_clip.w + cx);
        w = qMax(w, cx + 1); h = qMax(h, cy + 1);
    }
    g->setSelection(QRect(origin, QSize(qMax(w, 1), qMax(h, 1))));
    markDirty(); updateAllGrids(); updatePropsUi();
}

void ObjectEditor::applyProp(int which, int value) {
    if (m_updatingUi || !m_loaded) return;
    ObjectGridWidget *g = currentGrid();
    if (!g->hasSelection()) return;
    pushUndo();
    ObjectLayer &layer = m_lib.layers[m_curLayer];
    const QRect r = g->selection();
    for (int y = r.top(); y <= r.bottom(); y++) for (int x = r.left(); x <= r.right(); x++) {
        ObjectCell &c = layer.at(x, y);
        if (which == 0) c.behavior = value; else if (which == 1) c.terrain = value; else c.encounter = value;
    }
    markDirty(); updateAllGrids();
}

// ---------------------------------------------------------------- ui

void ObjectEditor::updateTitle() {
    setWindowTitle(tr("Objetos (etapa 4)%1").arg(m_dirty ? " *" : ""));
}

void ObjectEditor::updateAllGrids() {
    for (int l = 0; l < 3; l++) {
        m_grids[l]->refreshLayout();
        int used = 0;
        for (const ObjectCell &c : m_lib.layers[l].cells) if (!c.isEmpty()) used++;
        int aliases = 0;
        for (int a : m_lib.layers[l].computeAliases()) if (a >= 0) aliases++;
        m_titles[l]->setText(tr("%1 celula(s) usada(s), %2 alias").arg(used).arg(aliases));
    }
    updateMapBrush();
    m_summary->setText(tr("Arquivo: %1%2  |  Legenda: = alias, I independente, P propriedades.")
        .arg(m_savePath).arg(m_dirty ? tr("  (alteracoes nao salvas)") : QString()));
}

void ObjectEditor::updatePropsUi() {
    m_updatingUi = true;
    ObjectGridWidget *g = currentGrid();
    bool enable = m_loaded && g->hasSelection();
    for (int i = 0; i < 3; i++) { m_propSpin[i]->setEnabled(enable && m_propSpin[i]->maximum() > 0); }
    m_independent->setEnabled(enable);
    if (!enable) {
        m_cellInfo->setText(tr("Selecione uma celula (qualquer ferramenta)."));
        for (int i = 0; i < 3; i++) m_propSpin[i]->setValue(-1);
        m_independent->setChecked(false);
    } else {
        const ObjectLayer &layer = m_lib.layers[m_curLayer];
        const QRect r = g->selection();
        const ObjectCell &c = layer.at(r.x(), r.y());
        const int a = layer.computeAliases().at(r.y() * layer.cols + r.x());
        QString info = tr("Camada %1, celula (%2,%3)").arg(m_curLayer + 1).arg(r.x()).arg(r.y());
        if (r.width() * r.height() > 1) info += tr(" (+%1 selecionada(s); mostra a primeira)").arg(r.width() * r.height() - 1);
        if (c.isEmpty()) info += tr(" - vazia");
        else if (a >= 0) info += tr(" - ALIAS de (%1,%2)").arg(a % layer.cols).arg(a / layer.cols);
        m_cellInfo->setText(info);
        m_propSpin[0]->setValue(c.behavior);
        m_propSpin[1]->setValue(c.terrain);
        m_propSpin[2]->setValue(c.encounter);
        m_independent->setChecked(c.independent);
    }
    m_updatingUi = false;
}

QImage ObjectEditor::renderTile(int tileId, int palette, bool xflip, bool yflip, const QList<QList<QRgb>> &palettes) const {
    const Layout *layout = m_editor->layout;
    QImage img = getColoredTileImage(tileId, layout->tileset_primary, layout->tileset_secondary, palettes.value(palette));
    if (img.colorCount()) { // cor 0 transparente
        QColor c(img.color(0)); c.setAlpha(0); img.setColor(0, c.rgba());
    }
    Tile(static_cast<uint16_t>(tileId), xflip, yflip, static_cast<uint16_t>(palette)).flip(&img);
    return img;
}

QImage ObjectEditor::renderSlice(const LayerSlice &slice) {
    const quint64 key = slice.key();
    auto it = m_cache.constFind(key);
    if (it != m_cache.constEnd()) return it.value();
    QImage out(16, 16, QImage::Format_RGBA8888);
    out.fill(Qt::transparent);
    const Layout *layout = m_editor ? m_editor->layout : nullptr;
    if (layout && layout->tileset_primary) {
        const QList<QList<QRgb>> palettes = Tileset::getBlockPalettes(layout->tileset_primary, layout->tileset_secondary);
        QPainter painter(&out);
        for (int t = 0; t < 4; t++) {
            const Tile &tile = slice.tiles[t];
            painter.drawImage((t % 2) * 8, (t / 2) * 8, renderTile(tile.tileId, tile.palette, tile.xflip, tile.yflip, palettes));
        }
    }
    m_cache.insert(key, out);
    return out;
}

void ObjectEditor::rebuildPicker() {
    const Layout *layout = m_editor ? m_editor->layout : nullptr;
    if (!layout || !layout->tileset_primary) return;
    const QList<QList<QRgb>> palettes = Tileset::getBlockPalettes(layout->tileset_primary, layout->tileset_secondary);
    QList<int> ids; QList<QImage> images;
    const Tileset *sets[2] = { layout->tileset_primary, layout->tileset_secondary };
    for (const Tileset *ts : sets) {
        if (!ts) continue;
        for (int i = 0; i < ts->numTiles(); i++) {
            const int id = ts->firstTileId() + i;
            ids.append(id);
            images.append(renderTile(id, m_paletteSpin->value(), false, false, palettes));
        }
    }
    m_picker->setTiles(ids, images);
}

void ObjectEditor::updateBrush() {
    m_brush.tileId = m_picker->selectedTile();
    m_brush.palette = m_paletteSpin->value();
    m_brush.xflip = m_flipH->isChecked();
    m_brush.yflip = m_flipV->isChecked();
    for (int l = 0; l < 3; l++) m_grids[l]->setBrush(m_brush);
    const Layout *layout = m_editor ? m_editor->layout : nullptr;
    if (layout && layout->tileset_primary) {
        const QList<QList<QRgb>> palettes = Tileset::getBlockPalettes(layout->tileset_primary, layout->tileset_secondary);
        QImage img = renderTile(m_brush.tileId, m_brush.palette, m_brush.xflip, m_brush.yflip, palettes);
        QImage bg(8, 8, QImage::Format_RGBA8888);
        bg.fill(QColor(90, 90, 90));
        QPainter p(&bg); p.drawImage(0, 0, img); p.end();
        m_brushPreview->setPixmap(QPixmap::fromImage(bg.scaled(48, 48, Qt::KeepAspectRatio, Qt::FastTransformation)));
    }
}
