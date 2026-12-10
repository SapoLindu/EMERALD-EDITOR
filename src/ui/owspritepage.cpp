#include "owspritepage.h"

#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QHash>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QIcon>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QScrollArea>
#include <QTimer>
#include <QPair>
#include <QPushButton>
#include <QRegularExpression>
#include <QSplitter>
#include <QStringList>
#include <QVBoxLayout>
#include <QFileDialog>
#include <QScrollArea>
#include <QAbstractItemView>
#include <QFrame>
#include <QStandardItemModel>
#include <QSaveFile>
#include <QDialog>
#include <QMessageBox>
#include <QSet>
#include <algorithm>
#include <cmath>

static const QString kNotFoundGroup = QStringLiteral("__NAO_ENCONTRADOS__ (struct nao localizada em src/ ou include/)");

static QHash<QString, QString> parseFields(const QString &block) {
    QHash<QString, QString> f;
    static const QRegularExpression re(R"RE(\.(\w+)\s*=\s*([^,\n]+),?)RE");
    QRegularExpressionMatchIterator it = re.globalMatch(block);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        f.insert(m.captured(1), m.captured(2).trimmed());
    }
    return f;
}

OwSpritePage::OwSpritePage(QWidget *parent) : QWidget(parent) {
    auto *backBtn = new QPushButton(QString::fromUtf8("← Voltar"));
    backBtn->setCursor(Qt::PointingHandCursor);
    auto *reloadBtn = new QPushButton(QString::fromUtf8("↻ Recarregar"));
    reloadBtn->setToolTip(QString::fromUtf8("Le os .h do projeto de novo (use depois de editar fora do editor)"));
    auto *title = new QLabel(QString::fromUtf8("Sprites OW"));
    QFont tf = title->font();
    tf.setPointSize(14);
    tf.setBold(true);
    title->setFont(tf);
    statusLabel = new QLabel;

    auto *top = new QHBoxLayout;
    top->addWidget(backBtn);
    top->addWidget(title);
    top->addStretch();
    top->addWidget(statusLabel);
    top->addWidget(reloadBtn);

    // coluna esquerda: grupos em cima, OW IDs do grupo embaixo
    groupSearch = new QLineEdit;
    groupSearch->setPlaceholderText(QString::fromUtf8("Buscar grupo..."));
    groupSearch->setClearButtonEnabled(true);
    groupList = new QListWidget;
    auto *groupBox = new QWidget;
    auto *gv = new QVBoxLayout(groupBox);
    gv->setContentsMargins(0, 0, 0, 0);
    gv->addWidget(new QLabel(QString::fromUtf8("Grupos (tabelas de animação)")));
    gv->addWidget(groupSearch);
    gv->addWidget(groupList);

    idHeader = new QLabel(QStringLiteral("OW IDs"));
    idHeader->setWordWrap(true);
    QFont hf = idHeader->font();
    hf.setBold(true);
    idHeader->setFont(hf);
    idSearch = new QLineEdit;
    idSearch->setPlaceholderText(QString::fromUtf8("Filtrar ids..."));
    idSearch->setClearButtonEnabled(true);
    idList = new QListWidget;
    auto *idBox = new QWidget;
    auto *iv = new QVBoxLayout(idBox);
    iv->setContentsMargins(0, 0, 0, 0);
    iv->addWidget(idHeader);
    iv->addWidget(idSearch);
    iv->addWidget(idList);

    auto *leftSplit = new QSplitter(Qt::Vertical);
    leftSplit->addWidget(groupBox);
    leftSplit->addWidget(idBox);
    leftSplit->setSizes(QList<int>() << 320 << 320);

    // coluna direita: informacoes em cima, visualizador embaixo
    infoLabel = new QLabel;
    infoLabel->setTextFormat(Qt::RichText);
    infoLabel->setWordWrap(true);
    infoLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    infoLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    animTimer = new QTimer(this);
    animTimer->setInterval(300);

    vizTitle = new QLabel(QString::fromUtf8("Visualizador grande"));
    QFont vf = vizTitle->font();
    vf.setBold(true);
    vizTitle->setFont(vf);

    canvas = new QLabel;
    canvas->setAlignment(Qt::AlignCenter);
    canvas->setMinimumSize(288, 288);
    canvas->setStyleSheet(QStringLiteral("background:#2b2b2b;color:#aaa;"));

    prevBtn = new QPushButton(QString::fromUtf8("◄"));
    nextBtn = new QPushButton(QString::fromUtf8("►"));
    prevBtn->setFixedWidth(40);
    nextBtn->setFixedWidth(40);
    frameLabel = new QLabel(QStringLiteral("frame -/-"));
    frameLabel->setAlignment(Qt::AlignCenter);
    auto *nav = new QHBoxLayout;
    nav->addWidget(prevBtn);
    nav->addWidget(frameLabel, 1);
    nav->addWidget(nextBtn);

    thumbs = new QListWidget;
    thumbs->setViewMode(QListView::IconMode);
    thumbs->setMovement(QListView::Static);
    thumbs->setResizeMode(QListView::Adjust);
    thumbs->setWrapping(true);
    thumbs->setUniformItemSizes(true);
    thumbs->setIconSize(QSize(64, 64));
    thumbs->setSpacing(2);
    thumbs->setFixedHeight(160);

    zoomBox = new QComboBox;
    zoomBox->addItem(QStringLiteral("Auto"), 0);
    const int zooms[] = {1, 2, 3, 4, 6, 8, 10, 12};
    for (int z : zooms)
        zoomBox->addItem(QStringLiteral("%1x").arg(z), z);
    bgBox = new QComboBox;
    bgBox->addItem(QString::fromUtf8("Xadrez (transparência)"));
    bgBox->addItem(QString::fromUtf8("Mosaico (paleta)"));
    bgBox->addItem(QStringLiteral("Preto"));
    bgBox->addItem(QStringLiteral("Branco"));
    bgBox->addItem(QString::fromUtf8("Cor sólida"));
    auto *zrow = new QHBoxLayout;
    zrow->addWidget(new QLabel(QStringLiteral("Zoom")));
    zrow->addWidget(zoomBox);
    zrow->addSpacing(12);
    zrow->addWidget(new QLabel(QStringLiteral("Fundo")));
    zrow->addWidget(bgBox, 1);

    transCheck = new QCheckBox(QString::fromUtf8("Índice 0 transparente"));
    transCheck->setChecked(true);
    gridCheck = new QCheckBox(QStringLiteral("grade 8x8"));
    mirrorCheck = new QCheckBox(QStringLiteral("espelhar"));
    animCheck = new QCheckBox(QStringLiteral("animar"));
    auto *crow = new QHBoxLayout;
    crow->addWidget(transCheck);
    crow->addWidget(gridCheck);
    crow->addWidget(mirrorCheck);
    crow->addWidget(animCheck);
    crow->addStretch();

    zinfo = new QLabel;
    palWidget = new QWidget;
    palGrid = new QGridLayout(palWidget);
    palGrid->setContentsMargins(0, 0, 0, 0);
    palGrid->setSpacing(2);
    srcLabel = new QLabel;
    srcLabel->setWordWrap(true);
    srcLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    srcLabel->setStyleSheet(QStringLiteral("color:#888;"));

    auto *vizBox = new QWidget;
    auto *vv = new QVBoxLayout(vizBox);
    vv->setContentsMargins(0, 0, 0, 0);
    vv->addWidget(vizTitle);
    vv->addWidget(canvas, 0, Qt::AlignHCenter);
    vv->addLayout(nav);
    vv->addWidget(thumbs);
    vv->addLayout(zrow);
    vv->addLayout(crow);
    vv->addWidget(zinfo);
    vv->addWidget(palWidget);
    vv->addWidget(srcLabel);

    auto *rightInner = new QWidget;
    auto *rv = new QVBoxLayout(rightInner);
    rv->setContentsMargins(4, 0, 4, 0);
    rv->addWidget(new QLabel(QString::fromUtf8("Informações")));
    rv->addWidget(infoLabel);
    rv->addWidget(vizBox);
    rv->addWidget(buildOwMenu());
    rv->addStretch(1);
    auto *right = new QScrollArea;
    right->setWidgetResizable(true);
    right->setFrameShape(QFrame::NoFrame);
    right->setWidget(rightInner);

    connect(prevBtn, &QPushButton::clicked, this, [this]() { stepFrame(-1); });
    connect(nextBtn, &QPushButton::clicked, this, [this]() { stepFrame(1); });
    connect(thumbs, &QListWidget::currentRowChanged, this, [this](int r) {
        if (r < 0 || r >= frames.size() || r == frameIdx) return;
        frameIdx = r;
        renderVisual();
    });
    connect(zoomBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { renderVisual(); });
    connect(bgBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { renderVisual(); });
    connect(gridCheck, &QCheckBox::toggled, this, [this](bool) { renderVisual(); });
    connect(mirrorCheck, &QCheckBox::toggled, this, [this](bool) { renderVisual(); });
    connect(transCheck, &QCheckBox::toggled, this, [this](bool) { buildFrames(); });
    connect(animCheck, &QCheckBox::toggled, this, [this](bool on) {
        if (on) animTimer->start();
        else animTimer->stop();
    });
    connect(animTimer, &QTimer::timeout, this, [this]() { stepFrame(1); });

    auto *split = new QSplitter(Qt::Horizontal);
    split->addWidget(leftSplit);
    split->addWidget(right);
    split->setStretchFactor(0, 0);
    split->setStretchFactor(1, 1);
    split->setSizes(QList<int>() << 320 << 680);

    auto *col = new QVBoxLayout(this);
    col->addLayout(top);
    col->addWidget(split, 1);

    showEntry(nullptr);

    connect(backBtn, &QPushButton::clicked, this, &OwSpritePage::backClicked);
    connect(reloadBtn, &QPushButton::clicked, this, [this]() {
        if (projectDir.isEmpty()) return;
        scan();
        fillGroups();
        fillIds();
        showEntry(nullptr);
    });
    connect(groupSearch, &QLineEdit::textChanged, this, [this]() { fillGroups(); });
    connect(idSearch, &QLineEdit::textChanged, this, [this]() { fillIds(); });
    connect(groupList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *cur, QListWidgetItem *) {
        if (!cur) return;
        currentTable = cur->data(Qt::UserRole).toString();
        currentId.clear();
        fillIds();
        showEntry(nullptr);
    });
    connect(idList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *cur, QListWidgetItem *) {
        if (!cur) {
            currentId.clear();
            showEntry(nullptr);
            return;
        }
        const auto it = tables.constFind(currentTable);
        const int i = cur->data(Qt::UserRole).toInt();
        if (it == tables.constEnd() || i < 0 || i >= it->size()) return;
        currentId = it->at(i).id;
        showEntry(&it->at(i));
    });
}

void OwSpritePage::loadProject(const QString &dir) {
    if (dir == projectDir && !tables.isEmpty())
        return;
    projectDir = dir;
    groupSearch->clear();
    idSearch->clear();
    scan();
    fillGroups();
    fillIds();
    showEntry(nullptr);
}

void OwSpritePage::scan() {
    QApplication::setOverrideCursor(Qt::WaitCursor);
    tables.clear();
    srcCacheReady = false;
    srcCache.clear();
    currentTable.clear();
    currentId.clear();
    dupCount = 0;

    // 1) OBJ_EVENT_GFX_X -> nome da struct (ordem do arquivo)
    QVector<QPair<QString, QString>> order;
    {
        QFile pf(projectDir + QStringLiteral("/src/data/object_events/object_event_graphics_info_pointers.h"));
        if (!pf.open(QIODevice::ReadOnly)) {
            statusLabel->setText(QString::fromUtf8("object_event_graphics_info_pointers.h não encontrado em src/data/object_events/"));
            QApplication::restoreOverrideCursor();
            return;
        }
        const QString txt = QString::fromUtf8(pf.readAll());
        static const QRegularExpression ptrRe(
            R"RE(\[OBJ_EVENT_GFX_(\w+)\]\s*=\s*&gObjectEventGraphicsInfo_(\w+))RE");
        QRegularExpressionMatchIterator mi = ptrRe.globalMatch(txt);
        while (mi.hasNext()) {
            const QRegularExpressionMatch m = mi.next();
            order.append(qMakePair(m.captured(1), m.captured(2)));
        }
    }

    // 2) definicoes "const struct ObjectEventGraphicsInfo gObjectEventGraphicsInfo_X = { ... };"
    struct Def { QString block; QString path; qint64 mtime; };
    QHash<QString, QVector<Def>> defs;
    static const QRegularExpression defRe(
        R"RE(const\s+struct\s+ObjectEventGraphicsInfo\s+gObjectEventGraphicsInfo_(\w+)\s*=\s*\{)RE");
    QStringList filters;
    filters << QStringLiteral("*.h") << QStringLiteral("*.c");
    QStringList subs;
    subs << QStringLiteral("src") << QStringLiteral("include");
    for (const QString &sub : subs) {
        QDirIterator it(projectDir + QLatin1Char('/') + sub, filters, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString p = it.next();
            QFile f(p);
            if (!f.open(QIODevice::ReadOnly)) continue;
            const QByteArray raw = f.readAll();
            if (!raw.contains("gObjectEventGraphicsInfo_")) continue;
            const QString txt = QString::fromUtf8(raw);
            QRegularExpressionMatchIterator mi = defRe.globalMatch(txt);
            while (mi.hasNext()) {
                const QRegularExpressionMatch m = mi.next();
                const int end = txt.indexOf(QLatin1String("};"), m.capturedEnd());
                if (end < 0) continue;
                Def d;
                d.block = txt.mid(m.capturedStart(), end + 2 - m.capturedStart());
                d.path = p;
                d.mtime = QFileInfo(p).lastModified().toSecsSinceEpoch();
                defs[m.captured(1)].append(d);
            }
        }
    }

    // 3) monta { anims -> [OWs] }
    const QDir root(projectDir);
    int total = 0, notFound = 0;
    for (const auto &pr : order) {
        const QString &gfxId = pr.first;
        const QString &structName = pr.second;
        total++;
        OwEntry e;
        e.id = gfxId;
        const auto di = defs.constFind(structName);
        if (di == defs.constEnd() || di->isEmpty()) {
            e.structName = QStringLiteral("?");
            e.width = e.height = e.images = e.paletteTag = e.file = QStringLiteral("?");
            tables[kNotFoundGroup].append(e);
            notFound++;
            continue;
        }
        const Def *chosen = nullptr;
        if (di->size() == 1) {
            chosen = &di->at(0);
        } else {
            dupCount++;
            for (const Def &d : *di) {
                if (d.path.endsWith(QLatin1String("/src/data/object_events/object_event_graphics_info.h"))) {
                    chosen = &d;
                    break;
                }
            }
            if (!chosen) {
                chosen = &di->at(0);
                for (const Def &d : *di)
                    if (d.mtime > chosen->mtime) chosen = &d;
            }
        }
        const QHash<QString, QString> f = parseFields(chosen->block);
        e.structName = structName;
        e.width = f.value(QStringLiteral("width"), QStringLiteral("?"));
        e.height = f.value(QStringLiteral("height"), QStringLiteral("?"));
        e.images = f.value(QStringLiteral("images"), QStringLiteral("?"));
        e.paletteTag = f.value(QStringLiteral("paletteTag"), QStringLiteral("?"));
        e.file = root.relativeFilePath(chosen->path);
        tables[f.value(QStringLiteral("anims"), QStringLiteral("desconhecido"))].append(e);
    }

    QString st = QString::fromUtf8("%1 grupos · %2 OWs").arg(tables.size()).arg(total);
    if (notFound) st += QString::fromUtf8(" · %1 sem struct").arg(notFound);
    if (dupCount) st += QString::fromUtf8(" · %1 structs duplicadas").arg(dupCount);
    statusLabel->setText(st);
    refreshOwAddForm();
    QApplication::restoreOverrideCursor();
}

