#pragma once
#ifndef HOMESCREEN_H
#define HOMESCREEN_H

#include <QWidget>
#include <QString>
#include <QPixmap>

class QToolButton;

class HomeScreen : public QWidget {
    Q_OBJECT
public:
    explicit HomeScreen(QWidget *parent = nullptr);
    void loadProject(const QString &projectDir, const QPixmap &mapPreview);

signals:
    void pokemonClicked();
    void trainersClicked();
    void owClicked();
    void movesClicked();
    void itemsClicked();
    void mapsClicked();

private:
    QToolButton *makeButton(const QString &text);
    QPixmap loadSprite(const QString &path, bool cropTopSquare = false);
    QPixmap loadFirstFrame(const QString &path);

    QToolButton *btnPokemon = nullptr;
    QToolButton *btnTrainers = nullptr;
    QToolButton *btnOw = nullptr;
    QToolButton *btnMoves = nullptr;
    QToolButton *btnItems = nullptr;
    QToolButton *btnMaps = nullptr;
};

#endif // HOMESCREEN_H
