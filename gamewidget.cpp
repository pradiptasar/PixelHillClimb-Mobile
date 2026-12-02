#include "gamewidget.h"
#include <QKeyEvent>
#include <QCloseEvent>
#include <QTouchEvent>
#include <QMouseEvent>
#include <QDateTime>
#include <QFont>
#include <QtMath>
#include <algorithm>
#include <cmath>

using namespace Tuning;

// ---------- palette ----------
namespace Col {
constexpr QRgb White = 0xffffff, Black = 0x000000, Gold = 0xffd23f, GoldLight = 0xfff2a8;
constexpr QRgb Red = 0xe63946, DarkRed = 0x9d1c28, Glass = 0x9ad7ff, Headlight = 0xfff7a8;
constexpr QRgb Grass = 0x6ee26e, GrassDark = 0x3f9b3f, DirtA = 0x6b4423, DirtB = 0x5a381c;
constexpr QRgb Mountain = 0x4a2f6e, SunCol = 0xffe29a, SkyBottom = 0xf5a97a;
constexpr QRgb NitroBlue = 0x3fa9f5, NitroLight = 0xbfe8ff, Flame = 0xff9f1c;
constexpr QRgb SandTop = 0xf2d98a, SandMid = 0xdcb860, SandA = 0xc9a24d, SandB = 0xb88f3a, SandSpeck = 0x9c7a2e;
constexpr QRgb ClayTop = 0xd0764a, ClayMid = 0xb35a35, ClayA = 0x8b4a2b, ClayB = 0x7a3f22, ClaySpeck = 0x5e2f19;
constexpr QRgb WaterTop = 0xbfe9ff, Water = 0x3f8fd9, WaterDeep = 0x2a5fa8, Mud = 0x4a3a28, MudB = 0x3a2c1c, Orange = 0xff8a1c;
constexpr QRgb PitDark = 0x140c1c, StoneA = 0x8a8a94, StoneB = 0x5c5c68, StoneHi = 0xc4c4d0, CloudW = 0xf8e0ec, CloudS = 0xd9a3c0, FogW = 0xffffff;
constexpr QRgb RockTop = 0xa4a4b0, RockMid = 0x7c7c88, RockA = 0x60606c, RockB = 0x545460, RockSpeck = 0x34343e;
constexpr QRgb Tyre = 0x111111, Hub = 0xaaaaaa, Spoke = 0x555555, Smoke = 0xaaaaaa;
constexpr QRgb Rope = 0x2a2a2a;
}

static const double PI = 3.14159265358979323846;

static double sstep(double e0, double e1, double x)       // smoothstep
{
    const double t = std::min(1.0, std::max(0.0, (x - e0) / (e1 - e0)));
    return t * t * (3.0 - 2.0 * t);
}

static QRgb mixRgb(QRgb a, QRgb b, double t)              // linear blend a -> b
{
    t = std::min(1.0, std::max(0.0, t));
    QRgb out = 0;
    for (int sh = 0; sh <= 16; sh += 8) {
        const double v = double((a >> sh) & 255) * (1.0 - t) + double((b >> sh) & 255) * t;
        out |= QRgb(std::min(255, std::max(0, int(v + 0.5)))) << sh;
    }
    return out;
}

// ---- biomes along the road: 0 = meadow, 1 = desert, 2 = dense forest; very long zones with smooth edges ----
static const double BIOME_START = 1500.0;
static const double BIOME_CELL = 5000.0;
static const double BIOME_EDGE = 250.0;
static int biomeOfCell(long long k)
{
    if (k < 0) return 0;
    uint32_t h = uint32_t(k) * 2654435761u + 0x3c6ef372u;
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    const uint32_t r = h % 9u;
    return r == 0 ? 0 : (r <= 4 ? 1 : 2);
}
static double biomeW(double x, int type)
{
    const long long k = (long long)std::floor((x - BIOME_START) / BIOME_CELL);
    const double d0 = (x - BIOME_START) - double(k) * BIOME_CELL, d1 = double(k + 1) * BIOME_CELL - (x - BIOME_START);
    const double cur = biomeOfCell(k) == type ? 1.0 : 0.0;
    const bool same0 = biomeOfCell(k - 1) == biomeOfCell(k), same1 = biomeOfCell(k + 1) == biomeOfCell(k);
    if (!same0 && d0 < BIOME_EDGE) { const double t = sstep(0, 1, 0.5 + 0.5 * d0 / BIOME_EDGE); const double pv = biomeOfCell(k - 1) == type ? 1.0 : 0.0; return pv + (cur - pv) * t; }
    if (!same1 && d1 < BIOME_EDGE) { const double t = sstep(0, 1, 0.5 + 0.5 * d1 / BIOME_EDGE); const double nx = biomeOfCell(k + 1) == type ? 1.0 : 0.0; return nx + (cur - nx) * t; }
    return cur;
}

// weighted blend of three colours (sunny / rainy / snowy), weights sum to 1
static QRgb blend3(QRgb s, QRgb r, QRgb n, double ws, double wr, double wn)
{
    QRgb out = 0;
    for (int sh = 0; sh <= 16; sh += 8) {
        const double v = double((s >> sh) & 255) * ws + double((r >> sh) & 255) * wr + double((n >> sh) & 255) * wn;
        out |= QRgb(std::min(255, std::max(0, int(v + 0.5)))) << sh;
    }
    return out;
}

// ---------- 3x5 pixel font ----------
struct Glyph { char c; const char *row[5]; };
static const Glyph FONT[] = {
    {' ',{"...","...","...","...","..."}},
    {'0',{"###","#.#","#.#","#.#","###"}}, {'1',{".#.","##.",".#.",".#.","###"}},
    {'2',{"###","..#","###","#..","###"}}, {'3',{"###","..#","###","..#","###"}},
    {'4',{"#.#","#.#","###","..#","..#"}}, {'5',{"###","#..","###","..#","###"}},
    {'6',{"###","#..","###","#.#","###"}}, {'7',{"###","..#",".#.",".#.",".#."}},
    {'8',{"###","#.#","###","#.#","###"}}, {'9',{"###","#.#","###","..#","###"}},
    {'A',{".#.","#.#","###","#.#","#.#"}}, {'B',{"##.","#.#","##.","#.#","##."}},
    {'C',{".##","#..","#..","#..",".##"}}, {'D',{"##.","#.#","#.#","#.#","##."}},
    {'E',{"###","#..","##.","#..","###"}}, {'F',{"###","#..","##.","#..","#.."}},
    {'G',{".##","#..","#.#","#.#",".##"}}, {'H',{"#.#","#.#","###","#.#","#.#"}},
    {'I',{"###",".#.",".#.",".#.","###"}}, {'J',{"..#","..#","..#","#.#",".#."}},
    {'K',{"#.#","#.#","##.","#.#","#.#"}}, {'L',{"#..","#..","#..","#..","###"}},
    {'M',{"#.#","###","###","#.#","#.#"}}, {'N',{"##.","#.#","#.#","#.#","#.#"}},
    {'O',{"###","#.#","#.#","#.#","###"}}, {'P',{"##.","#.#","##.","#..","#.."}},
    {'Q',{"###","#.#","#.#","###","..#"}}, {'R',{"##.","#.#","##.","#.#","#.#"}},
    {'S',{".##","#..",".#.","..#","##."}}, {'T',{"###",".#.",".#.",".#.",".#."}},
    {'U',{"#.#","#.#","#.#","#.#","###"}}, {'V',{"#.#","#.#","#.#","#.#",".#."}},
    {'W',{"#.#","#.#","###","###","#.#"}}, {'X',{"#.#","#.#",".#.","#.#","#.#"}},
    {'Y',{"#.#","#.#",".#.",".#.",".#."}}, {'Z',{"###","..#",".#.","#..","###"}},
    {'$',{".##","##.",".#.",".##","##."}}, {'/',{"..#","..#",".#.","#..","#.."}},
    {'>',{"#..",".#.","..#",".#.","#.."}}, {'+',{"...",".#.","###",".#.","..."}}, {'-',{"...","...","###","...","..."}}, {'.',{"...","...","...","...",".#."}},
    {'?',{"###","..#",".#.","...",".#."}}, {'!',{".#.",".#.",".#.","...",".#."}},
};

static const Glyph *glyphFor(char ch)
{
    static const Glyph *table[128] = {};
    static bool ready = false;
    if (!ready) {
        for (const Glyph &g : FONT) table[(unsigned char)g.c] = &g;
        ready = true;
    }
    if (ch >= 'a' && ch <= 'z') ch = char(ch - 'a' + 'A');
    const Glyph *g = ((unsigned char)ch < 128) ? table[(unsigned char)ch] : nullptr;
    return g ? g : table[(unsigned char)'?'];
}

GameWidget::GameWidget(QWidget *parent)
    : QWidget(parent), buffer(W * SS, H * SS, QImage::Format_RGB32),
      settings("PixelHillClimb", "PixelHillClimb")
{
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_AcceptTouchEvents, true);
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setMinimumSize(480, 270);
    world.setBest(settings.value("best", 0).toInt());
    world.seed(uint32_t(QDateTime::currentMSecsSinceEpoch()));
    world.reset();
    camX = 0; camY = world.car().y - 80;
    clock.start();
    lastMs = clock.elapsed();
    connect(&timer, &QTimer::timeout, this, &GameWidget::onTimer);
    timer.setTimerType(Qt::PreciseTimer);
    timer.start(8);  // poll often; physics runs at a fixed 60 Hz
}

// ---------- flow ----------
void GameWidget::startRun()
{
    world.reset();
    clearTouchInputs();
    camX = 0; camY = world.car().y - 80;
    acc = 0; bestSaved = false; overTicks = 0;
    lastFlips = 0; flipMsg = 0; lastHits = 0; bonkMsg = 0; lastSmash = 0; smashMsg = 0; flyDeny = 0;
    lastMs = clock.elapsed();
    dayPhase = 0.10;
    state = State::Playing;
}

