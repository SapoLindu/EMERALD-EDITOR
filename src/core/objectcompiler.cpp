#include "objectcompiler.h"
#include "maplayout.h"
#include "objectpaint.h"
#include "layerslice.h"
#include "objectlibrary.h"
#include "objectprepare.h"
#include "tileset.h"
#include "metatile.h"
#include "project.h"
#include "config.h"
#include <QHash>
#include <QSet>
#include <QByteArray>
#include <QList>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QDateTime>
#include <QPair>

namespace {

struct Triple {
    LayerSlice s[3];
    bool painted = false;            // tripla resultante de pintura de objetos
    int attr[3] = {-1, -1, -1};      // behavior, terrain, encounter finais (so se painted)
    int attrLayer[3] = {-1, -1, -1}; // camada (0..2) de onde veio cada propriedade, -1 = herdada do metatile base
    // Chave so dos tiles (para casar com metatiles existentes).
    QByteArray key() const {
        QByteArray k;
        k.reserve(24);
        for (int i = 0; i < 3; i++) {
            const quint64 v = s[i].key();
            k.append(reinterpret_cast<const char*>(&v), sizeof(v));
        }
        return k;
    }
    // Chave completa: tiles + (se pintada) atributos calculados.
    QByteArray fullKey() const {
        QByteArray k = key();
        if (painted) {
            for (int i = 0; i < 3; i++) {
                const qint32 v = attr[i];
                k.append(reinterpret_cast<const char*>(&v), sizeof(v));
            }
        }
        return k;
    }
};

struct SliceProps { int v[3] = {-1, -1, -1}; };

// Le objects_<primario>.json (o mesmo arquivo da janela de Objetos). Sem arquivo = sem propriedades.
QString objectLibraryPath(const Layout *layout) {
    const Tileset *dirTileset = (layout->tileset_secondary && !layout->tileset_secondary->metatiles_path.isEmpty())
                                ? layout->tileset_secondary : layout->tileset_primary;
    QString safe = layout->tileset_primary->name;
    for (QChar &c : safe) if (!c.isLetterOrNumber() && c != '_') c = '_';
    return QFileInfo(dirTileset->metatiles_path).absolutePath() + "/objects_" + safe + ".json";
}

bool tripleFromMetatile(const Metatile *mt, Triple *out) {
    if (!mt || mt->tiles.length() < 3 * Metatile::tilesPerLayer()) return false;
    for (int l = 0; l < 3; l++)
        for (int t = 0; t < 4; t++)
            out->s[l].tiles[t] = mt->tiles.at(l * Metatile::tilesPerLayer() + t);
    return true;
}

} // namespace

