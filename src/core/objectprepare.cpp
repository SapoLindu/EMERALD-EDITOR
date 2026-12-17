#include "objectprepare.h"
#include "maplayout.h"
#include "tileset.h"
#include "metatile.h"
#include "project.h"
#include "config.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>
#include <QSaveFile>
#include <QSet>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace {

QString modeFilePath(const Layout *layout) {
    if (!layout || !layout->tileset_primary) return QString();
    const Tileset *dirTileset = (layout->tileset_secondary && !layout->tileset_secondary->metatiles_path.isEmpty())
                                ? layout->tileset_secondary : layout->tileset_primary;
    QString safe = layout->tileset_primary->name;
    for (QChar &c : safe) if (!c.isLetterOrNumber() && c != '_') c = '_';
    return QFileInfo(dirTileset->metatiles_path).absolutePath() + "/objects_" + safe + "_modo.json";
}

bool readIds(const QString &path, QSet<int> *out) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray d = f.readAll();
    for (int i = 0; i + 1 < d.size(); i += 2)
        out->insert(Block(static_cast<uint16_t>((d[i] & 0xff) | ((d[i + 1] & 0xff) << 8))).metatileId());
    return true;
}

void idsOf(const Blockdata &bd, QSet<int> *out) {
    for (const Block &b : bd) out->insert(b.metatileId());
}

QString fieldmapPath(Project *project) {
    return QString("%1/%2").arg(project->root, projectConfig.getFilePath(ProjectFilePath::constants_fieldmap));
}

QRegularExpression defineRegex(const QString &name, bool capture) {
    const QString num = "(?:0[xX][0-9a-fA-F]+|\\d+)";
    const QString head = QString("^([ \\t]*#define[ \\t]+%1[ \\t]+)\\(?[ \\t]*").arg(QRegularExpression::escape(name));
    return QRegularExpression(capture ? head + "(" + num + ")" : head + num + "[ \\t]*\\)?",
                              QRegularExpression::MultilineOption);
}

bool backupFile(const QString &src, const QString &dir, const QString &name, QString *err) {
    if (!QDir().mkpath(dir)) { *err = QObject::tr("nao criou a pasta de backup %1").arg(dir); return false; }
    if (!QFile::copy(src, dir + "/" + name)) { *err = QObject::tr("falha no backup de '%1'").arg(src); return false; }
    return true;
}

} // namespace

QString ObjectPrepare::modeName(Mode m) {
    switch (m) {
    case FreeSlots: return QObject::tr("espacos livres");
    case Clean: return QObject::tr("tilemap limpo");
    default: return QObject::tr("so no fim");
    }
}

bool ObjectPrepare::hasModeFile(const Layout *layout) {
    const QString p = modeFilePath(layout);
    return !p.isEmpty() && QFile::exists(p);
}

ObjectPrepare::Mode ObjectPrepare::readMode(const Layout *layout) {
    const QString p = modeFilePath(layout);
    QFile f(p);
    if (p.isEmpty() || !f.open(QIODevice::ReadOnly)) return AppendOnly;
    const int m = QJsonDocument::fromJson(f.readAll()).object().value("mode").toInt(0);
    return (m == FreeSlots || m == Clean) ? Mode(m) : AppendOnly;
}

bool ObjectPrepare::writeMode(const Layout *layout, Mode mode, QString *error) {
    const QString p = modeFilePath(layout);
    if (p.isEmpty()) { if (error) *error = QObject::tr("sem tileset carregado"); return false; }
    QSaveFile f(p);
    if (!f.open(QIODevice::WriteOnly)) { if (error) *error = f.errorString(); return false; }
    QJsonObject o; o["mode"] = int(mode);
    f.write(QJsonDocument(o).toJson());
    if (!f.commit()) { if (error) *error = f.errorString(); return false; }
    return true;
}

QString FreeScan::text() const {
    if (cancelled) return QObject::tr("Varredura cancelada.");
    if (!valid) return QObject::tr("Varredura falhou: %1").arg(error);
    QString s;
    s += QObject::tr("Mapas (layouts) no projeto: %1\n").arg(layoutsTotal);
    s += QObject::tr("  usam o tileset primario: %1\n  usam o tileset secundario: %2\n\n").arg(layoutsUsingPrimary).arg(layoutsUsingSecondary);
    s += QObject::tr("Primario:   %1 metatiles, %2 livres (%3 protegidos por label METATILE_xxx)\n")
            .arg(primaryCount).arg(freePrimary.size()).arg(labeledPrimary);
    s += QObject::tr("Secundario: %1 metatiles, %2 livres (%3 protegidos por label METATILE_xxx)\n")
            .arg(secondaryCount).arg(freeSecondary.size()).arg(labeledSecondary);
    s += QObject::tr("\nO id 0 do primario nunca e tratado como livre.\n"
                     "ATENCAO: a varredura so enxerga map.bin e borda dos mapas e os labels METATILE_xxx. Ids usados direto por numero "
                     "em scripts/C do jogo nao sao detectados.\n");
    return s;
}