void GameWidget::togglePause()
{
    clearTouchInputs();
    if (state == State::Playing)      state = State::Paused;
    else if (state == State::Paused)  { state = State::Playing; lastMs = clock.elapsed(); acc = 0; }
}

void GameWidget::pauseFromBackground()
{
    keys.clear();
    clearTouchInputs();
    saveBest();
    if (state == State::Playing && !world.isOver())
        state = State::Paused;
}

void GameWidget::updateCamera()
{
    const Car &car = world.car();
    camX += (car.x - 70 - camX) * 0.1;
    camY += (car.y - 80 - camY) * 0.1;
}

void GameWidget::saveBest()
{
    if (world.best() > settings.value("best", 0).toInt())
        settings.setValue("best", world.best());
}

bool GameWidget::gasHeld() const   { return touchGas   || keys.contains(Qt::Key_Right) || keys.contains(Qt::Key_D); }
bool GameWidget::brakeHeld() const { return touchBrake || keys.contains(Qt::Key_Left)  || keys.contains(Qt::Key_A); }
bool GameWidget::downHeld() const  { return touchDown  || keys.contains(Qt::Key_Down)  || keys.contains(Qt::Key_S); }
bool GameWidget::fireHeld() const  { return touchFire  || keys.contains(Qt::Key_F)     || keys.contains(Qt::Key_Space); }
bool GameWidget::nitroHeld() const { return touchNitro || keys.contains(Qt::Key_Up)    || keys.contains(Qt::Key_W) || keys.contains(Qt::Key_Shift); }

// ---------- mobile touch layout & input ----------
GameWidget::TouchLayout GameWidget::computeTouchLayout() const
{
    const double w = width();
    const double h = height();
    const double u = std::min(h / 5.2, w / 9.5);        // responsive unit scaled to screen
    const double pad = std::max(10.0, u * 0.22);
    const double gap = std::max(8.0, u * 0.18);

    const double pedalW = u * 1.45;
    const double pedalH = u * 1.15;
    const double actionW = u * 1.15;
    const double actionH = u * 0.85;
    const double topW = u * 0.82;
    const double topH = u * 0.56;

    TouchLayout L;
    // Bottom-left: BRAKE pedal and DOWN (descend/land when flying) above it
    L.brake = QRectF(pad, h - pad - pedalH, pedalW, pedalH);
    L.down  = QRectF(pad, L.brake.top() - gap - actionH, actionW, actionH);

    // Bottom-right: GAS pedal, NITRO/UP above Gas, FIRE to the left of Gas, FLY above Fire
    L.gas   = QRectF(w - pad - pedalW, h - pad - pedalH, pedalW, pedalH);
    L.nitro = QRectF(L.gas.right() - actionW, L.gas.top() - gap - actionH, actionW, actionH);
    L.fire  = QRectF(L.gas.left() - gap - actionW, h - pad - actionH, actionW, actionH);
    L.fly   = QRectF(L.fire.left(), L.fire.top() - gap - actionH, actionW, actionH);

    // Top-center/right utility strip (kept clear of the top-right HUD text by placing near top-center)
    const double topY = pad * 0.7;
    const double stripW = topW * 3 + gap * 2;
    const double stripX = (w - stripW) * 0.5;
    L.pause     = QRectF(stripX, topY, topW, topH);
    L.dayToggle = QRectF(stripX + topW + gap, topY, topW, topH);
    L.restart   = QRectF(stripX + (topW + gap) * 2, topY, topW, topH);

    return L;
}

void GameWidget::clearTouchInputs()
{
    touchGas = touchBrake = touchNitro = touchFire = touchDown = false;
    mouseDown = false;
}

void GameWidget::updateHoldFromPoints(const QVector<QPointF> &pts)
{
    touchGas = touchBrake = touchNitro = touchFire = touchDown = false;
    if (state != State::Playing || world.isOver()) return;

    const TouchLayout L = computeTouchLayout();
    for (const QPointF &pt : pts) {
        if (L.gas.contains(pt))   touchGas = true;
        if (L.brake.contains(pt)) touchBrake = true;
        if (L.nitro.contains(pt)) touchNitro = true;
        if (L.fire.contains(pt))  touchFire = true;
        if (L.down.contains(pt) && world.flying()) touchDown = true;
    }
}

void GameWidget::handleTapPress(const QPointF &pos)
{
    if (state == State::Title) {
        startRun();
        return;
    }
    if (state == State::Paused) {
        const TouchLayout L = computeTouchLayout();
        if (L.restart.contains(pos)) {
            startRun();
        } else if (L.dayToggle.contains(pos)) {
            cycleOn = !cycleOn;
        } else {
            togglePause();
        }
        return;
    }
    if (world.isOver()) {
        if (overTicks >= 25) startRun();
        return;
    }

    // Playing state: check one-shot toggle/utility buttons
    const TouchLayout L = computeTouchLayout();
    if (L.pause.contains(pos)) {
        togglePause();
    } else if (L.dayToggle.contains(pos)) {
        cycleOn = !cycleOn;
    } else if (L.restart.contains(pos)) {
        startRun();
    } else if (L.fly.contains(pos)) {
        if (!world.toggleFly() && !world.flying() && !world.isOver())
            flyDeny = 60;
    }
}

bool GameWidget::event(QEvent *e)
{
    if (e->type() == QEvent::TouchBegin ||
        e->type() == QEvent::TouchUpdate ||
        e->type() == QEvent::TouchEnd ||
        e->type() == QEvent::TouchCancel) {
        auto *te = static_cast<QTouchEvent *>(e);
        QVector<QPointF> activePts;

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        for (const QEventPoint &pt : te->points()) {
            if (pt.state() == QEventPoint::Pressed)
                handleTapPress(pt.position());
            if (pt.state() != QEventPoint::Released)
                activePts.append(pt.position());
        }
#else
        for (const QTouchEvent::TouchPoint &pt : te->touchPoints()) {
            if (pt.state() == Qt::TouchPointPressed)
                handleTapPress(pt.pos());
            if (pt.state() != Qt::TouchPointReleased)
                activePts.append(pt.pos());
        }
#endif
        if (e->type() == QEvent::TouchCancel)
            clearTouchInputs();
        else
            updateHoldFromPoints(activePts);

        te->accept();
        return true;
    }
    return QWidget::event(e);
}

void GameWidget::mousePressEvent(QMouseEvent *e)
{
    if (e->source() != Qt::MouseEventNotSynthesized) return; // ignore OS-synthesized touch->mouse duplicates
    mouseDown = true;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPointF pos = e->position();
#else
    const QPointF pos = e->localPos();
#endif
    handleTapPress(pos);
    updateHoldFromPoints({pos});
}

void GameWidget::mouseMoveEvent(QMouseEvent *e)
{
    if (!mouseDown || e->source() != Qt::MouseEventNotSynthesized) return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPointF pos = e->position();
#else
    const QPointF pos = e->localPos();
#endif
    updateHoldFromPoints({pos});
}

void GameWidget::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->source() != Qt::MouseEventNotSynthesized) return;
    clearTouchInputs();
}

// ---------- keyboard input (kept for desktop testing / hardware keyboards) ----------
void GameWidget::keyPressEvent(QKeyEvent *e)
{
    if (e->isAutoRepeat()) return;
    keys.insert(e->key());
    switch (e->key()) {
    case Qt::Key_Escape: close(); break;
    case Qt::Key_R:      startRun(); break;
    case Qt::Key_P:      togglePause(); break;
    case Qt::Key_N:      cycleOn = !cycleOn; break;
    case Qt::Key_E:      if (state == State::Playing && !world.toggleFly() && !world.flying() && !world.isOver()) flyDeny = 60; break;
    case Qt::Key_Return: case Qt::Key_Enter: case Qt::Key_Space:
        if (state == State::Title) startRun();
        else if (state == State::Paused) togglePause();
        else if (world.isOver()) startRun();
        break;
    default: break;
    }
}

void GameWidget::keyReleaseEvent(QKeyEvent *e)
{
    if (e->isAutoRepeat()) return;
    keys.remove(e->key());
}

void GameWidget::focusOutEvent(QFocusEvent *e)
{
    pauseFromBackground();
    QWidget::focusOutEvent(e);
}

void GameWidget::closeEvent(QCloseEvent *e)
{
    saveBest();
    QWidget::closeEvent(e);
}

// ---------- loop ----------
void GameWidget::onTimer()
{
    const qint64 now = clock.elapsed();
    const double dt = double(now - lastMs);
    lastMs = now;

    if (state == State::Playing) {
        acc = std::min(acc + dt, 250.0);
        Input in;
        in.gas = gasHeld();
        in.brake = brakeHeld();
        in.nitro = nitroHeld();
        in.fire = fireHeld();
        in.down = downHeld();
        while (acc >= STEP_MS) {
            world.step(in);
            updateCamera();
            acc -= STEP_MS;
        }
        if (world.flips() > lastFlips) { lastFlips = world.flips(); flipMsg = 90; }
        if (flipMsg > 0) --flipMsg;
        if (world.stoneHits() > lastHits) { lastHits = world.stoneHits(); bonkMsg = 45; }
        if (bonkMsg > 0) --bonkMsg;
        if (world.stonesDestroyed() > lastSmash) { lastSmash = world.stonesDestroyed(); smashMsg = 30; }
        if (smashMsg > 0) --smashMsg;
        if (flyDeny > 0) --flyDeny;
        if (world.isOver()) {
            if (!bestSaved) { saveBest(); bestSaved = true; }
            if (overTicks < 60) ++overTicks;
        }
    } else {
        acc = 0;
    }

    {   // clouds blow faster in windy weather
        const double wb = world.weatherBlend();
        const double wind = (world.weatherOld() == Weather::Windy ? 1.0 - wb : 0.0) + (world.weatherNew() == Weather::Windy ? wb : 0.0);
        cloudScroll += 1.0 + 7.0 * wind;
    }
    if (cycleOn && state != State::Paused)
        dayPhase = std::fmod(dayPhase + dt / (DAY_LENGTH_S * 1000.0), 1.0);
    tick++;
    this->update();
}

