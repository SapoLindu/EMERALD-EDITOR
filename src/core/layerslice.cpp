#include "layerslice.h"
#include "tileset.h"
#include "metatile.h"

void SliceLibrary::addMetatiles(const Tileset *tileset) {
    if (!tileset) return;
    const uint16_t firstId = tileset->firstMetatileId();
    const QList<Metatile*> &metatiles = tileset->metatiles();
    for (int i = 0; i < metatiles.length(); i++) {
        const Metatile *mt = metatiles.at(i);
        m_stats.totalMetatiles++;
        if (!mt || mt->tiles.length() < 3 * Metatile::tilesPerLayer()) {
            m_stats.skippedMetatiles++;
            continue;
        }
        const uint16_t metatileId = firstId + i;
        for (int layer = 0; layer < 3; layer++) {
            LayerSlice slice;
            for (int t = 0; t < 4; t++) {
                slice.tiles[t] = mt->tiles.at(layer * Metatile::tilesPerLayer() + t);
            }
            if (slice.isEmpty()) {
                m_stats.emptyUsesPerLayer[layer]++;
                continue; // fatia vazia nao ocupa espaco na area
            }
            const quint64 key = slice.key();
            int idx = m_index[layer].value(key, -1);
            if (idx < 0) {
                idx = m_layers[layer].length();
                m_index[layer].insert(key, idx);
                SliceEntry entry;
                entry.slice = slice;
                m_layers[layer].append(entry);
            }
            SliceEntry &entry = m_layers[layer][idx];
            entry.useCount++;
            if (entry.metatileIds.length() < kMaxIdsPerEntry) entry.metatileIds.append(metatileId);
        }
    }
}

void SliceLibrary::build(const Tileset *primary, const Tileset *secondary) {
    for (int l = 0; l < 3; l++) { m_layers[l].clear(); m_index[l].clear(); }
    m_stats = SliceLibraryStats();
    addMetatiles(primary);
    addMetatiles(secondary);
    for (int l = 0; l < 3; l++) {
        m_stats.uniquePerLayer[l] = m_layers[l].length();
        m_stats.uniqueTotal += m_layers[l].length();
    }
}

QString SliceLibrary::report() const {
    QString s;
    s += QString("metatiles=%1 ignorados=%2\n").arg(m_stats.totalMetatiles).arg(m_stats.skippedMetatiles);
    for (int l = 0; l < 3; l++) {
        s += QString("camada%1 unicas=%2 vazias=%3\n").arg(l + 1).arg(m_stats.uniquePerLayer[l]).arg(m_stats.emptyUsesPerLayer[l]);
    }
    s += QString("total_unicas=%1\n").arg(m_stats.uniqueTotal);
    return s;
}