QString CompileReport::text() const {
    if (!valid) return QObject::tr("Simulacao impossivel: %1").arg(error);
    QString s;
    s += QObject::tr("=== SIMULACAO (nada foi gravado) ===\n\n");
    s += QObject::tr("Celulas do mapa: %1 (ignoradas: %2, com pintura de objetos: %3)\n")
            .arg(cellsTotal).arg(cellsSkipped).arg(cellsPainted);
    s += QObject::tr("Combinacoes (fatia1+fatia2+fatia3) distintas: %1\n").arg(triplesDistinct);
    s += QObject::tr("  - reaproveitam metatile existente: %1\n").arg(triplesReused);
    s += QObject::tr("  - metatiles novos a criar: %1\n").arg(triplesNew);
    s += QObject::tr("      para o tileset primario: %1\n").arg(newToPrimary);
    s += QObject::tr("      para o tileset secundario: %1\n\n").arg(newToSecondary);

    s += QObject::tr("Metatiles primario:   %1 usados de %2 (sobram %3)")
            .arg(primaryUsed).arg(primaryMax).arg(primaryMax - primaryUsed);
    if (newToPrimary > 0 && firstNewPrimaryId >= 0)
        s += QObject::tr(" -> novos ids a partir de %1").arg(firstNewPrimaryId);
    s += "\n";
    s += QObject::tr("Metatiles secundario: %1 usados de %2 (sobram %3)")
            .arg(secondaryUsed).arg(secondaryMax).arg(secondaryMax - secondaryUsed);
    if (newToSecondary > 0 && firstNewSecondaryId >= 0)
        s += QObject::tr(" -> novos ids a partir de %1").arg(firstNewSecondaryId);
    s += "\n";
    s += QObject::tr("Tiles 8x8 novos necessarios: %1\n").arg(newTilesNeeded);
    if (cellsPainted > 0) {
        static const char *names[3] = {"behavior", "terrain", "encounter"};
        s += QObject::tr("\nPropriedades (regra: camada mais baixa vence) - biblioteca %1:\n").arg(libraryFound ? QObject::tr("encontrada") : QObject::tr("NAO encontrada"));
        s += QObject::tr("  celulas pintadas com propriedade vinda de fatia: %1\n").arg(paintedWithProps);
        for (int a = 0; a < 3; a++)
            s += QString("  %1: camada1=%2  camada2=%3  camada3=%4\n").arg(names[a]).arg(propFromLayer[a][0]).arg(propFromLayer[a][1]).arg(propFromLayer[a][2]);
        s += QObject::tr("  (o que nenhuma camada define, herda do metatile original da celula)\n");
    }

    if (!warnings.isEmpty()) {
        s += QObject::tr("\nAvisos:\n");
        for (const QString &w : warnings) s += "  * " + w + "\n";
    }
    if (!errors.isEmpty()) {
        s += QObject::tr("\nERROS (a gravacao seria bloqueada):\n");
        for (const QString &e : errors) s += "  ! " + e + "\n";
    }
    s += fits() ? QObject::tr("\nResultado: CABE. Nenhum problema encontrado.\n")
                : QObject::tr("\nResultado: NAO CABE / ha erros. Nada seria gravado.\n");
    s += QObject::tr("\nModo de alocacao: %1").arg(allocMode.isEmpty() ? QObject::tr("so no fim") : allocMode);
    if (freeSlotsPrimary || freeSlotsSecondary || holesUsedPrimary || holesUsedSecondary)
        s += QObject::tr(" (livres: primario %1, secundario %2; usados: %3 e %4)")
                .arg(freeSlotsPrimary).arg(freeSlotsSecondary).arg(holesUsedPrimary).arg(holesUsedSecondary);
    s += QObject::tr("\nIds existentes nunca sao reordenados.\n");
    return s;
}


namespace {

struct NewMeta {
    Triple t;
    const Metatile *base = nullptr; // metatile da primeira celula que usa a tripla (herda atributos)
    bool secondary = false;
    bool hole = false;   // sobrescreve um metatile livre em vez de acrescentar no fim
    int id = -1;
};

struct CellChange {
    int x = 0, y = 0;
    int index = 0;
    QByteArray key;
};

struct Plan {
    CompileReport report;
    QList<NewMeta> news;                 // ordem de alocacao (determinista)
    QHash<QByteArray, int> idOfKey;      // tripla -> id final (existente ou novo)
    QList<CellChange> painted;           // celulas pintadas (so estas sao remapeadas)
};

} // namespace