// ---------- drawing ----------
void GameWidget::box(QPainter &p, double x, double y, double w, double h, QRgb c, int a)
{
    if (w <= 0 || h <= 0 || a <= 0) return;
    const int x0 = qRound(x * SS), y0 = qRound(y * SS);
    const int x1 = qRound((x + w) * SS), y1 = qRound((y + h) * SS);
    QColor col(c);
    col.setAlpha(std::min(255, a));
    p.fillRect(QRect(x0, y0, std::max(1, x1 - x0), std::max(1, y1 - y0)), col);
}

void GameWidget::disc(QPainter &p, double cx, double cy, double r, QRgb c, int a)
{
    if (a <= 0 || r <= 0) return;
    const double rs = r * SS, cxs = cx * SS, cys = cy * SS;
    QColor col(c);
    col.setAlpha(std::min(255, a));
    for (int y = int(std::floor(-rs)); y <= int(std::ceil(rs)); ++y) {
        const double dy = y + 0.5;
        if (dy * dy > rs * rs) continue;
        const double w = std::sqrt(rs * rs - dy * dy);
        const int x0 = qRound(cxs - w), x1 = qRound(cxs + w);
        if (x1 > x0) p.fillRect(QRect(x0, qRound(cys) + y, x1 - x0, 1), col);
    }
}

double GameWidget::daylightLevel() const
{
    if (!cycleOn) return 1.0;
    return sstep(-0.2, 0.35, std::sin(dayPhase * 2.0 * PI));
}

void GameWidget::text(QPainter &p, const QString &s, int x, int y, QRgb col)
{
    for (QChar qc : s) {
        const Glyph *g = glyphFor(qc.toLatin1());
        for (int j = 0; j < 5; j++)
            for (int i = 0; i < 3; i++)
                if (g->row[j][i] == '#') box(p, x + i, y + j, 1, 1, col);
        x += 4;
    }
}

void GameWidget::textCentered(QPainter &p, const QString &s, int y, QRgb col)
{
    const int w = s.size() * 4 - 1;
    text(p, s, (W - w) / 2, y, col);
}

void GameWidget::drawPanel(QPainter &p, int x, int y, int w, int h)
{
    box(p, x, y, w, h, Col::Black, 190);
}

void GameWidget::drawWheel(QPainter &p, float x, float y)
{
    const double r = WHEEL_RADIUS + 0.25;
    disc(p, x, y, r, Col::Tyre);
    disc(p, x, y, r * 0.55, Col::Hub);
    const double a = tick * 0.5;
    for (int k = 0; k < 2; ++k) {
        const double d = (k == 0 ? 1.0 : -1.0) * r * 0.3;
        box(p, x + std::cos(a) * d - 0.25, y + std::sin(a) * d - 0.25, 0.5, 0.5, Col::Spoke);
    }
}

