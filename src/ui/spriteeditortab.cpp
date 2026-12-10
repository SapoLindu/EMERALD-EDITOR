#include "spriteeditortab.h"

#include "log.h"
#include "speciesdata.h"

#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QProcess>
#include <cstring>
#include <QTimer>
#include <QStandardPaths>
#include <QUrl>
#include <QCursor>
#include <QHash>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QRegularExpression>
#include <algorithm>
#include <QButtonGroup>
#include <QComboBox>
#include <QColorDialog>
#include <QEvent>
#include <QFile>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollArea>
#include <QStyle>
#include <QVariantAnimation>
#include <QEasingCurve>
#include <cmath>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <cstdlib>

namespace {
const int kZooms[] = {1, 2, 3, 4, 6, 8, 12, 16, 24, 32};
const int kZoomCount = int(sizeof(kZooms) / sizeof(kZooms[0]));
const int kMaxUndo = 100;
const int kPanelW = 177;

int floorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

// O GBA usa 5 bits por canal: so existem multiplos de 8.
QRgb toGba(const QColor &c) { return qRgb(c.red() & 0xF8, c.green() & 0xF8, c.blue() & 0xF8); }

// gbagfx le JASC-PAL com fim de linha CRLF
bool writeJasc(const QString &path, const QVector<QRgb> &colors) {
    QByteArray out = "JASC-PAL\r\n0100\r\n" + QByteArray::number(colors.size()) + "\r\n";
    for (QRgb c : colors)
        out += QByteArray::number(qRed(c)) + ' ' + QByteArray::number(qGreen(c)) + ' ' + QByteArray::number(qBlue(c)) + "\r\n";
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(out);
    return f.commit();
}

void backup(const QString &full) {
    QFile::remove(full + QStringLiteral(".prev"));
    QFile::copy(full, full + QStringLiteral(".prev"));
}
} // namespace

// ---------------------------------------------------------------- canvas
class SpriteCanvas : public QWidget {
public:
    explicit SpriteCanvas(SpriteEditorTab *t) : tab(t) {
        setMouseTracking(true);
        setCursor(Qt::CrossCursor);
    }
    void rebuild() {
        const QImage &im = tab->img;
        colored = QImage(im.size(), QImage::Format_ARGB32);
        for (int y = 0; y < im.height(); y++) {
            const uchar *s = im.constScanLine(y);
            QRgb *d = reinterpret_cast<QRgb *>(colored.scanLine(y));
            for (int x = 0; x < im.width(); x++)
                d[x] = s[x] == 0 ? qRgba(0, 0, 0, 0) : (tab->pal.value(s[x], qRgb(0, 0, 0)) | 0xFF000000u);
        }
        setFixedSize(qRound(im.width() * tab->zoom), qRound(im.height() * tab->zoom));
        update();
    }

protected:
    void paintEvent(QPaintEvent *e) override {
        QPainter p(this);
        const QRect r = e->rect();
        const int c = 8; // xadrez da cor 0 (transparente)
        for (int y = floorDiv(r.top(), c) * c; y <= r.bottom(); y += c)
            for (int x = floorDiv(r.left(), c) * c; x <= r.right(); x += c)
                p.fillRect(x, y, c, c, tab->bgCustom ? QColor(tab->bgRgb) : (((x / c + y / c) & 1) ? QColor(204, 204, 204) : QColor(244, 244, 244)));
        p.drawImage(QRect(0, 0, width(), height()), colored);
        const double z = tab->zoom;
        const int iw = tab->img.width(), ih = tab->img.height();
        if (tab->grid > 0) {
            p.setPen(QColor(0, 0, 0, 80));
            for (int x = tab->grid; x < iw; x += tab->grid) p.drawLine(x * z, 0, x * z, height());
            for (int y = tab->grid; y < ih; y += tab->grid) p.drawLine(0, y * z, width(), y * z);
        }
        if (ih > iw) { // divisao entre quadros da folha
            QPen pen(QColor(255, 160, 0));
            pen.setWidth(2);
            p.setPen(pen);
            for (int y = iw; y < ih; y += iw) p.drawLine(0, y * z, width(), y * z);
        }
        if (tab->selRect.isValid()) {
            const QRect sr = tab->selRect;
            const int sx0 = qRound(sr.left() * z), sy0 = qRound(sr.top() * z);
            const int sx1 = qRound((sr.right() + 1) * z), sy1 = qRound((sr.bottom() + 1) * z);
            p.fillRect(QRect(sx0, sy0, sx1 - sx0, sy1 - sy0), QColor(0, 120, 255, 50));
            p.setBrush(Qt::NoBrush);
            p.setPen(QColor(0, 0, 0));
            p.drawRect(sx0, sy0, sx1 - sx0 - 1, sy1 - sy0 - 1);
            QPen dash(QColor(255, 255, 255));
            dash.setStyle(Qt::DashLine);
            p.setPen(dash);
            p.drawRect(sx0, sy0, sx1 - sx0 - 1, sy1 - sy0 - 1);
        }
        if (tab->linePreview && tab->hasAnchor) {
            const QColor lc(tab->pal.value(tab->sel, qRgb(0, 0, 0)));
            const QVector<QPoint> pts = SpriteEditorTab::linePoints(tab->anchorPx, tab->hover);
            for (const QPoint &q : pts) {
                if (q.x() < 0 || q.y() < 0 || q.x() >= iw || q.y() >= ih) continue;
                const int qx0 = qRound(q.x() * z), qy0 = qRound(q.y() * z);
                const int qw = qRound((q.x() + 1) * z) - qx0, qh = qRound((q.y() + 1) * z) - qy0;
                p.fillRect(qx0, qy0, qw, qh, lc);
                if (z >= 4) {
                    p.setBrush(Qt::NoBrush);
                    p.setPen(QColor(255, 255, 255, 160));
                    p.drawRect(qx0, qy0, qw - 1, qh - 1);
                }
            }
        }
        const QPoint h = tab->hover;
        if (h.x() >= 0 && h.y() >= 0 && h.x() < iw && h.y() < ih) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QColor(0, 0, 0));
            const int hx0 = qRound(h.x() * z), hy0 = qRound(h.y() * z);
            const int hw = qRound((h.x() + 1) * z) - hx0, hh = qRound((h.y() + 1) * z) - hy0;
            p.drawRect(hx0, hy0, hw - 1, hh - 1);
            if (z >= 4) {
                p.setPen(QColor(255, 255, 255));
                p.drawRect(hx0 + 1, hy0 + 1, hw - 3, hh - 3);
            }
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::MiddleButton) { panStart(e->globalPos()); return; }
        if (e->button() == Qt::LeftButton) tab->strokeBegin(toPx(e->pos()));
        else if (e->button() == Qt::RightButton) tab->pickAt(toPx(e->pos()));
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (panning) { panMove(e->globalPos()); return; }
        const QPoint px = toPx(e->pos());
        tab->hoverAt(px);
        if (e->buttons() & Qt::LeftButton) tab->strokeTo(px);
        else if (e->buttons() & Qt::RightButton) tab->pickAt(px);
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() == Qt::MiddleButton && panning) { panEnd(); return; }
        if (e->button() == Qt::LeftButton) tab->strokeEnd();
    }
    void leaveEvent(QEvent *) override { tab->hoverAt(QPoint(-1, -1)); }
    void wheelEvent(QWheelEvent *e) override {
        handleWheel(e, mapTo(tab->scroll->viewport(), e->pos()));
    }
    bool eventFilter(QObject *o, QEvent *ev) override {
        if (o == tab->scroll->viewport()) {
            const QEvent::Type t = ev->type();
            if (t == QEvent::MouseButtonPress && static_cast<QMouseEvent *>(ev)->button() == Qt::MiddleButton) {
                panStart(static_cast<QMouseEvent *>(ev)->globalPos());
                return true;
            }
            if (t == QEvent::MouseMove && panning) {
                panMove(static_cast<QMouseEvent *>(ev)->globalPos());
                return true;
            }
            if (t == QEvent::MouseButtonRelease && panning && static_cast<QMouseEvent *>(ev)->button() == Qt::MiddleButton) {
                panEnd();
                return true;
            }
        }
        if (ev->type() == QEvent::Wheel && o == tab->scroll->viewport()) {
            auto *we = static_cast<QWheelEvent *>(ev);
            handleWheel(we, we->pos());
            return true;
        }
        return QWidget::eventFilter(o, ev);
    }
    void panStart(const QPoint &g) {
        panning = true;
        panLast = g;
        setCursor(Qt::ClosedHandCursor);
        tab->scroll->viewport()->setCursor(Qt::ClosedHandCursor);
    }
    void panMove(const QPoint &g) {
        const QPoint d = g - panLast;
        panLast = g;
        QScrollBar *hb = tab->scroll->horizontalScrollBar();
        QScrollBar *vb = tab->scroll->verticalScrollBar();
        hb->setValue(hb->value() - d.x());
        vb->setValue(vb->value() - d.y());
    }
    void panEnd() {
        panning = false;
        setCursor(Qt::CrossCursor);
        tab->scroll->viewport()->unsetCursor();
    }
    void handleWheel(QWheelEvent *e, const QPoint &vp) {
        const int dx = e->angleDelta().x(), dy = e->angleDelta().y();
        const Qt::KeyboardModifiers m = e->modifiers();
        QScrollBar *hb = tab->scroll->horizontalScrollBar();
        QScrollBar *vb = tab->scroll->verticalScrollBar();
        if (dx != 0 && qAbs(dx) > qAbs(dy)) hb->setValue(hb->value() - dx);
        else if (dy != 0 && (m & Qt::ShiftModifier)) hb->setValue(hb->value() - dy);
        else if (dy != 0 && (m & Qt::ControlModifier)) vb->setValue(vb->value() - dy);
        else if (dy != 0) zoomAt(std::pow(1.0015, dy), vp);
        e->accept();
    }
    void zoomAt(double factor, const QPoint &vp) {
        const bool running = anim && anim->state() == QAbstractAnimation::Running;
        const double cur = tab->zoom;
        const double base = running ? targetZoom : cur;
        const double nz = qBound(1.0, base * factor, 64.0);
        if (qFuzzyCompare(nz, base)) return;
        targetZoom = nz;
        const QPoint origin = pos(); // posicao real do canvas dentro do viewport (inclui centralizacao)
        animFx = (vp.x() - origin.x()) / cur;
        animFy = (vp.y() - origin.y()) / cur;
        animVp = vp;
        if (!anim) {
            anim = new QVariantAnimation(this);
            anim->setDuration(110);
            anim->setEasingCurve(QEasingCurve::OutCubic);
            connect(anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { applyZoom(v.toDouble()); });
        }
        anim->stop();
        anim->setStartValue(cur);
        anim->setEndValue(nz);
        anim->start();
    }
    void applyZoom(double z) {
        tab->zoom = z;
        setFixedSize(qRound(tab->img.width() * z), qRound(tab->img.height() * z));
        update();
        tab->zoomLabel->setText(QStringLiteral("%1%").arg(qRound(z * 100)));
        tab->scroll->horizontalScrollBar()->setValue(qRound(animFx * z) - animVp.x());
        tab->scroll->verticalScrollBar()->setValue(qRound(animFy * z) - animVp.y());
    }