static Plan buildPlan(const Layout *layout, Project *project) {
    Plan plan;
    CompileReport &r = plan.report;
    if (!layout) { r.error = QObject::tr("nenhum mapa carregado."); return plan; }
    if (!projectConfig.tripleLayerMetatilesEnabled) { r.error = QObject::tr("triple layer nao esta ativo no projeto."); return plan; }
    const Tileset *primary = layout->tileset_primary;
    const Tileset *secondary = layout->tileset_secondary;
    if (!primary || !secondary) { r.error = QObject::tr("tilesets do mapa nao carregados."); return plan; }
    r.valid = true;

    // Indice de metatiles existentes (conteudo -> id). Primeiro primario, depois secundario.
    QHash<QByteArray, QList<QPair<int, const Metatile*>>> existing;
    for (const Tileset *ts : {primary, secondary}) {
        const QList<Metatile*> &mts = ts->metatiles();
        for (int i = 0; i < mts.length(); i++) {
            Triple t;
            if (!tripleFromMetatile(mts.at(i), &t)) continue;
            existing[t.key()].append(qMakePair(int(ts->firstMetatileId() + i), static_cast<const Metatile*>(mts.at(i))));
        }
    }

    // Etapa 8: propriedades por fatia, lidas da biblioteca de objetos.
    QHash<quint64, SliceProps> props[3];
    {
        ObjectLibrary lib;
        const QString libPath = objectLibraryPath(layout);
        if (QFile::exists(libPath) && lib.load(libPath, nullptr)) {
            r.libraryFound = true;
            for (int l = 0; l < 3; l++) {
                for (const ObjectCell &c : lib.layers[l].cells) {
                    if (c.isEmpty() || !c.hasProps()) continue;
                    const quint64 k = c.slice.key();
                    if (props[l].contains(k)) continue; // duplicata/alias: vale a primeira celula com propriedades
                    SliceProps sp; sp.v[0] = c.behavior; sp.v[1] = c.terrain; sp.v[2] = c.encounter;
                    props[l].insert(k, sp);
                }
            }
        }
    }

    // Etapa 9: modo de alocacao.
    const ObjectPrepare::Mode allocMode = ObjectPrepare::readMode(layout);
    r.allocMode = ObjectPrepare::modeName(allocMode);
    QList<int> holesP, holesS;
    if (allocMode != ObjectPrepare::AppendOnly) {
        if (!project) {
            r.warnings << QObject::tr("Modo '%1' ativo, mas sem projeto para varrer os mapas: acrescentando no fim.").arg(r.allocMode);
        } else {
            const FreeScan sc = ObjectPrepare::scan(project, layout, allocMode);
            if (sc.valid) { holesP = sc.freePrimary; holesS = sc.freeSecondary; r.freeSlotsPrimary = holesP.size(); r.freeSlotsSecondary = holesS.size(); }
            else r.warnings << QObject::tr("Varredura de espacos livres falhou (%1): acrescentando no fim.").arg(sc.error);
        }
    }

    // Passo 1: coletar as triplas usadas no mapa (com pintura em memoria aplicada).
    const QHash<int, SliceOverride> &ovs = layout->sliceOverrides();
    QHash<QByteArray, Triple> distinct;
    QList<QByteArray> order;
    QHash<QByteArray, const Metatile*> baseOf;
    const int w = layout->getWidth();
    const int h = layout->getHeight();
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            Block block;
            if (!layout->getBlock(x, y, &block)) continue;
            r.cellsTotal++;
            const uint16_t id = block.metatileId();
            const Metatile *mt = Tileset::getMetatile(id, primary, secondary);
            Triple t;
            if (!tripleFromMetatile(mt, &t)) { r.cellsSkipped++; continue; }
            const int index = y * w + x;
            auto it = ovs.constFind(index);
            if (it != ovs.constEnd() && it.value().baseMetatileId == id && it.value().layoutWidth == w) {
                bool changed = false;
                for (int l = 0; l < 3; l++) {
                    if (!(it.value().mask & (1 << l))) continue;
                    t.s[l] = it.value().slices[l];
                    changed = true;
                }
                if (changed) {
                    r.cellsPainted++;
                    // Etapa 8: atributos = os do metatile base, sobrescritos pelas propriedades das fatias (camada 1 > 2 > 3).
                    t.painted = true;
                    Metatile tmp = *mt;
                    bool anyProp = false;
                    for (int a = 0; a < 3; a++) {
                        for (int l = 0; l < 3; l++) {
                            if (t.s[l].isEmpty()) continue;
                            const auto pit = props[l].constFind(t.s[l].key());
                            if (pit == props[l].constEnd() || pit.value().v[a] < 0) continue;
                            if (a == 0) tmp.setBehavior(pit.value().v[a]);
                            else if (a == 1) tmp.setTerrainType(pit.value().v[a]);
                            else tmp.setEncounterType(pit.value().v[a]);
                            t.attrLayer[a] = l;
                            r.propFromLayer[a][l]++;
                            anyProp = true;
                            break; // camada mais baixa vence
                        }
                    }
                    if (anyProp) r.paintedWithProps++;
                    t.attr[0] = tmp.behavior(); t.attr[1] = tmp.terrainType(); t.attr[2] = tmp.encounterType();
                    CellChange cc; cc.x = x; cc.y = y; cc.index = index; cc.key = t.fullKey();
                    plan.painted.append(cc);
                }
            }
            const QByteArray k = t.fullKey();
            if (!distinct.contains(k)) { distinct.insert(k, t); order.append(k); baseOf.insert(k, mt); }
        }
    }
    r.triplesDistinct = distinct.size();

    // Passos 2 a 4: reaproveitar, decidir destino, validar.
    const int tilesPrimary = Project::getNumTilesPrimary();
    const int palsPrimary = Project::getNumPalettesPrimary();
    QSet<uint16_t> missingTiles;
    int badPalPrimary = 0;
    for (const QByteArray &key : order) {
        const Triple &tr = distinct[key];
        int foundId = -1;
        {
            const auto &cands = existing.value(tr.key());
            for (const auto &cand : cands) {
                if (tr.painted && !(int(cand.second->behavior()) == tr.attr[0] && int(cand.second->terrainType()) == tr.attr[1]
                                    && int(cand.second->encounterType()) == tr.attr[2])) continue;
                foundId = cand.first; break;
            }
        }
        if (foundId >= 0) { plan.idOfKey.insert(key, foundId); r.triplesReused++; continue; }
        r.triplesNew++;
        bool needsSecondary = false;
        int maxPalInTiles = 0;
        for (int l = 0; l < 3; l++) {
            for (int t = 0; t < 4; t++) {
                const Tile &tile = tr.s[l].tiles[t];
                if (tile.tileId >= tilesPrimary) needsSecondary = true;
                if (tile.palette > maxPalInTiles) maxPalInTiles = tile.palette;
                const Tileset *owner = Tileset::getTileTileset(tile.tileId, primary, secondary);
                if (!owner || Tile::getIndexInTileset(tile.tileId) >= owner->numTiles())
                    missingTiles.insert(tile.tileId);
            }
        }
        NewMeta nm; nm.t = tr; nm.base = baseOf.value(key); nm.secondary = needsSecondary;
        plan.news.append(nm);
        if (needsSecondary) {
            r.newToSecondary++;
        } else {
            r.newToPrimary++;
            if (maxPalInTiles >= palsPrimary) badPalPrimary++;
        }
    }
    r.newTilesNeeded = missingTiles.size();

    // Passo 5: capacidade.
    r.primaryUsed = primary->numMetatiles();
    r.primaryMax = primary->maxMetatiles();
    r.secondaryUsed = secondary->numMetatiles();
    r.secondaryMax = secondary->maxMetatiles();
    {
        // Buracos que foram reaproveitados por triplas existentes deixam de estar livres.
        QSet<int> reused;
        for (auto it = plan.idOfKey.constBegin(); it != plan.idOfKey.constEnd(); ++it) reused.insert(it.value());
        auto prune = [&](QList<int> &l) { QList<int> o; for (int id : l) if (!reused.contains(id)) o << id; l = o; };
        prune(holesP); prune(holesS);

        int nextP = primary->firstMetatileId() + primary->numMetatiles();
        int nextS = secondary->firstMetatileId() + secondary->numMetatiles();
        int appendP = 0, appendS = 0;
        for (NewMeta &nm : plan.news) {
            QList<int> &pool = nm.secondary ? holesS : holesP;
            if (!pool.isEmpty()) {
                nm.id = pool.takeFirst();
                nm.hole = true;
                if (nm.secondary) r.holesUsedSecondary++; else r.holesUsedPrimary++;
            } else if (nm.secondary) {
                if (appendS++ == 0) r.firstNewSecondaryId = nextS;
                nm.id = nextS++;
            } else {
                if (appendP++ == 0) r.firstNewPrimaryId = nextP;
                nm.id = nextP++;
            }
            plan.idOfKey.insert(nm.t.fullKey(), nm.id);
        }
        r.primaryUsed += appendP;
        r.secondaryUsed += appendS;
    }

    if (r.primaryUsed > r.primaryMax)
        r.errors << QObject::tr("Estoura o limite de metatiles do primario (%1 > %2).").arg(r.primaryUsed).arg(r.primaryMax);
    if (r.secondaryUsed > r.secondaryMax)
        r.errors << QObject::tr("Estoura o limite de metatiles do secundario (%1 > %2).").arg(r.secondaryUsed).arg(r.secondaryMax);
    if (r.newTilesNeeded > 0)
        r.errors << QObject::tr("%1 tile(s) referenciado(s) nao existem nos tilesets carregados.").arg(r.newTilesNeeded);
    if (badPalPrimary > 0)
        r.errors << QObject::tr("%1 metatile(s) novo(s) iriam para o primario mas usam paleta do secundario (>= %2).").arg(badPalPrimary).arg(palsPrimary);
    if (r.cellsSkipped > 0)
        r.warnings << QObject::tr("%1 celula(s) ignorada(s): metatile invalido ou com menos de 12 tiles.").arg(r.cellsSkipped);
    if (r.cellsPainted > 0 && !r.libraryFound)
        r.warnings << QObject::tr("Biblioteca de objetos (objects_*.json) nao encontrada: metatiles novos herdam os atributos do metatile original.");
    return plan;
}

