#pragma once
#ifndef ITEMSPAGE_H
#define ITEMSPAGE_H

#include <QImage>
#include <QCheckBox>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTabWidget;
class SpriteEditorTab;

// Pagina de itens: lista lateral por ID (menor -> maior) + painel de edicao
// (nome, preco, descricao) + icone (importar, exportar, editar em outra aba).
class ItemsPage : public QWidget {
    Q_OBJECT
public:
    explicit ItemsPage(QWidget *parent = nullptr);
    void loadProject(const QString &dir); // so le se ainda nao leu este projeto
    bool confirmLeave();                  // false = o usuario cancelou

signals:
    void backClicked();

private:
    struct Item {
        QString id;
        int num = -1;
        int order = 0;
        QString name, desc, priceText, descSym, iconRel, palRel;
        QString holdEffect, holdParam;
        QString pocket, itemType;
        qint64 price = 0;
        bool nameEd = false, priceEd = false, descEd = false, dup = false, hasPlural = false;
        bool holdEd = false;
        bool pocketEd = false, typeEd = false;
        bool battleEd = false, fieldEd = false;
        bool sortEd = false, impEd = false, flingEd = false;
        bool notEd = false, plEd = false;
        QString notText, plText;
        QString sortType, impText, flingText;
        QString battleUse, fieldUse;
    };
    struct Edit {
        QString name, desc, holdEffect, holdParam;
        QString battleUse, fieldUse;
        QString sortType, impText, flingText;
        QString notText, plText;
        QString pocket, itemType;
        qint64 price = 0;
    };

    bool parseProject(QString *err);
    void reloadAll();
    void createNewItem();
    void refreshList();
    QString listText(const Item &it) const;
    void showItem(const QString &id);
    void clearDetails();
    void onEdited();
    void updateDescInfo();
    void markListItem(const QString &id);
    bool isDirty() const;
    void updateDirtyUi();
    bool saveAll();
    bool saveItems(QString *err);
    void revertCurrent();
    void setStatus(const QString &msg, bool warning = false);
    void renderIcon();
    QImage loadIcon(QVector<QRgb> *pal, QString *err) const;
    bool confirmShared(const QString &rel);
    void importIcon();
    void exportIcon();
    void openEditor();
    SpriteEditorTab *editorFor(const QString &rel) const;
    void closeEditorTabs();

    QString projectDir, currentId, lastDir;
    bool loaded = false, loading = false;
    int nameMax = 20;
    QMap<QString, Item> items;
    QStringList sortedIds;
    QStringList holdList;
    QStringList pocketList, typeList;
    QStringList battleList, fieldList;
    QStringList sortList;
    QMap<QString, Edit> pending;           // edicoes de texto ainda nao gravadas
    QMap<QString, QImage> pendingIcons;    // PNG (relativo) -> imagem Indexed8 ainda nao gravada
    QMap<QString, QStringList> iconUsers;  // PNG (relativo) -> IDs que usam

    QTabWidget *tabs = nullptr;
    QLineEdit *searchEdit = nullptr;
    QListWidget *list = nullptr;
    QPushButton *backBtn = nullptr, *reloadBtn = nullptr, *saveBtn = nullptr, *revertBtn = nullptr;
    QPushButton *importBtn = nullptr, *exportBtn = nullptr, *editBtn = nullptr;
    QLabel *titleLabel = nullptr, *idLabel = nullptr, *descInfo = nullptr, *noteLabel = nullptr;
    QLabel *iconLabel = nullptr, *iconInfo = nullptr, *statusLabel = nullptr;
    QLineEdit *nameEdit = nullptr;
    QComboBox *holdCombo = nullptr;
    QLabel *holdLabel = nullptr;
    QPushButton *holdBtn = nullptr;
    QPushButton *newBtn = nullptr;
    QComboBox *pocketCombo = nullptr;
    QComboBox *battleCombo = nullptr;
    QComboBox *fieldCombo = nullptr;
    QComboBox *sortCombo = nullptr;
    QComboBox *impCombo = nullptr;
    QLineEdit *flingEdit = nullptr;
    QCheckBox *notCheck = nullptr;
    QLineEdit *plEdit = nullptr;
    QComboBox *typeCombo = nullptr;
    QLabel *typeHelp = nullptr;
    QLineEdit *paramEdit = nullptr;
    QSpinBox *priceSpin = nullptr;
    QPlainTextEdit *descEdit = nullptr;
};

#endif // ITEMSPAGE_H
