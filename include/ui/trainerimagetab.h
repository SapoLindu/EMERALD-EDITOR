#pragma once
// Aba Imagens: importa um sprite de frente 64x64 (sem Q_OBJECT: nao precisa mexer no .pro)
#include <QtWidgets>
#include <functional>

namespace TrainerImport {

struct Sprite {
    QStringList errors, warnings;
    QVector<int> pixels;   // 64x64 indices
    QVector<QRgb> palette; // sempre 16 cores
    bool ok() const { return errors.isEmpty() && pixels.size() == 64 * 64; }
};

inline quint32 be32(const QByteArray &d, int at) {
    quint32 v = 0;
    for (int i = 0; i < 4; i++) v = (v << 8) | uchar(d.at(at + i));
    return v;
}

inline Sprite readSprite(const QString &path) {
    Sprite s;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        s.errors << QString::fromUtf8("Não consegui abrir o arquivo.");
        return s;
    }
    const QByteArray d = f.readAll();
    if (d.size() < 33 || !d.startsWith(QByteArray("\x89PNG\r\n\x1a\n", 8)) || d.mid(12, 4) != "IHDR") {
        s.errors << QString::fromUtf8("O arquivo não é um PNG válido.");
        return s;
    }
    const quint32 w = be32(d, 16), h = be32(d, 20);
    const int type = uchar(d.at(25));
    int colors = 0;
    QByteArray trns;
    for (int at = 8; at + 12 <= d.size();) {
        const quint32 len = be32(d, at);
        if (len > quint32(d.size() - at - 12)) break;
        const QByteArray tag = d.mid(at + 4, 4);
        if (tag == "PLTE") colors = len / 3;
        if (tag == "tRNS") trns = d.mid(at + 8, len);
        at += 12 + len;
    }
    if (w != 64 || h != 64)
        s.errors << QString::fromUtf8("Tamanho errado: %1x%2. Precisa ser 64x64.").arg(w).arg(h);
    if (type != 3) {
        s.errors << QString::fromUtf8("Imagem não indexada. Converta para o modo indexado com até 16 cores.");
        if (w <= 512 && h <= 512) {
            const QImage rgb = QImage::fromData(d, "PNG").convertToFormat(QImage::Format_ARGB32);
            QSet<QRgb> used;
            for (int y = 0; y < rgb.height(); y++)
                for (int x = 0; x < rgb.width(); x++) used.insert(rgb.pixel(x, y));
            if (used.size() > 16) s.errors << QString::fromUtf8("Mais de 16 cores: a imagem usa %1.").arg(used.size());
        }
        return s;
    }
    if (w != 64 || h != 64) {
        if (colors > 16) s.errors << QString::fromUtf8("Paleta com %1 cores (máximo 16).").arg(colors);
        return s;
    }
    const QImage img = QImage::fromData(d, "PNG");
    if (img.isNull() || img.colorCount() == 0) {
        s.errors << QString::fromUtf8("PNG corrompido: não consegui ler os pixels.");
        return s;
    }
    QSet<int> used;
    int highest = 0;
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            const int i = img.pixelIndex(x, y);
            s.pixels << i;
            used.insert(i);
            highest = qMax(highest, i);
        }
    }
    if (highest > 15) {
        s.errors << QString::fromUtf8("Mais de 16 cores: há pixels na posição %1 da paleta (só valem 0 a 15).").arg(highest);
        s.pixels.clear();
        return s;
    }
    if (colors > 16)
        s.warnings << QString::fromUtf8("A paleta tinha %1 posições; só as 16 primeiras são usadas e gravadas.").arg(colors);
    const QVector<QRgb> table = img.colorTable();
    for (int i = 0; i < 16; i++) s.palette << (i < table.size() ? (table.at(i) | 0xff000000u) : qRgb(0, 0, 0));
    if (!used.contains(0))
        s.warnings << QString::fromUtf8("Nenhum pixel usa a cor 0 da paleta: o sprite vai aparecer sem fundo transparente.");
    else if (s.pixels.first() != 0)
        s.warnings << QString::fromUtf8("O canto superior esquerdo não é a cor 0: confira no preview se o fundo está transparente.");
    for (int i = 1; i < qMin(trns.size(), 16); i++) {
        if (uchar(trns.at(i)) == 0 && used.contains(i))
            s.warnings << QString::fromUtf8("O PNG marca a cor %1 como transparente, mas no jogo só a cor 0 é.").arg(i);
    }
    return s;
}

