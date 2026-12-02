#ifndef PHYSICS_H
#define PHYSICS_H

// Pure game simulation: no Qt, so it can be unit-tested and reused.
#include <algorithm>
#include <cstdint>
#include <unordered_set>
#include <vector>

namespace Tuning {
constexpr double STEP_MS        = 1000.0 / 60.0;   // fixed physics step

// body / wheels
constexpr double GRAVITY        = 0.14;
constexpr double CAR_SCALE      = 0.90;   // car size relative to the original sprite (sprite + body scale together)
constexpr double WHEEL_BASE     = 16.0 * CAR_SCALE;
constexpr double WHEEL_RADIUS   = 3.0 * CAR_SCALE;
constexpr double INERTIA        = 80.0 * CAR_SCALE;

// suspension (one spring-damper per wheel)
constexpr double SPRING_K       = 0.35;
constexpr double SPRING_C       = 0.35;
constexpr double SPRING_MAX     = 3.0;    // clamp on spring force per wheel
constexpr double MAX_COMPRESS   = 8.0;    // hard bump stop (px)

// drivetrain
constexpr double DRIVE_FORCE    = 0.10;   // total, split over both wheels
constexpr double BRAKE_FORCE    = 0.08;
constexpr double MAX_REVERSE    = 0.6;
constexpr double GROUND_DRAG    = 0.985;
constexpr double AIR_DRAG       = 0.999;
constexpr double AIR_SPIN       = 0.0025;
constexpr double SPIN_DAMPING   = 0.985;

// fuel
constexpr double FUEL_MAX       = 100.0;
constexpr double FUEL_GROUND    = 0.05;   // per step while driving
constexpr double FUEL_AIR       = 0.02;
constexpr double FUEL_PICKUP    = 50.0;
// fuel cans are spawned ahead of the car: after a random delay, or at once when fuel is low
constexpr double FUEL_LOW        = 30.0;
constexpr int    FUEL_DELAY_MIN  = 60 * 12;   // steps (12 s)
constexpr int    FUEL_DELAY_MAX  = 60 * 25;   // steps (25 s)
constexpr double FUEL_AHEAD_MIN  = 220.0;     // spawn distance in front of the car
constexpr double FUEL_AHEAD_MAX  = 380.0;
constexpr double FUEL_BEHIND     = 120.0;     // removed once this far behind

// nitro
constexpr double NITRO_MAX      = 100.0;
constexpr double NITRO_START    = 50.0;
constexpr double NITRO_DRAIN    = 0.5;    // per step while boosting (~3.3 s for a full tank)
constexpr double NITRO_FORCE    = 0.12;   // extra thrust, along the ground or the car's nose
constexpr double NITRO_PICKUP   = 40.0;
constexpr int    NITRO_EVERY    = 7;

// pickups
constexpr double PICKUP_START   = 150.0;
constexpr double PICKUP_SPACING = 70.0;
constexpr double PICKUP_JITTER  = 30.0;
constexpr double PICKUP_REACH   = 8.0;
constexpr double PICKUP_HEIGHT  = 14.0;

// rough terrain patches (sand / clay / water), placed on a fixed grid of cells
constexpr double PATCH_CELL      = 320.0;  // one possible patch per cell
constexpr long long PATCH_FIRST  = 2;      // first cell that may hold a patch (keeps the start clear)
constexpr int    PATCH_CHANCE    = 70;     // % of cells that hold a patch
constexpr double PATCH_LEN_MIN   = 70.0;
constexpr double PATCH_LEN_VAR   = 50.0;
constexpr double WATER_DEPTH     = 5.0;    // water patches dip into a pond this deep (px)
// per surface: speed-drag per step, drive grip (1 = full), fuel use multiplier
constexpr double SAND_DRAG  = 0.968, SAND_GRIP  = 0.70, SAND_FUEL  = 1.3;
constexpr double CLAY_DRAG  = 0.955, CLAY_GRIP  = 0.60, CLAY_FUEL  = 1.6;
constexpr double WATER_DRAG = 0.940, WATER_GRIP = 0.55, WATER_FUEL = 1.8;
// stony road: rocks stick up out of the road (a bumpy ride), plus moderate drag / grip loss
constexpr double STONY_DRAG = 0.975, STONY_GRIP = 0.75, STONY_FUEL = 1.4;
constexpr double STONY_BUMP = 1.2;    // tallest rock (px)
constexpr double STONY_ROCK = 7.0;    // rock spacing along the road (px)

// holes (gaps in the road): jump them or fall in
constexpr double HOLE_CELL       = 400.0;
constexpr long long HOLE_FIRST   = 2;
constexpr int    HOLE_CHANCE     = 45;     // % of cells
constexpr double HOLE_W_MIN      = 26.0;
constexpr double HOLE_W_VAR      = 12.0;
constexpr double HOLE_FALL       = 10.0;   // game over once the car sinks this far below the road inside a hole

// fog / cloud banks lying on the road (hide the car; no physics effect)
constexpr double FOG_CELL        = 700.0;
constexpr long long FOG_FIRST    = 2;
constexpr int    FOG_CHANCE      = 55;
constexpr double FOG_LEN_MIN     = 160.0;
constexpr double FOG_LEN_VAR     = 140.0;

// sliding stones: spawn ahead, slide down the slope (usually toward the car)
constexpr int    STONE_DELAY_MIN = 60 * 5;
constexpr int    STONE_DELAY_MAX = 60 * 10;
constexpr double STONE_AHEAD_MIN = 300.0;
constexpr double STONE_AHEAD_MAX = 420.0;
constexpr double STONE_RADIUS    = 3.5;
constexpr double STONE_SPEED_MIN = 0.9;    // initial speed toward the car
constexpr double STONE_SPEED_MAX = 1.7;
constexpr double STONE_SLOPE_ACC = 0.10;   // downhill acceleration per unit slope
constexpr double STONE_FRICTION  = 0.996;
constexpr double STONE_HIT       = 9.0 * CAR_SCALE;    // contact distance from the car body
constexpr double STONE_HIT_WHEEL = 6.5 * CAR_SCALE;
constexpr double STONE_KNOCK     = 0.30;   // car keeps this fraction of its speed
constexpr double STONE_KNOCK_VY  = 0.9;
constexpr double STONE_KNOCK_SPIN = 0.035;
constexpr double STONE_BEHIND    = 220.0;
constexpr double STONE_FAR       = 800.0;

// weather: sunny / rainy / snowy, changing over time with a cross-fade
constexpr int    WEATHER_MIN     = 60 * 18;   // steps a weather lasts (incl. the fade-in)
constexpr int    WEATHER_MAX     = 60 * 30;
constexpr int    WEATHER_FADE    = 60 * 4;    // steps to blend from one weather to the next
constexpr double RAIN_GRIP       = 0.85;      // drive/nitro traction multiplier (wet road)
constexpr double SNOW_GRIP       = 0.70;      // (icy road)
constexpr double WIND_FORCE      = 0.032;     // windy weather: constant headwind decelerating the car (ground and air)


// gun: shoots forward from the nose and smashes sliding stones
constexpr double BULLET_SPEED    = 7.0;    // muzzle speed (px per step), plus the car's own velocity
constexpr int    BULLET_LIFE     = 70;     // steps before a bullet fizzles out
constexpr int    BULLET_COOLDOWN = 14;     // steps between shots (~4 per second when held)
constexpr double BULLET_HIT      = 3.0;    // added to STONE_RADIUS for the hit test
constexpr size_t BULLET_MAX      = 12;

// flying mode (E toggles): the car hovers and flies, costing fuel; W/Up climb, S/Down descend, D/A speed up / slow down
constexpr double FLY_TANK_MAX    = 100.0;   // separate flight tank (not the driving fuel)
constexpr double FLY_START       = 25.0;    // flight fuel at the start of a run
constexpr double FLY_CAN_BONUS   = 35.0;    // each fuel can the car collects also adds this much flight fuel
constexpr double FLY_MIN_FUEL    = 8.0;     // need at least this much flight fuel to take off
constexpr double FLY_FUEL        = 0.10;    // flight fuel per step while flying (~16 s for a full tank)
constexpr double FLY_FUEL_CLIMB  = 0.05;    // extra while climbing
constexpr double FLY_CRUISE      = 2.5;     // speed it settles to with no throttle
constexpr double FLY_MAX_SPEED   = 5.0;
constexpr double FLY_MIN_SPEED   = 1.0;
constexpr double FLY_ACCEL       = 0.06;
constexpr double FLY_LIFT        = 0.12;    // vertical acceleration from W / S
constexpr double FLY_MAX_VY      = 3.2;
constexpr double FLY_CEILING     = 150.0;   // max height above the road
constexpr double FLY_LAND_CLEAR  = 12.0;    // holding S this close to the road lands the car

// parachute: opens by itself when the car drops off a hill / ledge, slows the fall and levels the car for landing
constexpr double PARA_MIN_HEIGHT = 30.0;   // opens only when at least this high above the road ...
constexpr double PARA_TRIGGER_VY = 1.8;    // ... and falling at least this fast (px per step)
constexpr double PARA_VY         = 1.0;    // terminal fall speed under the canopy
constexpr double PARA_PULL       = 0.15;   // how quickly the fall speed is pulled down to PARA_VY (per step, at full canopy)
constexpr double PARA_OPEN_STEP  = 0.10;   // canopy opening speed (full in ~10 steps)
constexpr double PARA_CLOSE_STEP = 0.10;   // canopy folding speed after landing
constexpr double PARA_LEVEL      = 0.004;  // torque turning the car parallel to the slope below
constexpr double PARA_SPIN_DAMP  = 0.88;   // extra spin damping at full canopy
constexpr double PARA_DRAG       = 0.992;  // extra horizontal drag at full canopy

// game over
constexpr double ROOF_HEIGHT    = 7.0 * CAR_SCALE;
constexpr int    ROOF_GRACE     = 20;     // steps of roof contact (~1/3 s)
constexpr double FALL_LIMIT     = 60.0;
}