void OwSpritePage::fillGroups() {
    groupList->blockSignals(true);
    groupList->clear();
    const QString q = groupSearch->text().trimmed().toLower();
    for (auto it = tables.constBegin(); it != tables.constEnd(); ++it) {
        if (!q.isEmpty() && !it.key().toLower().contains(q)) continue;
        auto *li = new QListWidgetItem(QStringLiteral("%1 (%2)").arg(it.key()).arg(it.value().size()), groupList);
        li->setData(Qt::UserRole, it.key());
        if (it.key() == kNotFoundGroup) li->setForeground(QBrush(QColor(200, 60, 60)));
        if (it.key() == currentTable) groupList->setCurrentItem(li);
    }
    groupList->blockSignals(false);
}

void OwSpritePage::fillIds() {
    idList->blockSignals(true);
    idList->clear();
    idHeader->setText(currentTable.isEmpty() ? QStringLiteral("OW IDs") : QStringLiteral("OW IDs - ") + currentTable);
    const QString q = idSearch->text().trimmed().toLower();
    const auto it = tables.constFind(currentTable);
    if (it != tables.constEnd()) {
        for (int i = 0; i < it->size(); i++) {
            const OwEntry &e = it->at(i);
            if (!q.isEmpty() && !e.id.toLower().contains(q)) continue;
            auto *li = new QListWidgetItem(QStringLiteral("%1 (%2x%3)").arg(e.id, e.width, e.height), idList);
            li->setData(Qt::UserRole, i);
            if (e.id == currentId) idList->setCurrentItem(li);
        }
    }
    idList->blockSignals(false);
}

void OwSpritePage::showEntry(const OwEntry *e) {
    loadVisual(e);
    if (owRemoveBtn) owRemoveBtn->setEnabled(e && e->structName != QLatin1String("?"));
    if (owResizeBtn) owResizeBtn->setEnabled(e && e->structName != QLatin1String("?"));
    if (!e) {
        infoLabel->setText(QString::fromUtf8("Selecione um grupo e depois um OW.<br><br>"
                                             "<i>O visualizador de frames entra na próxima etapa.</i>"));
        return;
    }
    infoLabel->setText(QString::fromUtf8("<b>%1</b><br><br>struct: %2<br>tamanho: %3x%4<br>"
                                         "paletteTag: %5<br>images: %6<br>arquivo: %7")
                           .arg(e->id.toHtmlEscaped(), e->structName.toHtmlEscaped(),
                                e->width.toHtmlEscaped(), e->height.toHtmlEscaped(),
                                e->paletteTag.toHtmlEscaped(), e->images.toHtmlEscaped(),
                                e->file.toHtmlEscaped()));
}


// ---------------- visualizador (etapa 2) ----------------

static void paintChecker(QPainter &p, const QSize &sz, int tile) {
    const QColor a(0x99, 0x99, 0x99), b(0xcc, 0xcc, 0xcc);
    for (int y = 0; y * tile < sz.height(); y++)
        for (int x = 0; x * tile < sz.width(); x++)
            p.fillRect(x * tile, y * tile, tile, tile, ((x + y) & 1) ? b : a);
}

static QString frameName(int i, int n) {
    static const char *names[] = {"Frente parado", "Costas parado", "Esquerda parado",
                                  "Frente andando 1", "Frente andando 2",
                                  "Costas andando 1", "Costas andando 2",
                                  "Esquerda andando 1", "Esquerda andando 2"};
    if (n == 9 && i >= 0 && i < 9) return QString::fromLatin1(names[i]);
    return QString();
}

void OwSpritePage::ensureCache() {
    if (srcCacheReady) return;
    srcCacheReady = true;
    srcCache.clear();
    QStringList filters;
    filters << QStringLiteral("*.h") << QStringLiteral("*.c");
    QStringList subs;
    subs << QStringLiteral("src") << QStringLiteral("include");
    QApplication::setOverrideCursor(Qt::WaitCursor);
    for (const QString &sub : subs) {
        QDirIterator it(projectDir + QLatin1Char('/') + sub, filters, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString p = it.next();
            QFile f(p);
            if (!f.open(QIODevice::ReadOnly)) continue;
            const QByteArray raw = f.readAll();
            if (!(raw.contains("gObjectEventPic_") || raw.contains("gObjectEventPal_") || raw.contains("sPicTable_")))
                continue;
            srcCache.append(qMakePair(p, QString::fromUtf8(raw)));
        }
    }
    QApplication::restoreOverrideCursor();
}

QString OwSpritePage::cacheMatch(const QString &needle, const QString &pattern) {
    ensureCache();
    const QRegularExpression re(pattern);
    for (const auto &pr : srcCache) {
        if (!pr.second.contains(needle)) continue;
        const QRegularExpressionMatch m = re.match(pr.second);
        if (m.hasMatch()) return m.captured(1);
    }
    return QString();
}