private:
    QPoint toPx(const QPoint &p) const { return QPoint(int(std::floor(p.x() / tab->zoom)), int(std::floor(p.y() / tab->zoom))); }
    SpriteEditorTab *tab;
    QImage colored;
    QVariantAnimation *anim = nullptr;
    bool panning = false;
    QPoint panLast;
    double targetZoom = 1.0, animFx = 0.0, animFy = 0.0;
    QPoint animVp;
};

// ---------------------------------------------------------------- paleta
class PaletteView : public QWidget {
public:
    static const int kCell = 44;
    static const int kCols = 4;
    explicit PaletteView(SpriteEditorTab *t) : tab(t) {
        setMouseTracking(true);
        setFixedSize(kCols * kCell + 1, 4 * kCell + 1);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        for (int i = 0; i < 16; i++) {
            const QRect r = cellRect(i);
            if (i == 0) {
                const int h = kCell / 2;
                p.fillRect(r, QColor(244, 244, 244));
                p.fillRect(r.x(), r.y(), h, h, QColor(204, 204, 204));
                p.fillRect(r.x() + h, r.y() + h, h, h, QColor(204, 204, 204));
            } else {
                p.fillRect(r, QColor(tab->pal.value(i, qRgb(0, 0, 0))));
            }
            p.setPen(QColor(80, 80, 80));
            p.drawRect(r);
        }
        const QRect s = cellRect(tab->sel);
        p.setPen(QColor(0, 0, 0));
        p.drawRect(s.adjusted(1, 1, -1, -1));
        p.drawRect(s.adjusted(4, 4, -4, -4));
        p.setPen(QColor(255, 255, 255));
        p.drawRect(s.adjusted(2, 2, -2, -2));
        p.drawRect(s.adjusted(3, 3, -3, -3));
    }
    void mousePressEvent(QMouseEvent *e) override {
        const int i = indexAt(e->pos());
        if (i >= 0) tab->selectColor(i);
    }
    void mouseMoveEvent(QMouseEvent *e) override { tab->paletteHover(indexAt(e->pos())); }
    void leaveEvent(QEvent *) override { tab->paletteHover(-1); }

private:
    QRect cellRect(int i) const { return QRect((i % kCols) * kCell, (i / kCols) * kCell, kCell, kCell); }
    int indexAt(const QPoint &p) const {
        if (p.x() < 0 || p.y() < 0 || p.x() >= kCols * kCell || p.y() >= 4 * kCell) return -1;
        return (p.y() / kCell) * kCols + p.x() / kCell;
    }
    SpriteEditorTab *tab;
};

// ---------------------------------------------------------------- seletor de cor
// Em cima: saturacao (horizontal) e brilho (vertical). Embaixo: matiz.
class SpriteColorField : public QWidget {
public:
    static const int kSvH = 110;
    static const int kGap = 6;
    static const int kHueH = 18;
    explicit SpriteColorField(SpriteEditorTab *t) : tab(t) {
        setFixedSize(kPanelW, kSvH + kGap + kHueH);
        setCursor(Qt::CrossCursor);
    }
    void setColor(QRgb c) {
        const QColor q(c);
        if (q.hsvSaturationF() > 0) h = q.hsvHueF(); // cinza nao tem matiz: mantem a barra
        s = q.hsvSaturationF();
        v = q.valueF();
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        if (!isEnabled()) p.setOpacity(0.3);
        const QRect sv(0, 0, width(), kSvH);
        p.fillRect(sv, QColor::fromHsvF(h, 1, 1));
        QLinearGradient white(0, 0, width() - 1, 0);
        white.setColorAt(0, QColor(255, 255, 255, 255));
        white.setColorAt(1, QColor(255, 255, 255, 0));
        p.fillRect(sv, white);
        QLinearGradient black(0, 0, 0, kSvH - 1);
        black.setColorAt(0, QColor(0, 0, 0, 0));
        black.setColorAt(1, QColor(0, 0, 0, 255));
        p.fillRect(sv, black);
        QLinearGradient hue(0, 0, width() - 1, 0);
        for (int i = 0; i <= 6; i++) hue.setColorAt(i / 6.0, QColor::fromHsv((i * 60) % 360, 255, 255));
        p.fillRect(QRect(0, kSvH + kGap, width(), kHueH), hue);

        const QPoint m(qRound(s * (width() - 1)), qRound((1 - v) * (kSvH - 1)));
        p.setPen(QColor(0, 0, 0));
        p.drawEllipse(m, 5, 5);
        p.setPen(QColor(255, 255, 255));
        p.drawEllipse(m, 4, 4);
        const int hx = qBound(0, qRound(h * (width() - 1)), width() - 4);
        p.setPen(QColor(0, 0, 0));
        p.drawRect(hx, kSvH + kGap, 3, kHueH - 1);
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton) return;
        drag = e->pos().y() < kSvH ? 1 : (e->pos().y() >= kSvH + kGap ? 2 : 0);
        if (!drag) return;
        tab->colorEditBegin();
        apply(e->pos());
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (drag) apply(e->pos());
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton || !drag) return;
        drag = 0;
        tab->colorEditEnd();
    }

private:
    void apply(const QPoint &p) {
        const qreal x = qBound(0.0, p.x() / qreal(width() - 1), 1.0);
        if (drag == 1) {
            s = x;
            v = 1.0 - qBound(0.0, p.y() / qreal(kSvH - 1), 1.0);
        } else {
            h = x;
        }
        update();
        tab->colorEditChange(toGba(QColor::fromHsvF(h, s, v)));
    }
    SpriteEditorTab *tab;
    qreal h = 0, s = 0, v = 0;
    int drag = 0;
};

// ---------------------------------------------------------------- aba
bool SpriteEditorTab::paletteMatches(const QString &fullPath, const QVector<QRgb> &colors) {
    if (!fullPath.endsWith(QStringLiteral(".pal")) || !QFile::exists(fullPath) || colors.size() < 16) return false;
    const QVector<QRgb> disk = SpeciesData::loadPalette(fullPath);
    if (disk.size() < 16) return false;
    for (int i = 1; i < 16; i++)
        if ((disk[i] & 0x00F8F8F8u) != (colors[i] & 0x00F8F8F8u)) return false;
    return true;
}