void GameWidget::drawScene(QPainter &p, bool gasing)
{
    const Car &car = world.car();

    const double wb = world.weatherBlend();
    auto wt = [&](Weather w) { return (world.weatherOld() == w ? 1.0 - wb : 0.0) + (world.weatherNew() == w ? wb : 0.0); };
    const double wS = wt(Weather::Sunny), wR = wt(Weather::Rainy), wN = wt(Weather::Snowy), wW = wt(Weather::Windy);
    auto mix3 = [&](QRgb s, QRgb r, QRgb n, QRgb w) {
        const QRgb a = blend3(s, r, n, wS, wR, wN);
        const double k = wS + wR + wN;
        return blend3(k > 0.001 ? blend3(s, r, n, wS / k, wR / k, wN / k) : a, w, w, k, wW, 0.0);
    };

    const double ph = dayPhase;
    const double sinT = std::sin(ph * 2.0 * PI);
    const double night = 1.0 - daylightLevel();
    const double twi = cycleOn ? std::max(0.0, 1.0 - std::fabs(sinT) / 0.4) : 0.0;
    const double clearSky = std::min(1.0, wS + 0.6 * wW);

    static const QRgb bands[]  = {0x2a1f4d, 0x3b2a6b, 0x5b3a8c, 0x8a4fa3, 0xd9718a, Col::SkyBottom};
    static const QRgb windy[]  = {0x3b5666, 0x4d6e80, 0x628796, 0x7ea2af, 0x9bbcc5, 0xb4d2d6};
    static const QRgb rainy[]  = {0x2b2f3a, 0x3a404d, 0x4b5260, 0x5d6572, 0x6f7885, 0x808a96};
    static const QRgb snowy[]  = {0x7d8aa0, 0x93a0b5, 0xa9b5c8, 0xbcc6d6, 0xcfd7e3, 0xdde3ec};
    static const QRgb dusk[]   = {0x2a2350, 0x4b2f78, 0x9a4a86, 0xd86a6a, 0xf08a5a, 0xf9b66e};
    static const QRgb nightSky[] = {0x03040c, 0x060a1a, 0x0a1230, 0x101a42, 0x172457, 0x1f2f66};
    QRgb sky[6];
    for (int i = 0; i < 6; i++) {
        QRgb c = mix3(bands[i], rainy[i], snowy[i], windy[i]);
        c = mixRgb(c, dusk[i], twi * 0.7 * clearSky);
        c = mixRgb(c, nightSky[i], night * 0.97);
        sky[i] = c;
        box(p, 0, i * 14, W, 15, c);
    }
    box(p, 0, 84, W, H - 84, sky[5]);

    if (night > 0.04) {
        for (int i = 0; i < 80; ++i) {
            const uint32_t hh = uint32_t(i + 1) * 2654435761u;
            const double sx = double((hh >> 8) % uint32_t(W * SS)) / SS;
            const double sy = double((hh >> 18) % uint32_t(70 * SS)) / SS;
            const bool dim = ((tick / (18 + i % 7) + i) % 5) == 0;
            const int a = int(255 * night * night * clearSky * (dim ? 0.35 : 1.0));
            const double sz = (i % 9 == 0) ? 1.0 : 0.5;
            box(p, sx, sy, sz, sz, 0xffffff, a);
        }
    }

    {
        double sh = 1.0, sx = 190, sy = 40;
        bool show = true;
        if (cycleOn) {
            show = ph < 0.5;
            const double u = ph * 2.0;
            sh = std::sin(u * PI);
            sx = 25 + 190 * u;
            sy = 88 - 66 * sh;
        }
        if (show && wS > 0.03) {
            const double b = cycleOn ? sstep(0.0, 0.55, sh) : 1.0;
            const QRgb core = cycleOn ? mixRgb(0xff5a22, 0xfff4c8, b) : Col::SunCol;
            const double r = 6.0 + 2.0 * (1.0 - b);
            const double k = wS * (0.55 + 0.45 * b);
            disc(p, sx, sy, r + 6, core, int(26 * k));
            disc(p, sx, sy, r + 3, core, int(46 * k));
            disc(p, sx, sy, r, core, int(255 * k));
        }
    }
    if (cycleOn && ph >= 0.5 && clearSky > 0.03) {
        const double u = (ph - 0.5) * 2.0, sh = std::sin(u * PI);
        const double mx = 25 + 190 * u, my = 88 - 66 * sh;
        const double k = clearSky * (0.5 + 0.5 * sstep(0.0, 0.5, sh));
        disc(p, mx, my, 11, 0xbcd0ff, int(22 * k));
        disc(p, mx, my, 8, 0xbcd0ff, int(40 * k));
        disc(p, mx, my, 5.5, 0xeef2ff, int(255 * k));
        box(p, mx - 2.5, my - 1.5, 1.5, 1.5, 0xc2cbe6, int(255 * k));
        box(p, mx + 1.0, my + 1.5, 1.0, 1.0, 0xc2cbe6, int(255 * k));
        box(p, mx + 1.5, my - 2.5, 1.0, 1.0, 0xc2cbe6, int(255 * k));
    }
    for (int i = 0; i < 7; ++i) {
        const double span = W + 80;
        double sx = i * 61.0 - camX * 0.08 - cloudScroll * (0.04 + 0.015 * (i % 3));
        sx = std::fmod(std::fmod(sx, span) + span, span) - 40;
        const int cy = 8 + (i * 13) % 36, cw = 20 + (i * 7) % 16;
        const QRgb cw1 = mixRgb(mix3(Col::CloudW, 0x6b7280, 0xffffff, 0xeef6f8), 0x39426e, night * 0.85);
        const QRgb cs1 = mixRgb(mix3(Col::CloudS, 0x4a505c, 0xc9d3e0, 0xa9c2cc), 0x242b4a, night * 0.85);
        box(p, sx + 2, cy + 4, cw - 4, 1, cs1);
        box(p, sx, cy, cw, 4, cw1);
        box(p, sx + 4, cy - 3, cw - 10, 3, cw1);
        box(p, sx + cw / 3, cy - 5, cw / 3, 2, cw1);
    }
    static double mtnTop[W * SS];
    const QRgb mtnCol = mix3(Col::Mountain, 0x3a3f52, 0x8c97b0, 0x4d6475);
    for (int i = 0; i < W * SS; i++) {
        const double xs = double(i) / SS;
        const double wx = xs + camX * 0.2;
        const double h = 62 - camY * 0.2 + std::sin(wx * 0.03) * 10 + std::sin(wx * 0.08) * 4;
        mtnTop[i] = h;
        const double mdw = biomeW(wx, 1), mfw = biomeW(wx, 2);
        box(p, xs, h, 1.0 / SS, H, mixRgb(mixRgb(mtnCol, 0xb98a52, mdw * 0.85), 0x2f5a46, mfw * 0.6));
    }
    {
        const double dull = std::min(1.0, wR * 0.6 + wN * 0.35 + wW * 0.15);
        auto S = [&](QRgb col) {
            col = mixRgb(col, 0x6f7a86, dull * 0.6);
            return mixRgb(col, 0x050a26, night * 0.8);
        };
        const double hy = 68.0 - camY * 0.2;
        static const QRgb band[5] = {0x7fd0e8, 0x4fb0dc, 0x3b9bd6, 0x2a78c0, 0x1c5aa0};
        const bool daySun = night < 0.5 && wS > 0.3;
        for (int i = 0; i < W * SS; i++) {
            const double xs = double(i) / SS, colW = 1.0 / SS;
            const double wx = xs + camX;
            const double u = xs + camX * 0.35;
            const double gy = World::baseGroundY(wx) - camY;
            const double beach = 5.0 + 1.5 * std::sin(wx * 0.05);
            const double seaBot = std::min(double(H), gy - beach);
            if (seaBot > hy) {
                const double depth = std::max(1.0, seaBot - hy);
                for (int b2 = 0; b2 < 5; ++b2)
                    box(p, xs, hy + depth * b2 / 5.0, colW, depth / 5.0 + 1.0, S(band[b2]));
                box(p, xs, hy, colW, 0.5, S(0xcfeefc));
                for (int k = 0; k < 6; ++k) {
                    const double wy = hy + 3.0 + k * 8.0;
                    if (wy >= seaBot - 0.5) break;
                    if (std::sin(u * 0.45 + tick * 0.06 * (1.0 + k * 0.2) + k * 2.1) > 0.9)
                        box(p, xs, wy, colW * 3.0, 0.5, S(0xffffff), 200);
                }
                if (daySun) {
                    const uint32_t g = (uint32_t(i) * 2654435761u + uint32_t(tick / 6) * 40503u) >> 24;
                    if (g < 6) box(p, xs, hy + 2.0 + double(g) * 5.0, colW * 2.0, 0.5, 0xfff4c8, 200);
                }
                const double lap = 0.5 + 0.5 * std::sin(tick * 0.05 + wx * 0.08);
                box(p, xs, seaBot - 1.0, colW, 1.0 + lap, S(0xe6f6ff), 230);
            }
            const double dwSea = biomeW(wx, 1);
            if (dwSea > 0.02 && seaBot > hy) {
                const double dtop = hy + 2.0 + 3.0 + std::sin(u * 0.045) * 3.0 + std::sin(u * 0.11) * 1.2;
                const int da = int(255 * dwSea);
                box(p, xs, dtop, colW, seaBot - dtop + 1.0, S(0xe3b86e), da);
                box(p, xs, dtop, colW, 1.0, S(0xf4d796), da);
                box(p, xs, hy, colW, std::max(0.5, dtop - hy), S(0xd6a860), int(da * 0.6));
            }
            if (gy - beach < H && gy > hy) {
                const double top = std::max(hy, gy - beach);
                box(p, xs, top, colW, gy - top + 1.0, S(0xe8d49a));
                box(p, xs, gy - 2.0, colW, 2.5, S(0xc9b074));
                const uint32_t sp = (uint32_t(int(std::floor(wx * SS))) * 2654435761u) >> 28;
                if (sp == 0) box(p, xs, top + 1.0, colW, 0.5, S(0xfff2c8));
            }
        }
        const long long b0 = (long long)std::floor(camX * 0.35 / 200.0) - 1;
        for (long long k = b0; k <= b0 + (long long)(W / 200.0) + 2; ++k) {
            const uint32_t hh = uint32_t(k) * 2246822519u + 0x9e3779b9u;
            if ((hh >> 7) % 100u > 65u) continue;
            const double u = double(k) * 200.0 + 30.0 + double((hh >> 14) % 140u) + std::sin(tick * 0.004 + (hh & 15)) * 6.0;
            const double bx = u - camX * 0.35, by = hy + 8.0 + double((hh >> 4) % 14u) + std::sin(tick * 0.05 + k) * 0.5;
            if (bx < -14 || bx > W + 14) continue;
            const double gyb = World::baseGroundY(bx + camX) - camY - 7.0;
            if (by + 1 > gyb) continue;
            const QRgb sail = S(0xffffff), sail2 = S(0xe9eef4), hull = S((hh >> 9) % 2 ? 0x7a3b1a : 0xb03030);
            box(p, bx - 4, by - 1.5, 8, 1.5, hull);
            box(p, bx - 3, by, 6, 0.5, S(0x3a2210));
            box(p, bx - 0.25, by - 11, 0.5, 9.5, S(0x3a2210));
            for (int r = 0; r < 8; ++r) box(p, bx + 0.5, by - 10 + r, 1.0 + r * 0.45, 1.0, r % 2 ? sail2 : sail);
            for (int r = 0; r < 5; ++r) box(p, bx - 0.5 - r * 0.5, by - 8 + r * 1.2, 0.5 + r * 0.5, 1.0, sail2);
            box(p, bx - 0.25, by - 12, 1.5, 1.0, S(Col::Red));
            box(p, bx - 4.5, by + 0.5, 9, 0.5, S(0xcfeefc), 140);
        }
    }
    const QRgb grassTop = mix3(Col::Grass, 0x4f9a55, 0xf2f8ff, 0x7fd07a), grassDark = mix3(Col::GrassDark, 0x2e6b3a, 0xc5d9e8, 0x4aa04a);
    for (int i = 0; i < W * SS; i++) {
        const double xs = double(i) / SS, colW = 1.0 / SS;
        const double wx = xs + camX;
        const double gy = World::groundY(wx) - camY;
        const bool stripe = ((long long)std::floor(wx / 6) % 2 != 0);
        const uint32_t hsh = (uint32_t(int(std::floor(wx * SS))) * 2654435761u) >> 27;
        if (World::inHole(wx)) {
            box(p, xs, gy, colW, H, Col::PitDark);
            if (!World::inHole(wx - 2) || !World::inHole(wx + 2)) box(p, xs, gy, colW, H, Col::DirtB);
            box(p, xs, gy, colW, 0.5, Col::DirtA);
            continue;
        }
        switch (World::surfaceAt(wx)) {
        case Surface::Sand:
            box(p, xs, gy, colW, 1, Col::SandTop);
            box(p, xs, gy + 1, colW, 2, Col::SandMid);
            box(p, xs, gy + 3, colW, H, stripe ? Col::SandA : Col::SandB);
            if (hsh % 5 == 0) box(p, xs, gy + 1.5 + (hsh % 7) * 0.5, colW, 0.5, Col::SandSpeck);
            break;
        case Surface::Clay:
            box(p, xs, gy, colW, 1, Col::ClayTop);
            box(p, xs, gy + 1, colW, 2, Col::ClayMid);
            box(p, xs, gy + 3, colW, H, stripe ? Col::ClayA : Col::ClayB);
            if (hsh % 4 == 0) box(p, xs, gy + 1.5 + (hsh % 8) * 0.5, colW, 1, Col::ClaySpeck);
            break;
        case Surface::Water:
            box(p, xs, gy, colW, 1.5, Col::Mud);
            box(p, xs, gy + 1.5, colW, H, stripe ? Col::MudB : Col::DirtB);
            break;
        case Surface::Stony:
            box(p, xs, gy, colW, 1, Col::RockTop);
            box(p, xs, gy + 1, colW, 2, Col::RockMid);
            box(p, xs, gy + 3, colW, H, stripe ? Col::RockA : Col::RockB);
            if (World::stonyBump(wx) < -0.6) box(p, xs, gy, colW, 0.5, Col::StoneHi);
            if (hsh % 4 == 0) box(p, xs, gy + 1.5 + (hsh % 8) * 0.5, colW, 0.5, Col::RockSpeck);
            break;
        default: {
            const double dw = biomeW(wx, 1), fw = biomeW(wx, 2);
            const QRgb gt = mixRgb(mixRgb(grassTop, 0xedc982, dw), 0x3f9a4a, fw);
            const QRgb gd = mixRgb(mixRgb(grassDark, 0xcfa35e, dw), 0x1f6b32, fw);
            const QRgb da = mixRgb(mixRgb(Col::DirtA, 0xb98a48, dw), 0x4a3418, fw);
            const QRgb db = mixRgb(mixRgb(Col::DirtB, 0xa6783c, dw), 0x3b2a12, fw);
            box(p, xs, gy, colW, 1, gt);
            box(p, xs, gy + 1, colW, 2, gd);
            box(p, xs, gy + 3, colW, H, stripe ? da : db);
            if (dw > 0.5 && hsh % 6 == 0) box(p, xs, gy + 0.5 + (hsh % 5) * 0.5, colW, 0.5, 0xf6dea0);
            break;
        }
        }
    }

    // scenery along the road
    {
        const QRgb leafA = mix3(0x2f8f4a, 0x2a5a3c, 0xdfeaf4, 0x3f9a50), leafB = mix3(0x1f6b38, 0x1e4430, 0xb9ccdd, 0x2c7a3e);
        const QRgb leafHi = mix3(0x58c46a, 0x3f7a52, 0xffffff, 0x6fcf78);
        const QRgb pinkA = mix3(0xf4a3c4, 0x8a6a7a, 0xf3e6ee, 0xf0a8c8), pinkB = mix3(0xd97aa5, 0x6e4f60, 0xd8c4d2, 0xd283ab);
        const QRgb pinkHi = mix3(0xffd6e6, 0xa88898, 0xffffff, 0xffdcea);
        const QRgb bark = 0x5a381c, barkHi = 0x7a5230;
        auto hash32 = [](long long k, uint32_t salt) {
            uint32_t h = uint32_t(k) * 2654435761u + salt;
            h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
            return h;
        };
        auto clear = [](double x) {
            return x > 70 && World::surfaceAt(x) == Surface::Normal && !World::inHole(x - 6) && !World::inHole(x + 6);
        };
        const double sway = (1.0 + 2.5 * wW) * std::sin(tick * 0.08);

        auto fruits = [&](double cx, double cy, double rx, double ry, int n, QRgb col, uint32_t seed, double fs) {
            for (int i = 0; i < n; ++i) {
                const uint32_t q = hash32(i, seed);
                const double fx = cx + (double(q % 200u) / 100.0 - 1.0) * rx * 0.85;
                const double fy = cy + (double((q >> 9) % 200u) / 100.0 - 1.0) * ry * 0.8;
                box(p, fx, fy, fs, fs, col);
            }
        };
        auto crown = [&](double cx, double cy, double r, QRgb dark, QRgb mid, QRgb hi) {
            disc(p, cx, cy, r, dark);
            disc(p, cx - r * 0.5, cy + r * 0.3, r * 0.68, mid);
            disc(p, cx + r * 0.5, cy + r * 0.2, r * 0.72, mid);
            disc(p, cx - r * 0.25, cy - r * 0.45, r * 0.5, hi);
            disc(p, cx + r * 0.35, cy - r * 0.3, r * 0.32, hi);
        };

        auto tree = [&](int kind, float sx, float gy, double sz, uint32_t h, double dk) {
            auto D = [&](QRgb c) { return dk > 0 ? mixRgb(c, mtnCol, dk) : c; };
            const QRgb lA = D(leafA), lB = D(leafB), lH = D(leafHi), bk = D(bark), bkH = D(barkHi);
            const double sw = sway * 0.12;
            switch (kind) {
            case 0: {
                const double th = 24 * sz;
                box(p, sx - 0.5, gy - 4 * sz, 1.5, 4.5 * sz, bk);
                for (int t = 0; t < 5; ++t) {
                    const double w = (3.0 + t * 2.0) * sz, y0 = gy - th + t * th * 0.17;
                    for (int r = 0; r < 5; ++r) {
                        const double ww = w * (0.3 + 0.7 * r / 4.0);
                        box(p, sx + 0.5 - ww / 2 + sw * (1 - double(t) / 5), y0 + r * th * 0.04, ww, th * 0.045 + 0.3,
                            (r == 0 || (r == 4 && t % 2)) ? lH : (r % 2 ? lA : lB));
                    }
                }
                break;
            }
            case 1: {
                const double th = 16 * sz;
                box(p, sx - 1, gy - th * 0.6, 2, th * 0.6 + 1, bk);
                crown(sx + sw * 0.8, gy - th, 6.5 * sz, lB, lA, lH);
                break;
            }
            case 2: {
                const double th = 28 * sz;
                box(p, sx - 0.5, gy - th * 0.45, 1.5, th * 0.45 + 1, bk);
                disc(p, sx + 0.25 + sw, gy - th * 0.65, 4.2 * sz, lB);
                disc(p, sx + 0.25 + sw * 1.2, gy - th * 0.82, 3.4 * sz, lA);
                disc(p, sx + sw * 1.5, gy - th, 2.4 * sz, lH);
                break;
            }
            case 3: case 4: case 8: {
                const double th = 15 * sz;
                box(p, sx - 1, gy - th * 0.55, 2, th * 0.55 + 1, bk);
                crown(sx + sw * 0.8, gy - th, 7.0 * sz, lB, lA, lH);
                const QRgb fc = kind == 3 ? Col::Red : (kind == 4 ? Col::Orange : ((h >> 4) % 2 ? 0xffe14a : 0xffa630));
                fruits(sx + sw * 0.8, gy - th, 6.5 * sz, 5.5 * sz, 7, D(fc), h, 1.0);
                if (!dk) { box(p, sx - 3 * sz, gy - 0.8, 1, 1, fc); box(p, sx + 2.5 * sz, gy - 0.8, 1, 1, fc); }
                break;
            }
            case 5: {
                const double th = 15 * sz;
                box(p, sx - 1, gy - th * 0.55, 2, th * 0.55 + 1, bk);
                crown(sx + sw * 0.8, gy - th, 7.0 * sz, D(pinkB), D(pinkA), D(pinkHi));
                if (!dk && tick % 3 == 0) box(p, sx + double((h >> 3) % 9) - 4 + sw, gy - th * 0.4 + double(tick % 40) * 0.2, 0.5, 0.5, pinkHi);
                break;
            }
            case 6: {
                const double th = 21 * sz;
                box(p, sx - 1.5, gy - th, 3, th + 1, bk);
                box(p, sx - 0.5, gy - th, 1, th, bkH);
                box(p, sx - 3, gy - 2, 7, 2, bk);
                const double cy = gy - th - 1.5 * sz;
                const double cx = sx + sw;
                disc(p, cx - 9 * sz, cy + 2, 5.5 * sz, lB);
                disc(p, cx + 9 * sz, cy + 2, 5.5 * sz, lB);
                disc(p, cx, cy, 8 * sz, lB);
                disc(p, cx - 5 * sz, cy - 1, 6 * sz, lA);
                disc(p, cx + 5 * sz, cy - 1, 6 * sz, lA);
                disc(p, cx - 2 * sz, cy - 4 * sz, 5 * sz, lH);
                disc(p, cx + 4 * sz, cy - 3.5 * sz, 3.5 * sz, lH);
                for (int v = 0; v < 6; ++v) {
                    const uint32_t q = hash32(v, h);
                    const double vx = cx + (double(q % 200u) / 100.0 - 1.0) * 9 * sz, vl = (3 + (q >> 8) % 8) * sz;
                    box(p, vx, cy + 5 * sz, 0.5, vl, lB);
                    if ((q >> 16) % 3 == 0) box(p, vx - 0.5, cy + 5 * sz + vl, 1.5, 1.5, D(0x7a3fb0));
                }
                break;
            }
            default: {
                const double th = 24 * sz, lean = ((h >> 5) % 2 ? 1.0 : -1.0) * 4 * sz;
                for (int i = 0; i < 12; ++i) {
                    const double t = double(i) / 11.0;
                    box(p, sx + lean * t * t + sw * t - 0.75, gy - th * t, 1.5, th / 11.0 + 0.6, (i % 2) ? bk : bkH);
                }
                const double tx = sx + lean + sw, ty = gy - th;
                for (int f = 0; f < 7; ++f) {
                    const double dir = (f - 3) / 3.0;
                    for (int s = 1; s <= 8; ++s) {
                        const double u = s / 8.0;
                        box(p, tx + dir * 9 * sz * u, ty - 2.5 * sz * std::sin(u * PI * 0.9) * (1.0 - std::fabs(dir) * 0.4) + 7 * sz * u * u * std::fabs(dir) + sw * u,
                            1.2, 0.7, s % 2 ? lA : lB);
                    }
                }
                box(p, tx - 1, ty + 1, 1.5, 1.5, D((h >> 7) % 2 ? 0xffd23f : 0x7a4a1c));
                box(p, tx + 1, ty + 1.5, 1.5, 1.5, D((h >> 7) % 2 ? 0xffd23f : 0x7a4a1c));
                break;
            }
            }
        };

        for (int layer = 0; layer < 3; ++layer) {
            const double STEP = layer == 0 ? 22.0 : (layer == 1 ? 30.0 : 15.0);
            const long long q0 = (long long)std::floor(camX / STEP) - 2;
            for (long long k = q0; k <= q0 + (long long)(W / STEP) + 5; ++k) {
                const uint32_t h = hash32(k, 0xf0e57u + uint32_t(layer) * 977u);
                const double x = double(k) * STEP + double(h % uint32_t(STEP));
                const double fw = biomeW(x, 2);
                if (fw < 0.05 || double((h >> 10) % 100u) > fw * 100.0 || !clear(x)) continue;
                const float sx = float(x - camX), gy = float(World::groundY(x) - camY);
                if (sx < -20 || sx > W + 20) continue;
                const double sz = 0.8 + 0.5 * double((h >> 20) % 100u) / 100.0;
                if (layer == 2) {
                    disc(p, sx, gy - 1.5, 2.8, leafB);
                    disc(p, sx - 2.2, gy - 0.6, 2.2, leafA);
                    disc(p, sx + 2.2, gy - 0.6, 2.4, leafA);
                    box(p, sx - 0.5, gy - 3.4, 1, 1, leafHi);
                    if ((h >> 3) % 5u == 0) box(p, sx + 1.5, gy - 2.5, 1, 1, ((h >> 3) % 2) ? Col::Red : 0x7a3fb0);
                    continue;
                }
                int kind = int((h >> 16) % 9u);
                if (kind == 5 || kind == 4) kind = 0;
                tree(kind, sx, gy, layer == 0 ? sz * 1.1 : sz, h, layer == 0 ? 0.45 : 0.2);
            }
        }
        {
            const double CS = 70.0;
            const long long c0 = (long long)std::floor(camX / CS) - 1;
            for (long long k = c0; k <= c0 + (long long)(W / CS) + 2; ++k) {
                const uint32_t h = hash32(k, 0xcac705u);
                const double x = double(k) * CS + double(h % uint32_t(CS));
                const double dw = biomeW(x, 1);
                if (dw < 0.5 || (h >> 9) % 100u > 70u || !clear(x)) continue;
                const float sx = float(x - camX), gy = float(World::groundY(x) - camY);
                if (sx < -12 || sx > W + 12) continue;
                const int what = int((h >> 16) % 5u);
                if (what <= 2) {
                    const double sz = 0.8 + 0.5 * double((h >> 20) % 100u) / 100.0;
                    const QRgb cg = 0x3f8f3a, cd = 0x2c6b2a, ch = 0x62b45a;
                    const double th = 16 * sz;
                    box(p, sx - 1.5, gy - th, 3, th + 0.5, cg);
                    box(p, sx - 1.5, gy - th, 0.8, th + 0.5, ch);
                    box(p, sx + 0.7, gy - th, 0.8, th + 0.5, cd);
                    box(p, sx - 1.5, gy - th - 1, 3, 1, cg);
                    if (what != 1) { box(p, sx - 5.5, gy - th * 0.62, 4, 1.8, cg); box(p, sx - 5.5, gy - th * 0.62 - 4.5 * sz, 1.8, 4.5 * sz + 1.8, cg); }
                    if (what != 0) { box(p, sx + 1.5, gy - th * 0.45, 4, 1.8, cg); box(p, sx + 3.7, gy - th * 0.45 - 4 * sz, 1.8, 4 * sz + 1.8, cg); }
                    if ((h >> 5) % 3u == 0) box(p, sx - 0.5, gy - th - 2, 1.5, 1.5, 0xf0508a);
                } else if (what == 3) {
                    const QRgb dc = 0x8a6a34, dl = 0xb08a46;
                    for (int s = -2; s <= 2; ++s) box(p, sx + s * 1.2, gy - 3 - (2 - std::abs(s)) * 0.9, 0.6, 3 + (2 - std::abs(s)) * 0.9, (s % 2) ? dc : dl);
                } else {
                    disc(p, sx, gy - 1.6, 2.6, 0xa8845a);
                    disc(p, sx + 3.0, gy - 1.0, 1.8, 0x8d6c46);
                    box(p, sx - 1.2, gy - 3.4, 1.5, 0.8, 0xc9a574);
                }
            }
        }

        const double SLOT = 300.0;
        const long long k0 = (long long)std::floor(camX / SLOT) - 1;
        for (long long k = k0; k <= k0 + (long long)(W / SLOT) + 2; ++k) {
            const uint32_t h = hash32(k, 0x51ed270bu);
            double x = double(k) * SLOT + 30.0 + double(h % 240u);
            for (int tries = 0; tries < 8 && !clear(x); ++tries) x += 10.0;
            if (!clear(x) || biomeW(x, 1) > 0.5) continue;
            const float sx = float(x - camX), gy = float(World::groundY(x) - camY);
            if (sx < -20 || sx > W + 20) continue;
            const double sz = 0.9 + 0.4 * double((h >> 20) % 100u) / 100.0;
            tree(int((h >> 16) % 9u), sx, gy, sz, h, 0.0);
            const double bx = x + ((h >> 4) % 2 ? 11.0 : -11.0);
            if ((h >> 6) % 100u < 70u && clear(bx)) {
                const float bsx = float(bx - camX), bgy = float(World::groundY(bx) - camY);
                if ((h >> 12) % 4u != 3) {
                    disc(p, bsx, bgy - 1.5, 3.2, leafB);
                    disc(p, bsx - 2.5, bgy - 0.5, 2.4, leafA);
                    disc(p, bsx + 2.5, bgy - 0.5, 2.6, leafA);
                    box(p, bsx - 1, bgy - 3.5, 1, 1, leafHi);
                    if ((h >> 3) % 3u == 0) box(p, bsx + 1.5, bgy - 2.5, 1, 1, ((h >> 3) % 2) ? Col::Red : 0x7a3fb0);
                } else {
                    box(p, bsx, bgy - 2, 1, 2, Col::White);
                    box(p, bsx - 1, bgy - 3.5, 3, 1.5, Col::Red);
                    box(p, bsx - 0.5, bgy - 3.5, 0.5, 0.5, Col::White);
                }
            }
        }
    }

    // warning signs
    {
        const long long c0 = (long long)std::floor(camX / PATCH_CELL) - 1;
        for (long long ci = c0; ci <= c0 + (long long)(W / PATCH_CELL) + 3; ++ci) {
            const Patch pa = World::patchInCell(ci);
            if (!pa.exists) continue;
            const double sx = pa.x0 - 34;
            const float x = float(sx - camX);
            if (x < -10 || x > W + 10) continue;
            const float y = float(World::groundY(sx) - camY);
            QRgb bg = Col::Gold; const char *ch = "S";
            if (pa.type == Surface::Clay)  { bg = Col::Orange;   ch = "C"; }
            if (pa.type == Surface::Water) { bg = Col::NitroBlue; ch = "W"; }
            if (pa.type == Surface::Stony) { bg = Col::StoneHi;   ch = "R"; }
            box(p, x, y - 7, 1, 7, Col::DirtA);
            box(p, x - 3, y - 15, 8, 8, Col::Black);
            box(p, x - 2, y - 14, 6, 6, bg);
            text(p, QString(ch), int(x) - 1, int(y) - 14, Col::Black);
        }
    }
    {
        const long long h0 = (long long)std::floor(camX / HOLE_CELL) - 1;
        for (long long ci = h0; ci <= h0 + (long long)(W / HOLE_CELL) + 3; ++ci) {
            const Patch ho = World::holeInCell(ci);
            if (!ho.exists) continue;
            const double sx = ho.x0 - 38;
            const float x = float(sx - camX);
            if (x < -10 || x > W + 10) continue;
            const float y = float(World::groundY(sx) - camY);
            box(p, x, y - 7, 1, 7, Col::DirtA);
            box(p, x - 3, y - 15, 8, 8, Col::Black);
            box(p, x - 2, y - 14, 6, 6, Col::Red);
            text(p, "H", int(x) - 1, int(y) - 14, Col::White);
        }
    }

    // sliding stones
    for (const Stone &st : world.stones()) {
        const float x = float(st.x - camX);
        if (x < -8 || x > W + 8) continue;
        const float y = float(World::groundY(st.x) - camY) - 1;
        const int r = int(STONE_RADIUS);
        box(p, x - r, y - 2 * r + 2, 2 * r + 1, 2 * r - 2, Col::StoneA);
        box(p, x - r + 1, y - 2 * r + 1, 2 * r - 1, 1, Col::StoneA);
        box(p, x - r + 1, y - 2 * r + 1, 2, 2, Col::StoneHi);
        box(p, x - r, y - 2, 2 * r + 1, 2, Col::StoneB);
        const int spin = int(std::floor(st.x / 3)) % 3;
        box(p, x - 1 + spin, y - r - 1, 1, 2, Col::StoneB);
    }

    // bullets & smash burst
    for (const Bullet &b : world.bullets()) {
        const float x = float(b.x - camX), y = float(b.y - camY);
        if (x < -8 || x > W + 8) continue;
        const double n = std::hypot(b.vx, b.vy) > 0.01 ? std::hypot(b.vx, b.vy) : 1.0;
        for (int k = 1; k <= 3; ++k)
            box(p, x - b.vx / n * k * 1.2 - 0.5, y - b.vy / n * k * 1.2 - 0.25, 1.0, 0.5, Col::Flame, 200 - k * 50);
        box(p, x - 1, y - 0.75, 2, 1.5, Col::GoldLight);
        box(p, x - 0.5, y - 0.5, 1, 1, Col::White);
    }
    if (world.gunFlash()) {
        const Car &fc = world.car();
        const float fx = float(fc.x - camX + std::cos(fc.a) * 11.5 * CAR_SCALE), fy = float(fc.y - camY + std::sin(fc.a) * 11.5 * CAR_SCALE - CAR_SCALE);
        box(p, fx - 1, fy - 1, 3, 2, Col::GoldLight);
        box(p, fx, fy - 2, 1, 4, Col::Flame);
    }
    if (smashMsg > 0) {
        const float bx = float(world.lastSmashX() - camX), by = float(world.lastSmashY() - camY);
        const double t = (30 - smashMsg) / 30.0;
        for (int k = 0; k < 10; ++k) {
            const double ang = k * 0.628 + 0.3, r = 2 + t * 10;
            box(p, bx + std::cos(ang) * r, by + std::sin(ang) * r * 0.8 + t * t * 6, 1.0, 1.0, k % 2 ? Col::StoneA : Col::StoneHi, int(255 * (1 - t)));
        }
    }

    // pickups
    long long first = std::max(1LL, (long long)std::floor((camX - PICKUP_START) / PICKUP_SPACING) - 1);
    for (long long i = first; i <= first + W / int(PICKUP_SPACING) + 4; i++) {
        if (world.isTaken(i)) continue;
        double wx = World::pickupX(i);
        float x = float(wx - camX); if (x < -8 || x > W + 8) continue;
        if (World::isNitro(i)) {
            float y = float(World::groundY(wx) - camY) - 13;
            box(p, x - 2, y - 5, 4, 10, Col::NitroBlue); box(p, x - 1, y - 7, 2, 2, Col::NitroLight); box(p, x - 1, y - 2, 2, 4, Col::NitroLight);
        } else {
            float y = float(World::groundY(wx) - camY) - 14;
            box(p, x - 2, y - 2, 4, 4, Col::Gold); box(p, x - 1, y - 1, 2, 2, Col::GoldLight);
        }
    }

    // fuel can
    if (world.fuelCanActive()) {
        const double wx = world.fuelCanX();
        const float x = float(wx - camX);
        if (x >= -8 && x <= W + 8) {
            const float y = float(World::groundY(wx) - camY) - 12;
            box(p, x - 3, y - 4, 6, 8, Col::Red); box(p, x - 1, y - 6, 3, 2, Col::Red); box(p, x - 1, y - 2, 3, 3, Col::White);
        } else if (x > W && world.fuel() < FUEL_LOW && (tick / 15) % 2 == 0) {
            text(p, "FUEL>", W - 24, 66, Col::Red);
        }
    }

    // car
    const float WBf = float(WHEEL_BASE);
    float cx = float(car.x - camX), c = float(std::cos(car.a)), s = float(std::sin(car.a));
    auto pt = [&](float lx, float ly, float &ox, float &oy) {
        ox = cx + c * lx - s * ly; oy = float(car.y - camY) + s * lx + c * ly;
    };
    float px, py;
    pt(-WBf / 2, 0, px, py); drawWheel(p, px, py);
    pt(WBf / 2, 0, px, py);  drawWheel(p, px, py);
    const float S = float(CAR_SCALE);
    for (int sx = -18; sx <= 19; sx++)
        for (int sy = -10; sy <= 1; sy++) {
            const int lx = int(std::floor(sx / 2.0)), ly = int(std::floor(sy / 2.0));
            const bool cab = ly < -2 && lx > -6 && lx < 3;
            const bool hood = ly >= -2;
            if (!cab && !hood) continue;
            pt(float(sx) * 0.5f * S, (float(sy) * 0.5f - 0.5f) * S, px, py);
            QRgb col = Col::Red;
            if (cab) col = (ly == -5 || lx == -5 || lx == 2) ? Col::Red : Col::Glass;
            if (ly == 0) col = Col::DarkRed;
            box(p, px, py, 0.5, 0.5, col);
        }
    pt(9.5f * S, -2.f * S, px, py); box(p, px, py, 0.5, 1, Col::Headlight);
    if (!world.isOver() && world.flying()) {
        pt(0, -7.5f * S, px, py); box(p, px - 0.25f, py, 0.5, 1.5, Col::Spoke);
        const double blade = std::fabs(std::cos(tick * 0.9)) * 8.0;
        for (float k = -float(blade); k <= float(blade); k += 0.5f) {
            pt(k * S, -9.f * S, px, py); box(p, px, py, 0.5, 0.5, (int(k * 2) % 2) ? Col::Hub : Col::Spoke);
        }
        for (int k = 0; k < 5; ++k) { pt((-3.f + k) * S, 1.5f * S, px, py); box(p, px, py, 0.5, 0.5, Col::DarkRed); }
        const int fl = 3 + tick % 3;
        for (int k = 0; k < fl; ++k) { pt((-10.5f - k) * S, -1 * S, px, py); box(p, px, py, 1.0, 1.0, k < 2 ? Col::NitroLight : Col::NitroBlue, 255 - k * 40); }
    } else if (!world.isOver() && world.boosting()) {
        const int len = 2 * (5 + (tick % 3) * 2);
        for (int k = 0; k < len; ++k) {
            pt((-10.f - k) * S, -1 * S, px, py);
            const double sz = k < 10 ? 1.0 : 0.5;
            box(p, px, py, sz, sz, k < 6 ? Col::NitroLight : (k < 10 ? Col::NitroBlue : Col::Flame));
        }
    } else if (!world.isOver() && gasing && world.fuel() > 0) {
        pt(-10 * S, -1 * S, px, py); box(p, px - 1 - (tick % 3) * 0.5, py, 1.0, 0.5, Col::Smoke);
    }

    // parachute
    if (world.chute() > 0.02) {
        const double o = world.chute();
        const double sw = std::sin(tick * 0.07) * 1.5 + car.a * 6.0;
        const double pcx = car.x - camX + sw * o, base = car.y - camY - ROOF_HEIGHT - 26.0 * o;
        const double R = 13.0 * o;
        const double rx0 = car.x - camX, ry0 = car.y - camY - ROOF_HEIGHT;
        for (int k = 0; k < 4; ++k) {
            const double ex = pcx + (-R + R * 2.0 * (k + 0.5) / 4.0) * 0.9, ey = base;
            const int n = 22;
            for (int st = 0; st <= n; ++st) {
                const double t = double(st) / n;
                box(p, ex + (rx0 + (k - 1.5) * 1.0 - ex) * t, ey + (ry0 - ey) * t, 0.5, 0.5, Col::Rope);
            }
        }
        for (double j = 0; j <= R * 0.62; j += 0.5) {
            const double w = R * std::sqrt(std::max(0.0, 1.0 - (j / (R * 0.62)) * (j / (R * 0.62))));
            for (double xx = -w; xx < w; xx += 0.5) {
                const int stripe = int(std::floor((xx + R) / (R * 2.0 / 6.0)));
                const QRgb col = (stripe % 2) ? Col::White : Col::Red;
                box(p, pcx + xx, base - j, 0.5, 0.5, j > R * 0.62 - 1 ? Col::DarkRed : col);
            }
        }
        box(p, pcx - R, base, R * 2, 0.5, Col::DarkRed);
        for (int k = 0; k < 4; ++k) box(p, pcx - R + k * R * 2.0 / 4.0, base + 0.5, R / 2.0, 0.5, Col::DarkRed);
    }

    // water overlay
    for (int i = 0; i < W * SS; i++) {
        const double xs = double(i) / SS, colW = 1.0 / SS;
        const double wx = xs + camX;
        if (World::surfaceAt(wx) != Surface::Water) continue;
        const double top = World::baseGroundY(wx) - camY - 1;
        const double bot = World::groundY(wx) - camY + 2;
        if (bot <= top) continue;
        box(p, xs, top, colW, bot - top, Col::Water, 190);
        box(p, xs, bot - 2, colW, 2, Col::WaterDeep, 220);
        box(p, xs, top, colW, 0.5, Col::WaterTop);
        if ((i + tick / 3) % 12 < 4) box(p, xs, top + 0.5, colW, 0.5, Col::WaterTop, 200);
    }

    // fog banks
    for (int i = 0; i < W * SS; i++) {
        const double xs = double(i) / SS, colW = 1.0 / SS;
        const double wx = xs + camX;
        const double d = World::fogAt(wx);
        if (d <= 0) continue;
        const double gy = World::groundY(wx) - camY;
        const double top = gy - 30 - (5 * std::sin(wx * 0.11 + tick * 0.03) + 3 * std::sin(wx * 0.27));
        box(p, xs, top, colW, gy + 3 - top, Col::FogW, int(175 * d));
        box(p, xs, top - 2, colW, 2, Col::FogW, int(90 * d));
    }

    // wheel spray / dust
    if (!world.isOver() && world.grounded() && world.surface() != Surface::Normal && std::fabs(car.vx) > 0.4) {
        const Surface sf = world.surface();
        for (int w = 0; w < 2; ++w) {
            float wx0, wy0; pt(w == 0 ? -WBf / 2 : WBf / 2, 0, wx0, wy0);
            for (int k = 0; k < 5; ++k) {
                const uint32_t r = uint32_t(tick * 31 + k * 17 + w * 7) * 2654435761u >> 24;
                const float dx = -float(r % 9) * (car.vx > 0 ? 1.f : -1.f) * 0.8f;
                const float dy = -float((r / 9) % 8) - 1.f;
                QRgb col = (sf == Surface::Water) ? Col::WaterTop : (sf == Surface::Sand ? Col::SandTop : (sf == Surface::Stony ? Col::StoneHi : Col::ClayMid));
                box(p, wx0 + dx, wy0 + dy, (r & 1) ? 1.0 : 0.5, (r & 1) ? 1.0 : 0.5, col);
            }
        }
    }

    // night tint & headlights
    if (night > 0.02) {
        for (int i = 0; i < W * SS; i++)
            box(p, double(i) / SS, mtnTop[i], 1.0 / SS, H - mtnTop[i] + 1, 0x070c24, int(150 * night));
    }
    if (night > 0.15 && !world.isOver()) {
        const int a0 = int(70 * night);
        for (int k = 0; k < 32; ++k) {
            const float d = 0.5f * k, spread = 0.4f + 0.12f * d;
            for (float j = -spread; j <= spread; j += 0.5f) {
                pt(9.5f * S + d, -2.f * S + j, px, py);
                box(p, px, py, 0.5, 0.5, Col::Headlight, int(a0 * (1.0 - k / 32.0)));
            }
        }
        pt(-9.f * S, -2.f * S, px, py);
        box(p, px, py, 1, 1, Col::Red, int(255 * night));
    }

    // weather overlays
    if (wR > 0.02) {
        box(p, 0, 0, W, H, 0x0a1224, int(45 * wR));
        const int n = int(110 * wR);
        for (int i = 0; i < n; ++i) {
            const int rx = ((i * 47 - tick) % W + W) % W, ry = (i * 61 + tick * 5) % H;
            box(p, rx, ry, 0.5, 3, 0xaad4ff, 190);
            box(p, rx + 0.5, ry - 1, 0.5, 1, 0xaad4ff, 120);
        }
    }
    if (wN > 0.02) {
        box(p, 0, 0, W, H, 0xffffff, int(22 * wN));
        const int n = int(120 * wN);
        for (int i = 0; i < n; ++i) {
            const double fx = std::fmod(i * 37.0 + tick * 0.15 + std::sin(tick * 0.04 + i) * 4 + W * 4, double(W));
            const double fy = std::fmod(i * 53.0 + tick * (0.7 + (i % 3) * 0.3), double(H));
            const double sz = (i % 4 == 0) ? 1.0 : 0.5;
            box(p, fx, fy, sz, sz, Col::White);
        }
    }
    if (wW > 0.02) {
        const int n = int(34 * wW);
        for (int i = 0; i < n; ++i) {
            const double fx = std::fmod(i * 53.0 - tick * (3.0 + (i % 4)) + W * 40, double(W + 30)) - 10;
            const int fy = 6 + (i * 37) % (H - 12);
            box(p, fx, fy, 7 + (i % 3) * 4, 0.5, 0xffffff, 120);
        }
        for (int i = 0; i < int(8 * wW); ++i) {
            const double fx = std::fmod(i * 71.0 - tick * (2.2 + (i % 3) * 0.5) + W * 40, double(W + 20)) - 6;
            const double fy = 40 + (i * 29) % 70 + std::sin(tick * 0.12 + i) * 4;
            box(p, fx, fy, 1.0, 0.5, i % 2 ? 0x6ee26e : 0xd0a040);
        }
    }

    drawHud(p);
}

