#include <QHash>
#include <QMap>
#pragma once
#ifndef MOVESEDITOR_H
#define MOVESEDITOR_H

#include <QWidget>
#include <QString>
#include <QStringList>
#include <QHash>
#include <QSet>
#include <functional>

class QLineEdit;
class QPlainTextEdit;
class QComboBox;
class QTableWidget;
class QListWidget;
class QPushButton;
class QPlainTextEdit;
class QLabel;
class QPushButton;

// Pagina de moves: tabela + edicao de nome, descricao e animacao (src/data/moves_info.h)
class MovesPage : public QWidget {
public:
    explicit MovesPage(QWidget *parent = nullptr);
    void loadProject(const QString &dir);
    bool confirmLeave(); // false = cancelou
    std::function<void()> onBack;

private:
    struct Move {
        QString id, name, desc, anim, effect, arg, addfx;
        bool nameOk = false, descOk = false, animOk = false, effOk = false, argOk = false, addOk = false, argNew = false, addNew = false;
    };
    struct Edit {
        QString name, desc, anim, effect, arg, addfx;
    };

    bool parse(QString *err);
    void fillTable();
    void showMove(const QString &id);
    void onEdited();
    void updateRow(const QString &id);
    void updateInfo();
    void applyFilter();
    bool save();
    QString effName(const Move &m) const;
    QString effAnim(const Move &m) const;

    QString root;
    int nameLen = 16;
    QList<Move> moves;
    QHash<QString, int> index;
    QHash<QString, Edit> edits;
    QStringList anims;
    QSet<QString> animSet;
    QHash<QString, int> widths;
    QString cur;
    bool loading = false;

    QLineEdit *filter = nullptr;
    QTableWidget *table = nullptr;
    QLabel *idLabel = nullptr;
    QLineEdit *nameEdit = nullptr;
    QLabel *nameInfo = nullptr;
    QPlainTextEdit *descEdit = nullptr;
    QLabel *descInfo = nullptr;
    QComboBox *animBox = nullptr;
    QLabel *status = nullptr;
    QComboBox *effBox = nullptr;
    QLineEdit *argEdit = nullptr;
    QComboBox *argStatus = nullptr;
    QTableWidget *addTable = nullptr;
    QPushButton *addBtn = nullptr;
    QPushButton *dupBtn = nullptr;
    QPushButton *delBtn = nullptr;
    QStringList addEffects;
    QString curAdd;
    QLabel *effInfo = nullptr;
    // campos extras do golpe (tipo, categoria, alvo, numeros e flags)
    QHash<QString, QMap<QString, QString>> xOrig; // id -> campo -> valor original (so os editaveis)
    QHash<QString, QMap<QString, QString>> xEdit; // id -> campo -> novo valor
    QMap<QString, QWidget *> xW;
    void xShow();
    void xChanged();
    QStringList effects;
    QSet<QString> effSet;
    QPushButton *btnSave = nullptr;
    QPushButton *btnRevert = nullptr;
    QPushButton *btnBack = nullptr;
};

#endif