void OwSpritePage::loadVisual(const OwEntry *e) {
    frames.clear();
    srcImg = QImage();
    palRgb.clear();
    frameIdx = 0;
    frameW = frameH = 0;
    QString note;

    if (!e) {
        vizTitle->setText(QString::fromUtf8("Visualizador grande"));
    } else {
        vizTitle->setText(QString::fromUtf8("Visualizador grande - ") + e->id);
        const QDir root(projectDir);
        const QString incPat = QString::fromUtf8(R"RE(\b%1\s*\[[^\]]*\]\s*=\s*INC(?:BIN|GFX)_\w+\(\s*"([^"]+)")RE");

        // images -> tabela -> gObjectEventPic_X -> .png
        QString picVar;
        static const QRegularExpression picRe(R"RE(\b(gObjectEventPic_\w+))RE");
        const QRegularExpressionMatch dm = picRe.match(e->images);
        if (dm.hasMatch()) {
            picVar = dm.captured(1);
        } else if (e->images != QLatin1String("?")) {
            const QString blk = cacheMatch(e->images,
                QString::fromUtf8(R"RE(\b%1\s*\[[^\]]*\]\s*=\s*\{([^;]*?)\};)RE").arg(QRegularExpression::escape(e->images)));
            const QRegularExpressionMatch bm = picRe.match(blk);
            if (bm.hasMatch()) picVar = bm.captured(1);
        }
        QString pngPath;
        if (!picVar.isEmpty()) {
            QString rel = cacheMatch(picVar, incPat.arg(QRegularExpression::escape(picVar)));
            if (!rel.isEmpty()) {
                rel.replace(QLatin1String(".4bpp"), QLatin1String(".png"));
                pngPath = projectDir + QLatin1Char('/') + rel;
            }
        }
        if (pngPath.isEmpty())
            note += QString::fromUtf8("PNG não encontrado (images = %1)").arg(e->images);
        else if (!QFileInfo::exists(pngPath))
            note += QString::fromUtf8("PNG não existe no disco: %1").arg(root.relativeFilePath(pngPath));
        else {
            srcImg = QImage(pngPath);
            note += QStringLiteral("png: %1 (%2x%3)").arg(root.relativeFilePath(pngPath)).arg(srcImg.width()).arg(srcImg.height());
        }

        // paletteTag -> { gObjectEventPal_X, TAG } -> .pal
        QString palPath;
        if (e->paletteTag != QLatin1String("?")) {
            const QString palVar = cacheMatch(e->paletteTag,
                QString::fromUtf8(R"RE(\{\s*(\w+)\s*,\s*%1\s*\})RE").arg(QRegularExpression::escape(e->paletteTag)));
            if (!palVar.isEmpty()) {
                QString rel = cacheMatch(palVar, incPat.arg(QRegularExpression::escape(palVar)));
                if (rel.isEmpty()) {
                    // paleta de runtime (ex.: sPlayerPalette): a base vem de CpuCopy16(gObjectEventPal_X, palVar, ...)
                    const QString baseVar = cacheMatch(palVar,
                        QString::fromUtf8(R"RE(CpuCopy16\(\s*(gObjectEventPal_\w+)\s*,\s*%1\b)RE").arg(QRegularExpression::escape(palVar)));
                    if (!baseVar.isEmpty())
                        rel = cacheMatch(baseVar, incPat.arg(QRegularExpression::escape(baseVar)));
                }
                if (!rel.isEmpty()) {
                    rel.replace(QLatin1String(".gbapal"), QLatin1String(".pal"));
                    palPath = projectDir + QLatin1Char('/') + rel;
                }
            }
        }
        if (!palPath.isEmpty() && QFileInfo::exists(palPath)) {
            QFile pf(palPath);
            if (pf.open(QIODevice::ReadOnly)) {
                const QStringList lines = QString::fromUtf8(pf.readAll()).split(QLatin1Char('\n'));
                for (int i = 3; i < lines.size(); i++) {
                    const QStringList parts = lines.at(i).simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
                    if (parts.size() == 3)
                        palRgb.append(qRgb(parts[0].toInt(), parts[1].toInt(), parts[2].toInt()));
                }
                note += QStringLiteral(" | pal: %1").arg(root.relativeFilePath(palPath));
            }
        }
        if (palRgb.isEmpty() && srcImg.colorCount() > 0) {
            const auto ct = srcImg.colorTable();
            for (int i = 0; i < ct.size() && i < 16; i++) palRgb.append(ct.at(i));
            note += QString::fromUtf8(" | .pal não encontrado, usando a paleta do PNG");
        }
        bool okW = false, okH = false;
        frameW = e->width.toInt(&okW);
        frameH = e->height.toInt(&okH);
        if (!okW || !okH) frameW = frameH = 0;
    }
    srcLabel->setText(note);
    setPaletteSwatches();
    buildFrames();
}

void OwSpritePage::setPaletteSwatches() {
    while (QLayoutItem *it = palGrid->takeAt(0)) {
        delete it->widget();
        delete it;
    }
    for (int i = 0; i < palRgb.size(); i++) {
        const QColor c = QColor::fromRgb(palRgb.at(i));
        auto *b = new QPushButton(QString::number(i));
        b->setFixedSize(30, 24);
        b->setCursor(Qt::PointingHandCursor);
        const QString fg = c.lightness() > 128 ? QStringLiteral("#000") : QStringLiteral("#fff");
        const QString bd = (i == 0) ? QStringLiteral("2px solid red") : QStringLiteral("1px solid #555");
        b->setStyleSheet(QStringLiteral("QPushButton{background:%1;color:%2;border:%3;}").arg(c.name(), fg, bd));
        b->setToolTip(QString::fromUtf8("%1%2 %3 - clique para usar de fundo")
                          .arg(i == 0 ? QString::fromUtf8("índice 0 (transparente) ") : QString::fromUtf8("índice %1 ").arg(i))
                          .arg(QString())
                          .arg(c.name()));
        connect(b, &QPushButton::clicked, this, [this, c]() {
            solidColor = c;
            bgBox->setCurrentIndex(4);
            renderVisual();
        });
        palGrid->addWidget(b, i / 8, i % 8);
    }
}

void OwSpritePage::buildFrames() {
    frames.clear();
    thumbs->blockSignals(true);
    thumbs->clear();
    if (!srcImg.isNull()) {
        QImage img;
        if (srcImg.colorCount() > 0) {
            const bool opaque = !transCheck->isChecked();
            QVector<QRgb> pal = palRgb;
            if (pal.isEmpty()) pal = srcImg.colorTable();
            while (pal.size() < 256) pal.append(qRgb(0, 0, 0));
            img = QImage(srcImg.size(), QImage::Format_ARGB32);
            for (int y = 0; y < srcImg.height(); y++) {
                QRgb *dst = reinterpret_cast<QRgb *>(img.scanLine(y));
                for (int x = 0; x < srcImg.width(); x++) {
                    const int v = srcImg.pixelIndex(x, y);
                    const QRgb col = pal.at(v & 0xFF);
                    dst[x] = (opaque || v != 0) ? qRgba(qRed(col), qGreen(col), qBlue(col), 255) : 0;
                }
            }
        } else {
            img = srcImg.convertToFormat(QImage::Format_ARGB32);
        }
        if (frameW > 0 && frameH > 0 && frameW <= img.width() && frameH <= img.height()) {
            const int cols = img.width() / frameW, rows = img.height() / frameH;
            for (int r = 0; r < rows; r++)
                for (int cI = 0; cI < cols; cI++)
                    frames.append(img.copy(cI * frameW, r * frameH, frameW, frameH));
        } else {
            frames.append(img);
        }
    }
    if (frameIdx >= frames.size()) frameIdx = 0;
    for (int i = 0; i < frames.size(); i++) {
        const QImage &fr = frames.at(i);
        const int s = qMax(1, 64 / qMax(1, qMax(fr.width(), fr.height())));
        QPixmap pm(fr.width() * s, fr.height() * s);
        QPainter p(&pm);
        paintChecker(p, pm.size(), 8);
        p.drawImage(0, 0, fr.scaled(pm.size(), Qt::IgnoreAspectRatio, Qt::FastTransformation));
        p.end();
        auto *li = new QListWidgetItem(QIcon(pm), QString(), thumbs);
        li->setToolTip(frames.size() == 9 ? frameName(i, 9) : QStringLiteral("frame %1").arg(i));
    }
    thumbs->blockSignals(false);
    renderVisual();
}

void OwSpritePage::stepFrame(int d) {
    if (frames.isEmpty()) return;
    frameIdx = (frameIdx + d + frames.size()) % frames.size();
    renderVisual();
}

void OwSpritePage::renderVisual() {
    if (frames.isEmpty()) {
        canvas->setPixmap(QPixmap());
        canvas->setText(QString::fromUtf8("sem PNG fonte"));
        frameLabel->setText(QString::fromUtf8("frame -/- (sem PNG fonte)"));
        zinfo->clear();
        return;
    }
    if (frameIdx < 0 || frameIdx >= frames.size()) frameIdx = 0;
    const QImage &fr = frames.at(frameIdx);
    const int w = fr.width(), h = fr.height();
    int z = zoomBox->currentData().toInt();
    if (z <= 0) z = qBound(1, 280 / qMax(1, w), 12);
    const QSize sz(w * z, h * z);

    QPixmap pm(sz);
    QPainter p(&pm);
    switch (bgBox->currentIndex()) {
    case 0:
        paintChecker(p, sz, 16);
        break;
    case 1: {
        const int cell = 24;
        for (int cy = 0; cy * cell < sz.height(); cy++)
            for (int cx = 0; cx * cell < sz.width(); cx++) {
                QColor col(0x55, 0x55, 0x55);
                if (!palRgb.isEmpty())
                    col = QColor::fromRgb(palRgb.at(((cy % 4) * 4 + (cx % 4)) % palRgb.size()));
                p.fillRect(cx * cell, cy * cell, cell, cell, col);
            }
        break;
    }
    case 2:
        p.fillRect(pm.rect(), Qt::black);
        break;
    case 3:
        p.fillRect(pm.rect(), Qt::white);
        break;
    default:
        p.fillRect(pm.rect(), solidColor);
        break;
    }
    QImage sc = fr.scaled(sz, Qt::IgnoreAspectRatio, Qt::FastTransformation);
    if (mirrorCheck->isChecked()) sc = sc.mirrored(true, false);
    p.drawImage(0, 0, sc);
    if (gridCheck->isChecked()) {
        p.setPen(QColor(255, 255, 255, 110));
        const int step = 8 * z;
        for (int x = 0; x <= sz.width(); x += step) p.drawLine(x, 0, x, sz.height());
        for (int y = 0; y <= sz.height(); y += step) p.drawLine(0, y, sz.width(), y);
    }
    p.end();
    canvas->setPixmap(pm);

    frameLabel->setText(QStringLiteral("frame %1/%2").arg(frameIdx).arg(frames.size() - 1) +
                        (frames.size() == 9 ? QStringLiteral(" - ") + frameName(frameIdx, 9) : QString()));
    zinfo->setText(QStringLiteral("%1x%2px @ %3x").arg(w).arg(h).arg(z));
    thumbs->blockSignals(true);
    thumbs->setCurrentRow(frameIdx);
    thumbs->blockSignals(false);
}

// ===================== menu Overworld: "+ Add OW" (etapa 1: UI + validacao) =====================
namespace {

struct OwAddType { int w; int h; };
const OwAddType kOwAddTypes[5] = {{16, 32}, {32, 32}, {16, 16}, {64, 64}, {128, 64}};

QLabel *owAddBold(const QString &t) {
    auto *l = new QLabel(t);
    QFont f = l->font();
    f.setBold(true);
    l->setFont(f);
    l->setWordWrap(true);
    return l;
}

// espaco vira "_"; qualquer outro caractere invalido bloqueia (igual ao normalize_ow_name do py)
bool owAddNormalizeName(const QString &raw, QString &name, QString &err, bool &changed) {
    const QString trimmed = raw.trimmed();
    name = trimmed;
    name.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral("_"));
    name.replace(QRegularExpression(QStringLiteral("_+")), QStringLiteral("_"));
    while (name.startsWith(QLatin1Char('_'))) name.remove(0, 1);
    while (name.endsWith(QLatin1Char('_'))) name.chop(1);
    changed = (name != trimmed);
    err.clear();
    if (name.isEmpty()) {
        err = QString::fromUtf8("nome vazio");
        return false;
    }
    QString badChars;
    for (int i = 0; i < name.size(); ++i) {
        const QChar c = name.at(i);
        const ushort u = c.unicode();
        const bool ok = (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z') || (u >= '0' && u <= '9') || u == '_';
        if (!ok && !badChars.contains(c)) badChars.append(c);
    }
    if (!badChars.isEmpty()) {
        QStringList parts;
        for (int i = 0; i < badChars.size(); ++i) parts << QStringLiteral("'%1'").arg(badChars.at(i));
        err = QString::fromUtf8("caractere(s) inválido(s): ") + parts.join(QLatin1Char(' ')) +
              QString::fromUtf8(" (use só letras sem acento, números e _)");
        return false;
    }
    if (name.at(0).isDigit()) {
        err = QString::fromUtf8("o nome não pode começar com número");
        return false;
    }
    return true;
}

QString owAddUpper(const QString &name) {
    QString s = name;
    s.replace(QRegularExpression(QStringLiteral("(?<=[^_])(?=[A-Z])")), QStringLiteral("_"));
    return s.toUpper();
}

int owAddDetectGridType(const QImage &img) {
    for (int i = 0; i < 5; ++i)
        if (img.width() == 3 * kOwAddTypes[i].w && img.height() == 4 * kOwAddTypes[i].h) return i;
    return -1;
}

// indice 0 (PNG indexado) ou cor do canto superior esquerdo (RGB/RGBA) vira transparente - so pro preview
QImage owAddMakeTransparent(const QImage &img) {
    if (img.isNull()) return img;
    if (img.format() == QImage::Format_Indexed8 || img.format() == QImage::Format_Mono) {
        QImage tmp = img;
        QVector<QRgb> ct = tmp.colorTable();
        if (!ct.isEmpty()) {
            ct[0] = qRgba(qRed(ct[0]), qGreen(ct[0]), qBlue(ct[0]), 0);
            tmp.setColorTable(ct);
        }
        return tmp.convertToFormat(QImage::Format_ARGB32);
    }
    QImage out = img.convertToFormat(QImage::Format_ARGB32);
    const QRgb key = out.pixel(0, 0);
    const bool cornerTransparent = qAlpha(key) < 128;
    for (int y = 0; y < out.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            const QRgb p = line[x];
            if (qAlpha(p) < 128 || (!cornerTransparent && (p & 0x00FFFFFF) == (key & 0x00FFFFFF)))
                line[x] = 0;
        }
    }
    return out;
}

// mesma logica do auto_normalize_sprite_image do py: grade 3x4 / horizontal / vertical -> lista de frames
bool owAddNormalize(const QImage &src, int fw, int fh, const QString &layout, const QString &order,
                    QVector<QImage> &out, QString &summary, QString &err) {
    out.clear();
    const int w = src.width(), h = src.height();
    const bool isGrid = (w == 3 * fw && h == 4 * fh);
    if (layout == QLatin1String("grid") && !isGrid) {
        err = QString::fromUtf8("layout 'grade fangame' exige %1x%2px (3 colunas x 4 linhas de %3x%4px), mas a imagem tem %5x%6px.")
                  .arg(3 * fw).arg(4 * fh).arg(fw).arg(fh).arg(w).arg(h);
        return false;
    }
    if (layout != QLatin1String("none") && isGrid) {
        static const struct { char d; int c; } kStrip[9] = {
            {'S', 0}, {'N', 0}, {'W', 0}, {'S', 1}, {'S', 2}, {'N', 1}, {'N', 2}, {'W', 1}, {'W', 2}};
        for (const auto &s : kStrip) {
            const int r = order.indexOf(QLatin1Char(s.d));
            if (r < 0) {
                err = QString::fromUtf8("ordem de linhas inválida: %1").arg(order);
                return false;
            }
            out.append(src.copy(s.c * fw, r * fh, fw, fh));
        }
        summary = QString::fromUtf8("grade fangame %1x%2px → tira vertical de 9 frames (%3x%4px), ordem %5")
                      .arg(w).arg(h).arg(fw).arg(fh * 9).arg(order);
        return true;
    }
    if (w == fw) {
        if (h <= 0 || h % fh != 0) {
            err = QString::fromUtf8("altura (%1px) não é múltiplo de %2px (altura de 1 frame).").arg(h).arg(fh);
            return false;
        }
        for (int y = 0; y < h; y += fh) out.append(src.copy(0, y, fw, fh));
        summary = QString::fromUtf8("%1x%2px → tira vertical, %3 frame(s) de %4x%5px")
                      .arg(w).arg(h).arg(out.size()).arg(fw).arg(fh);
        return true;
    }
    if (layout != QLatin1String("none") && h == fh && w % fw == 0) {
        for (int x = 0; x < w; x += fw) out.append(src.copy(x, 0, fw, fh));
        summary = QString::fromUtf8("%1x%2px → spritesheet horizontal convertida para tira vertical, %3 frame(s) de %4x%5px")
                      .arg(w).arg(h).arg(out.size()).arg(fw).arg(fh);
        return true;
    }
    err = QString::fromUtf8("a imagem (%1x%2px) não bate com o tipo (%3x%4px por frame): precisa ser tira vertical "
                            "(%3px de largura), spritesheet horizontal de 1 linha (%4px de altura) ou grade 3x4.")
              .arg(w).arg(h).arg(fw).arg(fh);
    return false;
}

const char *const kOwOk = "color:#3c9d4e;";
const char *const kOwBad = "color:#d9534f;";

} // namespace

QWidget *OwSpritePage::buildOwMenu() {
    auto *box = new QWidget;
    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(8, 8, 8, 8);
    // owmenu_frame_done: um unico quadro com borda para o menu todo
    box->setObjectName(QStringLiteral("owMenuBox"));
    box->setAttribute(Qt::WA_StyledBackground, true);
    box->setStyleSheet(QStringLiteral("QWidget#owMenuBox { border: 1px solid #666; border-radius: 4px; }"));
    v->addWidget(owAddBold(QString::fromUtf8("Overworld Menu")));
    auto *hr = new QFrame;
    hr->setFrameShape(QFrame::HLine);
    hr->setFrameShadow(QFrame::Sunken);
    v->addWidget(hr);

    owAddToggle = new QPushButton(QStringLiteral("+ Add OW"));
    v->addWidget(owAddToggle);

    addForm = new QWidget;
    auto *f = new QVBoxLayout(addForm);
    f->setContentsMargins(0, 0, 0, 4);

    f->addWidget(owAddBold(QString::fromUtf8("Nome (PascalCase)")));
    addName = new QLineEdit;
    addName->setPlaceholderText(QStringLiteral("Ex: BrendanPijama"));
    f->addWidget(addName);
    addNameInfo = new QLabel;
    addNameInfo->setWordWrap(true);
    f->addWidget(addNameInfo);

    f->addWidget(owAddBold(QString::fromUtf8("Tabela de anim (destino)")));
    addTable = new QComboBox;
    f->addWidget(addTable);

    f->addWidget(owAddBold(QStringLiteral("Tipo")));
    addType = new QComboBox;
    for (int i = 0; i < 5; ++i) addType->addItem(QString(), i);
    f->addWidget(addType);

    f->addWidget(owAddBold(QStringLiteral("Palette Slot")));
    addPalSlot = new QComboBox;
    const char *owPalSlots[] = {"PALSLOT_PLAYER", "PALSLOT_NPC_1", "PALSLOT_NPC_2", "PALSLOT_NPC_3",
                           "PALSLOT_NPC_4", "PALSLOT_NPC_SPECIAL"};
    for (const char *s : owPalSlots) addPalSlot->addItem(QString::fromLatin1(s));
    addPalSlot->setCurrentIndex(1);
    f->addWidget(addPalSlot);

    f->addWidget(owAddBold(QString::fromUtf8("Reflection Palette Tag (opcional)")));
    addReflect = new QLineEdit(QStringLiteral("OBJ_EVENT_PAL_TAG_NONE"));
    f->addWidget(addReflect);

    f->addWidget(owAddBold(QString::fromUtf8("Imagem PNG (tira vertical OU spritesheet horizontal - detectado e convertido automaticamente)")));
    auto *prow = new QHBoxLayout;
    addPngBtn = new QPushButton(QString::fromUtf8("Escolher arquivo"));
    addPngPath = new QLabel(QString::fromUtf8("Nenhum arquivo escolhido"));
    addPngPath->setWordWrap(true);
    addPngPath->setMinimumWidth(0);
    prow->addWidget(addPngBtn);
    prow->addWidget(addPngPath, 1);
    f->addLayout(prow);
    addPngInfo = new QLabel;
    addPngInfo->setWordWrap(true);
    addPngInfo->setStyleSheet(QStringLiteral("color:#888;font-size:11px;"));
    f->addWidget(addPngInfo);

    f->addWidget(owAddBold(QString::fromUtf8("Layout da imagem")));
    addLayout = new QComboBox;
    addLayout->addItem(QString::fromUtf8("Automático (grade fangame 3x4 / spritesheet horizontal / tira vertical)"), QStringLiteral("auto"));
    addLayout->addItem(QString::fromUtf8("Forçar grade fangame (3 colunas x 4 linhas)"), QStringLiteral("grid"));
    addLayout->addItem(QString::fromUtf8("Não converter (já está na ordem do jogo)"), QStringLiteral("none"));
    f->addWidget(addLayout);

    f->addWidget(owAddBold(QString::fromUtf8("Ordem das linhas da grade (cima p/ baixo)")));
    addOrder = new QComboBox;
    addOrder->addItem(QString::fromUtf8("Frente, Costas, Direita, Esquerda"), QStringLiteral("SNEW"));
    addOrder->addItem(QString::fromUtf8("Frente, Esquerda, Direita, Costas (RPG Maker)"), QStringLiteral("SWEN"));
    addOrder->addItem(QString::fromUtf8("Frente, Costas, Esquerda, Direita"), QStringLiteral("SNWE"));
    f->addWidget(addOrder);
    auto *hint = new QLabel(QString::fromUtf8("Colunas = parado, andando 1, andando 2. O jogo só usa a linha Esquerda; a Direita é gerada espelhando."));
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("color:#888;font-size:10px;"));
    f->addWidget(hint);

    auto *pv = new QFrame;
    pv->setObjectName(QStringLiteral("owAddPv"));
    pv->setStyleSheet(QStringLiteral("QFrame#owAddPv { border: 1px dashed #888; }"));
    auto *pvl = new QVBoxLayout(pv);
    addPreviewText = new QLabel;
    addPreviewText->setTextFormat(Qt::RichText);
    addPreviewText->setWordWrap(true);
    addPreviewPix = new QLabel;
    addPreviewPix->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    pvl->addWidget(addPreviewText);
    pvl->addWidget(addPreviewPix);
    f->addWidget(pv);

    addSubmit = new QPushButton(QStringLiteral("Adicionar"));
    f->addWidget(addSubmit);
    addMsg = new QLabel;
    addMsg->setWordWrap(true);
    addMsg->setTextFormat(Qt::PlainText);
    f->addWidget(addMsg);

    addForm->setVisible(false);
    v->addWidget(addForm);

    owResizeBtn = new QPushButton(QString::fromUtf8("↔ Resize"));
    owRemoveBtn = new QPushButton(QString::fromUtf8("✕ Remove"));
    owResizeBtn->setEnabled(false);
    owRemoveBtn->setEnabled(false);
    owResizeBtn->setToolTip(QString::fromUtf8("redimensiona o OW selecionado (troca tipo, tabela ou imagem)"));
    owRemoveBtn->setToolTip(QString::fromUtf8("apaga o OW selecionado do projeto (pede confirmação)"));
    v->addWidget(owResizeBtn);
    v->addWidget(owRemoveBtn);

    connect(owAddToggle, &QPushButton::clicked, this, [this]() {
        const bool show = !addForm->isVisible();
        addForm->setVisible(show);
        if (show) {
            ensureOamChecked();
            updateAddNameInfo();
            updateAddPreview();
        }
    });
    connect(addName, &QLineEdit::textChanged, this, [this](const QString &) { updateAddNameInfo(); });
    connect(addPngBtn, &QPushButton::clicked, this, [this]() { chooseAddPng(); });
    connect(addType, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { updateAddPreview(); });
    connect(addLayout, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        autoDetectAddType();
        updateAddPreview();
    });
    connect(addOrder, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { updateAddPreview(); });
    connect(addSubmit, &QPushButton::clicked, this, [this]() { validateAddForm(); });
    connect(owRemoveBtn, &QPushButton::clicked, this, [this]() { removeSelectedOw(); });
    connect(owResizeBtn, &QPushButton::clicked, this, [this]() { openResizeDialog(); });

    ensureOamChecked(); // so ajusta os textos do combo (sem projeto ainda, nao varre nada)
    updateAddPreview();

    // owmenu_ui_done: combos com popup curto (scroll) e sem forcar a largura da janela
    const QList<QComboBox *> owCombos = box->findChildren<QComboBox *>();
    for (QComboBox *cb : owCombos) {
        cb->setStyleSheet(QStringLiteral("combobox-popup: 0;"));
        cb->setMaxVisibleItems(8);
        cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        cb->setMinimumContentsLength(12);
        cb->setMinimumWidth(80);
        cb->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        cb->view()->setMinimumWidth(260);
        cb->view()->setTextElideMode(Qt::ElideNone);
    }

    return box;
}

