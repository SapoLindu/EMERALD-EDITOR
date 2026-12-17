#pragma once
#ifndef LAYERSLICE_H
#define LAYERSLICE_H

// Etapa 3 (Modo Objetos): decomposicao SOMENTE LEITURA de metatiles em fatias de camada.
// Uma "fatia" = 4 tiles 8x8 (2x2) de UMA camada de um metatile triple layer.
// Nada aqui escreve em tileset, mapa ou arquivo.

#include "tile.h"
#include <QList>
#include <QHash>
#include <QString>
#include <QtGlobal>

class Tileset;

struct LayerSlice {
    Tile tiles[4]; // ordem y*2+x, igual ao metatile

    // Chave exata (sem colisao): os 4 valores brutos de tile (16 bits cada) empacotados em 64 bits.
    quint64 key() const {
        return  (quint64(tiles[0].rawValue()))
              | (quint64(tiles[1].rawValue()) << 16)
              | (quint64(tiles[2].rawValue()) << 32)
              | (quint64(tiles[3].rawValue()) << 48);
    }
    // Fatia vazia = os 4 tiles com valor bruto 0 (tile 0, paleta 0, sem flip).
    bool isEmpty() const { return key() == 0; }
};

struct SliceEntry {
    LayerSlice slice;
    int useCount = 0;              // quantos metatiles usam esta fatia nesta camada
    QList<uint16_t> metatileIds;   // primeiros metatiles que usam (limitado, so para dica)
};

struct SliceLibraryStats {
    int totalMetatiles = 0;
    int skippedMetatiles = 0;      // metatiles com menos de 12 tiles (ignorados)
    int uniquePerLayer[3] = {0, 0, 0};      // fatias unicas NAO vazias
    int emptyUsesPerLayer[3] = {0, 0, 0};   // quantos metatiles tem fatia vazia na camada
    int uniqueTotal = 0;
};

class SliceLibrary {
public:
    static constexpr int kMaxIdsPerEntry = 8;

    // Le os dois tilesets e decompoe cada metatile nas 3 fatias (camada 0 = fundo).
    // Fatias identicas (mesma chave) sao unificadas. Ordem = primeira aparicao (id de metatile crescente).
    void build(const Tileset *primary, const Tileset *secondary);

    const QList<SliceEntry> &layer(int layerNum) const { return m_layers[layerNum]; }
    const SliceLibraryStats &stats() const { return m_stats; }
    QString report() const;

private:
    void addMetatiles(const Tileset *tileset);

    QList<SliceEntry> m_layers[3];
    QHash<quint64, int> m_index[3];
    SliceLibraryStats m_stats;
};

#endif // LAYERSLICE_H