// Preview com ladrilho atras da cor 0
inline QPixmap preview(const Sprite &s, int scale) {
    QPixmap pm(64 * scale, 64 * scale);
    QPainter p(&pm);
    for (int y = 0; y < pm.height(); y += 8)
        for (int x = 0; x < pm.width(); x += 8)
            p.fillRect(x, y, 8, 8, ((x + y) / 8) % 2 ? QColor(150, 150, 150) : QColor(210, 210, 210));
    for (int i = 0; i < s.pixels.size(); i++) {
        if (s.pixels.at(i) != 0)
            p.fillRect((i % 64) * scale, (i / 64) * scale, scale, scale, QColor(s.palette.at(s.pixels.at(i))));
    }
    return pm;
}

inline QByteArray chunk(const char *tag, const QByteArray &data) {
    auto be = [](quint32 v) {
        QByteArray b;
        for (int i = 24; i >= 0; i -= 8) b.append(char((v >> i) & 0xff));
        return b;
    };
    const QByteArray body = QByteArray(tag, 4) + data;
    quint32 crc = 0xffffffffu;
    for (char ch : body) {
        crc ^= uchar(ch);
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return be(data.size()) + body + be(crc ^ 0xffffffffu);
}

// PNG indexado de 4 bits com 16 cores, como os sprites do jogo
inline QByteArray toPng(const Sprite &s) {
    QByteArray ihdr("\0\0\0\x40\0\0\0\x40\x04\x03\0\0\0", 13), plte, raw;
    for (QRgb c : s.palette) plte.append(char(qRed(c))).append(char(qGreen(c))).append(char(qBlue(c)));
    for (int y = 0; y < 64; y++) {
        raw.append(char(0));
        for (int x = 0; x < 64; x += 2)
            raw.append(char((s.pixels.at(y * 64 + x) << 4) | s.pixels.at(y * 64 + x + 1)));
    }
    return QByteArray("\x89PNG\r\n\x1a\n", 8) + chunk("IHDR", ihdr) + chunk("PLTE", plte)
           + chunk("IDAT", qCompress(raw, 9).mid(4)) + chunk("IEND", QByteArray());
}

inline QString nameError(const QString &name) {
    static const QRegularExpression snake(QStringLiteral("^[a-z][a-z0-9]*(_[a-z0-9]+)*$"));
    if (name.isEmpty()) return QString::fromUtf8("Digite um nome para o sprite.");
    if (!snake.match(name).hasMatch())
        return QString::fromUtf8("O nome \"%1\" não está em snake_case. Use letras minúsculas, números e _ "
                                 "(ex: rival_novo).").arg(name);
    if (name == QLatin1String("none") || name == QLatin1String("count"))
        return QString::fromUtf8("\"%1\" é um nome reservado.").arg(name);
    if (name.size() > 48) return QString::fromUtf8("Nome grande demais (máximo 48).");
    return QString();
}

inline QString pascal(const QString &name) {
    QString out;
    for (QString part : name.split(QLatin1Char('_'))) {
        if (part.isEmpty()) continue;
        part[0] = part.at(0).toUpper();
        out += part;
    }
    return out;
}

inline bool writeBytes(const QString &path, const QByteArray &data) {
    if (QFile::exists(path)) {
        QFile::remove(path + QStringLiteral(".bak"));
        if (!QFile::copy(path, path + QStringLiteral(".bak"))) return false;
    }
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit();
}

// Confere tudo antes de gravar. Devolve false sem alterar nada se houver erro.
inline bool importSprite(const QString &project, const Sprite &s, const QString &name, bool overwrite,
                         QStringList *errors, QStringList *log) {
    if (!s.ok()) {
        *errors << QString::fromUtf8("Nenhuma imagem válida selecionada.");
        return false;
    }
    const QString bad = nameError(name);
    if (!bad.isEmpty()) {
        *errors << bad;
        return false;
    }
    const QString constPath = project + QStringLiteral("/include/constants/trainers.h");
    const QString gfxPath = project + QStringLiteral("/src/data/graphics/trainers.h");
    const QString pngRel = QStringLiteral("graphics/trainers/front_pics/") + name + QStringLiteral(".png");
    const QString pngPath = project + QLatin1Char('/') + pngRel;
    auto read = [errors](const QString &path, QString *out) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            *errors << QString::fromUtf8("Não consegui abrir ") + path;
            return false;
        }
        *out = QString::fromUtf8(f.readAll());
        return true;
    };
    QString consts, gfx;
    if (!read(constPath, &consts) || !read(gfxPath, &gfx)) return false;

    const QString id = QStringLiteral("TRAINER_PIC_") + name.toUpper();
    const QString pic = QStringLiteral("gTrainerFrontPic_") + pascal(name);
    const QString pal = QStringLiteral("gTrainerPalette_") + pascal(name);
    auto has = [](const QString &text, const QString &pattern) {
        return QRegularExpression(pattern, QRegularExpression::MultilineOption).match(text).hasMatch();
    };
    const bool hasConst = has(consts, QStringLiteral("^\\s*%1\\s*(=[^,\\n]*)?,").arg(id));
    const bool hasEntry = has(gfx, QStringLiteral("\\[\\s*%1\\s*\\]\\s*=").arg(id));
    const bool hasPic = has(gfx, QStringLiteral("\\b%1\\s*\\[").arg(pic));
    const bool hasPal = has(gfx, QStringLiteral("\\b%1\\s*\\[").arg(pal));
    const bool hasFile = QFile::exists(pngPath);
    if (!overwrite && (hasConst || hasEntry || hasPic || hasPal || hasFile)) {
        *errors << QString::fromUtf8("Já existe um sprite registrado com o nome \"%1\". Troque o nome ou marque "
                                     "\"Sobrescrever se existir\".").arg(name);
        return false;
    }

    const QString nlC = consts.contains(QLatin1String("\r\n")) ? QStringLiteral("\r\n") : QStringLiteral("\n");
    const QString nlG = gfx.contains(QLatin1String("\r\n")) ? QStringLiteral("\r\n") : QStringLiteral("\n");
    QString newConsts = consts, newGfx = gfx;
    if (!hasConst) {
        static const QRegularExpression countRx(QStringLiteral("^[ \\t]*TRAINER_PIC_COUNT\\b"),
                                                QRegularExpression::MultilineOption);
        const QRegularExpressionMatch m = countRx.match(newConsts);
        if (!m.hasMatch()) {
            *errors << QString::fromUtf8("Não achei TRAINER_PIC_COUNT em include/constants/trainers.h.");
            return false;
        }
        newConsts.insert(m.capturedStart(), QStringLiteral("    ") + id + QLatin1Char(',') + nlC);
    }
    static const QRegularExpression tableRx(
        QStringLiteral("^const\\s+struct\\s+TrainerPicInfo\\s+gTrainerPicInfo\\b"), QRegularExpression::MultilineOption);
    const QRegularExpressionMatch table = tableRx.match(newGfx);
    if (!table.hasMatch()) {
        *errors << QString::fromUtf8("Não achei gTrainerPicInfo em src/data/graphics/trainers.h.");
        return false;
    }
    if (!hasEntry) {
        static const QRegularExpression endRx(QStringLiteral("^\\};"), QRegularExpression::MultilineOption);
        const QRegularExpressionMatch end = endRx.match(newGfx, table.capturedEnd());
        if (!end.hasMatch()) {
            *errors << QString::fromUtf8("Não achei o fim de gTrainerPicInfo.");
            return false;
        }
        const QStringList entry = {QStringLiteral("    [%1] =").arg(id), QStringLiteral("    {"),
                                   QStringLiteral("        .frontPic = TRAINER_FRONT_PIC(%1, %2),").arg(pic, pal),
                                   QStringLiteral("    },")};
        newGfx.insert(end.capturedStart(), entry.join(nlG) + nlG);
    }
    QString decl;
    if (!hasPic) decl += QStringLiteral("const u32 %1[] = INCGFX_U32(\"%2\", \".4bpp.smol\");").arg(pic, pngRel) + nlG;
    if (!hasPal) decl += QStringLiteral("const u16 %1[] = INCGFX_U16(\"%2\", \".gbapal\");").arg(pal, pngRel) + nlG;
    if (!decl.isEmpty()) newGfx.insert(table.capturedStart(), decl + nlG);

    // quando ja registrado, o jogo pode estar usando outro desenho para este nome
    if (hasEntry) {
        const QRegularExpression useRx(
            QStringLiteral("\\[\\s*%1\\s*\\]\\s*=\\s*\\{[^;]*?TRAINER_FRONT_PIC\\(\\s*(\\w+)").arg(id));
        const QRegularExpressionMatch u = useRx.match(gfx);
        if (u.hasMatch() && u.captured(1) != pic)
            *log << QString::fromUtf8("Atenção: %1 desenha %2, não %3. O arquivo foi gravado, mas o jogo continua "
                                      "mostrando o outro.").arg(id, u.captured(1), pic);
    }

    if (!writeBytes(pngPath, toPng(s))) {
        *errors << QString::fromUtf8("Não consegui gravar ") + pngRel;
        return false;
    }
    if (newConsts != consts && !writeBytes(constPath, newConsts.toUtf8())) {
        *errors << QString::fromUtf8("O PNG foi gravado, mas não consegui gravar include/constants/trainers.h.");
        return false;
    }
    if (newGfx != gfx && !writeBytes(gfxPath, newGfx.toUtf8())) {
        *errors << QString::fromUtf8("Não consegui gravar src/data/graphics/trainers.h (confira os .bak).");
        return false;
    }
    log->prepend(QString::fromUtf8("%1 importado: %2%3").arg(id, pngRel,
                 newConsts != consts || newGfx != gfx ? QString::fromUtf8(" e registrado no código.")
                                                      : QString::fromUtf8(" (já estava registrado).")));
    return true;
}

} // namespace TrainerImport

