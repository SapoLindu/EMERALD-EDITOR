#pragma once
#ifndef OBJECTLIBRARY_H
#define OBJECTLIBRARY_H

// Etapa 4 (Modo Objetos): biblioteca de fatias editavel, salva em um arquivo lateral
// (objects_*.json). NAO toca em tileset nem em mapa.

#include "layerslice.h"
#include <QList>
#include <QString>

// Compativel com Qt5 e Qt6 (QList::fill so existe no Qt6).
template <typename T>
inline QList<T> objFilledList(int count, const T &value) {
    QList<T> list;
    for (int i = 0; i < count; i++) list.append(value);
    return list;
}

struct ObjectCell {
    LayerSlice slice;
    int behavior = -1;     // -1 = nao definido
    int terrain = -1;
    int encounter = -1;
    bool independent = false; // quebra o vinculo de alias

    bool isEmpty() const { return slice.isEmpty(); }
    bool hasProps() const { return behavior >= 0 || terrain >= 0 || encounter >= 0; }
    bool isDefault() const { return isEmpty() && !hasProps() && !independent; }
};

struct ObjectLayer {
    static constexpr int kMaxDim = 64;
    int cols = 8;
    int rows = 4;
    QList<ObjectCell> cells;

    ObjectLayer() { cells = objFilledList(cols * rows, ObjectCell()); }
    ObjectCell &at(int x, int y) { return cells[y * cols + x]; }
    const ObjectCell &at(int x, int y) const { return cells[y * cols + x]; }

    // Para cada celula: indice da celula original se for alias, senao -1.
    // Alias = conteudo identico a uma celula anterior (nao vazia) e nao marcada como independente.
    QList<int> computeAliases() const;

    // Muda o tamanho preservando as posicoes (x,y). Se perderia celulas usadas e !force, nao muda e retorna false.
    bool resize(int newCols, int newRows, bool force = false);

    // Acrescenta fatias ainda inexistentes nas primeiras celulas livres (cresce em linhas se precisar).
    int importSlices(const QList<SliceEntry> &entries);
};

class ObjectLibrary {
public:
    QString primaryName;
    QString secondaryName;
    ObjectLayer layers[3];

    bool load(const QString &path, QString *error = nullptr);
    bool save(const QString &path, QString *error = nullptr) const; // atomico (QSaveFile)
};

#endif // OBJECTLIBRARY_H
