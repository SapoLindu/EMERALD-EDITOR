#pragma once
#ifndef OBJECTPREPARE_H
#define OBJECTPREPARE_H

// Etapa 9 (Modo Objetos): preparar o tileset.
//  - varredura de TODOS os mapas que usam o par de tilesets (quais metatiles estao livres)
//  - modo de alocacao: so no fim (padrao) / usar espacos livres / tilemap limpo
//  - limpar metatiles (destrutivo, com backup)
//  - conferir/ajustar os limites de tiles (512 primario + 512 secundario = 1024)

#include <QString>
#include <QList>
#include <functional>

class Layout;
class Project;

struct FreeScan {
    bool valid = false;
    QString error;
    int layoutsTotal = 0;
    int layoutsUsingPrimary = 0;
    int layoutsUsingSecondary = 0;
    int primaryCount = 0;
    int secondaryCount = 0;
    int labeledPrimary = 0;        // protegidos por label (METATILE_xxx): nunca livres
    int labeledSecondary = 0;
    QList<int> freePrimary;        // ids globais livres (crescente)
    QList<int> freeSecondary;
    bool cancelled = false;
    QString text() const;
};

struct TileLimits {
    bool ok = false;
    QString error;
    QString filePath;
    int filePrimary = -1;          // valor de NUM_TILES_IN_PRIMARY no fieldmap.h (-1 = nao achou)
    int fileTotal = -1;            // valor de NUM_TILES_TOTAL
    bool isTarget() const { return filePrimary == 512 && fileTotal == 1024; }
    QString text() const;
};

namespace ObjectPrepare {

enum Mode { AppendOnly = 0, FreeSlots = 1, Clean = 2 };

QString modeName(Mode m);
bool hasModeFile(const Layout *layout);
Mode readMode(const Layout *layout);
bool writeMode(const Layout *layout, Mode mode, QString *error);

// progress(atual, total) devolve false para cancelar.
// No modo Clean so conta como "livre" o metatile em branco que o mapa atual nao usa.
FreeScan scan(Project *project, const Layout *layout, Mode mode = FreeSlots,
              const std::function<bool(int, int)> &progress = nullptr);

// DESTRUTIVO: zera o conteudo (tiles e atributos) de todos os metatiles do(s) tileset(s). Mantem a
// quantidade, entao nenhum id muda de lugar. Nao mexe em tiles.png nem nos mapas. Backup antes.
bool cleanMetatiles(Layout *layout, Project *project, bool clearPrimary, bool clearSecondary, QString *message);

TileLimits checkLimits(Project *project);
// Grava NUM_TILES_IN_PRIMARY=512 e NUM_TILES_TOTAL=1024 no fieldmap.h (backup antes).
bool applyLimits(Project *project, QString *message);

} // namespace ObjectPrepare

#endif // OBJECTPREPARE_H