void GameWidget::drawHud(QPainter &p)
{
    {
        const double wb = world.weatherBlend();
        const double snow = (world.weatherOld() == Weather::Snowy ? 1.0 - wb : 0.0) + (world.weatherNew() == Weather::Snowy ? wb : 0.0);
        if (snow > 0.02) {
            box(p, 2, 2, 94, 68, Col::Black, int(110 * snow));
            box(p, W - 52, 2, 50, 34, Col::Black, int(110 * snow));
        }
    }
    const double fuel = world.fuel();
    box(p, 4, 4, 62, 6, Col::Black);
    box(p, 5, 5, int(std::max(0.0, fuel) * 0.6), 4, fuel > 25 ? Col::Grass : Col::Red);
    text(p, "FUEL", 70, 4, Col::White);
    box(p, 4, 12, 62, 6, Col::Black);
    box(p, 5, 13, int(std::max(0.0, world.nitro()) * 0.6), 4, world.boosting() ? Col::NitroLight : Col::NitroBlue);
    text(p, "NITRO", 70, 12, Col::White);
    text(p, QString("%1M").arg(world.distance()), 4, 30, Col::White);
    {
        const double ff = world.flyFuel();
        box(p, 4, 20, 62, 6, Col::Black);
        box(p, 5, 21, int(std::max(0.0, ff) * 0.6), 4, world.flying() ? Col::NitroLight : (ff < FLY_MIN_FUEL ? Col::Red : Col::Gold));
        text(p, "FLY", 70, 20, Col::White);
    }
    text(p, QString("$%1").arg(world.coins()), 4, 38, Col::Gold);
    text(p, QString("FLIPS %1").arg(world.flips()), 4, 46, Col::Glass);
    if (state == State::Playing && !world.isOver() && world.surface() != Surface::Normal) {
        const Surface sf = world.surface();
        const char *label = sf == Surface::Sand ? "SAND! SLOW" : (sf == Surface::Clay ? "CLAY! STICKY" : (sf == Surface::Stony ? "ROCKS! BUMPY" : "WATER! SLOW"));
        const QRgb col = sf == Surface::Sand ? Col::SandTop : (sf == Surface::Clay ? Col::ClayTop : (sf == Surface::Stony ? Col::StoneHi : Col::WaterTop));
        text(p, label, 4, 54, ((tick / 10) % 2) ? col : Col::White);
    }
    if (state == State::Playing && !world.isOver() && World::fogAt(world.car().x) > 0.3)
        text(p, "FOG! CLOUDS", 4, 62, Col::White);
    if (bonkMsg > 0 && state == State::Playing)
        textCentered(p, "BONK!", 34, (bonkMsg / 5) % 2 ? Col::Red : Col::White);
    if (state == State::Playing && !world.isOver()) {
        if (world.flying())
            text(p, "FLYING  UP/DOWN  FLY LAND", 4, 78, ((tick / 14) % 2) ? Col::NitroLight : Col::White);
        else if (flyDeny > 0)
            text(p, "FLY TANK LOW", 4, 78, Col::Red);
    }
    if (smashMsg > 8 && state == State::Playing)
        textCentered(p, "SMASH!", 44, Col::StoneHi);
    text(p, QString("SMASHED %1").arg(world.stonesDestroyed()), 4, 70, Col::StoneHi);
    if (flipMsg > 0 && state == State::Playing)
        textCentered(p, "FLIP!", 24, (flipMsg / 6) % 2 ? Col::Gold : Col::White);
    text(p, QString("BEST %1M").arg(world.best()), W - 50, 4, Col::White);
    {
        const Weather dom = world.weatherBlend() > 0.5 ? world.weatherNew() : world.weatherOld();
        const char *wl = dom == Weather::Rainy ? "RAIN" : (dom == Weather::Snowy ? "SNOW" : (dom == Weather::Windy ? "WINDY" : "SUNNY"));
        const QRgb wc = dom == Weather::Rainy ? 0xaad4ff : (dom == Weather::Snowy ? Col::White : (dom == Weather::Windy ? 0xd8f2f2 : Col::Gold));
        text(p, wl, W - 50, 12, wc);
        if (world.weatherGrip() < 0.95) text(p, "SLIPPERY", W - 50, 20, Col::Glass);
        else if (world.weatherWind() > 0.01) text(p, "HEADWIND", W - 50, 20, Col::Glass);
    }

    if (cycleOn) {
        const double L = daylightLevel();
        const bool rising = dayPhase < 0.25 || dayPhase > 0.75;
        const char *tl = L > 0.9 ? "DAY" : (L < 0.1 ? "NIGHT" : (rising ? "DAWN" : "DUSK"));
        const QRgb tc = L > 0.9 ? Col::Gold : (L < 0.1 ? 0x9ab0ff : 0xff9f6a);
        text(p, tl, W - 50, 28, tc);
    }

    if (state == State::Title) {
        drawPanel(p, 36, 12, 168, 112);
        textCentered(p, "PIXEL HILL CLIMB", 20, Col::Gold);
        textCentered(p, "MOBILE EDITION", 29, Col::NitroLight);
        textCentered(p, "TAP SCREEN TO START", 42, ((tick / 20) % 2) ? Col::White : Col::GoldLight);
        textCentered(p, "LEFT BRAKE  RIGHT GAS", 56, Col::White);
        textCentered(p, "NITRO BOOST  FIRE GUN", 65, Col::NitroLight);
        textCentered(p, "FLY TOGGLE  UP/DOWN", 74, Col::Gold);
        textCentered(p, "WATCH FOR", 87, Col::White);
        textCentered(p, "SAND CLAY WATER ROCKS", 96, Col::SandTop);
        textCentered(p, "HOLES STONES FOG WEATHER", 105, Col::StoneHi);
        textCentered(p, QString("BEST %1M").arg(world.best()), 115, Col::Gold);
    } else if (state == State::Paused) {
        drawPanel(p, 64, 48, 112, 34);
        textCentered(p, "PAUSED", 55, Col::White);
        textCentered(p, "TAP SCREEN TO RESUME", 67, Col::Gold);
    } else if (world.isOver()) {
        drawPanel(p, 44, 44, 152, 42);
        textCentered(p, "GAME OVER", 51, Col::White);
        textCentered(p, QString("%1M  $%2  FLIPS %3").arg(world.distance()).arg(world.coins()).arg(world.flips()), 62, Col::Gold);
        textCentered(p, "TAP SCREEN TO RESTART", 74, Col::White);
    }
}