FreeScan ObjectPrepare::scan(Project *project, const Layout *layout, Mode mode,
                             const std::function<bool(int, int)> &progress) {
    FreeScan r;
    if (!project || !layout || !layout->tileset_primary || !layout->tileset_secondary) {
        r.error = QObject::tr("sem mapa/tilesets carregados."); return r;
    }
    Tileset *primary = layout->tileset_primary;
    Tileset *secondary = layout->tileset_secondary;
    const int numPrimaryMeta = Project::getNumMetatilesPrimary();
    QSet<int> usedP, usedS;
    const QStringList ids = project->layoutIdsOrdered();
    r.layoutsTotal = ids.size();

    auto collect = [&](const QSet<int> &set, bool usesP, bool usesS) {
        for (int id : set) {
            if (id < numPrimaryMeta) { if (usesP) usedP.insert(id); }
            else if (usesS) usedS.insert(id);
        }
    };

    if (mode == Clean) {
        // Tilemap limpo: so o mapa atual precisa ser preservado.
        QSet<int> cur; idsOf(layout->blockdata, &cur); idsOf(layout->border, &cur);
        collect(cur, true, true);
        r.layoutsUsingPrimary = r.layoutsUsingSecondary = 1;
    } else {
        int i = 0;
        for (const QString &id : ids) {
            if (progress && !progress(i, ids.size())) { r.cancelled = true; return r; }
            i++;
            const Layout *l = project->getLayout(id);
            if (!l) continue;
            const bool usesP = l->tileset_primary_label == layout->tileset_primary_label;
            const bool usesS = l->tileset_secondary_label == layout->tileset_secondary_label;
            if (usesP) r.layoutsUsingPrimary++;
            if (usesS) r.layoutsUsingSecondary++;
            if (!usesP && !usesS) continue;
            QSet<int> set;
            if (l->id == layout->id) {
                idsOf(layout->blockdata, &set); idsOf(layout->border, &set);   // versao em memoria
            } else {
                const int expected = l->width * l->height;
                if (l->blockdata.count() == expected && expected > 0) idsOf(l->blockdata, &set);
                else if (!readIds(QString("%1/%2").arg(project->root, l->blockdata_path), &set)) {
                    r.error = QObject::tr("nao consegui ler o mapa '%1' (%2). Varredura incompleta nao e segura.").arg(l->name, l->blockdata_path);
                    return r;
                }
                if (!l->border.isEmpty()) idsOf(l->border, &set);
                else if (!l->border_path.isEmpty()) readIds(QString("%1/%2").arg(project->root, l->border_path), &set);
            }
            collect(set, usesP, usesS);
        }
        if (progress) progress(ids.size(), ids.size());
    }

    r.primaryCount = primary->numMetatiles();
    r.secondaryCount = secondary->numMetatiles();
    const Metatile blank(projectConfig.getNumTilesInMetatile());
    auto classify = [&](Tileset *ts, const QSet<int> &used, QList<int> *freeList, int *labeled) {
        for (int i = 0; i < ts->numMetatiles(); i++) {
            const int gid = ts->firstMetatileId() + i;
            if (gid == 0 || used.contains(gid)) continue;
            if (!Tileset::getOwnedMetatileLabel(gid, primary, secondary).isEmpty()) { (*labeled)++; continue; }
            if (mode == Clean && !(*ts->metatiles().at(i) == blank)) continue;
            freeList->append(gid);
        }
    };
    classify(primary, usedP, &r.freePrimary, &r.labeledPrimary);
    classify(secondary, usedS, &r.freeSecondary, &r.labeledSecondary);
    r.valid = true;
    return r;
}