void OwSpritePage::refreshOwAddForm() {
    if (!addTable) return;
    addOamChecked = false;
    const QString prev = addTable->currentText();
    QStringList names;
    const QString nf = QString(kNotFoundGroup);
    for (auto it = tables.constBegin(); it != tables.constEnd(); ++it)
        if (it.key() != nf && it.key() != QLatin1String("desconhecido")) names << it.key();
    names.sort();
    addTable->blockSignals(true);
    addTable->clear();
    addTable->addItems(names);
    int idx = names.indexOf(prev);
    if (idx < 0) idx = names.indexOf(QStringLiteral("sAnimTable_Standard"));
    if (idx >= 0) addTable->setCurrentIndex(idx);
    addTable->blockSignals(false);
    updateAddNameInfo();
    if (addForm && addForm->isVisible()) {
        ensureOamChecked();
        updateAddPreview();
    }
}

// confere se o fork tem gObjectEventBaseOam_WxH e sOamTables_WxH DEFINIDOS (nao so usados) pra cada tipo
void OwSpritePage::ensureOamChecked() {
    if (!addType) return;
    if (!addOamChecked && !projectDir.isEmpty()) {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        bool baseOk[5] = {false, false, false, false, false};
        bool tabOk[5] = {false, false, false, false, false};
        QRegularExpression baseRe[5], tabRe[5];
        for (int i = 0; i < 5; ++i) {
            baseRe[i] = QRegularExpression(QStringLiteral("gObjectEventBaseOam_%1x%2\\b\\s*(?:\\[[^\\]]*\\])?\\s*=")
                                               .arg(kOwAddTypes[i].w).arg(kOwAddTypes[i].h));
            tabRe[i] = QRegularExpression(QStringLiteral("sOamTables_%1x%2\\b\\s*\\[[^\\]]*\\]\\s*=")
                                              .arg(kOwAddTypes[i].w).arg(kOwAddTypes[i].h));
        }
        QStringList filters;
        filters << QStringLiteral("*.h") << QStringLiteral("*.c");
        QStringList subs;
        subs << QStringLiteral("src") << QStringLiteral("include");
        for (const QString &sub : subs) {
            QDirIterator it(projectDir + QLatin1Char('/') + sub, filters, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                QFile fl(it.next());
                if (!fl.open(QIODevice::ReadOnly)) continue;
                const QByteArray raw = fl.readAll();
                const bool hasB = raw.contains("gObjectEventBaseOam_");
                const bool hasT = raw.contains("sOamTables_");
                if (!hasB && !hasT) continue;
                const QString txt = QString::fromUtf8(raw);
                for (int i = 0; i < 5; ++i) {
                    if (hasB && !baseOk[i] && baseRe[i].match(txt).hasMatch()) baseOk[i] = true;
                    if (hasT && !tabOk[i] && tabRe[i].match(txt).hasMatch()) tabOk[i] = true;
                }
            }
        }
        for (int i = 0; i < 5; ++i) addOamOk[i] = baseOk[i] && tabOk[i];
        addOamChecked = true;
        QApplication::restoreOverrideCursor();
    }
    for (int i = 0; i < 5; ++i) {
        QString t = QString::fromUtf8("Tipo %1 (%2x%3)").arg(i + 1).arg(kOwAddTypes[i].w).arg(kOwAddTypes[i].h);
        if (!addOamOk[i]) t += QString::fromUtf8("  ⚠ sem OAM no fork");
        addType->setItemText(i, t);
    }
}

QString OwSpritePage::addNameProblem(const QString &raw, QString *nameOut, bool *changedOut) const {
    QString name, err;
    bool changed = false;
    if (!owAddNormalizeName(raw, name, err, changed)) return err;
    if (nameOut) *nameOut = name;
    if (changedOut) *changedOut = changed;
    const QString up = owAddUpper(name);
    for (auto it = tables.constBegin(); it != tables.constEnd(); ++it) {
        for (const OwEntry &e : it.value()) {
            if (e.id == up || e.structName.compare(name, Qt::CaseInsensitive) == 0)
                return QString::fromUtf8("já existe um OW chamado %1 (OBJ_EVENT_GFX_%2)").arg(e.structName, e.id);
        }
    }
    if (!projectDir.isEmpty() &&
        QFileInfo::exists(projectDir + QStringLiteral("/graphics/object_events/pics/people/") + name.toLower() + QStringLiteral(".png")))
        return QString::fromUtf8("já existe o arquivo graphics/object_events/pics/people/%1.png").arg(name.toLower());
    return QString();
}

void OwSpritePage::updateAddNameInfo() {
    if (!addName || !addNameInfo || !addSubmit) return;
    const QString raw = addName->text();
    if (raw.trimmed().isEmpty()) {
        addNameInfo->clear();
        addSubmit->setEnabled(true);
        return;
    }
    QString name;
    bool changed = false;
    const QString prob = addNameProblem(raw, &name, &changed);
    if (!prob.isEmpty()) {
        addNameInfo->setStyleSheet(QString::fromLatin1(kOwBad) + QStringLiteral("font-size:11px;"));
        addNameInfo->setText(QString::fromUtf8("✕ ") + prob);
        addSubmit->setEnabled(false);
        return;
    }
    addSubmit->setEnabled(true);
    addNameInfo->setStyleSheet(QString::fromLatin1(kOwOk) + QStringLiteral("font-size:11px;"));
    addNameInfo->setText((changed ? QString::fromUtf8("✓ será salvo como: %1").arg(name) : QString::fromUtf8("✓ ok")) +
                         QString::fromUtf8("  (OBJ_EVENT_GFX_%1)").arg(owAddUpper(name)));
}

void OwSpritePage::autoDetectAddType() {
    if (addImg.isNull() || !addLayout || !addType) return;
    if (addLayout->currentData().toString() == QLatin1String("none")) return;
    const int ti = owAddDetectGridType(addImg);
    if (ti >= 0 && addType->currentIndex() != ti) addType->setCurrentIndex(ti);
}

void OwSpritePage::chooseAddPng() {
    const QString p = QFileDialog::getOpenFileName(this, QString::fromUtf8("Escolher imagem do sprite"), addLastDir,
                                                   QString::fromUtf8("Imagens (*.png *.webp);;Todos os arquivos (*)"));
    if (p.isEmpty()) return;
    addLastDir = QFileInfo(p).absolutePath();
    QImage img(p);
    if (img.isNull()) {
        addImg = QImage();
        addPngFile.clear();
        addPngPath->setText(QString::fromUtf8("Nenhum arquivo escolhido"));
        updateAddPreview();
        addPngInfo->setText(QString::fromUtf8("⚠ não consegui ler essa imagem (arquivo corrompido, formato sem suporte ou não é um PNG válido)."));
        return;
    }
    addImg = img;
    addPngFile = p;
    addPngPath->setText(QFileInfo(p).fileName());
    autoDetectAddType();
    updateAddPreview();
}

