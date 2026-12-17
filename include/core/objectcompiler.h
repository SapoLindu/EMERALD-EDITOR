#pragma once
#ifndef OBJECTCOMPILER_H
#define OBJECTCOMPILER_H

// Etapa 6: simulate() = so relatorio, nao escreve nada.
// Etapa 7: apply() = grava tileset + mapa (com backup).

#include <QString>
#include <QStringList>

class Layout;
class Project;

struct CompileReport {
    bool valid = false;            // false = nao foi possivel simular (sem mapa / sem triple layer)
    QString error;

    int cellsTotal = 0;
    int cellsSkipped = 0;          // metatile invalido ou com menos de 12 tiles
    int cellsPainted = 0;          // celulas com fatia substituida (pintura em memoria)
    int triplesDistinct = 0;
    int triplesReused = 0;         // ja existe metatile identico nos tilesets
    int triplesNew = 0;
    int newToPrimary = 0;
    int newToSecondary = 0;

    int primaryUsed = 0, primaryMax = 0;
    int secondaryUsed = 0, secondaryMax = 0;
    int firstNewPrimaryId = -1;
    int firstNewSecondaryId = -1;

    // Etapa 9: modo de alocacao
    QString allocMode;
    int freeSlotsPrimary = 0, freeSlotsSecondary = 0;
    int holesUsedPrimary = 0, holesUsedSecondary = 0;

    // Etapa 8: propriedades vindas das fatias (regra: camada mais baixa vence)
    bool libraryFound = false;
    int paintedWithProps = 0;      // triplas pintadas em que alguma propriedade veio de fatia
    int propFromLayer[3][3] = {{0,0,0},{0,0,0},{0,0,0}}; // [0=behavior,1=terrain,2=encounter][camada 0..2]

    int newTilesNeeded = 0;        // tiles 8x8 que nao existem no tileset (sempre 0 se o seletor so usa tiles existentes)
    QStringList errors;            // impedem gravar
    QStringList warnings;

    bool fits() const { return valid && errors.isEmpty(); }
    QString text() const;
};

class ObjectCompiler {
public:
    // project e opcional; sem ele os modos "espacos livres"/"limpo" caem para "so no fim".
    static CompileReport simulate(const Layout *layout, Project *project = nullptr);
    // Etapa 7: GRAVA. Backup em <projeto>/.emerald_backups/, escrita atomica, rollback se falhar.
    // So acrescenta metatiles no fim dos tilesets; nunca reordena nem apaga ids existentes.
    static bool apply(Layout *layout, Project *project, QString *message);
};

#endif // OBJECTCOMPILER_H
