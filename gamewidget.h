#ifndef GAMEWIDGET_H
#define GAMEWIDGET_H

#include <QWidget>
#include <QTimer>
#include <QElapsedTimer>
#include <QSet>
#include <QPainter>
#include <QImage>
#include <QSettings>
#include <QRectF>
#include <QPointF>
#include <QVector>
#include "physics.h"

class QTouchEvent;
class QMouseEvent;

class GameWidget : public QWidget
{
    Q_OBJECT
public:
    explicit GameWidget(QWidget *parent = nullptr);

public slots:
    void pauseFromBackground();

protected:
    bool event(QEvent *e) override;
    void paintEvent(QPaintEvent *) override;
    void keyPressEvent(QKeyEvent *e) override;
    void keyReleaseEvent(QKeyEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;
    void closeEvent(QCloseEvent *e) override;

private slots:
    void onTimer();

private:
    enum class State { Title, Playing, Paused };

    struct TouchLayout {
        QRectF brake;
        QRectF down;
        QRectF gas;
        QRectF nitro;
        QRectF fire;
        QRectF fly;
        QRectF pause;
        QRectF dayToggle;
        QRectF restart;
    };

    // game flow
    void startRun();
    void togglePause();
    void updateCamera();
    void saveBest();
    bool gasHeld() const;
    bool brakeHeld() const;
    bool nitroHeld() const;
    bool fireHeld() const;
    bool downHeld() const;

    // mobile touch handling
    TouchLayout computeTouchLayout() const;
    void updateHoldFromPoints(const QVector<QPointF> &pts);
    void handleTapPress(const QPointF &pos);
    void clearTouchInputs();
    void drawTouchControls(QPainter &p) const;
    void drawTouchButton(QPainter &p, const QRectF &r, const QString &label,
                         const QColor &accent, bool active, bool enabled = true) const;

    // drawing (into the low-res buffer)
    void drawScene(QPainter &p, bool gasing);
    void drawHud(QPainter &p);
    void drawPanel(QPainter &p, int x, int y, int w, int h);
    void box(QPainter &p, double x, double y, double w, double h, QRgb c, int a = 255);
    void disc(QPainter &p, double cx, double cy, double r, QRgb c, int a = 255);
    double daylightLevel() const;          // 1 = full day, 0 = full night
    void drawWheel(QPainter &p, float x, float y);
    void text(QPainter &p, const QString &s, int x, int y, QRgb col);
    void textCentered(QPainter &p, const QString &s, int y, QRgb col);

    static const int W = 240, H = 135;     // game view, in "game pixels"
    static const int SS = 2;               // buffer sub-pixels per game pixel (higher = finer pixels)
    static constexpr double DAY_LENGTH_S = 100.0;   // seconds for one full sunrise -> night -> sunrise

    World world;
    State state = State::Title;
    QImage buffer;
    QTimer timer;
    QElapsedTimer clock;
    qint64 lastMs = 0;
    double acc = 0;
    int tick = 0;
    double cloudScroll = 0;           // cloud drift position (speeds up in wind)
    double dayPhase = 0.10;           // 0 = sunrise, 0.25 = noon, 0.5 = sunset, 0.75 = midnight
    bool cycleOn = true;              // toggles the day/night cycle (off = permanent day)

    QSet<int> keys;
    // multi-touch virtual controls state
    bool touchGas = false;
    bool touchBrake = false;
    bool touchNitro = false;
    bool touchFire = false;
    bool touchDown = false;
    bool mouseDown = false;

    double camX = 0, camY = 0;
    bool bestSaved = false;
    int overTicks = 0;                // brief delay after game over before tap-to-restart activates
    int lastFlips = 0, flipMsg = 0;
    int flyDeny = 0;                  // frames left of the 'cannot fly' message
    int lastSmash = 0, smashMsg = 0;  // stones destroyed seen / burst animation (frames left)
    int lastHits = 0, bonkMsg = 0;    // stone hits seen / BONK popup (frames left)
    QSettings settings;
};

#endif // GAMEWIDGET_H
