#pragma once
#ifndef OBJECTPAINT_H
#define OBJECTPAINT_H

// Etapa 5 (Modo Objetos): estado global da ferramenta de pintar fatias no mapa.
// Tudo fica em memoria: nada daqui e gravado em tileset ou map.bin.
#include "layerslice.h"
#include <QList>

struct ObjectPaintState {
    enum Tool { Off = 0, Paint = 1, Erase = 2 };
    Tool tool = Off;
    int activeLayer = 0;          // 0..2 = camada 1..3 do mapa
    int brushW = 0;
    int brushH = 0;
    QList<LayerSlice> brush;      // linha a linha, brushW*brushH fatias (vazias sao puladas ao pintar)
};

inline ObjectPaintState &objectPaintState() {
    static ObjectPaintState state;
    return state;
}

// Fatia(s) que substituem a camada de um metatile numa celula especifica do mapa (so em memoria).
struct SliceOverride {
    uint16_t baseMetatileId = 0;  // metatile da celula quando a substituicao foi feita
    int layoutWidth = 0;          // largura do mapa naquele momento (se mudar, descarta)
    quint8 mask = 0;              // bit n = camada n substituida
    LayerSlice slices[3];
};

#endif // OBJECTPAINT_H