bool ObjectPrepare::cleanMetatiles(Layout *layout, Project *project, bool clearPrimary, bool clearSecondary, QString *message) {
    QString dummy; QString &msg = message ? *message : dummy;
    if (!layout || !project || !layout->tileset_primary || !layout->tileset_secondary) { msg = QObject::tr("Nada carregado."); return false; }
    QList<Tileset*> targets;
    if (clearPrimary) targets << layout->tileset_primary;
    if (clearSecondary) targets << layout->tileset_secondary;
    if (targets.isEmpty()) { msg = QObject::tr("Nenhum tileset escolhido."); return false; }

    const QString dir = QString("%1/.emerald_backups/limpeza_%2").arg(project->root, QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
    QString err;
    int n = 0;
    for (Tileset *ts : targets) {
        if (!backupFile(ts->metatiles_path, dir, QString("%1_%2").arg(n).arg(QFileInfo(ts->metatiles_path).fileName()), &err)
         || !backupFile(ts->metatile_attrs_path, dir, QString("%1_%2").arg(n + 1).arg(QFileInfo(ts->metatile_attrs_path).fileName()), &err)) {
            msg = QObject::tr("%1. Nada foi alterado.").arg(err); return false;
        }
        n += 2;
    }

    const int numTiles = projectConfig.getNumTilesInMetatile();
    QList<QList<Metatile>> saved;
    for (Tileset *ts : targets) {
        QList<Metatile> old;
        for (Metatile *mt : ts->metatiles()) { old.append(*mt); *mt = Metatile(numTiles); }
        saved.append(old);
    }
    bool ok = true;
    for (Tileset *ts : targets) ok = ts->saveMetatiles() && ts->saveMetatileAttributes() && ok;
    if (!ok) {
        for (int t = 0; t < targets.size(); t++) {
            const QList<Metatile*> &cur = targets[t]->metatiles();
            for (int i = 0; i < cur.size(); i++) *cur.at(i) = saved[t].at(i);
        }
        for (Tileset *ts : targets) { ts->saveMetatiles(); ts->saveMetatileAttributes(); }
        msg = QObject::tr("ERRO ao gravar. Conteudo anterior regravado. Backup em: %1").arg(dir);
        return false;
    }
    msg = QObject::tr("Metatiles zerados em %1 tileset(s). Backup em: %2\n\nReabra o projeto para ver tudo atualizado. tiles.png e os mapas nao foram tocados: mapas antigos que usavam esses metatiles agora aparecem vazios.")
            .arg(targets.size()).arg(dir);
    return true;
}

QString TileLimits::text() const {
    if (!ok) return QObject::tr("Nao consegui conferir os limites: %1").arg(error);
    QString s = QObject::tr("Arquivo: %1\n").arg(filePath);
    s += QObject::tr("NUM_TILES_IN_PRIMARY = %1\nNUM_TILES_TOTAL = %2\n").arg(filePrimary < 0 ? QObject::tr("(nao achei)") : QString::number(filePrimary))
            .arg(fileTotal < 0 ? QObject::tr("(nao achei)") : QString::number(fileTotal));
    s += QObject::tr("\nAlvo: 512 no primario + 512 no secundario = 1024 no total.\n");
    s += isTarget() ? QObject::tr("Ja esta no alvo.\n")
                    : QObject::tr("Fora do alvo. Ajustar muda so o .h; o codigo C do jogo (buffers de tiles, tiles.png/.4bpp com mais de 512 tiles por tileset) tambem precisa suportar isso.\n");
    s += QObject::tr("O editor limita o total a 1024 (ids de tile tem 10 bits).\n");
    return s;
}

TileLimits ObjectPrepare::checkLimits(Project *project) {
    TileLimits r;
    if (!project) { r.error = QObject::tr("sem projeto."); return r; }
    r.filePath = fieldmapPath(project);
    QFile f(r.filePath);
    if (!f.open(QIODevice::ReadOnly)) { r.error = QObject::tr("nao abriu %1").arg(r.filePath); return r; }
    const QString text = QString::fromUtf8(f.readAll());
    auto find = [&](ProjectIdentifier id) {
        const auto m = defineRegex(projectConfig.getIdentifier(id), true).match(text);
        if (!m.hasMatch()) return -1;
        bool ok = false; const int v = m.captured(2).toInt(&ok, 0);
        return ok ? v : -1;
    };
    r.filePrimary = find(ProjectIdentifier::define_tiles_primary);
    r.fileTotal = find(ProjectIdentifier::define_tiles_total);
    r.ok = true;
    return r;
}

bool ObjectPrepare::applyLimits(Project *project, QString *message) {
    QString dummy; QString &msg = message ? *message : dummy;
    const TileLimits cur = checkLimits(project);
    if (!cur.ok) { msg = cur.text(); return false; }
    if (cur.filePrimary < 0 || cur.fileTotal < 0) { msg = QObject::tr("Nao achei os dois #define como numeros simples; edite a mao:\n%1").arg(cur.filePath); return false; }
    if (cur.isTarget()) { msg = QObject::tr("Ja esta em 512/1024."); return true; }
    QString err;
    const QString dir = QString("%1/.emerald_backups/limites_%2").arg(project->root, QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
    if (!backupFile(cur.filePath, dir, QFileInfo(cur.filePath).fileName(), &err)) { msg = err; return false; }
    QFile in(cur.filePath);
    if (!in.open(QIODevice::ReadOnly)) { msg = in.errorString(); return false; }
    QString text = QString::fromUtf8(in.readAll());
    in.close();
    auto sub = [&](ProjectIdentifier id, int value) {
        const auto m = defineRegex(projectConfig.getIdentifier(id), false).match(text);
        if (!m.hasMatch()) return false;
        text.replace(m.capturedStart(0), m.capturedLength(0), m.captured(1) + QString::number(value));
        return true;
    };
    if (!sub(ProjectIdentifier::define_tiles_primary, 512) || !sub(ProjectIdentifier::define_tiles_total, 1024)) {
        msg = QObject::tr("Nao consegui reescrever os #define. Nada foi alterado."); return false;
    }
    QSaveFile out(cur.filePath);
    if (!out.open(QIODevice::WriteOnly) || out.write(text.toUtf8()) < 0 || !out.commit()) {
        msg = QObject::tr("Falha ao gravar %1. Backup em %2").arg(cur.filePath, dir); return false;
    }
    msg = QObject::tr("fieldmap.h atualizado (512/1024). Backup em: %1\n\nAVISO: o codigo C do jogo precisa suportar isso. Reabra o projeto no editor para recarregar os limites.").arg(dir);
    return true;
}