class TrainerImageTab : public QWidget {
public:
    std::function<QString()> projectDirFn;
    std::function<QString()> trainerFn;                 // id do trainer selecionado
    std::function<void(const QString &, bool)> doneFn;  // (nome, usar no trainer)

    TrainerImageTab() {
        auto *root = new QVBoxLayout(this);
        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        auto *w = new QWidget;
        auto *v = new QVBoxLayout(w);
        v->addWidget(wrap(QString::fromUtf8("Importa um sprite de frente de trainer: PNG 64x64, indexado, até 16 cores. "
                                            "A cor 0 da paleta fica transparente.")));
        auto *choose = new QPushButton(QString::fromUtf8("Escolher imagem…"));
        v->addWidget(choose, 0, Qt::AlignLeft);
        fileLabel = wrap(QStringLiteral("Nenhuma imagem selecionada."));
        v->addWidget(fileLabel);
        checkBox_ = wrap();
        v->addWidget(checkBox_);
        previewLabel = new QLabel;
        v->addWidget(previewLabel, 0, Qt::AlignLeft);
        v->addWidget(wrap(QStringLiteral("<b>Nome</b>")));
        nameEdit = new QLineEdit;
        nameEdit->setMaximumWidth(320);
        v->addWidget(nameEdit);
        useCheck = new QCheckBox(QStringLiteral("Usar no trainer selecionado"));
        useCheck->setChecked(true);
        useCheck->setMinimumWidth(1);
        v->addWidget(useCheck);
        overCheck = new QCheckBox(QStringLiteral("Sobrescrever se existir"));
        overCheck->setMinimumWidth(1);
        v->addWidget(overCheck);
        auto *import = new QPushButton(QStringLiteral("Importar"));
        import->setStyleSheet(QStringLiteral("QPushButton{background:#2e8b57;color:white;font-weight:bold;"
                                             "padding:6px 18px;border-radius:3px;}"
                                             "QPushButton:hover{background:#37a366;}"));
        v->addWidget(import, 0, Qt::AlignLeft);
        resultBox = wrap();
        v->addWidget(resultBox);
        v->addStretch();
        scroll->setWidget(w);
        root->addWidget(scroll);
        show_(checkBox_, QStringList(), QString());
        show_(resultBox, QStringList(), QString());

        connect(choose, &QPushButton::clicked, this, [this]() {
            const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Escolher sprite"), lastDir,
                                                              QStringLiteral("Imagem PNG (*.png *.PNG)"));
            if (!path.isEmpty()) loadFile(path);
        });
        connect(import, &QPushButton::clicked, this, [this]() { doImport(); });
        connect(nameEdit, &QLineEdit::textEdited, this, [this]() { show_(resultBox, QStringList(), QString()); });
    }

    void refresh() {
        const QString dir = projectDirFn();
        if (dir != project) {
            project = dir;
            sprite = TrainerImport::Sprite();
            fileLabel->setText(QStringLiteral("Nenhuma imagem selecionada."));
            previewLabel->clear();
            nameEdit->clear();
            show_(checkBox_, QStringList(), QString());
            show_(resultBox, QStringList(), QString());
        }
        const QString id = trainerFn();
        useCheck->setEnabled(!id.isEmpty());
        useCheck->setText(QStringLiteral("Usar no trainer selecionado"));
        useCheck->setToolTip(id);
    }

    void loadFile(const QString &path) {
        const QFileInfo fi(path);
        lastDir = fi.absolutePath();
        sprite = TrainerImport::readSprite(path);
        fileLabel->setText(fi.fileName());
        nameEdit->setText(fi.completeBaseName());
        show_(resultBox, QStringList(), QString());
        if (!sprite.ok()) {
            previewLabel->clear();
            show_(checkBox_, sprite.errors, QStringLiteral("#d9534f"));
            return;
        }
        previewLabel->setPixmap(TrainerImport::preview(sprite, 3));
        if (sprite.warnings.isEmpty())
            show_(checkBox_, {QString::fromUtf8("Imagem OK. Ainda não foi salva: confira o nome e clique em Importar.")},
                  QStringLiteral("#2e8b57"));
        else
            show_(checkBox_, sprite.warnings, QStringLiteral("#d39e00"));
    }

    void doImport() {
        QStringList errors, log;
        const QString name = nameEdit->text().trimmed();
        if (!TrainerImport::importSprite(project, sprite, name, overCheck->isChecked(), &errors, &log)) {
            show_(resultBox, errors, QStringLiteral("#d9534f"));
            return;
        }
        const bool use = useCheck->isEnabled() && useCheck->isChecked();
        if (doneFn) doneFn(name, use);
        if (use)
            log << QString::fromUtf8("Pic de %1 trocado na memória (salvar o .party vem na etapa B).").arg(trainerFn());
        log << QString::fromUtf8("Rode o make no projeto para o jogo usar o sprite.");
        show_(resultBox, log, QStringLiteral("#2e8b57"));
    }

private:
    static QLabel *wrap(const QString &t = QString()) {
        auto *l = new QLabel(t);
        l->setWordWrap(true);
        l->setMinimumWidth(1);
        return l;
    }

    static void show_(QLabel *box, const QStringList &raw, const QString &color) {
        QStringList lines;
        for (const QString &l : raw) lines << l.toHtmlEscaped();
        box->setTextFormat(Qt::RichText);
        box->setVisible(!lines.isEmpty());
        box->setText(lines.isEmpty() ? QString() : QString::fromUtf8("• ") + lines.join(QString::fromUtf8("<br>• ")));
        box->setStyleSheet(lines.isEmpty() ? QString()
                                           : QStringLiteral("QLabel{border:2px solid %1;border-radius:4px;padding:6px;}").arg(color));
    }

    TrainerImport::Sprite sprite;
    QString project, lastDir = QDir::homePath();
    QLabel *fileLabel = nullptr, *checkBox_ = nullptr, *previewLabel = nullptr, *resultBox = nullptr;
    QLineEdit *nameEdit = nullptr;
    QCheckBox *useCheck = nullptr, *overCheck = nullptr;
};
