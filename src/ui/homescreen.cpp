#include "homescreen.h"
#include <QToolButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QImage>
#include <QIcon>
#include <QFont>

static const int ICON_TARGET = 96;

HomeScreen::HomeScreen(QWidget *parent) : QWidget(parent) {
    auto *title = new QLabel(QString::fromUtf8("Ir para:"));
    title->setAlignment(Qt::AlignCenter);
    QFont f = title->font();
    f.setPointSize(16);
    title->setFont(f);

    btnPokemon  = makeButton(QString::fromUtf8("Pokémon"));
    btnTrainers = makeButton("Trainers");
    btnOw       = makeButton("Sprites OW");
    btnMoves    = makeButton("Moves");
    btnItems    = makeButton("Items");
    btnMaps     = makeButton("Maps");

    auto *row = new QHBoxLayout;
    row->setSpacing(20);
    row->addStretch();
    row->addWidget(btnPokemon);
    row->addWidget(btnTrainers);
    row->addWidget(btnOw);
    row->addWidget(btnMoves);
    row->addWidget(btnItems);
    row->addWidget(btnMaps);
    row->addStretch();

    auto *col = new QVBoxLayout(this);
    col->addStretch();
    col->addWidget(title);
    col->addSpacing(12);
    col->addLayout(row);
    col->addStretch();

    connect(btnPokemon,  &QToolButton::clicked, this, &HomeScreen::pokemonClicked);
    connect(btnTrainers, &QToolButton::clicked, this, &HomeScreen::trainersClicked);
    connect(btnOw,       &QToolButton::clicked, this, &HomeScreen::owClicked);
    connect(btnMoves,    &QToolButton::clicked, this, &HomeScreen::movesClicked);
    connect(btnItems,    &QToolButton::clicked, this, &HomeScreen::itemsClicked);
    connect(btnMaps,     &QToolButton::clicked, this, &HomeScreen::mapsClicked);
}

QToolButton *HomeScreen::makeButton(const QString &text) {
    auto *b = new QToolButton;
    b->setText(text);
    b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    b->setIconSize(QSize(ICON_TARGET, ICON_TARGET));
    b->setFixedSize(130, 140);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QPixmap HomeScreen::loadSprite(const QString &path, bool cropTopSquare) {
    QImage img(path);
    if (img.isNull())
        return QPixmap();
    // PNGs indexados do decomp: a cor 0 da paleta e o fundo transparente.
    if (img.format() == QImage::Format_Indexed8 && img.colorCount() > 0)
        img.setColor(0, qRgba(0, 0, 0, 0));
    img = img.convertToFormat(QImage::Format_ARGB32);
    if (cropTopSquare && img.height() > img.width())
        img = img.copy(0, 0, img.width(), img.width());
    const int maxDim = qMax(img.width(), img.height());
    const int s = qMax(1, ICON_TARGET / maxDim); // zoom inteiro mantem o pixel art nitido
    return QPixmap::fromImage(img.scaled(img.width() * s, img.height() * s,
                                         Qt::IgnoreAspectRatio, Qt::FastTransformation));
}

QPixmap HomeScreen::loadFirstFrame(const QString &path) {
    QImage img(path);
    if (img.isNull())
        return QPixmap();
    if (img.format() == QImage::Format_Indexed8 && img.colorCount() > 0)
        img.setColor(0, qRgba(0, 0, 0, 0));
    img = img.convertToFormat(QImage::Format_ARGB32);
    // tira de frames lado a lado: largura do frame = altura se a tira divide exato (32x32),
    // senao metade da altura (16x32)
    int fw = img.width();
    if (img.width() > img.height())
        fw = (img.width() % img.height() == 0) ? img.height() : img.height() / 2;
    img = img.copy(0, 0, qMin(fw, img.width()), img.height());
    const int maxDim = qMax(img.width(), img.height());
    const int s = qMax(1, ICON_TARGET / maxDim);
    return QPixmap::fromImage(img.scaled(img.width() * s, img.height() * s,
                                         Qt::IgnoreAspectRatio, Qt::FastTransformation));
}

void HomeScreen::loadProject(const QString &dir, const QPixmap &mapPreview) {
    const QString g = dir + "/graphics/";
    btnPokemon->setIcon(QIcon(loadSprite(g + "pokemon/bulbasaur/anim_front.png", true)));
    btnTrainers->setIcon(QIcon(loadSprite(g + "trainers/front_pics/hiker.png")));
    btnOw->setIcon(QIcon(loadFirstFrame(g + "object_events/pics/people/brendan/walking.png")));
    btnMoves->setIcon(QIcon(loadSprite(g + "items/icons/tm.png")));
    btnItems->setIcon(QIcon(loadSprite(g + "items/icons/potion.png")));
    if (!mapPreview.isNull()) {
        btnMaps->setIcon(QIcon(mapPreview.scaled(ICON_TARGET, ICON_TARGET,
                                                 Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    } else {
        btnMaps->setIcon(QIcon(QStringLiteral(":/icons/map.ico")));
    }
}