void OwSpritePage::updateAddPreview() {
    if (!addPreviewText || !addPreviewPix || !addType || !addLayout || !addOrder || !addPngInfo) return;
    addPreviewPix->clear();
    if (addImg.isNull()) {
        addPngInfo->clear();
        addPreviewText->setText(QString::fromUtf8("<i>selecione uma imagem para ver o preview</i>"));
        return;
    }
    const int ti = qBound(0, addType->currentIndex(), 4);
    const int fw = kOwAddTypes[ti].w, fh = kOwAddTypes[ti].h;
    const int w = addImg.width(), h = addImg.height();

    // linha de info (igual ao showPngInfo do py)
    QString info = QString::fromUtf8("Imagem selecionada: %1x%2px. ").arg(w).arg(h);
    if (w == fw) {
        if (h % fh == 0)
            info += QString::fromUtf8("✓ tira vertical, %1 frame(s) detectado(s) (%2x%3px cada).").arg(h / fh).arg(fw).arg(fh);
        else
            info += QString::fromUtf8("⚠ altura (%1px) não é múltiplo de %2px (altura de 1 frame do tipo %3).").arg(h).arg(fh).arg(ti + 1);
    } else if (w == 3 * fw && h == 4 * fh) {
        info += QString::fromUtf8("✓ grade fangame 3x4 detectada - será convertida para os 9 frames do jogo.");
    } else if (h == fh && w % fw == 0) {
        info += QString::fromUtf8("✓ spritesheet horizontal detectada (%1 frame(s) lado a lado) - será convertida automaticamente para tira vertical.").arg(w / fw);
    } else {
        info += QString::fromUtf8("⚠ essa imagem não bate nem como tira vertical (precisa %1px de largura) nem como spritesheet horizontal de 1 linha (precisa %2px de altura, múltiplo de %1px de largura).").arg(fw).arg(fh);
    }
    addPngInfo->setText(info);

    QVector<QImage> fr;
    QString summary, err;
    const QImage tr = owAddMakeTransparent(addImg);
    if (!owAddNormalize(tr, fw, fh, addLayout->currentData().toString(), addOrder->currentData().toString(), fr, summary, err)) {
        addPreviewText->setText(QStringLiteral("<span style=\"%1\">%2</span>").arg(QString::fromLatin1(kOwBad), err.toHtmlEscaped()));
        return;
    }
    QString txt = summary.toHtmlEscaped();
    if (fr.size() != 9)
        txt += QString::fromUtf8("<br><span style=\"color:#c98a1b;\">[info] NPCs que andam usam 9 frames; esta imagem gera %1.</span>").arg(fr.size());
    txt += QString::fromUtf8("<br><span style=\"color:#888;\">preview aproximado: fundo = índice 0 (PNG indexado) ou cor do canto; a redução para 16 cores é feita ao Adicionar.</span>");
    addPreviewText->setText(txt);

    const int z = (fw <= 32) ? 2 : 1;
    const int labelH = 14;
    const int cellW = fw * z + 6;
    const int cellH = fh * z + labelH + 6;
    const int cols = qMax(1, 340 / cellW);
    const int rows = (fr.size() + cols - 1) / cols;
    QImage pic(cols * cellW, rows * cellH, QImage::Format_ARGB32);
    pic.fill(Qt::transparent);
    QPainter p(&pic);
    static const char *const lbl9[9] = {"S", "N", "W", "S1", "S2", "N1", "N2", "W1", "W2"};
    for (int i = 0; i < fr.size(); ++i) {
        const int cx = (i % cols) * cellW + 3;
        const int cy = (i / cols) * cellH + 3;
        for (int yy = 0; yy < fh * z; yy += 8)
            for (int xx = 0; xx < fw * z; xx += 8)
                p.fillRect(cx + xx, cy + yy, qMin(8, fw * z - xx), qMin(8, fh * z - yy),
                           (((xx / 8) + (yy / 8)) % 2) ? QColor(0xcc, 0xcc, 0xcc) : QColor(0x99, 0x99, 0x99));
        p.drawImage(QRect(cx, cy, fw * z, fh * z), fr.at(i));
        p.setPen(QColor(0x88, 0x88, 0x88));
        p.drawText(QRect(cx, cy + fh * z + 1, fw * z, labelH), Qt::AlignCenter,
                   fr.size() == 9 ? QString::fromLatin1(lbl9[i]) : QString::number(i));
    }
    p.end();
    addPreviewPix->setPixmap(QPixmap::fromImage(pic));
}

// ---------------- "+ Add OW": gravacao no decomp (port do add_ow_sprite_web.py) ----------------
namespace {

struct OwAddJob {
    QString dir, name, upper, table, palSlot, reflect;
    QVector<QImage> frames;
    int fw = 0, fh = 0;
};

struct OwFile { QString rel; QByteArray orig, data; bool existed = false; bool crlf = false; };

QRgb owSnap(QRgb c) {  // GBA: 5 bits por canal
    auto e = [](int v) { v >>= 3; return (v << 3) | (v >> 2); };
    return qRgb(e(qRed(c)), e(qGreen(c)), e(qBlue(c)));
}

double owDist(QRgb a, QRgb b) {
    const int r = qRed(a) - qRed(b), g = qGreen(a) - qGreen(b), bl = qBlue(a) - qBlue(b);
    return std::sqrt((2.0 * r * r + 4.0 * g * g + 3.0 * bl * bl) / 9.0);
}

// 15 cores + fundo (indice 0 = transparente ou cor do canto superior esquerdo)
void owReduce(const QImage &img, QVector<QRgb> &pal, QByteArray &idx, QString &info) {
    const int w = img.width(), h = img.height();
    const QRgb corner = img.pixel(0, 0);
    const bool clear = qAlpha(corner) < 128;
    auto isBg = [&](QRgb p) {
        if (qAlpha(p) < 128) return true;
        return !clear && ((p & 0xFFFFFF) == (corner & 0xFFFFFF) || owDist(p, corner) <= 6.0);
    };
    QHash<QRgb, int> count;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (!isBg(img.pixel(x, y))) count[owSnap(img.pixel(x, y))]++;
    QVector<QPair<int, QRgb>> c;
    for (auto it = count.constBegin(); it != count.constEnd(); ++it) c.append(qMakePair(it.value(), it.key()));
    auto more = [](const QPair<int, QRgb> &a, const QPair<int, QRgb> &b) {
        return a.first != b.first ? a.first > b.first : a.second < b.second;
    };
    std::sort(c.begin(), c.end(), more);
    const int original = c.size();
    if (c.size() > 96) c.resize(96);  // imagem que nao e pixel art: fica com as 96 mais usadas
    while (c.size() > 15) {
        int a = 0, b = 1;
        double best = 1e9;
        for (int i = 0; i < c.size(); ++i)
            for (int k = i + 1; k < c.size(); ++k) {
                const double d = owDist(c[i].second, c[k].second);
                if (d < best) { best = d; a = i; b = k; }
            }
        if (best <= 24.0) {  // funde as parecidas, mantendo a mais usada
            if (c[b].first > c[a].first) std::swap(a, b);
            c[a].first += c[b].first;
            c.remove(b);
        } else {  // descarta a menos usada
            std::sort(c.begin(), c.end(), more);
            c.removeLast();
        }
    }
    std::sort(c.begin(), c.end(), more);
    pal.clear();
    pal.append(clear ? qRgb(0, 0, 0) : owSnap(corner));
    for (const auto &p : c) pal.append(p.second);
    const int used = pal.size();
    while (pal.size() < 16) pal.append(qRgb(0, 0, 0));
    idx = QByteArray(w * h, char(0));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const QRgb p = img.pixel(x, y);
            if (isBg(p) || used < 2) continue;
            const QRgb sc = owSnap(p);
            int best = 1;
            for (int k = 2; k < used; ++k)
                if (owDist(sc, pal[k]) < owDist(sc, pal[best])) best = k;
            idx[y * w + x] = char(best);
        }
    info = QString::fromUtf8("%1 cor(es) → %2 + fundo").arg(original).arg(used - 1);
}

QByteArray owBe32(quint32 v) {
    QByteArray b(4, 0);
    b[0] = char(v >> 24); b[1] = char(v >> 16); b[2] = char(v >> 8); b[3] = char(v);
    return b;
}

void owChunk(QByteArray &out, const char *type, const QByteArray &data) {
    const QByteArray td = QByteArray(type, 4) + data;
    quint32 crc = 0xFFFFFFFFu;
    for (int i = 0; i < td.size(); ++i) {
        crc ^= quint8(td[i]);
        for (int k = 0; k < 8; ++k) crc = (crc & 1) ? (0xEDB88320u ^ (crc >> 1)) : (crc >> 1);
    }
    out += owBe32(quint32(data.size())) + td + owBe32(crc ^ 0xFFFFFFFFu);
}

// PNG indexado de 4 bits (o QImage::save gravaria 8 bits)
QByteArray owPng4(int w, int h, const QByteArray &idx, const QVector<QRgb> &pal) {
    QByteArray out("\x89PNG\r\n\x1a\n", 8);
    QByteArray head = owBe32(w) + owBe32(h);
    head.append(char(4)).append(char(3)).append(char(0)).append(char(0)).append(char(0));
    owChunk(out, "IHDR", head);
    QByteArray plte;
    for (QRgb c : pal) plte.append(char(qRed(c))).append(char(qGreen(c))).append(char(qBlue(c)));
    owChunk(out, "PLTE", plte);
    QByteArray raw;
    for (int y = 0; y < h; ++y) {
        raw.append(char(0));
        for (int x = 0; x < w; x += 2)
            raw.append(char((quint8(idx[y * w + x]) << 4) | quint8(idx[y * w + x + 1])));
    }
    QByteArray z = qCompress(raw, 9);
    z.remove(0, 4);  // tira o cabecalho de tamanho do Qt: sobra o stream zlib
    owChunk(out, "IDAT", z);
    owChunk(out, "IEND", QByteArray());
    return out;
}