enum class Weather { Sunny, Rainy, Snowy, Windy };
enum class Surface { Normal, Sand, Clay, Water, Stony };

struct Patch { bool exists; Surface type; double x0, x1; };

struct Stone { double x, vx; };


struct Car { double x, y, vx, vy, a, va; };
struct Input { bool gas = false; bool brake = false; bool nitro = false; bool fire = false; bool down = false; };
struct Bullet { double x, y, vx, vy; int age; };

class World
{
public:
    World() { reset(); }

    void reset();                       // keeps best score
    void step(const Input &in);

    // terrain / pickups (stateless, endless)
    static double groundY(double x);
    static double groundSlope(double x);
    static double baseGroundY(double x);               // terrain without the water pond dips
    static Patch  patchInCell(long long cell);         // stateless, endless
    static Surface surfaceAt(double x);
    static double waterDip(double x);
    static double stonyBump(double x);                 // <= 0: how far rocks stick up above the road (0 outside stony patches)
    static Patch  holeInCell(long long cell);          // type is unused; x0..x1 is the gap
    static bool   inHole(double x);
    static Patch  fogInCell(long long cell);
    static double fogAt(double x);                     // 0..1 fog density
    static double weatherWind(Weather w) { return w == Weather::Windy ? Tuning::WIND_FORCE : 0.0; }
    static double weatherGrip(Weather w) { return w == Weather::Rainy ? Tuning::RAIN_GRIP : (w == Weather::Snowy ? Tuning::SNOW_GRIP : 1.0); }
    static double pickupX(long long i);
    static bool   isNitro(long long i) { return i % Tuning::NITRO_EVERY == 3; }   // the rest are coins