SpriteEditorTab::SpriteEditorTab(const QString &dir, const QString &relPath, const QImage &sheet,
                                 const QVector<QRgb> &viewPal, const QVector<QRgb> &fp,
                                 const QString &paletteRel, const QString &normalRel, QWidget *parent)
    : QWidget(parent), projectDir(dir), rel(relPath), palRel(paletteRel), normalPalRel(normalRel),
      img(sheet), savedImg(sheet), pal(viewPal), filePal(fp) {
    if (!palRel.isEmpty()) pal = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + palRel);
    while (pal.size() < 16) pal.append(qRgb(0, 0, 0));
    savedPal = pal;

    // ---- topo ----
    gridCombo = new QComboBox;
    gridCombo->addItem(QString::fromUtf8("Nenhuma"), 0);
    gridCombo->addItem(QStringLiteral("8x8"), 8);
    gridCombo->addItem(QStringLiteral("16x16"), 16);
    gridCombo->addItem(QStringLiteral("32x32"), 32);
    gridCombo->setCurrentIndex(1);
    gridCombo->setFocusPolicy(Qt::NoFocus);
    auto *zoomOut = new QToolButton;
    zoomOut->setText(QString::fromUtf8("−"));
    zoomOut->setFocusPolicy(Qt::NoFocus);
    auto *zoomIn = new QToolButton;
    zoomIn->setText(QStringLiteral("+"));
    zoomIn->setFocusPolicy(Qt::NoFocus);
    zoomLabel = new QLabel;
    zoomLabel->setMinimumWidth(52);
    zoomLabel->setAlignment(Qt::AlignCenter);
    auto *saveBtn = new QPushButton(QString::fromUtf8("Salvar (Ctrl+S)"));
    saveBtn->setFocusPolicy(Qt::NoFocus);
    auto *top = new QHBoxLayout;
    top->addWidget(new QLabel(QString::fromUtf8("Grade:")));
    top->addWidget(gridCombo);
    {
        auto *bgBtn = new QPushButton(QString::fromUtf8("Fundo..."));
        bgBtn->setFocusPolicy(Qt::NoFocus);
        bgBtn->setToolTip(QString::fromUtf8("Escolhe a cor do fundo (atrás dos pixels transparentes). Não altera o sprite."));
        auto *bgReset = new QPushButton(QString::fromUtf8("Xadrez"));
        bgReset->setFocusPolicy(Qt::NoFocus);
        bgReset->setToolTip(QString::fromUtf8("Volta ao fundo xadrez padrão"));
        top->addSpacing(8);
        top->addWidget(bgBtn);
        top->addWidget(bgReset);
        connect(bgBtn, &QPushButton::clicked, this, [this]() {
            const QColor init = bgCustom ? QColor(bgRgb) : QColor(244, 244, 244);
            const QColor chosen = QColorDialog::getColor(init, this, QString::fromUtf8("Cor do fundo"));
            if (!chosen.isValid()) return;
            bgRgb = chosen.rgb();
            bgCustom = true;
            canvas->update();
        });
        connect(bgReset, &QPushButton::clicked, this, [this]() {
            bgCustom = false;
            canvas->update();
        });
    }
    top->addSpacing(16);
    top->addWidget(new QLabel(QStringLiteral("Zoom:")));
    top->addWidget(zoomOut);
    top->addWidget(zoomLabel);
    top->addWidget(zoomIn);
    top->addStretch(1);
    auto *hintLbl = new QLabel(QString::fromUtf8("Esq pinta · Dir pega cor · Ctrl+Z desfaz"));
    hintLbl->setToolTip(QString::fromUtf8("Esquerdo pinta · Direito pega a cor · Ctrl+Z desfaz · B pincel · E borracha"));
    top->addWidget(hintLbl);
    top->addSpacing(12);
    top->addWidget(saveBtn);

    // ---- esquerda: paleta + editor de cor ----
    paletteView = new PaletteView(this);
    colorField = new SpriteColorField(this);
    colorLabel = new QLabel;
    colorLabel->setWordWrap(true);
    colorLabel->setFixedWidth(kPanelW);
    auto *leftCol = new QVBoxLayout;
    leftCol->addWidget(new QLabel(QString::fromUtf8("Paleta (16 cores)")));
    leftCol->addWidget(paletteView);
    paletteView->setToolTip(QString::fromUtf8("Mouse aqui + Ctrl+C copia a paleta · Ctrl+V cola"));
    shinyBtn = new QPushButton;
    shinyBtn->setFocusPolicy(Qt::NoFocus);
    auto *impBtn = new QPushButton(QString::fromUtf8("Importar"));
    impBtn->setFocusPolicy(Qt::NoFocus);
    auto *expBtn = new QPushButton(QString::fromUtf8("Exportar"));
    expBtn->setFocusPolicy(Qt::NoFocus);
    shinyBtn->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    leftCol->addWidget(shinyBtn);
    impBtn->setToolTip(QString::fromUtf8("Importar paleta de um arquivo .pal"));
    expBtn->setToolTip(QString::fromUtf8("Salvar a paleta em um arquivo .pal"));
    auto *palRow = new QHBoxLayout;
    palRow->setContentsMargins(0, 0, 0, 0);
    palRow->setSpacing(4);
    palRow->addWidget(impBtn);
    palRow->addWidget(expBtn);
    leftCol->addLayout(palRow);
    connect(shinyBtn, &QPushButton::clicked, this, [this]() { toggleShiny(); });
    connect(impBtn, &QPushButton::clicked, this, [this]() { importPal(); });
    connect(expBtn, &QPushButton::clicked, this, [this]() { exportPal(); });
    updateShinyBtn();
    leftCol->addWidget(colorField);
    leftCol->addWidget(colorLabel);
    leftCol->addStretch(1);

    // ---- centro ----
    canvas = new SpriteCanvas(this);
    scroll = new QScrollArea;
    scroll->setWidget(canvas);
    scroll->setAlignment(Qt::AlignCenter);
    scroll->viewport()->installEventFilter(canvas);
    scroll->setBackgroundRole(QPalette::Dark);

    // ---- direita: ferramentas ----
    auto *rightCol = new QVBoxLayout;
    auto *group = new QButtonGroup(this);
    const char *names[5] = {"Pincel\n(B)", "Borracha\n(E)", "Seleção\n(S)", "Balde\n(G)", "Conta-\ngotas (I)"};
    const char *tips[5] = {"Pinta com a cor selecionada", "Pinta com a cor 0 (transparente)",
                           "Arraste para selecionar uma área · Ctrl+C copia a área · Ctrl+V cola sob o mouse · Esc limpa",
                           "Preenche a área contígua de mesmo índice com a cor selecionada",
                           "Pega a cor de qualquer lugar da tela (Espaço confirma) e aplica na cor selecionada da paleta"};
    for (int i = 0; i < 5; i++) {
        toolBtn[i] = new QToolButton;
        toolBtn[i]->setText(QString::fromUtf8(names[i]));
        toolBtn[i]->setToolTip(QString::fromUtf8(tips[i]));
        toolBtn[i]->setCheckable(true);
        toolBtn[i]->setFixedSize(76, 50);
        toolBtn[i]->setFocusPolicy(Qt::NoFocus);
        group->addButton(toolBtn[i], i);
        rightCol->addWidget(toolBtn[i]);
        connect(toolBtn[i], &QToolButton::clicked, this, [this, i]() { setTool(i); });
    }
    toolBtn[0]->setChecked(true);
    rightCol->addStretch(1);

    auto *mid = new QHBoxLayout;
    leftCol->setContentsMargins(0, 0, 0, 0);
    auto *leftBox = new QWidget;
    leftBox->setLayout(leftCol);
    auto *leftScroll = new QScrollArea;
    leftScroll->setWidget(leftBox);
    leftScroll->setWidgetResizable(true);
    leftScroll->setFrameShape(QFrame::NoFrame);
    leftScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    leftScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    leftBox->setAutoFillBackground(false);
    leftScroll->viewport()->setAutoFillBackground(false);
    leftScroll->setFixedWidth(qMax(kPanelW, leftBox->sizeHint().width())
                              + leftScroll->style()->pixelMetric(QStyle::PM_ScrollBarExtent) + 4);
    mid->addWidget(leftScroll);
    mid->addWidget(scroll, 1);
    mid->addLayout(rightCol);

    statusLabel = new QLabel;
    msgLabel = new QLabel;
    msgLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    auto *bottom = new QHBoxLayout;
    bottom->addWidget(statusLabel, 1);
    bottom->addWidget(msgLabel);

    auto *root = new QVBoxLayout(this);
    root->addLayout(top);
    root->addLayout(mid, 1);
    root->addLayout(bottom);

    connect(gridCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        grid = gridCombo->currentData().toInt();
        canvas->update();
    });
    connect(zoomOut, &QToolButton::clicked, this, [this]() { zoomStep(-1); });
    connect(zoomIn, &QToolButton::clicked, this, [this]() { zoomStep(+1); });
    connect(saveBtn, &QPushButton::clicked, this, [this]() { save(); });

    int z = 1; // maior zoom que cabe em 512 px
    for (int k = 0; k < kZoomCount; k++)
        if (img.width() * kZooms[k] <= 512 && img.height() * kZooms[k] <= 512) z = kZooms[k];
    setZoom(z);
    syncColorEditor(true);
    qApp->installEventFilter(this);
    updateStatus();
}

#include "colorpicker.h"
#include <QProcess>
#include <QStandardPaths>
#include <QShortcut>
#include <QDialog>
#include <QVBoxLayout>
#include <QLabel>
SpriteEditorTab::~SpriteEditorTab() { qApp->removeEventFilter(this); }