CompileReport ObjectCompiler::simulate(const Layout *layout, Project *project) {
    return buildPlan(layout, project).report;
}

// ---------------------------------------------------------------- Etapa 7: gravacao

namespace {

bool writeFileAtomic(const QString &path, const QByteArray &data, QString *err) {
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) { *err = QObject::tr("nao abriu '%1': %2").arg(path, f.errorString()); return false; }
    if (f.write(data) != data.size()) { *err = QObject::tr("escrita incompleta em '%1'").arg(path); return false; }
    if (!f.commit()) { *err = QObject::tr("nao conseguiu gravar '%1': %2").arg(path, f.errorString()); return false; }
    return true;
}

// Mesmo formato de Tileset::saveMetatiles / saveMetatileAttributes, mas atomico.
bool writeTilesetBins(const Tileset *ts, QString *err) {
    QByteArray tiles;
    const int numTiles = projectConfig.getNumTilesInMetatile();
    for (const Metatile *mt : ts->metatiles()) {
        for (int i = 0; i < numTiles; i++) {
            const uint16_t raw = mt->tiles.value(i).rawValue();
            tiles.append(static_cast<char>(raw));
            tiles.append(static_cast<char>(raw >> 8));
        }
    }
    QByteArray attrs;
    for (const Metatile *mt : ts->metatiles()) {
        const uint32_t a = mt->getAttributes();
        for (int i = 0; i < projectConfig.metatileAttributesSize; i++)
            attrs.append(static_cast<char>(a >> (8 * i)));
    }
    return writeFileAtomic(ts->metatiles_path, tiles, err) && writeFileAtomic(ts->metatile_attrs_path, attrs, err);
}