// monta TUDO em memoria; so grava se todas as etapas passarem
bool owAddCommit(const OwAddJob &j, QString &info, QString &err) {
    const QString low = j.name.toLower();
    const QString pngRel = QStringLiteral("graphics/object_events/pics/people/%1.png").arg(low);
    const QString palRel = QStringLiteral("graphics/object_events/palettes/%1.pal").arg(low);
    auto fill = [&](QString t) {
        t.replace(QLatin1String("@NAME@"), j.name);
        t.replace(QLatin1String("@UP@"), j.upper);
        t.replace(QLatin1String("@PNG@"), pngRel);
        t.replace(QLatin1String("@PAL@"), palRel);
        t.replace(QLatin1String("@TW@"), QString::number(j.fw / 8));
        t.replace(QLatin1String("@TH@"), QString::number(j.fh / 8));
        return t;
    };
    static const QRegularExpression ident(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
    if (!ident.match(j.reflect).hasMatch()) { err = QString::fromUtf8("Reflection Palette Tag inválida"); return false; }

    QVector<OwFile> files;
    auto load = [&](const QString &rel, QString &text) {
        QFile f(j.dir + QLatin1Char('/') + rel);
        if (!f.open(QIODevice::ReadOnly)) { err = QString::fromUtf8("não consegui ler %1").arg(rel); return false; }
        OwFile o;
        o.rel = rel;
        o.orig = f.readAll();
        o.existed = true;
        o.crlf = o.orig.contains("\r\n");
        text = QString::fromUtf8(o.orig);
        if (text.toUtf8() != o.orig) { err = QString::fromUtf8("%1 não é UTF-8").arg(rel); return false; }
        text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
        files.append(o);
        return true;
    };
    auto keep = [&](const QString &text) {  // grava o texto no ultimo arquivo carregado
        QString t = text;
        if (files.last().crlf) t.replace(QLatin1Char('\n'), QLatin1String("\r\n"));
        files.last().data = t.toUtf8();
    };
    auto append = [](QString &t, const QString &add) {
        while (t.endsWith(QLatin1Char('\n'))) t.chop(1);
        t += QLatin1Char('\n') + add;
    };
    auto has = [](const QString &t, const QString &pattern) {
        return QRegularExpression(pattern, QRegularExpression::MultilineOption).match(t).hasMatch();
    };
    auto exists = [&](const QString &what) { err = QString::fromUtf8("já existe %1 no projeto").arg(what); return false; };
    const auto ML = QRegularExpression::MultilineOption;
    QString t;

    // 1) constantes: id do OW e tag da paleta
    const QString consts = QStringLiteral("include/constants/event_objects.h");
    if (!load(consts, t)) return false;
    if (has(t, fill(QStringLiteral("\\bOBJ_EVENT_(GFX|PAL_TAG)_@UP@\\b")))) return exists(fill(QStringLiteral("OBJ_EVENT_*_@UP@")));
    const QRegularExpression numDef(QStringLiteral("^#define[ \\t]+NUM_OBJ_EVENT_GFX[ \\t]+(\\d+)\\b"), ML);
    const QRegularExpression numEnum(QStringLiteral("^([ \\t]*)NUM_OBJ_EVENT_GFX\\b"), ML);
    QRegularExpressionMatch m = numDef.match(t);
    if (m.hasMatch()) {
        const int n = m.captured(1).toInt();
        t.replace(m.capturedStart(), m.capturedLength(),
                  fill(QStringLiteral("#define OBJ_EVENT_GFX_@UP@ %1\n#define NUM_OBJ_EVENT_GFX %2")).arg(n).arg(n + 1));
    } else if ((m = numEnum.match(t)).hasMatch()) {
        t.insert(m.capturedStart(), m.captured(1) + fill(QStringLiteral("OBJ_EVENT_GFX_@UP@,\n")));
    } else {
        const QRegularExpressionMatch l = QRegularExpression(QStringLiteral("^.*NUM_OBJ_EVENT_GFX.*$"), ML).match(t);
        err = QString::fromUtf8("formato de NUM_OBJ_EVENT_GFX não reconhecido: %1").arg(l.captured(0));
        return false;
    }
    const QRegularExpression tagRe(QStringLiteral("^#define[ \\t]+OBJ_EVENT_PAL_TAG_\\w+[ \\t]+0x([0-9A-Fa-f]+).*$"), ML);
    QSet<int> tags;
    int maxTag = 0x1000, lastEnd = -1;
    for (auto it = tagRe.globalMatch(t); it.hasNext();) {
        const QRegularExpressionMatch tm = it.next();
        const int v = tm.captured(1).toInt(nullptr, 16);
        tags.insert(v);
        if (v < 0x8000) maxTag = qMax(maxTag, v);  // bit 15 = imune ao dia/noite
        lastEnd = tm.capturedEnd();
    }
    int tag = maxTag + 1;
    while (tags.contains(tag)) ++tag;
    if (lastEnd < 0 || tag >= 0x8000) { err = QString::fromUtf8("não achei uma OBJ_EVENT_PAL_TAG livre"); return false; }
    t.insert(lastEnd, fill(QStringLiteral("\n#define OBJ_EVENT_PAL_TAG_@UP@          0x"))
                          + QString::number(tag, 16).toUpper().rightJustified(4, QLatin1Char('0')));
    keep(t);

    // 2) graficos (INCGFX nas versoes novas, INCBIN + spritesheet_rules nas antigas)
    if (!load(QStringLiteral("src/data/object_events/object_event_graphics.h"), t)) return false;
    if (has(t, fill(QStringLiteral("\\bgObjectEventP(ic|al)_@NAME@\\b")))) return exists(fill(QStringLiteral("gObjectEventPic/Pal_@NAME@")));
    const bool incgfx = t.contains(QLatin1String("INCGFX_U16"));
    if (incgfx)
        append(t, fill(QStringLiteral(
            "const u16 gObjectEventPic_@NAME@[] = INCGFX_U16(\"@PNG@\", \".4bpp\", \"-mwidth @TW@ -mheight @TH@\");\n"
            "const u16 gObjectEventPal_@NAME@[] = INCGFX_U16(\"@PAL@\", \".gbapal\");\n")));
    else
        append(t, fill(QStringLiteral("const u32 gObjectEventPic_@NAME@[] = INCBIN_U32(\"@PNG@\");\n"
                                      "const u16 gObjectEventPal_@NAME@[] = INCBIN_U16(\"@PAL@\");\n"))
                      .replace(QLatin1String(".png"), QLatin1String(".4bpp"))
                      .replace(QLatin1String(".pal\""), QLatin1String(".gbapal\"")));
    keep(t);

    // 3) pic table
    if (!load(QStringLiteral("src/data/object_events/object_event_pic_tables.h"), t)) return false;
    if (has(t, fill(QStringLiteral("\\bsPicTable_@NAME@\\b")))) return exists(fill(QStringLiteral("sPicTable_@NAME@")));
    QString rows;
    if (t.contains(QLatin1String("overworld_ascending_frames(")))
        rows = QStringLiteral("    overworld_ascending_frames(gObjectEventPic_@NAME@, @TW@, @TH@),\n");
    else
        for (int i = 0; i < j.frames.size(); ++i)
            rows += QStringLiteral("    overworld_frame(gObjectEventPic_@NAME@, @TW@, @TH@, %1),\n").arg(i);
    append(t, QLatin1Char('\n') + fill(QStringLiteral("static const struct SpriteFrameImage sPicTable_@NAME@[] = {\n")
                                       + rows + QStringLiteral("};\n")));
    keep(t);

    // 4) graphics info
    if (!load(QStringLiteral("src/data/object_events/object_event_graphics_info.h"), t)) return false;
    if (has(t, fill(QStringLiteral("\\bgObjectEventGraphicsInfo_@NAME@\\b")))) return exists(fill(QStringLiteral("gObjectEventGraphicsInfo_@NAME@")));
    QString st = QStringLiteral(
        "\nconst struct ObjectEventGraphicsInfo gObjectEventGraphicsInfo_@NAME@ = {\n"
        "    .tileTag = TAG_NONE,\n"
        "    .paletteTag = OBJ_EVENT_PAL_TAG_@UP@,\n"
        "    .reflectionPaletteTag = %1,\n"
        "    .size = %2,\n"
        "    .width = %3,\n"
        "    .height = %4,\n"
        "    .paletteSlot = %5,\n"
        "    .shadowSize = SHADOW_SIZE_M,\n"
        "    .inanimate = FALSE,\n"
        "    .compressed = FALSE,\n"
        "    .tracks = TRACKS_FOOT,\n"
        "    .oam = &gObjectEventBaseOam_%3x%4,\n"
        "    .subspriteTables = sOamTables_%3x%4,\n"
        "    .anims = %6,\n"
        "    .images = sPicTable_@NAME@,\n"
        "    .affineAnims = gDummySpriteAffineAnimTable,\n"
        "};\n");
    st = st.arg(j.reflect).arg(j.fw * j.fh / 2).arg(j.fw).arg(j.fh).arg(j.palSlot, j.table);
    append(t, fill(st));
    keep(t);

    // 5) ponteiros
    if (!load(QStringLiteral("src/data/object_events/object_event_graphics_info_pointers.h"), t)) return false;
    const int decl = t.indexOf(QLatin1String("const struct ObjectEventGraphicsInfo *const gObjectEventGraphicsInfoPointers["));
    const int close = decl < 0 ? -1 : t.indexOf(QLatin1String("\n};"), decl);
    if (close < 0) { err = QString::fromUtf8("não achei o array gObjectEventGraphicsInfoPointers"); return false; }
    t.insert(close + 1, fill(QStringLiteral("    [OBJ_EVENT_GFX_@UP@] = &gObjectEventGraphicsInfo_@NAME@,\n")));
    t.insert(decl, fill(QStringLiteral("extern const struct ObjectEventGraphicsInfo gObjectEventGraphicsInfo_@NAME@;\n")));
    keep(t);

    // 6) tabela de paletas
    if (!load(QStringLiteral("src/event_object_movement.c"), t)) return false;
    m = QRegularExpression(QStringLiteral("sObjectEventSpritePalettes\\[\\]\\s*=\\s*\\{[^\\n]*\\n")).match(t);
    if (!m.hasMatch()) { err = QString::fromUtf8("não achei sObjectEventSpritePalettes"); return false; }
    t.insert(m.capturedEnd(), fill(QStringLiteral("    {gObjectEventPal_@NAME@, OBJ_EVENT_PAL_TAG_@UP@},\n")));
    keep(t);

    if (!incgfx) {
        if (!load(QStringLiteral("spritesheet_rules.mk"), t)) return false;
        append(t, fill(QStringLiteral("\n$(OBJEVENTGFXDIR)/people/%1.4bpp: %.4bpp: %.png\n\t$(GFX) $< $@ -mwidth @TW@ -mheight @TH@\n")
                           .arg(low)));
        keep(t);
    }

    // 7) PNG e .pal
    QImage strip(j.fw, j.fh * j.frames.size(), QImage::Format_ARGB32);
    for (int i = 0; i < j.frames.size(); ++i) {
        const QImage fr = j.frames[i].convertToFormat(QImage::Format_ARGB32);
        for (int y = 0; y < j.fh; ++y)
            memcpy(strip.scanLine(i * j.fh + y), fr.constScanLine(y), size_t(j.fw) * sizeof(QRgb));
    }
    QVector<QRgb> pal;
    QByteArray idx;
    owReduce(strip, pal, idx, info);
    QString palTxt = QStringLiteral("JASC-PAL\r\n0100\r\n16\r\n");
    for (QRgb c : pal) palTxt += QStringLiteral("%1 %2 %3\r\n").arg(qRed(c)).arg(qGreen(c)).arg(qBlue(c));
    for (const QString &rel : {pngRel, palRel}) {
        if (QFile::exists(j.dir + QLatin1Char('/') + rel)) return exists(rel);
        OwFile o;
        o.rel = rel;
        o.data = (rel == pngRel) ? owPng4(strip.width(), strip.height(), idx, pal) : palTxt.toUtf8();
        files.append(o);
    }

    // backup dos originais e gravacao; se uma falhar, desfaz as anteriores
    const QString bak = j.dir + QStringLiteral("/.ow_backup/")
                        + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
    auto put = [](const QString &p, const QByteArray &d) {
        QDir().mkpath(QFileInfo(p).absolutePath());
        QSaveFile f(p);
        return f.open(QIODevice::WriteOnly) && f.write(d) == d.size() && f.commit();
    };
    for (const OwFile &o : files)
        if (o.existed && !put(bak + QLatin1Char('/') + o.rel, o.orig)) {
            err = QString::fromUtf8("não consegui criar o backup; nada foi alterado");
            return false;
        }
    for (int i = 0; i < files.size(); ++i) {
        if (put(j.dir + QLatin1Char('/') + files[i].rel, files[i].data)) continue;
        for (int k = 0; k < i; ++k) {
            const QString p = j.dir + QLatin1Char('/') + files[k].rel;
            if (files[k].existed) put(p, files[k].orig);
            else QFile::remove(p);
        }
        err = QString::fromUtf8("falha ao gravar %1; desfiz o que já tinha gravado").arg(files[i].rel);
        return false;
    }
    return true;
}

} // namespace