    const Car &car() const { return car_; }
    double fuel() const { return fuel_; }
    int  distance() const { return dist_; }
    int  best() const { return best_; }
    void setBest(int b) { best_ = b; }
    int  coins() const { return coins_; }
    double nitro() const { return nitro_; }
    bool boosting() const { return boosting_; }
    int  flips() const { return flips_; }
    bool   fuelCanActive() const { return canActive_; }
    double fuelCanX() const { return canX_; }
    void placeCar(double x);                   // tests: car at rest on the ground at x
    void setFuel(double f) { fuel_ = f; }     // for tests / debugging
    void seed(uint32_t s) { rng_ = s ? s : 1; }
    bool isOver() const { return over_; }
    bool grounded() const { return grounded_; }
    // weather: the world is blending from weatherOld() to weatherNew(); blend is 0..1
    Weather weatherOld() const { return wOld_; }
    Weather weatherNew() const { return wNew_; }
    double  weatherBlend() const { return double(wBlend_) / Tuning::WEATHER_FADE; }
    double  weatherGrip() const { const double t = weatherBlend(); return weatherGrip(wOld_) * (1 - t) + weatherGrip(wNew_) * t; }
    double  weatherWind() const { const double t = weatherBlend(); return weatherWind(wOld_) * (1 - t) + weatherWind(wNew_) * t; }
    void setWeather(Weather w) { wOld_ = wNew_ = w; wBlend_ = Tuning::WEATHER_FADE; wTimer_ = 1 << 30; }   // tests / debugging
    const std::vector<Stone> &stones() const { return stones_; }
    int stoneHits() const { return stoneHits_; }
    const std::vector<Bullet> &bullets() const { return bullets_; }
    int  stonesDestroyed() const { return smashed_; }
    double lastSmashX() const { return smashX_; }
    double lastSmashY() const { return smashY_; }
    int  shots() const { return shots_; }
    bool gunFlash() const { return gunCool_ > Tuning::BULLET_COOLDOWN - 3; }
    void addStone(double x, double vx) { stones_.push_back({x, vx}); }   // tests / debugging
    Surface surface() const { return surface_; }       // what the wheels are on now
    // flying mode
    bool flying() const { return flying_; }
    double chute() const { return chute_; }            // 0 = packed, 1 = fully open canopy
    bool chuteOut() const { return chuteOut_; }        // deployed (opening or open)
    double flyFuel() const { return flyFuel_; }
    void setFlyFuel(double f) { flyFuel_ = std::min(Tuning::FLY_TANK_MAX, std::max(0.0, f)); }
    bool toggleFly();                                  // true if the mode changed (take-off needs fuel, not over)
    double height() const;                             // car height above the road (px)
    bool isTaken(long long i) const { return taken_.count(i) != 0; }

private:
    void integrate(const Input &in);
    void updateChute();
    void checkGameOver();
    void checkPickups(double prevX);
    void updateFuelCan();
    void updateStones();
    void updateBullets(const Input &in);
    void flyStep(const Input &in);
    void stopFly();
    void updateWeather();
    uint32_t nextRand();
    double randRange(double lo, double hi);

    Car car_{};
    double fuel_ = Tuning::FUEL_MAX;
    double nitro_ = Tuning::NITRO_START, airRot_ = 0;
    int dist_ = 0, best_ = 0, coins_ = 0, roofCt_ = 0, flips_ = 0;
    bool over_ = false, grounded_ = false, boosting_ = false;
    Surface surface_ = Surface::Normal;
    Weather wOld_ = Weather::Sunny, wNew_ = Weather::Sunny; int wBlend_ = Tuning::WEATHER_FADE, wTimer_ = 0;
    std::vector<Bullet> bullets_; int gunCool_ = 0, smashed_ = 0, shots_ = 0; double smashX_ = 0, smashY_ = 0;
    std::vector<Stone> stones_; int stoneTimer_ = 0, stoneHits_ = 0;
    bool chuteOut_ = false; double chute_ = 0;
    bool flying_ = false; double flyFuel_ = Tuning::FLY_START;
    bool canActive_ = false; double canX_ = 0; int canTimer_ = 0;
    uint32_t rng_ = 2463534242u;   // kept across resets so every run differs
    std::unordered_set<long long> taken_;
};

#endif