struct BackupItem { QString original; QString copy; };

bool restoreBackup(const QList<BackupItem> &items) {
    bool ok = true;
    for (const BackupItem &b : items) {
        QFile::remove(b.original);
        if (!QFile::copy(b.copy, b.original)) ok = false;
    }
    return ok;
}

} // namespace

bool ObjectCompiler::apply(Layout *layout, Project *project, QString *message) {
    QString dummy;
    QString &msg = message ? *message : dummy;
    if (!layout || !project) { msg = QObject::tr("Nenhum mapa/projeto carregado."); return false; }

    Plan plan = buildPlan(layout, project);
    if (!plan.report.valid) { msg = plan.report.text(); return false; }
    if (!plan.report.fits()) { msg = plan.report.text(); return false; }
    if (plan.painted.isEmpty()) { msg = QObject::tr("Nada a gravar: nenhuma celula tem pintura de objetos."); return false; }

    Tileset *primary = layout->tileset_primary;
    Tileset *secondary = layout->tileset_secondary;
    const bool touchPrimary = plan.report.newToPrimary > 0;
    const bool touchSecondary = plan.report.newToSecondary > 0;
    if (plan.report.allocMode == ObjectPrepare::modeName(ObjectPrepare::Clean) && (plan.report.holesUsedPrimary || plan.report.holesUsedSecondary))
        plan.report.warnings << QObject::tr("Modo tilemap limpo: metatiles em branco serao sobrescritos.");

    // Celulas a remapear (so as pintadas cujo id final difere do atual).
    struct Remap { int x, y; Block oldBlock; Block newBlock; };
    QList<Remap> remaps;
    for (const CellChange &cc : plan.painted) {
        Block cur;
        if (!layout->getBlock(cc.x, cc.y, &cur)) continue;
        const int newId = plan.idOfKey.value(cc.key, -1);
        if (newId < 0 || newId == cur.metatileId()) continue;
        remaps.append({cc.x, cc.y, cur, Block(static_cast<uint16_t>(newId), cur.collision(), cur.elevation())});
    }

    // 1) Backup de tudo que sera tocado. Se falhar, nada foi alterado.
    const QString backupDir = QString("%1/.emerald_backups/objetos_%2")
            .arg(project->root, QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
    if (!QDir().mkpath(backupDir)) { msg = QObject::tr("Nao consegui criar a pasta de backup: %1").arg(backupDir); return false; }
    QList<BackupItem> backups;
    QStringList toBackup;
    if (touchPrimary) toBackup << primary->metatiles_path << primary->metatile_attrs_path;
    if (touchSecondary) toBackup << secondary->metatiles_path << secondary->metatile_attrs_path;
    const QString blockPath = QString("%1/%2").arg(project->root, layout->blockdata_path);
    toBackup << blockPath;
    int n = 0;
    for (const QString &orig : toBackup) {
        const QString copy = QString("%1/%2_%3").arg(backupDir).arg(n++).arg(QFileInfo(orig).fileName());
        if (!QFile::copy(orig, copy)) { msg = QObject::tr("Falha no backup de '%1'. Nada foi alterado.").arg(orig); return false; }
        backups.append({orig, copy});
    }

    // 2) Acrescentar metatiles novos em memoria (so no fim) e gravar os .bin de forma atomica.
    const int origPrimaryCount = primary->numMetatiles();
    const int origSecondaryCount = secondary->numMetatiles();
    struct HoleUndo { Tileset *ts; int index; Metatile old; };
    QList<HoleUndo> holeUndo;
    auto rollbackMemory = [&] {
        for (const HoleUndo &h : holeUndo) *h.ts->metatiles().at(h.index) = h.old;
        primary->resizeMetatiles(origPrimaryCount);
        secondary->resizeMetatiles(origSecondaryCount);
    };
    for (const NewMeta &nm : plan.news) {
        Metatile *mt = new Metatile(nm.base ? *nm.base : Metatile(projectConfig.getNumTilesInMetatile()));
        for (int l = 0; l < 3; l++)
            for (int t = 0; t < 4; t++)
                mt->tiles[l * Metatile::tilesPerLayer() + t] = nm.t.s[l].tiles[t];
        if (nm.t.painted) {
            mt->setBehavior(nm.t.attr[0]);
            mt->setTerrainType(nm.t.attr[1]);
            mt->setEncounterType(nm.t.attr[2]);
        }
        Tileset *dest = nm.secondary ? secondary : primary;
        if (nm.hole) {
            const int idx = nm.id - dest->firstMetatileId();
            if (idx < 0 || idx >= dest->numMetatiles()) { delete mt; rollbackMemory(); msg = QObject::tr("Buraco invalido (id %1). Nada foi gravado.").arg(nm.id); return false; }
            holeUndo.append({dest, idx, *dest->metatiles().at(idx)});
            *dest->metatiles().at(idx) = *mt;
            delete mt;
        } else {
            dest->addMetatile(mt);
        }
    }
    QString err;
    bool ok = true;
    if (touchPrimary) ok = writeTilesetBins(primary, &err);
    if (ok && touchSecondary) ok = writeTilesetBins(secondary, &err);
    if (!ok) {
        const bool restored = restoreBackup(backups);
        rollbackMemory();
        msg = QObject::tr("ERRO ao gravar tileset: %1\nBackup %2 em: %3").arg(err, restored ? QObject::tr("restaurado") : QObject::tr("NAO restaurado, restaure a mao"), backupDir);
        return false;
    }

    // 3) Mapa: trocar ids e gravar o map.bin.
    for (const Remap &rm : remaps) layout->setBlock(rm.x, rm.y, rm.newBlock, false);
    if (!layout->saveBlockdata(project->root)) {
        for (const Remap &rm : remaps) layout->setBlock(rm.x, rm.y, rm.oldBlock, false);
        const bool restored = restoreBackup(backups);
        rollbackMemory();
        msg = QObject::tr("ERRO ao gravar o mapa. Tudo revertido (backup %1) em: %2").arg(restored ? QObject::tr("restaurado") : QObject::tr("NAO restaurado"), backupDir);
        return false;
    }

    layout->clearSliceOverrides();
    msg = QObject::tr("Gravado com sucesso.\n\nMetatiles novos: %1 (primario %2, secundario %3; em espacos livres: %6)\nCelulas do mapa atualizadas: %4\nBackup em: %5\n\nReabra o mapa (e o editor de tileset, se estiver aberto) para ver tudo atualizado. Depois rode o make do projeto do jogo.")
            .arg(plan.news.size()).arg(plan.report.newToPrimary).arg(plan.report.newToSecondary).arg(remaps.size()).arg(backupDir)
            .arg(plan.report.holesUsedPrimary + plan.report.holesUsedSecondary);
    return true;
}