// ---------------- "Remove": apaga o OW do decomp (port do remove_ow do add_ow_sprite_web.py) ----------------
namespace {

struct OwRmFile { QByteArray orig; QString text; bool crlf = false; bool changed = false; };
struct OwRmWrite { QString rel; QByteArray orig, data; bool del = false; };

// apply=false: so simula (monta o plano e confere se da pra remover); apply=true: grava
bool owRemoveCommit(const QString &dir, const QString &id, bool apply, QString &plan, QString &warn, QString &err) {
    static const QRegularExpression ident(QStringLiteral("^[A-Za-z0-9_]+$"));
    if (!ident.match(id).hasMatch()) { err = QString::fromUtf8("ID inválido"); return false; }
    const auto ML = QRegularExpression::MultilineOption;
    const auto DOT = QRegularExpression::DotMatchesEverythingOption;
    QStringList steps, warns, gfxPaths;

    // le src/ e include/ uma vez; so guarda arquivos que falam de object events
    QHash<QString, OwRmFile> fl;
    const QStringList subs = QStringList() << QStringLiteral("src") << QStringLiteral("include");
    for (const QString &sub : subs) {
        QDirIterator it(dir + QLatin1Char('/') + sub, QStringList() << QStringLiteral("*.h") << QStringLiteral("*.c"),
                        QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString p = it.next();
            QFile f(p);
            if (!f.open(QIODevice::ReadOnly)) continue;
            const QByteArray raw = f.readAll();
            if (!raw.contains("ObjectEvent") && !raw.contains("sPicTable_") && !raw.contains("OBJ_EVENT_")) continue;
            OwRmFile o;
            o.orig = raw;
            o.crlf = raw.contains("\r\n");
            o.text = QString::fromUtf8(raw);
            if (o.crlf) o.text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
            fl.insert(QDir(dir).relativeFilePath(p), o);
        }
    }

    auto filesMatching = [&](const QRegularExpression &re) -> QStringList {
        QStringList r;
        for (auto it = fl.constBegin(); it != fl.constEnd(); ++it)
            if (re.match(it->text).hasMatch()) r << it.key();
        return r;
    };
    // linhas que citam a palavra (fora comentario //; opcionalmente fora 'extern')
    auto countRefs = [&](const QString &w, bool skipExtern, QStringList *where) -> int {
        const QRegularExpression re(QStringLiteral("\\b") + QRegularExpression::escape(w) + QStringLiteral("\\b"));
        int n = 0;
        for (auto it = fl.constBegin(); it != fl.constEnd(); ++it) {
            if (!it->text.contains(w)) continue;
            const QStringList lines = it->text.split(QLatin1Char('\n'));
            for (const QString &ln : lines) {
                if (!ln.contains(w)) continue;
                const QString tr = ln.trimmed();
                if (tr.startsWith(QLatin1String("//"))) continue;
                if (skipExtern && tr.startsWith(QLatin1String("extern"))) continue;
                int k = 0;
                QRegularExpressionMatchIterator mi = re.globalMatch(ln);
                while (mi.hasNext()) { mi.next(); ++k; }
                if (k && where && !where->contains(it.key())) where->append(it.key());
                n += k;
            }
        }
        return n;
    };
    // remove o 1o trecho que casa em qualquer arquivo; blank: tira tambem 1 linha em branco antes
    auto cut = [&](const QRegularExpression &re, QString *removed, bool blank) -> bool {
        for (auto it = fl.begin(); it != fl.end(); ++it) {
            const QRegularExpressionMatch m = re.match(it->text);
            if (!m.hasMatch()) continue;
            if (removed) *removed = m.captured(0);
            int rs = m.capturedStart();
            const int re_ = m.capturedEnd();
            if (blank && rs >= 2 && it->text[rs - 1] == QLatin1Char('\n') && it->text[rs - 2] == QLatin1Char('\n')) --rs;
            it->text.remove(rs, re_ - rs);
            it->changed = true;
            return true;
        }
        return false;
    };
    auto addGfx = [&](const QString &line) {
        const QRegularExpressionMatch q = QRegularExpression(QStringLiteral("\"(graphics/[^\"]+)\"")).match(line);
        if (q.hasMatch()) gfxPaths << q.captured(1);
    };
    // remove a definicao de uma variavel (1 linha) e os 'extern' dela, se ninguem mais a usa
    auto dropVar = [&](const QString &var) {
        QStringList where;
        const int n = countRefs(var, true, &where);
        if (n != 1) {
            warns << (n > 1 ? QString::fromUtf8("%1 é usado em outros lugares: mantido").arg(var)
                            : QString::fromUtf8("não achei a definição de %1 em uma linha: mantido").arg(var));
            return;
        }
        QString removed;
        const QRegularExpression defLine(QStringLiteral("^(?![ \\t]*extern)[^\\n]*\\b") + var
                                         + QStringLiteral("[ \\t]*\\[[ \\t]*\\][^\\n]*=[^\\n]*;[^\\n]*\\n"), ML);
        if (!cut(defLine, &removed, false)) {
            warns << QString::fromUtf8("a definição de %1 não está em uma linha só: mantido").arg(var);
            return;
        }
        addGfx(removed);
        const QRegularExpression ext(QStringLiteral("^[ \\t]*extern[^\\n]*\\b") + var + QStringLiteral("\\b[^\\n]*\\n"), ML);
        while (cut(ext, nullptr, false)) {}
        steps << var;
    };

    // 1) ponteiro: OBJ_EVENT_GFX_ID -> nome da struct
    const QString ptrRel = QStringLiteral("src/data/object_events/object_event_graphics_info_pointers.h");
    if (!fl.contains(ptrRel)) { err = QString::fromUtf8("não achei %1").arg(ptrRel); return false; }
    QString st;
    {
        OwRmFile &pf = fl[ptrRel];
        const QRegularExpression entryRe(QStringLiteral("^[ \\t]*\\[OBJ_EVENT_GFX_") + id
            + QStringLiteral("\\][ \\t]*=[ \\t]*&gObjectEventGraphicsInfo_(\\w+)[ \\t]*,[^\\n]*\\n"), ML);
        const QRegularExpressionMatch em = entryRe.match(pf.text);
        if (!em.hasMatch()) { err = QString::fromUtf8("não achei [OBJ_EVENT_GFX_%1] em %2").arg(id, ptrRel); return false; }
        st = em.captured(1);
        pf.text.remove(em.capturedStart(), em.capturedLength());
        pf.changed = true;
    }
    cut(QRegularExpression(QStringLiteral("^[ \\t]*extern[ \\t]+const[ \\t]+struct[ \\t]+ObjectEventGraphicsInfo[ \\t]+gObjectEventGraphicsInfo_")
                           + st + QStringLiteral("[ \\t]*;[^\\n]*\\n"), ML), nullptr, false);

    // 2) constante: entrada de enum OU "#define OBJ_EVENT_GFX_X <valor>"
    {
        const QRegularExpression idRe(QStringLiteral("^[ \\t]*OBJ_EVENT_GFX_") + id + QStringLiteral("[ \\t]*,[^\\n]*\\n"), ML);
        const QRegularExpression defRe2(QStringLiteral("^[ \\t]*#[ \\t]*define[ \\t]+OBJ_EVENT_GFX_") + id
                                        + QStringLiteral("(?:[ \\t][^\\n]*)?\\n"), ML);
        const QStringList idFiles = filesMatching(idRe);
        const QStringList defFiles = filesMatching(defRe2);
        const int total = idFiles.size() + defFiles.size();
        if (total != 1) {
            err = total == 0
                ? QString::fromUtf8("não achei a constante OBJ_EVENT_GFX_%1 (nem como entrada de enum, nem como #define)").arg(id)
                : QString::fromUtf8("a constante OBJ_EVENT_GFX_%1 está definida mais de uma vez; resolva antes de remover").arg(id);
            return false;
        }
        if (!defFiles.isEmpty()) {
            OwRmFile &cf = fl[defFiles.first()];
            const QRegularExpressionMatch dm = defRe2.match(cf.text);
            cf.text.remove(dm.capturedStart(), dm.capturedLength());
            cf.changed = true;
            warns << QString::fromUtf8("formato #define: só a linha do sprite é apagada; os números dos outros OWs não mudam "
                                       "(fica um buraco na numeração, o que é inofensivo)");
            steps << QString::fromUtf8("OBJ_EVENT_GFX_%1 (linha #define)").arg(id);
        } else {
            OwRmFile &cf = fl[idFiles.first()];
            const QRegularExpressionMatch im = idRe.match(cf.text);
            const QRegularExpression numRe(QStringLiteral("^[ \\t]*NUM_OBJ_EVENT_GFX\\b"), ML);
            const int numPos = cf.text.indexOf(numRe, im.capturedEnd());
            if (numPos < 0) { err = QString::fromUtf8("não achei NUM_OBJ_EVENT_GFX depois dele no enum"); return false; }
            const QString between = cf.text.mid(im.capturedEnd(), numPos - im.capturedEnd());
            const QRegularExpression laterRe(QStringLiteral("^[ \\t]*OBJ_EVENT_GFX_\\w+[ \\t]*,"), ML);
            int later = 0;
            QRegularExpressionMatchIterator li = laterRe.globalMatch(between);
            while (li.hasNext()) { li.next(); ++later; }
            if (later > 0)
                warns << QString::fromUtf8("há %1 OW(s) depois dele no enum: os IDs deles serão renumerados "
                                           "(saves antigos e valores numéricos de graphics id em vars mudam de significado)").arg(later);
            cf.text.remove(im.capturedStart(), im.capturedLength());
            cf.changed = true;
            steps << QString::fromUtf8("OBJ_EVENT_GFX_%1 (entrada do enum)").arg(id);
        }
    }

    // 3) ainda e usado? (src/include ja sem as entradas acima; data/ = mapas e scripts)
    {
        const QString full = QStringLiteral("OBJ_EVENT_GFX_") + id;
        QStringList used;
        countRefs(full, false, &used);
        const QRegularExpression wre(QStringLiteral("\\b") + full + QStringLiteral("\\b"));
        QDirIterator it(dir + QStringLiteral("/data"),
                        QStringList() << QStringLiteral("*.json") << QStringLiteral("*.inc") << QStringLiteral("*.pory")
                                      << QStringLiteral("*.s") << QStringLiteral("*.c") << QStringLiteral("*.h") << QStringLiteral("*.txt"),
                        QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString p = it.next();
            QFile f(p);
            if (!f.open(QIODevice::ReadOnly)) continue;
            const QByteArray raw = f.readAll();
            if (!raw.contains(full.toUtf8())) continue;
            const QStringList lines = QString::fromUtf8(raw).split(QLatin1Char('\n'));
            for (const QString &ln : lines) {
                if (!ln.contains(full)) continue;
                const QString tr = ln.trimmed();
                if (tr.startsWith(QLatin1String("//")) || tr.startsWith(QLatin1Char('@')) || tr.startsWith(QLatin1Char('#'))) continue;
                if (wre.match(ln).hasMatch()) { used << QDir(dir).relativeFilePath(p); break; }
            }
        }
        if (!used.isEmpty()) {
            err = QString::fromUtf8("OBJ_EVENT_GFX_%1 ainda é usado em %2 arquivo(s):\n  %3%4")
                      .arg(id).arg(used.size()).arg(used.mid(0, 12).join(QStringLiteral("\n  ")))
                      .arg(used.size() > 12 ? QString::fromUtf8("\n  ...") : QString());
            return false;
        }
    }

    // 4) struct gObjectEventGraphicsInfo_<st>
    QString images, tag;
    {
        const QRegularExpression defRe(QStringLiteral("const[ \\t]+struct[ \\t]+ObjectEventGraphicsInfo[ \\t]+gObjectEventGraphicsInfo_") + st
                                       + QStringLiteral("[ \\t]*=[ \\t]*\\{.*?\\};[ \\t]*\\n?"), DOT);
        const QStringList defFiles = filesMatching(defRe);
        if (defFiles.size() != 1) {
            err = defFiles.isEmpty() ? QString::fromUtf8("não achei a struct gObjectEventGraphicsInfo_%1 em src/ ou include/").arg(st)
                                     : QString::fromUtf8("a struct gObjectEventGraphicsInfo_%1 está duplicada; resolva antes de remover").arg(st);
            return false;
        }
        QString block;
        cut(defRe, &block, true);
        const QHash<QString, QString> f = parseFields(block);
        images = f.value(QStringLiteral("images"));
        tag = f.value(QStringLiteral("paletteTag"));
        steps << QString::fromUtf8("struct gObjectEventGraphicsInfo_%1 e o ponteiro dela").arg(st);
    }

    // 5) tabela de frames (so se ninguem mais a usa) e suas variaveis gObjectEventPic_*
    QStringList picVars;
    if (!images.isEmpty() && images != QLatin1String("NULL")) {
        const int n = countRefs(images, false, nullptr);
        if (n > 1) {
            warns << QString::fromUtf8("a tabela de frames %1 é usada por outra struct: mantida").arg(images);
        } else {
            const QRegularExpression tabRe(QStringLiteral("(?:static[ \\t]+)?const[ \\t]+struct[ \\t]+SpriteFrameImage[ \\t]+")
                                           + QRegularExpression::escape(images)
                                           + QStringLiteral("[ \\t]*\\[[ \\t]*\\][ \\t]*=[ \\t]*\\{.*?\\};[ \\t]*\\n?"), DOT);
            QString tab;
            if (cut(tabRe, &tab, true)) {
                const QRegularExpression pvRe(QStringLiteral("\\b(gObjectEventPic_\\w+)\\b"));
                QRegularExpressionMatchIterator pi = pvRe.globalMatch(tab);
                while (pi.hasNext()) {
                    const QString v = pi.next().captured(1);
                    if (!picVars.contains(v)) picVars << v;
                }
                steps << QString::fromUtf8("tabela de frames %1").arg(images);
            } else {
                warns << QString::fromUtf8("não achei a definição da tabela de frames %1: mantida").arg(images);
            }
        }
    }
    for (const QString &v : picVars) dropVar(v);

    // 6) paleta: so se nenhuma outra struct usa a tag
    if (!tag.isEmpty() && tag != QLatin1String("OBJ_EVENT_PAL_TAG_NONE") && tag != QLatin1String("TAG_NONE")) {
        const QString esc = QRegularExpression::escape(tag);
        const QRegularExpression entLine(QStringLiteral("^[ \\t]*\\{[ \\t]*\\w+[ \\t]*,[ \\t]*") + esc + QStringLiteral("[ \\t]*\\}"));
        const QRegularExpression tagWord(QStringLiteral("\\b") + esc + QStringLiteral("\\b"));
        int uses = 0;
        for (auto it = fl.constBegin(); it != fl.constEnd(); ++it) {
            if (!it->text.contains(tag)) continue;
            const QStringList lines = it->text.split(QLatin1Char('\n'));
            for (const QString &ln : lines) {
                if (!ln.contains(tag)) continue;
                const QString tr = ln.trimmed();
                if (tr.startsWith(QLatin1String("//")) || tr.startsWith(QLatin1String("#define")) || entLine.match(ln).hasMatch()) continue;
                if (tagWord.match(ln).hasMatch()) ++uses;
            }
        }
        if (uses > 0) {
            warns << QString::fromUtf8("a paleta %1 ainda é usada por %2 referência(s): paleta e #define mantidos").arg(tag).arg(uses);
        } else {
            const QRegularExpression entRe(QStringLiteral("^[ \\t]*\\{[ \\t]*(\\w+)[ \\t]*,[ \\t]*") + esc
                                           + QStringLiteral("[ \\t]*\\}[ \\t]*,?[^\\n]*\\n"), ML);
            QStringList palVars;
            for (auto it = fl.begin(); it != fl.end(); ++it) {
                QRegularExpressionMatch m;
                while ((m = entRe.match(it->text)).hasMatch()) {
                    palVars << m.captured(1);
                    it->text.remove(m.capturedStart(), m.capturedLength());
                    it->changed = true;
                }
            }
            cut(QRegularExpression(QStringLiteral("^#define[ \\t]+") + esc + QStringLiteral("[ \\t]+[^\\n]*\\n"), ML), nullptr, false);
            steps << QString::fromUtf8("paleta %1 (entrada na tabela de paletas e #define)").arg(tag);
            if (palVars.isEmpty()) warns << QString::fromUtf8("não achei a entrada de %1 na tabela de paletas").arg(tag);
            for (const QString &v : palVars) dropVar(v);
        }
    }

    // 7) arquivos de imagem citados pelas linhas removidas (so se nada mais os cita)
    QStringList delFiles;
    for (QString gp : gfxPaths) {
        if (gp.endsWith(QLatin1String(".4bpp")) || gp.endsWith(QLatin1String(".8bpp"))) gp = gp.left(gp.size() - 5) + QStringLiteral(".png");
        else if (gp.endsWith(QLatin1String(".gbapal"))) gp = gp.left(gp.size() - 7) + QStringLiteral(".pal");
        if (!gp.endsWith(QLatin1String(".png")) && !gp.endsWith(QLatin1String(".pal"))) continue;
        if (delFiles.contains(gp) || !QFile::exists(dir + QLatin1Char('/') + gp)) continue;
        const QString stem = gp.left(gp.lastIndexOf(QLatin1Char('.')) + 1);  // com o ponto
        bool still = false;
        for (auto it = fl.constBegin(); it != fl.constEnd() && !still; ++it)
            if (it->text.contains(stem)) still = true;
        if (still) { warns << QString::fromUtf8("%1 ainda é citado em outro lugar: mantido").arg(gp); continue; }
        delFiles << gp;
        steps << QString::fromUtf8("arquivo %1 (vai para o backup)").arg(gp);
    }

    plan = steps.join(QString::fromUtf8("\n  • "));
    plan = QString::fromUtf8("Será removido:\n  • ") + plan;
    warn = warns.join(QString::fromUtf8("\n  • "));
    if (!warn.isEmpty()) warn = QString::fromUtf8("  • ") + warn;
    if (!apply) return true;

    // 8) grava: backup dos originais e escrita; se algo falhar, desfaz
    QVector<OwRmWrite> ws;
    for (auto it = fl.constBegin(); it != fl.constEnd(); ++it) {
        if (!it->changed) continue;
        if (QString::fromUtf8(it->orig).toUtf8() != it->orig) {
            err = QString::fromUtf8("%1 não é UTF-8; nada foi alterado").arg(it.key());
            return false;
        }
        QString t = it->text;
        if (it->crlf) t.replace(QLatin1Char('\n'), QLatin1String("\r\n"));
        OwRmWrite w;
        w.rel = it.key();
        w.orig = it->orig;
        w.data = t.toUtf8();
        ws.append(w);
    }
    for (const QString &gp : delFiles) {
        QFile f(dir + QLatin1Char('/') + gp);
        if (!f.open(QIODevice::ReadOnly)) { err = QString::fromUtf8("não consegui ler %1; nada foi alterado").arg(gp); return false; }
        OwRmWrite w;
        w.rel = gp;
        w.orig = f.readAll();
        w.del = true;
        ws.append(w);
    }
    const QString bak = dir + QStringLiteral("/.ow_backup/")
                        + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")) + QStringLiteral("_remove");
    auto put = [](const QString &p, const QByteArray &d) -> bool {
        QDir().mkpath(QFileInfo(p).absolutePath());
        QSaveFile f(p);
        return f.open(QIODevice::WriteOnly) && f.write(d) == d.size() && f.commit();
    };
    for (const OwRmWrite &w : ws)
        if (!put(bak + QLatin1Char('/') + w.rel, w.orig)) {
            err = QString::fromUtf8("não consegui criar o backup; nada foi alterado");
            return false;
        }
    for (int i = 0; i < ws.size(); ++i) {
        const QString p = dir + QLatin1Char('/') + ws[i].rel;
        const bool ok = ws[i].del ? QFile::remove(p) : put(p, ws[i].data);
        if (ok) continue;
        for (int k = 0; k < i; ++k) put(dir + QLatin1Char('/') + ws[k].rel, ws[k].orig);
        err = QString::fromUtf8("falha ao gravar %1; desfiz o que já tinha gravado").arg(ws[i].rel);
        return false;
    }
    return true;
}

} // namespace