#ifndef Q_OS_WIN
// WSL: o Qt nao enxerga a tela do Windows, entao um powershell.exe responde
// "R G B espaco" (cor sob o cursor + tecla Espaco) a cada ~25 ms.
// retorno: 1 = capturou, 0 = cancelou, -1 = nao conseguiu iniciar
static int pickColorViaWindows(QWidget *parent, const QString &ps, QColor &out) {
    static const char *kScript = R"PS(
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public class PK {
  [StructLayout(LayoutKind.Sequential)] public struct PT { public int X; public int Y; }
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool GetCursorPos(out PT p);
  [DllImport("user32.dll")] public static extern IntPtr GetDC(IntPtr h);
  [DllImport("user32.dll")] public static extern int ReleaseDC(IntPtr h, IntPtr dc);
  [DllImport("gdi32.dll")] public static extern uint GetPixel(IntPtr dc, int x, int y);
  [DllImport("user32.dll")] public static extern short GetAsyncKeyState(int k);
  public static string Read() {
    PT p; GetCursorPos(out p);
    IntPtr dc = GetDC(IntPtr.Zero);
    uint c = GetPixel(dc, p.X, p.Y);
    ReleaseDC(IntPtr.Zero, dc);
    if (c == 0xFFFFFFFF) return "ERR";
    int sp = (GetAsyncKeyState(0x20) & 0x8000) != 0 ? 1 : 0;
    return (c & 255) + " " + ((c >> 8) & 255) + " " + ((c >> 16) & 255) + " " + sp;
  }
}
'@
[void][PK]::SetProcessDPIAware()
while ($true) { [Console]::Out.WriteLine([PK]::Read()); [Console]::Out.Flush(); Start-Sleep -Milliseconds 25 }
)PS";
    const QString script = QString::fromLatin1(kScript);
    const QByteArray enc = QByteArray(reinterpret_cast<const char *>(script.utf16()), script.size() * 2).toBase64();

    QProcess proc;
    proc.start(ps, QStringList() << QStringLiteral("-NoProfile") << QStringLiteral("-NonInteractive")
                                 << QStringLiteral("-ExecutionPolicy") << QStringLiteral("Bypass")
                                 << QStringLiteral("-EncodedCommand") << QString::fromLatin1(enc));
    if (!proc.waitForStarted(3000)) return -1;

    QDialog dlg(parent);
    dlg.setWindowTitle(QString::fromUtf8("Conta-gotas"));
    auto *lay = new QVBoxLayout(&dlg);
    auto *swatch = new QLabel;
    swatch->setFixedSize(240, 70);
    swatch->setStyleSheet(QStringLiteral("background:#888; border:1px solid #000;"));
    auto *info = new QLabel(QString::fromUtf8("Iniciando..."));
    info->setAlignment(Qt::AlignCenter);
    auto *hint = new QLabel(QString::fromUtf8("Passe o mouse sobre qualquer cor da tela\nEspaço captura · Esc cancela"));
    hint->setAlignment(Qt::AlignCenter);
    lay->addWidget(swatch);
    lay->addWidget(info);
    lay->addWidget(hint);

    QColor cur;
    bool have = false, prevSpace = false, got = false;
    QByteArray buf;
    auto take = [&]() { if (have && !got) { got = true; dlg.accept(); } };
    QObject::connect(&proc, &QProcess::readyReadStandardOutput, &dlg, [&]() {
        buf += proc.readAllStandardOutput();
        int nl;
        while ((nl = buf.indexOf('\n')) >= 0) {
            const QStringList f = QString::fromLatin1(buf.left(nl)).trimmed().split(QLatin1Char(' '));
            buf.remove(0, nl + 1);
            if (f.size() != 4) continue;
            cur = QColor(f[0].toInt(), f[1].toInt(), f[2].toInt());
            have = true;
            swatch->setStyleSheet(QStringLiteral("background:%1; border:1px solid #000;").arg(cur.name()));
            info->setText(QStringLiteral("rgb(%1, %2, %3)   %4").arg(cur.red()).arg(cur.green()).arg(cur.blue()).arg(cur.name().toUpper()));
            const bool sp = f[3] == QLatin1String("1");
            if (sp && !prevSpace) take();
            prevSpace = sp;
        }
    });
    auto *sc = new QShortcut(QKeySequence(Qt::Key_Space), &dlg);
    QObject::connect(sc, &QShortcut::activated, &dlg, take);

    dlg.exec();
    proc.kill();
    proc.waitForFinished(1000);
    if (!got) return 0;
    out = cur;
    return 1;
}
#endif

void SpriteEditorTab::pickScreenColor() {
    if (palRel.isEmpty() || sel == 0) {
        showMessage(QString::fromUtf8("Selecione uma cor editável da paleta (não a 0) para usar o conta-gotas."), true);
        return;
    }
    QColor c;
    bool done = false;
#ifndef Q_OS_WIN
    QString ps = QStandardPaths::findExecutable(QStringLiteral("powershell.exe"));
    if (ps.isEmpty() && QFile::exists(QStringLiteral("/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe")))
        ps = QStringLiteral("/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe");
    if (!ps.isEmpty()) {
        const int r = pickColorViaWindows(this, ps, c);
        if (r == 0) return;
        done = (r == 1);
    }
#endif
    if (!done) {
        ColorPicker picker(this);
        if (picker.exec() != QDialog::Accepted) return;
        c = picker.getColor();
    }
    colorEditEnd();
    colorEditBegin();
    colorEditChange(toGba(c));
    colorEditEnd();
    syncColorEditor(true);
}

void SpriteEditorTab::setTool(int t) {
    if (t == Dropper) { pickScreenColor(); t = tool; }
    tool = (t == Eraser || t == Select || t == Fill) ? t : Pencil;
    toolBtn[tool]->setChecked(true);
    updateStatus();
}

void SpriteEditorTab::setZoom(double z) {
    zoom = z;
    canvas->rebuild();
    zoomLabel->setText(QStringLiteral("%1%").arg(qRound(z * 100)));
}

void SpriteEditorTab::zoomStep(int dir) {
    const double nz = qBound(1.0, zoom * (dir > 0 ? 1.25 : 0.8), 64.0);
    if (!qFuzzyCompare(nz, zoom)) setZoom(nz);
}

void SpriteEditorTab::selectColor(int i) {
    if (i > 1 && rel.section(QLatin1Char('/'), -1).startsWith(QLatin1String("footprint"))) return; // pegada: so 2 cores
    colorEditEnd();
    sel = qBound(0, i, 15);
    paletteView->update();
    syncColorEditor(true);
    updateStatus();
}

// conta-gotas: so le o desenho
void SpriteEditorTab::pickAt(const QPoint &px) {
    if (stroking || !img.rect().contains(px)) return;
    selectColor(img.constScanLine(px.y())[px.x()]);
}

void SpriteEditorTab::syncColorEditor(bool movePicker) {
    const bool editable = !palRel.isEmpty() && sel != 0;
    colorField->setEnabled(editable);
    if (movePicker) colorField->setColor(pal.value(sel));
    const QColor c(pal.value(sel));
    QString text = QString::fromUtf8("Cor %1: %2 (%3, %4, %5)")
                       .arg(sel).arg(c.name().toUpper()).arg(c.red()).arg(c.green()).arg(c.blue());
    if (palRel.isEmpty())
        text += QString::fromUtf8("\nPaleta da tela não bate com um .pal salvo: cores travadas.");
    else if (sel == 0)
        text += QString::fromUtf8("\nTransparente: não se edita.");
    else
        text += QString::fromUtf8("\nArquivo: %1").arg(palRel.section(QLatin1Char('/'), -1));
    colorLabel->setText(text);
}

void SpriteEditorTab::plot(int x, int y) {
    if (img.rect().contains(x, y)) img.scanLine(y)[x] = static_cast<uchar>(strokeIndex);
}

// SPRITEFLOAT: selecao flutuante (camada). Pixels indice 0 da selecao nao cobrem o fundo.
static bool sMoving = false, sFloat = false, sFPushed = false;
static QPoint sMoveStart, sMoveOff0, sFOff;
static QImage sFPre, sFBase, sFLift;
static QRect sFOrig;

static void spriteFloatEnd() {
    sFloat = false; sFPushed = false; sMoving = false;
    sFPre = QImage(); sFBase = QImage(); sFLift = QImage();
}

static QPoint spriteClampOff(const QImage &im, const QRect &o, QPoint d) {
    d.setX(qBound(-o.left(), d.x(), im.width() - 1 - o.right()));
    d.setY(qBound(-o.top(), d.y(), im.height() - 1 - o.bottom()));
    return d;
}

static QImage spriteCompose(const QImage &base, const QImage &lift, const QRect &o, const QPoint &d) {
    QImage out = base;
    for (int y = 0; y < lift.height(); y++) {
        const uchar *s = lift.constScanLine(y);
        uchar *t = out.scanLine(o.top() + d.y() + y) + o.left() + d.x();
        for (int x = 0; x < lift.width(); x++)
            if (s[x]) t[x] = s[x];
    }
    return out;
}

