#include "objectlibrary.h"

#include <QFile>
#include <QSaveFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QHash>
#include <QSet>
#include <algorithm>

QList<int> ObjectLayer::computeAliases() const {
    QList<int> result;
    result = objFilledList(int(cells.length()), -1);
    QHash<quint64, int> firstOf;
    for (int i = 0; i < cells.length(); i++) {
        const ObjectCell &c = cells.at(i);
        if (c.isEmpty()) continue;
        const quint64 key = c.slice.key();
        auto it = firstOf.constFind(key);
        if (it == firstOf.constEnd()) {
            firstOf.insert(key, i);
        } else if (!c.independent) {
            result[i] = it.value();
        }
    }
    return result;
}

bool ObjectLayer::resize(int newCols, int newRows, bool force) {
    newCols = std::clamp(newCols, 1, kMaxDim);
    newRows = std::clamp(newRows, 1, kMaxDim);
    QList<ObjectCell> next;
    next = objFilledList(newCols * newRows, ObjectCell());
    bool lost = false;
    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < cols; x++) {
            const ObjectCell &c = cells.at(y * cols + x);
            if (c.isDefault()) continue;
            if (x < newCols && y < newRows) next[y * newCols + x] = c;
            else lost = true;
        }
    }
    if (lost && !force) return false;
    cols = newCols; rows = newRows; cells = next;
    return true;
}

int ObjectLayer::importSlices(const QList<SliceEntry> &entries) {
    QSet<quint64> existing;
    for (const ObjectCell &c : cells) if (!c.isEmpty()) existing.insert(c.slice.key());
    int added = 0;
    int cursor = 0;
    for (const SliceEntry &e : entries) {
        const quint64 key = e.slice.key();
        if (existing.contains(key)) continue;
        while (cursor < cells.length() && !cells.at(cursor).isDefault()) cursor++;
        if (cursor >= cells.length()) {
            if (rows >= kMaxDim) break; // cheio
            rows++;
            cells.append(objFilledList(cols, ObjectCell()));
        }
        cells[cursor].slice = e.slice;
        existing.insert(key);
        added++;
    }
    return added;
}

static bool fail(QString *error, const QString &msg) {
    if (error) *error = msg;
    return false;
}

bool ObjectLibrary::load(const QString &path, QString *error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return fail(error, QString("Nao foi possivel abrir '%1': %2").arg(path, file.errorString()));
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject())
        return fail(error, QString("JSON invalido em '%1': %2").arg(path, pe.errorString()));
    const QJsonObject root = doc.object();

    ObjectLibrary tmp;
    tmp.primaryName = root.value("primary").toString();
    tmp.secondaryName = root.value("secondary").toString();
    const QJsonArray layersArr = root.value("layers").toArray();
    for (int l = 0; l < 3 && l < layersArr.size(); l++) {
        const QJsonObject lo = layersArr.at(l).toObject();
        ObjectLayer &layer = tmp.layers[l];
        layer.cols = std::clamp(lo.value("cols").toInt(8), 1, ObjectLayer::kMaxDim);
        layer.rows = std::clamp(lo.value("rows").toInt(4), 1, ObjectLayer::kMaxDim);
        layer.cells = objFilledList(layer.cols * layer.rows, ObjectCell());
        for (const QJsonValue &v : lo.value("cells").toArray()) {
            const QJsonObject co = v.toObject();
            const int i = co.value("i").toInt(-1);
            if (i < 0 || i >= layer.cells.length()) continue;
            ObjectCell &c = layer.cells[i];
            const QJsonArray t = co.value("t").toArray();
            for (int k = 0; k < 4 && k < t.size(); k++) c.slice.tiles[k] = Tile(static_cast<uint16_t>(t.at(k).toInt()));
            c.behavior = co.value("behavior").toInt(-1);
            c.terrain = co.value("terrain").toInt(-1);
            c.encounter = co.value("encounter").toInt(-1);
            c.independent = co.value("independent").toBool(false);
        }
    }
    *this = tmp;
    return true;
}

bool ObjectLibrary::save(const QString &path, QString *error) const {
    QJsonObject root;
    root["format"] = "emerald-editor-objects";
    root["version"] = 1;
    root["primary"] = primaryName;
    root["secondary"] = secondaryName;
    QJsonArray layersArr;
    for (int l = 0; l < 3; l++) {
        const ObjectLayer &layer = layers[l];
        QJsonObject lo;
        lo["cols"] = layer.cols;
        lo["rows"] = layer.rows;
        QJsonArray cellsArr;
        for (int i = 0; i < layer.cells.length(); i++) {
            const ObjectCell &c = layer.cells.at(i);
            if (c.isDefault()) continue;
            QJsonObject co;
            co["i"] = i;
            QJsonArray t;
            for (int k = 0; k < 4; k++) t.append(static_cast<int>(c.slice.tiles[k].rawValue()));
            co["t"] = t;
            if (c.behavior >= 0) co["behavior"] = c.behavior;
            if (c.terrain >= 0) co["terrain"] = c.terrain;
            if (c.encounter >= 0) co["encounter"] = c.encounter;
            if (c.independent) co["independent"] = true;
            cellsArr.append(co);
        }
        lo["cells"] = cellsArr;
        layersArr.append(lo);
    }
    root["layers"] = layersArr;

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return fail(error, QString("Nao foi possivel gravar '%1': %2").arg(path, file.errorString()));
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) return fail(error, QString("Falha ao concluir a gravacao de '%1': %2").arg(path, file.errorString()));
    return true;
}