void OwSpritePage::removeSelectedOw() {
    if (projectDir.isEmpty() || currentId.isEmpty()) return;
    const QString id = currentId;
    const QString title = QString::fromUtf8("Remover OW");
    QString plan, warn, err;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const bool ok = owRemoveCommit(projectDir, id, false, plan, warn, err);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        QMessageBox::critical(this, title, QString::fromUtf8("Não é possível remover OBJ_EVENT_GFX_%1:\n\n%2").arg(id, err));
        return;
    }
    QMessageBox box(QMessageBox::Warning, title,
                    QString::fromUtf8("Remover OBJ_EVENT_GFX_%1 do projeto?\n\n"
                                      "Os arquivos alterados vão para .ow_backup/ antes de qualquer mudança.").arg(id),
                    QMessageBox::NoButton, this);
    QString detail = plan;
    if (!warn.isEmpty()) {
        box.setInformativeText(QString::fromUtf8("Atenção:\n") + warn);
        detail += QString::fromUtf8("\n\nAtenção:\n") + warn;
    }
    box.setDetailedText(detail);
    QPushButton *yes = box.addButton(QString::fromUtf8("Remover"), QMessageBox::DestructiveRole);
    QPushButton *no = box.addButton(QString::fromUtf8("Cancelar"), QMessageBox::RejectRole);
    box.setDefaultButton(no);
    box.setEscapeButton(no);
    box.exec();
    if (box.clickedButton() != yes) return;

    QApplication::setOverrideCursor(Qt::WaitCursor);
    const bool done = owRemoveCommit(projectDir, id, true, plan, warn, err);
    QApplication::restoreOverrideCursor();
    if (!done) {
        QMessageBox::critical(this, title, QString::fromUtf8("Falhou: %1").arg(err));
        return;
    }
    scan();
    currentId.clear();
    fillGroups();
    fillIds();
    showEntry(nullptr);
    QMessageBox::information(this, title,
                             QString::fromUtf8("OBJ_EVENT_GFX_%1 removido. Backup em .ow_backup/.\n"
                                               "Para refletir nos mapas: File > Reload Project.").arg(id));
}

// ---------------- "Resize": janela (etapa 4a: so UI, preview e validacao; ainda nao grava) ----------------
void OwSpritePage::openResizeDialog() {
    if (projectDir.isEmpty() || currentId.isEmpty() || !addType || !addTable) return;
    const OwEntry *cur = nullptr;
    const QVector<OwEntry> list = tables.value(currentTable);
    for (const OwEntry &e : list)
        if (e.id == currentId) { cur = &e; break; }

    QDialog dlg(this);
    dlg.setWindowTitle(QString::fromUtf8("Resize OW"));
    dlg.setMinimumWidth(420);
    auto *v = new QVBoxLayout(&dlg);

    auto *title = new QLabel(QString::fromUtf8("Redimensiona o OW selecionado:\n<b>%1</b>").arg(currentId.toHtmlEscaped()));
    title->setTextFormat(Qt::RichText);
    v->addWidget(title);

    v->addWidget(owAddBold(QString::fromUtf8("Novo tipo")));
    auto *tcb = new QComboBox;
    for (int i = 0; i < addType->count(); ++i) tcb->addItem(addType->itemText(i), addType->itemData(i));
    if (cur) {
        const int cw = cur->width.toInt(), ch = cur->height.toInt();
        for (int i = 0; i < qMin(5, tcb->count()); ++i)
            if (kOwAddTypes[i].w == cw && kOwAddTypes[i].h == ch) { tcb->setCurrentIndex(i); break; }
    }
    const int origType = tcb->currentIndex();
    v->addWidget(tcb);

    v->addWidget(owAddBold(QString::fromUtf8("Mover para outra OW table (opcional - deixe como está pra não mover)")));
    auto *tbl = new QComboBox;
    tbl->addItem(QString::fromUtf8("(manter em %1)").arg(currentTable), QString());
    for (int i = 0; i < addTable->count(); ++i)
        if (addTable->itemText(i) != currentTable) tbl->addItem(addTable->itemText(i), addTable->itemText(i));
    v->addWidget(tbl);

    v->addWidget(owAddBold(QString::fromUtf8("Nova imagem (opcional - vertical ou horizontal, detecta automaticamente)")));
    auto *prow = new QHBoxLayout;
    auto *pngBtn = new QPushButton(QString::fromUtf8("Escolher arquivo"));
    auto *pngPath = new QLabel(QString::fromUtf8("Nenhum arquivo escolhido"));
    pngPath->setWordWrap(true);
    prow->addWidget(pngBtn);
    prow->addWidget(pngPath, 1);
    v->addLayout(prow);
    auto *pngInfo = new QLabel;
    pngInfo->setWordWrap(true);
    pngInfo->setStyleSheet(QStringLiteral("color:#888;font-size:11px;"));
    v->addWidget(pngInfo);

    v->addWidget(owAddBold(QString::fromUtf8("Layout da imagem")));
    auto *lay = new QComboBox;
    for (int i = 0; i < addLayout->count(); ++i) lay->addItem(addLayout->itemText(i), addLayout->itemData(i));
    v->addWidget(lay);

    v->addWidget(owAddBold(QString::fromUtf8("Ordem das linhas da grade (cima p/ baixo)")));
    auto *ord = new QComboBox;
    for (int i = 0; i < addOrder->count(); ++i) ord->addItem(addOrder->itemText(i), addOrder->itemData(i));
    v->addWidget(ord);
    auto *hint = new QLabel(QString::fromUtf8("Colunas = parado, andando 1, andando 2. O jogo só usa a linha Esquerda; a Direita é gerada espelhando."));
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("color:#888;font-size:10px;"));
    v->addWidget(hint);

    auto *pv = new QFrame;
    pv->setObjectName(QStringLiteral("owRsPv"));
    pv->setStyleSheet(QStringLiteral("QFrame#owRsPv { border: 1px dashed #888; }"));
    auto *pvl = new QVBoxLayout(pv);
    auto *pvText = new QLabel;
    pvText->setTextFormat(Qt::RichText);
    pvText->setWordWrap(true);
    auto *pvPix = new QLabel;
    pvPix->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    pvl->addWidget(pvText);
    pvl->addWidget(pvPix);
    v->addWidget(pv);

    auto *apply = new QPushButton(QString::fromUtf8("Aplicar Resize"));
    v->addWidget(apply);

    QImage img;
    QString pngFile, lastDir = addLastDir;

    auto update = [&]() {
        pvPix->clear();
        if (img.isNull()) {
            pngInfo->clear();
            pvText->setText(QString::fromUtf8("<i>selecione uma imagem para ver o preview (opcional)</i>"));
            return;
        }
        const int ti = qBound(0, tcb->currentIndex(), 4);
        const int fw = kOwAddTypes[ti].w, fh = kOwAddTypes[ti].h;
        pngInfo->setText(QString::fromUtf8("Imagem selecionada: %1x%2px.").arg(img.width()).arg(img.height()));
        QVector<QImage> fr;
        QString summary, err;
        const QImage tr = owAddMakeTransparent(img);
        if (!owAddNormalize(tr, fw, fh, lay->currentData().toString(), ord->currentData().toString(), fr, summary, err)) {
            pvText->setText(QStringLiteral("<span style=\"%1\">%2</span>").arg(QString::fromLatin1(kOwBad), err.toHtmlEscaped()));
            return;
        }
        QString txt = summary.toHtmlEscaped();
        if (fr.size() != 9)
            txt += QString::fromUtf8("<br><span style=\"color:#c98a1b;\">[info] NPCs que andam usam 9 frames; esta imagem gera %1.</span>").arg(fr.size());
        pvText->setText(txt);
        const int z = (fw <= 32) ? 2 : 1;
        const int cellW = fw * z + 6, cellH = fh * z + 6;
        const int cols = qMax(1, 340 / cellW);
        const int rows = (fr.size() + cols - 1) / cols;
        QImage pic(cols * cellW, rows * cellH, QImage::Format_ARGB32);
        pic.fill(Qt::transparent);
        QPainter p(&pic);
        for (int i = 0; i < fr.size(); ++i) {
            const int cx = (i % cols) * cellW + 3, cy = (i / cols) * cellH + 3;
            p.fillRect(cx, cy, fw * z, fh * z, QColor(0x99, 0x99, 0x99));
            p.drawImage(QRect(cx, cy, fw * z, fh * z), fr.at(i));
        }
        p.end();
        pvPix->setPixmap(QPixmap::fromImage(pic));
    };

    auto autoType = [&]() {
        if (img.isNull() || lay->currentData().toString() == QLatin1String("none")) return;
        const int ti = owAddDetectGridType(img);
        if (ti >= 0 && tcb->currentIndex() != ti) tcb->setCurrentIndex(ti);
    };

    connect(pngBtn, &QPushButton::clicked, &dlg, [&]() {
        const QString p = QFileDialog::getOpenFileName(&dlg, QString::fromUtf8("Escolher imagem do sprite"), lastDir,
                                                       QString::fromUtf8("Imagens (*.png *.webp);;Todos os arquivos (*)"));
        if (p.isEmpty()) return;
        lastDir = QFileInfo(p).absolutePath();
        QImage im(p);
        if (im.isNull()) {
            img = QImage();
            pngFile.clear();
            pngPath->setText(QString::fromUtf8("Nenhum arquivo escolhido"));
            update();
            pngInfo->setText(QString::fromUtf8("⚠ não consegui ler essa imagem."));
            return;
        }
        img = im;
        pngFile = p;
        pngPath->setText(QFileInfo(p).fileName());
        autoType();
        update();
    });
    connect(tcb, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { update(); });
    connect(lay, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { autoType(); update(); });
    connect(ord, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { update(); });
    connect(apply, &QPushButton::clicked, &dlg, [&]() {
        QStringList ch;
        if (tcb->currentIndex() != origType) ch << QString::fromUtf8("tipo: %1").arg(tcb->currentText());
        if (!tbl->currentData().toString().isEmpty()) ch << QString::fromUtf8("mover para a tabela: %1").arg(tbl->currentData().toString());
        if (!img.isNull()) ch << QString::fromUtf8("nova imagem: %1").arg(QFileInfo(pngFile).fileName());
        if (ch.isEmpty()) {
            QMessageBox::information(&dlg, QString::fromUtf8("Resize OW"), QString::fromUtf8("Nada a alterar."));
            return;
        }
        QMessageBox::information(&dlg, QString::fromUtf8("Resize OW"),
                                 QString::fromUtf8("Alterações pedidas em OBJ_EVENT_GFX_%1:\n  • %2\n\n"
                                                   "A gravação ainda não está ligada (próxima etapa). Nada foi alterado.")
                                     .arg(currentId, ch.join(QString::fromUtf8("\n  • "))));
    });
    update();
    dlg.exec();
    addLastDir = lastDir;
}

void OwSpritePage::validateAddForm() {
    auto fail = [this](const QString &m) {
        addMsg->setStyleSheet(QString::fromLatin1(kOwBad));
        addMsg->setText(QString::fromUtf8("✕ ") + m);
    };
    if (projectDir.isEmpty()) { fail(QString::fromUtf8("nenhum projeto carregado.")); return; }
    QString name;
    bool changed = false;
    const QString prob = addNameProblem(addName->text(), &name, &changed);
    if (!prob.isEmpty()) { fail(QString::fromUtf8("nome inválido: ") + prob); return; }
    if (addTable->currentText().isEmpty()) { fail(QString::fromUtf8("escolha a tabela de anim.")); return; }
    if (addImg.isNull()) { fail(QString::fromUtf8("escolha uma imagem.")); return; }
    ensureOamChecked();
    const int ti = qBound(0, addType->currentIndex(), 4);
    const int fw = kOwAddTypes[ti].w, fh = kOwAddTypes[ti].h;
    if (!addOamOk[ti]) {
        fail(QString::fromUtf8("o tipo %1 (%2x%3) não tem gObjectEventBaseOam_%2x%3 / sOamTables_%2x%3 definidos no fork - o código gerado não compilaria. Defina esses dois antes.")
                 .arg(ti + 1).arg(fw).arg(fh));
        return;
    }
    QVector<QImage> fr;
    QString summary, err;
    if (!owAddNormalize(addImg, fw, fh, addLayout->currentData().toString(), addOrder->currentData().toString(), fr, summary, err)) {
        fail(err);
        return;
    }
    OwAddJob job;
    job.dir = projectDir;
    job.name = name;
    job.upper = owAddUpper(name);
    job.table = addTable->currentText();
    job.palSlot = addPalSlot->currentText();
    job.reflect = addReflect->text().trimmed();
    if (job.reflect.isEmpty()) job.reflect = QStringLiteral("OBJ_EVENT_PAL_TAG_NONE");
    job.frames = fr;
    job.fw = fw;
    job.fh = fh;
    QString info;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const bool ok = owAddCommit(job, info, err);
    QApplication::restoreOverrideCursor();
    if (!ok) { fail(err); return; }

    // atualiza a lista sem reabrir o editor
    scan();
    currentTable = job.table;
    currentId = job.upper;
    fillGroups();
    fillIds();
    const auto added = tables.constFind(currentTable);
    if (added != tables.constEnd())
        for (const OwEntry &e : added.value())
            if (e.id == currentId) showEntry(&e);
    addName->clear();
    addMsg->setStyleSheet(QString::fromLatin1(kOwOk));
    addMsg->setText(QString::fromUtf8("✓ OBJ_EVENT_GFX_%1 gravado · %2 frame(s) · %3. Backup em .ow_backup/. "
                                      "Para usar nos mapas: File > Reload Project.")
                        .arg(job.upper).arg(fr.size()).arg(info));
}