static bool spriteFloatValid(const QImage &im, const QRect &sel) {
    return sFloat && !sFBase.isNull() && sFBase.size() == im.size() && sel == sFOrig.translated(sFOff)
        && spriteCompose(sFBase, sFLift, sFOrig, sFOff) == im;
}

static void spriteFloatBegin(const QImage &im, const QRect &sel) {
    sFOrig = sel.intersected(im.rect());
    sFPre = im;
    sFLift = im.copy(sFOrig);
    sFBase = im;
    for (int y = sFOrig.top(); y <= sFOrig.bottom(); y++)
        std::memset(sFBase.scanLine(y) + sFOrig.left(), 0, sFOrig.width());
    sFOff = QPoint(0, 0);
    sFloat = true;
    sFPushed = false;
}

QVector<QPoint> SpriteEditorTab::linePoints(QPoint a, QPoint b) {
    QVector<QPoint> pts;
    int x0 = a.x(), y0 = a.y();
    const int x1 = b.x(), y1 = b.y();
    const int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    const int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        pts.append(QPoint(x0, y0));
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
    return pts;
}

void SpriteEditorTab::updateLinePreview(bool shift) {
    const bool on = shift && tool == Pencil && hasAnchor && !stroking && img.rect().contains(hover);
    if (on != linePreview || on) {
        linePreview = on;
        canvas->update();
    }
}

void SpriteEditorTab::commitLine(const QPoint &px) {
    if (!img.rect().contains(px)) return;
    const QImage before = img;
    strokeIndex = sel;
    const QVector<QPoint> pts = linePoints(anchorPx, px);
    for (const QPoint &p : pts) plot(p.x(), p.y());
    anchorPx = px;
    linePreview = false;
    if (img != before) {
        Step s;
        s.image = before;
        pushUndo(s);
    }
    afterChange();
    canvas->rebuild();
}

void SpriteEditorTab::strokeBegin(const QPoint &px) {
    if (tool == Pencil && hasAnchor && !stroking && (QApplication::keyboardModifiers() & Qt::ShiftModifier)) {
        if (sFloat) spriteFloatEnd();
        commitLine(px);
        return;
    }
    if (tool == Select && selRect.isValid() && selRect.contains(px)) { // SPRITEMOVE
        if (stroking) return;
        if (!spriteFloatValid(img, selRect)) spriteFloatBegin(img, selRect);
        sMoving = true;
        sMoveStart = px;
        sMoveOff0 = sFOff;
        return;
    }
    if (sFloat) spriteFloatEnd(); // SPRITEMOVE
    if (tool == Select) { selectBegin(px); return; }
    if (tool == Fill) { fillAt(px); return; }
    if (stroking) return;
    strokeIndex = tool == Eraser ? 0 : sel;
    strokeBefore = img;
    stroking = true;
    lastPx = px;
    plot(px.x(), px.y());
    canvas->rebuild();
}

void SpriteEditorTab::fillAt(const QPoint &px) {
    if (!img.rect().contains(px)) return;
    const int w = img.width(), h = img.height();
    const uchar target = img.constScanLine(px.y())[px.x()];
    const uchar repl = static_cast<uchar>(sel);
    if (target == repl) return;
    const QImage before = img;
    QVector<QPoint> stack;
    stack.append(px);
    while (!stack.isEmpty()) {
        const QPoint p = stack.takeLast();
        if (p.x() < 0 || p.y() < 0 || p.x() >= w || p.y() >= h) continue;
        uchar *row = img.scanLine(p.y());
        if (row[p.x()] != target) continue;
        row[p.x()] = repl;
        stack.append(QPoint(p.x() + 1, p.y()));
        stack.append(QPoint(p.x() - 1, p.y()));
        stack.append(QPoint(p.x(), p.y() + 1));
        stack.append(QPoint(p.x(), p.y() - 1));
    }
    Step s;
    s.image = before;
    pushUndo(s);
    afterChange();
    canvas->rebuild();
}

void SpriteEditorTab::strokeTo(const QPoint &px) {
    if (sMoving) { // SPRITEMOVE
        const QPoint d = spriteClampOff(img, sFOrig, sMoveOff0 + (px - sMoveStart));
        if (d != sFOff) {
            if (!sFPushed) { Step s; s.image = sFPre; pushUndo(s); sFPushed = true; }
            sFOff = d;
            img = spriteCompose(sFBase, sFLift, sFOrig, d);
            selRect = sFOrig.translated(d);
            canvas->rebuild();
            updateStatus();
        }
        return;
    }
    if (selecting) { selectTo(px); return; }
    if (!stroking || px == lastPx) return;
    // linha de Bresenham: traco rapido sem buracos
    int x0 = lastPx.x(), y0 = lastPx.y();
    const int x1 = px.x(), y1 = px.y();
    const int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    const int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        plot(x0, y0);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
    lastPx = px;
    canvas->rebuild();
}

void SpriteEditorTab::strokeEnd() {
    if (sMoving) { // SPRITEMOVE
        sMoving = false;
        afterChange();
        return;
    }
    if (selecting) { selectEnd(); return; }
    if (!stroking) return;
    stroking = false;
    if (tool == Pencil) { anchorPx = lastPx; hasAnchor = true; }
    if (img != strokeBefore) {
        Step s;
        s.image = strokeBefore;
        pushUndo(s);
    }
    strokeBefore = QImage();
    afterChange();
}

void SpriteEditorTab::colorEditBegin() {
    if (palRel.isEmpty() || sel == 0) return;
    editIndex = sel;
    editBefore = pal[sel];
}

void SpriteEditorTab::colorEditChange(QRgb c) {
    if (editIndex < 0 || pal[editIndex] == c) return;
    pal[editIndex] = c;
    paletteView->update();
    syncColorEditor(false);
    afterChange();
}

void SpriteEditorTab::colorEditEnd() {
    if (editIndex < 0) return;
    if (pal[editIndex] != editBefore) {
        Step s;
        s.colorIndex = editIndex;
        s.color = editBefore;
        pushUndo(s);
    }
    editIndex = -1;
    updateStatus();
}

void SpriteEditorTab::selectBegin(const QPoint &px) {
    if (img.isNull()) return;
    const QPoint p(qBound(0, px.x(), img.width() - 1), qBound(0, px.y(), img.height() - 1));
    selecting = true;
    selStart = p;
    selRect = QRect(p, QSize(1, 1));
    canvas->update();
    updateStatus();
}

void SpriteEditorTab::selectTo(const QPoint &px) {
    if (!selecting) return;
    const QPoint p(qBound(0, px.x(), img.width() - 1), qBound(0, px.y(), img.height() - 1));
    selRect = QRect(selStart, p).normalized();
    canvas->update();
    updateStatus();
}

void SpriteEditorTab::selectEnd() {
    selecting = false;
    canvas->update();
    updateStatus();
}

void SpriteEditorTab::clearSelection() {
    spriteFloatEnd(); // SPRITEMOVE
    selecting = false;
    selRect = QRect();
    canvas->update();
    updateStatus();
}

void SpriteEditorTab::pushUndo(const Step &s) {
    undoStack.append(s);
    if (undoStack.size() > kMaxUndo) undoStack.removeFirst();
    redoStack.clear();
}

void SpriteEditorTab::applyStep(QVector<Step> &from, QVector<Step> &to) {
    if (stroking || editIndex >= 0 || from.isEmpty()) return;
    Step s = from.takeLast();
    Step inverse = s;
    if (s.colorIndex == -2) {
        inverse.palette = pal;
        pal = s.palette;
        sel = qBound(0, sel, 15);
        paletteView->update();
        syncColorEditor(true);
    } else if (s.colorIndex < 0) {
        inverse.image = img;
        img = s.image;
    } else {
        inverse.color = pal[s.colorIndex];
        pal[s.colorIndex] = s.color;
        sel = s.colorIndex;
        paletteView->update();
        syncColorEditor(true);
    }
    to.append(inverse);
    afterChange();
}

void SpriteEditorTab::afterChange() {
    emit imageEdited();
    canvas->rebuild();
    const bool m = isModified();
    if (m != lastModified) {
        lastModified = m;
        emit modifiedChanged(m);
    }
    updateStatus();
}

void SpriteEditorTab::reloadPalette() {
    if (palRel.isEmpty()) return;
    const QVector<QRgb> disk = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + palRel);
    if (disk.size() < 16) return;
    QVector<QRgb> merged = disk;
    for (int i = 0; i < 16; i++)
        if (pal[i] != savedPal[i]) merged[i] = pal[i]; // mantem o que ainda nao foi salvo aqui
    pal = merged;
    savedPal = disk;
    paletteView->update();
    syncColorEditor(true);
    afterChange();
}

void SpriteEditorTab::hoverAt(const QPoint &px) {
    if (px == hover) return;
    hover = px;
    updateLinePreview(QApplication::keyboardModifiers() & Qt::ShiftModifier);
    canvas->update();
    updateStatus();
}

void SpriteEditorTab::paletteHover(int i) {
    if (i == palHover) return;
    palHover = i;
    updateStatus();
}