void GameWidget::drawTouchButton(QPainter &p, const QRectF &r, const QString &label,
                                 const QColor &accent, bool active, bool enabled) const
{
    const double radius = std::min(r.width(), r.height()) * 0.22;
    QColor fill = active ? accent : QColor(15, 18, 28);
    fill.setAlpha(enabled ? (active ? 190 : 125) : 65);

    QColor border = accent;
    border.setAlpha(enabled ? (active ? 255 : 190) : 85);

    p.setPen(QPen(border, active ? 3.0 : 2.0));
    p.setBrush(fill);
    p.drawRoundedRect(r, radius, radius);

    QFont f = p.font();
    f.setBold(true);
    f.setPixelSize(std::max(11, int(std::min(r.height() * 0.34, r.width() * 0.28))));
    p.setFont(f);

    QColor textCol = enabled ? Qt::white : QColor(200, 200, 200, 120);
    p.setPen(textCol);
    p.drawText(r, Qt::AlignCenter, label);
}

void GameWidget::drawTouchControls(QPainter &p) const
{
    if (state == State::Title) return;

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);

    const TouchLayout L = computeTouchLayout();

    // Top utility buttons (always accessible while playing or paused)
    drawTouchButton(p, L.pause, state == State::Paused ? "PLAY" : "||", QColor(220, 220, 230), state == State::Paused);
    drawTouchButton(p, L.dayToggle, cycleOn ? "DAY" : "FIX", QColor(255, 210, 63), cycleOn);
    drawTouchButton(p, L.restart, "RST", QColor(230, 80, 90), false);

    // Driving / flying controls (only during active gameplay)
    if (state == State::Playing && !world.isOver()) {
        drawTouchButton(p, L.brake, "BRAKE", QColor(230, 57, 70), brakeHeld());
        if (world.flying()) {
            drawTouchButton(p, L.down, "DOWN", QColor(154, 215, 255), downHeld());
        }

        drawTouchButton(p, L.gas, "GAS", QColor(80, 210, 95), gasHeld());

        const bool canBoost = world.flying() || world.nitro() > 0.5;
        drawTouchButton(p, L.nitro, world.flying() ? "UP" : "NITRO",
                        QColor(63, 169, 245), nitroHeld(), canBoost);

        drawTouchButton(p, L.fire, "FIRE", QColor(255, 159, 28), fireHeld());

        const bool canFly = world.flying() || world.flyFuel() >= FLY_MIN_FUEL;
        drawTouchButton(p, L.fly, world.flying() ? "LAND" : "FLY",
                        QColor(255, 210, 63), world.flying(), canFly);
    }

    p.restore();
}

void GameWidget::paintEvent(QPaintEvent *)
{
    // 1) draw the whole scene into the low-res pixel-art buffer
    {
        QPainter bp(&buffer);
        drawScene(bp, state == State::Playing && gasHeld());
    }

    // 2) scale up with nearest-neighbour for crisp chunky pixels on any mobile resolution
    QPainter p(this);
    p.fillRect(rect(), Qt::black);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);

    const double sx = double(width()) / (W * SS);
    const double sy = double(height()) / (H * SS);
    const double scale = std::max(0.5, std::min(sx, sy));
    const int tw = qRound(W * SS * scale);
    const int th = qRound(H * SS * scale);
    const QRect dst((width() - tw) / 2, (height() - th) / 2, tw, th);
    p.drawImage(dst, buffer);

    // 3) draw responsive multi-touch overlay on top
    drawTouchControls(p);
}
