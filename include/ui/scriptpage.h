#pragma once
#ifndef SCRIPTPAGE_H
#define SCRIPTPAGE_H

#include <QWidget>
#include <QString>
#include <QStringList>
#include <QHash>
#include <QList>

class QPlainTextEdit;
class QLabel;
class QPushButton;

// Editor de um bloco "script Label { ... }" de um scripts.pory, mais os blocos que ele referencia (text, movement, outros scripts)
class ScriptPage : public QWidget {
    Q_OBJECT
public:
    explicit ScriptPage(QWidget *parent = nullptr);
    void openLabel(const QString &label, const QStringList &paths);
    bool confirmLeave(); // false = cancelar

signals:
    void backClicked();

private:
    struct Seg {
        QString label;
        QString path;
        QString text;
    };

    bool save();
    bool isDirty() const;
    QString buildText() const;
    static bool findBlock(const QString &text, const QString &label, int &start, int &end);
    static QString blankStringsAndComments(const QString &t);
    static QStringList collectRelated(const QString &block);

    QPlainTextEdit *edit = nullptr;
    QLabel *info = nullptr;
    QPushButton *btnSave = nullptr;
    QPushButton *btnBack = nullptr;
    QList<Seg> segs;
    QHash<QString, bool> crlf;
    QString shown;
    QString rootLabel;
};

#endif