void SpriteEditorTab::updateStatus() {
    QStringList parts;
    parts << (tool == Eraser ? QString::fromUtf8("Borracha") : tool == Select ? QString::fromUtf8("Selecionar") : tool == Fill ? QString::fromUtf8("Balde") : QString::fromUtf8("Pincel"));
    if (selRect.isValid()) parts << QString::fromUtf8("seleção %1x%2").arg(selRect.width()).arg(selRect.height());
    const int iw = img.width(), ih = img.height();
    if (img.rect().contains(hover)) {
        const int idx = img.constScanLine(hover.y())[hover.x()];
        const int n = qMax(1, ih / qMax(1, iw));
        QString s = QString::fromUtf8("x %1, y %2 · índice %3").arg(hover.x()).arg(hover.y() % iw).arg(idx);
        if (n > 1) s += QString::fromUtf8(" · quadro %1/%2").arg(hover.y() / iw + 1).arg(n);
        parts << s;
    }
    if (palHover >= 0)
        parts << QString::fromUtf8("cor %1 = %2").arg(palHover).arg(QColor(pal.value(palHover)).name().toUpper());
    parts << QString::fromUtf8("%1x%2 · desfazer: %3").arg(iw).arg(ih).arg(undoStack.size());
    statusLabel->setText(parts.join(QStringLiteral("   |   ")));
}

void SpriteEditorTab::showMessage(const QString &m, bool warning) {
    msgLabel->setStyleSheet(warning ? QStringLiteral("color:#c33;") : QStringLiteral("color:#2e7d32;"));
    msgLabel->setText(m);
}

bool SpriteEditorTab::save() {
    if (stroking) strokeEnd();
    colorEditEnd();
    if (!isModified()) {
        showMessage(QString::fromUtf8("Nada para salvar."), false);
        return true;
    }
    const QString base = projectDir + QLatin1Char('/');
    const bool palChanged = pal != savedPal;

    // paleta: parte do que esta no disco e aplica so as cores mexidas nesta aba
    QVector<QRgb> newPal;
    if (palChanged) {
        newPal = SpeciesData::loadPalette(base + palRel);
        if (newPal.size() < 16) {
            showMessage(QString::fromUtf8("Não consegui ler %1; nada foi salvo.").arg(palRel), true);
            return false;
        }
        for (int i = 0; i < 16; i++)
            if (pal[i] != savedPal[i]) newPal[i] = pal[i];
    }

    // o PNG leva a paleta normal embutida
    const bool normalChanged = palChanged && palRel == normalPalRel;
    QVector<QRgb> embedded = normalPalRel.isEmpty() ? filePal : SpeciesData::loadPalette(base + normalPalRel);
    if (normalChanged) embedded = newPal;
    if (embedded.isEmpty()) embedded = filePal;

    if (img != savedImg || normalChanged) {
        backup(base + rel);
        QString err;
        if (!SpeciesData::writeIndexedPng(base + rel, img, embedded, &err)) {
            logError(err);
            showMessage(err, true);
            return false;
        }
        savedImg = img;
    }
    if (palChanged) {
        backup(base + palRel);
        if (!writeJasc(base + palRel, newPal)) {
            showMessage(QString::fromUtf8("Falha ao gravar %1").arg(palRel), true);
            afterChange();
            return false;
        }
        pal = savedPal = newPal;
        paletteView->update();
        syncColorEditor(true);
    }
    afterChange();
    const QString m = QString::fromUtf8("Salvo (cópia anterior em .prev)");
    logInfo(m + QStringLiteral(": ") + rel);
    showMessage(m, false);
    emit saved(rel);
    return true;
}

bool SpriteEditorTab::maybeClose() {
    if (!isModified()) return true;
    QMessageBox box(this);
    box.setIcon(QMessageBox::Question);
    box.setWindowTitle(QString::fromUtf8("Alterações não salvas"));
    box.setText(QString::fromUtf8("%1 tem alterações não salvas.").arg(rel));
    QPushButton *bSave = box.addButton(QString::fromUtf8("Salvar"), QMessageBox::AcceptRole);
    QPushButton *bDiscard = box.addButton(QString::fromUtf8("Não salvar"), QMessageBox::DestructiveRole);
    box.addButton(QString::fromUtf8("Cancelar"), QMessageBox::RejectRole);
    box.setDefaultButton(bSave);
    box.exec();
    if (box.clickedButton() == bSave) return save();
    return box.clickedButton() == bDiscard;
}

// Atalhos so valem com esta aba visivel e a janela ativa.
bool SpriteEditorTab::eventFilter(QObject *obj, QEvent *ev) {
    if (ev->type() == QEvent::ShortcutOverride && (static_cast<QKeyEvent *>(ev)->modifiers() & Qt::ControlModifier) && (static_cast<QKeyEvent *>(ev)->key() == Qt::Key_C || static_cast<QKeyEvent *>(ev)->key() == Qt::Key_V)) qWarning("[SPRITE] Ctrl+C/V plataforma=%s visivel=%d janelaAtiva=%d regiao=%d foco=%s", qPrintable(QGuiApplication::platformName()), int(isVisible()), int(QApplication::activeWindow() == window()), cursorRegion(), QApplication::focusWidget() ? QApplication::focusWidget()->metaObject()->className() : "nenhum"); // SPRITEDBG
    const QEvent::Type t = ev->type();
    if ((t == QEvent::KeyPress || t == QEvent::KeyRelease) && isVisible() && static_cast<QKeyEvent *>(ev)->key() == Qt::Key_Shift)
        updateLinePreview(t == QEvent::KeyPress);
    if (t == QEvent::MouseButtonPress && selRect.isValid() && isVisible() && QApplication::activeWindow() == window()) { // SPRITEMOVE
        auto *w = qobject_cast<QWidget *>(obj);
        if (w && static_cast<QMouseEvent *>(ev)->button() == Qt::LeftButton && w != canvas && !canvas->isAncestorOf(w)
            && (w == scroll->viewport() || scroll->viewport()->isAncestorOf(w)))
            clearSelection();
    }
    if ((t == QEvent::ShortcutOverride || t == QEvent::KeyPress) && isVisible() && QApplication::activeWindow() == window()) {
        auto *ke = static_cast<QKeyEvent *>(ev);
        const Qt::KeyboardModifiers mods = ke->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier);
        const int k = ke->key();
        int action = 0;
        if (mods == Qt::ControlModifier && k == Qt::Key_Z) action = 1;
        else if ((mods == Qt::ControlModifier && k == Qt::Key_Y) || (mods == (Qt::ControlModifier | Qt::ShiftModifier) && k == Qt::Key_Z)) action = 2;
        else if (mods == Qt::ControlModifier && k == Qt::Key_S) action = 3;
        else if (mods == Qt::ControlModifier && k == Qt::Key_A && cursorRegion() > 1 && !qobject_cast<QLineEdit *>(QApplication::focusWidget())) action = 10; // SPRITECLIP
        else if (mods == Qt::ControlModifier && k == Qt::Key_C && cursorRegion() != 0 && !qobject_cast<QLineEdit *>(QApplication::focusWidget())) action = 6;
        else if (mods == Qt::ControlModifier && k == Qt::Key_V && cursorRegion() != 0 && !qobject_cast<QLineEdit *>(QApplication::focusWidget())) action = 7;
        else if (mods == Qt::NoModifier && !qobject_cast<QLineEdit *>(QApplication::focusWidget())) {
            if (k == Qt::Key_B) action = 4;
            else if (k == Qt::Key_E) action = 5;
            else if (k == Qt::Key_S) action = 8;
            else if (k == Qt::Key_G) action = 15;
            else if (k == Qt::Key_I) action = 16;
            else if (k == Qt::Key_Escape && selRect.isValid()) action = 9;
        }
        if (action == 0 && tool == Select && selRect.isValid() && !sMoving && (mods == Qt::NoModifier || mods == Qt::ShiftModifier) && cursorRegion() > 1 && !qobject_cast<QLineEdit *>(QApplication::focusWidget())) { // SPRITEMOVE
            if (k == Qt::Key_Left) action = 11;
            else if (k == Qt::Key_Right) action = 12;
            else if (k == Qt::Key_Up) action = 13;
            else if (k == Qt::Key_Down) action = 14;
        }
        if (action) {
            if (t == QEvent::ShortcutOverride) {
                ev->accept();
                return true;
            }
            if (ke->isAutoRepeat() && action >= 3) return true;
            if (action != 6 && action != 8 && (action < 11 || action > 14)) spriteFloatEnd(); // SPRITEMOVE
            switch (action) {
            case 1: applyStep(undoStack, redoStack); break;
            case 2: applyStep(redoStack, undoStack); break;
            case 3: save(); break;
            case 4: setTool(Pencil); break;
            case 5: setTool(Eraser); break;
            case 8: setTool(Select); break;
            case 15: setTool(Fill); break;
            case 16: QTimer::singleShot(0, this, [this]() { if (!stroking) pickScreenColor(); }); break;
            case 9: clearSelection(); break;
            case 11: case 12: case 13: case 14: { // SPRITEMOVE
                if (stroking) strokeEnd();
                if (selRect.intersected(img.rect()).isEmpty()) break;
                if (!spriteFloatValid(img, selRect)) spriteFloatBegin(img, selRect);
                const int st = (mods & Qt::ShiftModifier) ? 8 : 1;
                const QPoint d0(k == Qt::Key_Left ? -st : (k == Qt::Key_Right ? st : 0), k == Qt::Key_Up ? -st : (k == Qt::Key_Down ? st : 0));
                const QPoint d = spriteClampOff(img, sFOrig, sFOff + d0);
                if (d != sFOff) {
                    if (!sFPushed) { Step s; s.image = sFPre; pushUndo(s); sFPushed = true; }
                    sFOff = d;
                    img = spriteCompose(sFBase, sFLift, sFOrig, d);
                    selRect = sFOrig.translated(d);
                }
                afterChange();
                canvas->update();
                break;
            }
            case 10: { // SPRITECLIP
                if (stroking) strokeEnd();
                setTool(Select);
                selRect = img.rect();
                canvas->update();
                showMessage(QString::fromUtf8("Tudo selecionado (%1x%2).").arg(img.width()).arg(img.height()), false);
                break;
            }
            case 6: if (cursorRegion() == 1) copyPalette(); else copyImage(); break;
            case 7: if (cursorRegion() == 1) pastePalette(); else pasteImage(); break;
            }
            return true;
        }
    }
    return QWidget::eventFilter(obj, ev);
}

// ---------- paleta: copiar/colar/importar/exportar/shiny ----------
static QRgb round8(QRgb c) {
    return qRgb(qRed(c) & 0xF8, qGreen(c) & 0xF8, qBlue(c) & 0xF8);
}

static bool parseHexPalette(const QString &text, QVector<QRgb> &out) {
    static const QRegularExpression re(QStringLiteral("^#?([0-9a-fA-F]{6})$"));
    const QStringList lines = text.split(QRegularExpression(QStringLiteral("[\\r\\n]+")), Qt::SkipEmptyParts);
    QVector<QRgb> v;
    for (const QString &l : lines) {
        const QString t = l.trimmed();
        if (t.isEmpty()) continue;
        const QRegularExpressionMatch m = re.match(t);
        if (!m.hasMatch()) return false;
        bool ok = false;
        const uint rgb = m.captured(1).toUInt(&ok, 16);
        if (!ok) return false;
        v.append(round8(qRgb((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF)));
    }
    if (v.size() != 16) return false;
    out = v;
    return true;
}

void SpriteEditorTab::applyPalette(const QVector<QRgb> &np, const QString &msg) {
    if (stroking) strokeEnd();
    colorEditEnd();
    if (palRel.isEmpty()) {
        showMessage(QString::fromUtf8("Paleta da tela não bate com um .pal salvo: cores travadas."), true);
        return;
    }
    if (np.size() < 16 || np.mid(0, 16) == pal.mid(0, 16)) {
        showMessage(QString::fromUtf8("A paleta já é igual; nada mudou."), false);
        return;
    }
    Step s;
    s.colorIndex = -2;
    s.palette = pal;
    pushUndo(s);
    pal = np.mid(0, 16);
    paletteView->update();
    syncColorEditor(true);
    afterChange();
    showMessage(msg, false);
}

void SpriteEditorTab::copyPalette() {
    QStringList lines;
    for (int i = 0; i < 16; i++) lines << QColor(pal.value(i, qRgb(0, 0, 0))).name();
    QGuiApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
    showMessage(QString::fromUtf8("Paleta copiada (16 cores)."), false);
}

void SpriteEditorTab::pastePalette() {
    QVector<QRgb> np;
    if (!parseHexPalette(QGuiApplication::clipboard()->text(), np)) {
        showMessage(QString::fromUtf8("A área de transferência não tem 16 cores #rrggbb."), true);
        return;
    }
    applyPalette(np, QString::fromUtf8("Paleta colada (valores arredondados para múltiplos de 8)."));
}

void SpriteEditorTab::importPal() {
    const QString path = QFileDialog::getOpenFileName(this, QString::fromUtf8("Importar paleta"), projectDir,
                                                      QString::fromUtf8("Paleta JASC (*.pal)"));
    if (path.isEmpty()) return;
    QVector<QRgb> np = SpeciesData::loadPalette(path);
    if (np.size() < 16) {
        showMessage(QString::fromUtf8("Não consegui ler 16 cores de %1.").arg(QFileInfo(path).fileName()), true);
        return;
    }
    np.resize(16);
    for (int i = 0; i < 16; i++) np[i] = round8(np[i]);
    applyPalette(np, QString::fromUtf8("Paleta importada (Ctrl+S grava)."));
}

void SpriteEditorTab::exportPal() {
    QString path = QFileDialog::getSaveFileName(this, QString::fromUtf8("Salvar paleta como"),
                                                projectDir + QLatin1Char('/') + palRel,
                                                QString::fromUtf8("Paleta JASC (*.pal)"));
    if (path.isEmpty()) return;
    if (!path.endsWith(QLatin1String(".pal"), Qt::CaseInsensitive)) path += QStringLiteral(".pal");
    if (QFile::exists(path)) backup(path);
    if (!writeJasc(path, pal)) {
        showMessage(QString::fromUtf8("Falha ao gravar %1").arg(QFileInfo(path).fileName()), true);
        return;
    }
    showMessage(QString::fromUtf8("Paleta gravada: %1").arg(QFileInfo(path).fileName()), false);
}

void SpriteEditorTab::updateShinyBtn() {
    if (!shinyBtn) return;
    const bool ok = !normalPalRel.isEmpty() && !palRel.isEmpty();
    shinyBtn->setEnabled(ok);
    const bool shiny = ok && palRel != normalPalRel;
    shinyBtn->setText(shiny ? QString::fromUtf8("Paleta: Shiny ⇄") : QString::fromUtf8("Paleta: Normal ⇄"));
    shinyBtn->setToolTip(QString::fromUtf8("Troca a paleta editada entre normal e shiny (exige paleta sem alterações não salvas)"));
}

void SpriteEditorTab::toggleShiny() {
    if (stroking) strokeEnd();
    colorEditEnd();
    if (normalPalRel.isEmpty() || palRel.isEmpty()) return;
    if (pal != savedPal) {
        showMessage(QString::fromUtf8("Salve (Ctrl+S) ou desfaça as alterações da paleta antes de trocar."), true);
        return;
    }
    QString target;
    if (palRel == normalPalRel) {
        const int slash = normalPalRel.lastIndexOf(QLatin1Char('/'));
        const QString dir = slash >= 0 ? normalPalRel.left(slash + 1) : QString();
        QString name = normalPalRel.mid(slash + 1);
        if (!name.contains(QLatin1String("normal"))) {
            showMessage(QString::fromUtf8("Não sei o nome da shiny para %1.").arg(name), true);
            return;
        }
        name.replace(QLatin1String("normal"), QLatin1String("shiny"));
        target = dir + name;
    } else {
        target = normalPalRel;
    }
    if (!QFile::exists(projectDir + QLatin1Char('/') + target)) {
        showMessage(QString::fromUtf8("Arquivo não existe: %1").arg(target), true);
        return;
    }
    QVector<QRgb> np = SpeciesData::loadPalette(projectDir + QLatin1Char('/') + target);
    if (np.size() < 16) {
        showMessage(QString::fromUtf8("Não consegui ler %1.").arg(target), true);
        return;
    }
    // passos de cor pertencem a paleta antiga: descarta; os de desenho ficam
    auto drop = [](QVector<Step> &v) {
        v.erase(std::remove_if(v.begin(), v.end(), [](const Step &s) { return s.colorIndex >= 0 || s.colorIndex == -2; }),
                v.end());
    };
    drop(undoStack);
    drop(redoStack);
    palRel = target;
    pal = savedPal = np.mid(0, 16);
    paletteView->update();
    syncColorEditor(true);
    updateShinyBtn();
    afterChange();
    showMessage(QString::fromUtf8("Editando: %1").arg(target.section(QLatin1Char('/'), -1)), false);
}

// ---------- desenho: copiar/colar pela area de transferencia ----------
int SpriteEditorTab::cursorRegion() const {
    const QPoint g = QCursor::pos();
    if (paletteView && paletteView->rect().contains(paletteView->mapFromGlobal(g))) return 1;
    if (scroll && scroll->viewport()->rect().contains(scroll->viewport()->mapFromGlobal(g))) return 2;
    return 0;
}

// SPRITEWIN: ponte com a area de transferencia do Windows (so no WSL)
static bool runningInWsl() {
    return qEnvironmentVariableIsSet("WSL_DISTRO_NAME") && !QStandardPaths::findExecutable(QStringLiteral("powershell.exe")).isEmpty();
}

static QImage readWindowsClipboardImage(QString *formats) {
    if (!runningInWsl()) return QImage();
    const QString script = QStringLiteral(
        "$ErrorActionPreference='SilentlyContinue';"
        "Add-Type -AssemblyName System.Windows.Forms;Add-Type -AssemblyName System.Drawing;"
        "$ms=New-Object System.IO.MemoryStream;"
        "$p=[System.Windows.Forms.Clipboard]::GetData('PNG');"
        "if($p -is [System.IO.Stream]){$p.CopyTo($ms)}else{$i=[System.Windows.Forms.Clipboard]::GetImage();if($i){$i.Save($ms,[System.Drawing.Imaging.ImageFormat]::Png)}};"
        "if($ms.Length -gt 0){[Convert]::ToBase64String($ms.ToArray())}");
    QProcess ps;
    ps.start(QStringLiteral("powershell.exe"), QStringList{QStringLiteral("-NoProfile"), QStringLiteral("-STA"), QStringLiteral("-Command"), script});
    if (!ps.waitForFinished(5000)) {
        ps.kill();
        if (formats) *formats += QStringLiteral(" | powershell.exe demorou mais de 5 s");
        return QImage();
    }
    const QByteArray b64 = ps.readAllStandardOutput().trimmed();
    QImage im;
    if (!b64.isEmpty()) im.loadFromData(QByteArray::fromBase64(b64), "PNG");
    if (im.isNull() && formats) *formats += QStringLiteral(" | powershell.exe: o Windows tambem nao tem imagem");
    return im;
}

static void copyToWindowsClipboard(const QImage &im) { // SPRITEWIN2
    if (!runningInWsl()) return;
    if (!im.save(QStringLiteral("/tmp/sprite_clip.png"), "PNG")) return;
    QTimer::singleShot(600, [] {
        QProcess wp;
        wp.start(QStringLiteral("wslpath"), QStringList{QStringLiteral("-w"), QStringLiteral("/tmp/sprite_clip.png")});
        if (!wp.waitForFinished(2000)) { wp.kill(); return; }
        const QString win = QString::fromLocal8Bit(wp.readAllStandardOutput()).trimmed();
        const QString script = QStringLiteral(
            "$ErrorActionPreference='Stop';"
            "try{"
            "Add-Type -AssemblyName System.Windows.Forms;Add-Type -AssemblyName System.Drawing;"
            "$b=[System.IO.File]::ReadAllBytes('%1');"
            "$ms=New-Object System.IO.MemoryStream(,$b);"
            "$img=[System.Drawing.Image]::FromStream((New-Object System.IO.MemoryStream(,$b)));"
            "$d=New-Object System.Windows.Forms.DataObject;"
            "$d.SetData('PNG',$ms);$d.SetImage($img);"
            "[System.Windows.Forms.Clipboard]::SetDataObject($d,$true,5,200);"
            "'COPIOU '+$img.Width+'x'+$img.Height"
            "}catch{'ERRO: '+$_.Exception.Message}").arg(win);
        const QByteArray enc = QByteArray(reinterpret_cast<const char *>(script.utf16()), script.size() * 2).toBase64();
        QProcess *p = new QProcess;
        p->setProcessChannelMode(QProcess::MergedChannels);
        p->setStandardOutputFile(QStringLiteral("/tmp/sprite_clip.log"));
        QObject::connect(p, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished), p, &QObject::deleteLater);
        p->start(QStringLiteral("powershell.exe"), QStringList{QStringLiteral("-NoProfile"), QStringLiteral("-STA"), QStringLiteral("-EncodedCommand"), QString::fromLatin1(enc)});
    });
}

void SpriteEditorTab::copyImage() {
    if (stroking) strokeEnd();
    const bool part = selRect.isValid();
    const QRect r = part ? selRect.intersected(img.rect()) : img.rect();
    if (r.isEmpty()) return;
    QImage out(r.size(), QImage::Format_ARGB32);
    for (int y = 0; y < r.height(); y++) {
        const uchar *s = img.constScanLine(r.top() + y) + r.left();
        QRgb *d = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < r.width(); x++)
            d[x] = s[x] == 0 ? (pal.value(0, qRgb(0, 0, 0)) & 0x00FFFFFFu) : (pal.value(s[x], qRgb(0, 0, 0)) | 0xFF000000u); // SPRITECLIP
    }
    QGuiApplication::clipboard()->setImage(out);
    copyToWindowsClipboard(out); // SPRITEWIN
    qWarning("[SPRITE] copyImage gravou %dx%d; relido: nulo=%d tamanho=%dx%d", out.width(), out.height(), int(QGuiApplication::clipboard()->image().isNull()), QGuiApplication::clipboard()->image().width(), QGuiApplication::clipboard()->image().height()); // SPRITEDBG
    showMessage(QString::fromUtf8(part ? "Seleção copiada (%1x%2)." : "Desenho copiado (%1x%2).")
                    .arg(out.width()).arg(out.height()), false);
}

// SPRITECLIP: le imagem do clipboard (QImage direto, PNG/BMP em bytes ou arquivo copiado)
static QImage readClipboardImage(QString *formats) {
    const QClipboard *cb = QGuiApplication::clipboard();
    const QMimeData *md = cb->mimeData();
    if (formats) *formats = md ? md->formats().join(QStringLiteral(", ")) : QString();
    QImage im = cb->image();
    if (!im.isNull() || !md) return im;
    const QStringList fmts = md->formats();
    for (const QString &f : fmts) {
        if (!f.startsWith(QLatin1String("image/"))) continue;
        im.loadFromData(md->data(f));
        if (!im.isNull()) return im;
    }
    if (md->hasUrls()) {
        const QList<QUrl> urls = md->urls();
        for (const QUrl &u : urls) {
            if (!u.isLocalFile()) continue;
            im.load(u.toLocalFile());
            if (!im.isNull()) return im;
        }
    }
    return QImage();
}

void SpriteEditorTab::pasteImage() {
    if (stroking) strokeEnd();
    colorEditEnd();
    QString clipFormats;
    QImage clip = readClipboardImage(&clipFormats);
    if (clip.isNull()) clip = readWindowsClipboardImage(&clipFormats); // SPRITEWIN
    qWarning("[SPRITE] pasteImage clip nulo=%d %dx%d; desenho %dx%d; mouse global=%d,%d no canvas=%d,%d", int(clip.isNull()), clip.width(), clip.height(), img.width(), img.height(), QCursor::pos().x(), QCursor::pos().y(), canvas->mapFromGlobal(QCursor::pos()).x(), canvas->mapFromGlobal(QCursor::pos()).y()); // SPRITEDBG
    if (clip.isNull()) {
        qWarning("[SPRITE] clipboard sem imagem; formatos: %s", qPrintable(clipFormats)); // SPRITEDBG
        showMessage(QString::fromUtf8("A área de transferência não tem imagem. Formatos vistos: %1").arg(clipFormats.isEmpty() ? QString::fromUtf8("(nenhum)") : clipFormats), true);
        return;
    }
    const bool full = clip.size() == img.size();
    QPoint org(0, 0);
    if (!full) {
        const QPoint cp = canvas->mapFromGlobal(QCursor::pos());
        const QPoint m(int(std::floor(cp.x() / zoom)), int(std::floor(cp.y() / zoom)));
        if (img.rect().contains(m)) org = m;
        else if (selRect.isValid()) org = selRect.topLeft();
    }
    const QImage src = clip.convertToFormat(QImage::Format_ARGB32);
    QImage out = img;
    QHash<QRgb, int> cache;
    for (int y = 0; y < src.height(); y++) {
        const int dy = org.y() + y;
        if (dy >= out.height()) break;
        const QRgb *s = reinterpret_cast<const QRgb *>(src.constScanLine(y));
        uchar *d = out.scanLine(dy);
        for (int x = 0; x < src.width(); x++) {
            const int dx = org.x() + x;
            if (dx >= out.width()) break;
            const QRgb c = s[x];
            if (qAlpha(c) < 128) { if (full) d[dx] = 0; continue; }
            const QRgb key = c | 0xFF000000u;
            auto it = cache.constFind(key);
            if (it != cache.constEnd()) { d[dx] = static_cast<uchar>(it.value()); continue; }
            int best = 1, bestDist = 1 << 30;
            for (int i = 1; i < 16; i++) {
                const QRgb p = pal.value(i, qRgb(0, 0, 0));
                const int dr = qRed(p) - qRed(c), dg = qGreen(p) - qGreen(c), db = qBlue(p) - qBlue(c);
                const int dist = dr * dr + dg * dg + db * db;
                if (dist < bestDist) { bestDist = dist; best = i; }
            }
            cache.insert(key, best);
            d[dx] = static_cast<uchar>(best);
        }
    }
    if (out == img) {
        showMessage(QString::fromUtf8("A imagem colada é igual ao que já está lá; nada mudou."), false);
        return;
    }
    Step s;
    s.image = img;
    pushUndo(s);
    img = out;
    if (!full) selRect = QRect(org, src.size()).intersected(img.rect());
    afterChange();
    if (full)
        showMessage(QString::fromUtf8("Desenho colado (cores ajustadas à paleta atual)."), false);
    else
        showMessage(QString::fromUtf8("Colado em %1,%2 (%3x%4), cores ajustadas à paleta.")
                        .arg(org.x()).arg(org.y()).arg(src.width()).arg(src.height()), false);
}
