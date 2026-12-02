#include "physics.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

using namespace Tuning;
static const double PI = 3.14159265358979323846;

// Endless terrain from a formula. Amplitude is capped so the slope never exceeds
// ~0.85 (~40 degrees) however far you drive.
double World::baseGroundY(double x)
{
    double d = std::max(0.0, x) / 1000.0;
    double amp = 12.0 + std::min(d, 5.0);
    double flat = std::min(1.0, std::max(0.0, x / 120.0));
    double ramp = std::min(1.0, std::max(0.0, x / 1500.0));
    double hills = std::sin(x * 0.02) * amp + std::sin(x * 0.047) * amp * 0.30;
    double swell = ramp * (std::sin(x * 0.004) * 45.0 + std::sin(x * 0.0011) * 80.0);
    return 90.0 - flat * (hills + swell);
}

double World::groundY(double x)
{
    return baseGroundY(x) + waterDip(x) + stonyBump(x);
}

// One patch per 320 px cell, decided by a hash of the cell index (deterministic).
Patch World::patchInCell(long long cell)
{
    Patch p{false, Surface::Normal, 0, 0};
    if (cell < PATCH_FIRST) return p;
    uint32_t h = uint32_t(cell) * 2246822519u + 374761393u;
    h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
    if (int(h % 100u) >= PATCH_CHANCE) return p;
    const uint32_t k = h >> 8;
    p.exists = true;
    p.x0 = double(cell) * PATCH_CELL + 40.0 + double(k % 60u);
    p.x1 = p.x0 + PATCH_LEN_MIN + double((k / 64u) % uint32_t(PATCH_LEN_VAR));
    switch ((k / 4096u) % 4u) {
    case 0:  p.type = Surface::Sand;  break;
    case 1:  p.type = Surface::Clay;  break;
    case 2:  p.type = Surface::Water; break;
    default: p.type = Surface::Stony; break;
    }
    return p;
}

static uint32_t cellHash(long long cell, uint32_t salt)
{
    uint32_t h = uint32_t(cell) * 2654435761u + salt;
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
    return h;
}

// Holes sit on their own grid and are never placed on a sand/clay/water patch.
Patch World::holeInCell(long long cell)
{
    Patch p{false, Surface::Normal, 0, 0};
    if (cell < HOLE_FIRST) return p;
    const uint32_t h = cellHash(cell, 0x9e3779b9u);
    if (int(h % 100u) >= HOLE_CHANCE) return p;
    const uint32_t k = h >> 8;
    p.x0 = double(cell) * HOLE_CELL + 60.0 + double(k % 120u);
    p.x1 = p.x0 + HOLE_W_MIN + double((k / 128u) % uint32_t(HOLE_W_VAR));
    const long long a = (long long)std::floor((p.x0 - 60.0) / PATCH_CELL);
    const long long b = (long long)std::floor((p.x1 + 60.0) / PATCH_CELL);
    for (long long i = a; i <= b; ++i) {
        const Patch q = patchInCell(i);
        if (q.exists && q.x1 > p.x0 - 60.0 && q.x0 < p.x1 + 60.0) return p;   // keep clear of patches
    }
    p.exists = true;
    return p;
}

bool World::inHole(double x)
{
    if (x < 0) return false;
    const Patch p = holeInCell((long long)std::floor(x / HOLE_CELL));
    return p.exists && x >= p.x0 && x <= p.x1;
}

Patch World::fogInCell(long long cell)
{
    Patch p{false, Surface::Normal, 0, 0};
    if (cell < FOG_FIRST) return p;
    const uint32_t h = cellHash(cell, 0x85ebca6bu);
    if (int(h % 100u) >= FOG_CHANCE) return p;
    const uint32_t k = h >> 8;
    p.exists = true;
    p.x0 = double(cell) * FOG_CELL + 50.0 + double(k % 150u);
    p.x1 = p.x0 + FOG_LEN_MIN + double((k / 256u) % uint32_t(FOG_LEN_VAR));
    return p;
}

double World::fogAt(double x)
{
    if (x < 0) return 0;
    const Patch p = fogInCell((long long)std::floor(x / FOG_CELL));
    if (!p.exists || x < p.x0 || x > p.x1) return 0;
    const double t = (x - p.x0) / (p.x1 - p.x0);
    return std::min(1.0, 3.0 * std::sin(PI * t));
}

Surface World::surfaceAt(double x)
{
    if (x < 0) return Surface::Normal;
    const Patch p = patchInCell((long long)std::floor(x / PATCH_CELL));
    return (p.exists && x >= p.x0 && x <= p.x1) ? p.type : Surface::Normal;
}

double World::waterDip(double x)
{
    if (x < 0) return 0;
    const Patch p = patchInCell((long long)std::floor(x / PATCH_CELL));
    if (!p.exists || p.type != Surface::Water || x < p.x0 || x > p.x1) return 0;
    const double t = (x - p.x0) / (p.x1 - p.x0);
    const double s = std::sin(PI * t);
    return WATER_DEPTH * s * s;                       // smooth bowl, zero at both banks
}

// Rocks on a stony patch: one bump per STONY_ROCK px, each with its own (hashed) height.
// They grow in from both ends of the patch, so the road is smooth at the edges.
double World::stonyBump(double x)
{
    if (x < 0) return 0;
    const Patch p = patchInCell((long long)std::floor(x / PATCH_CELL));
    if (!p.exists || p.type != Surface::Stony || x < p.x0 || x > p.x1) return 0;
    const double t = (x - p.x0) / (p.x1 - p.x0);
    const double env = std::min(1.0, 4.0 * std::sin(PI * t));
    const double u = x / STONY_ROCK;
    const long long k = (long long)std::floor(u);
    const double s = std::sin(PI * (u - double(k)));
    const double hgt = 0.35 + 0.65 * double(cellHash(k, 0xc2b2ae35u) % 1000u) / 999.0;
    const double hill = std::fabs(baseGroundY(x + 2) - baseGroundY(x - 2)) / 4.0;
    const double flat = std::max(0.0, 1.0 - hill / 1.0);   // rocks fade out on steep hills so the road never gets too steep
    return -STONY_BUMP * env * flat * hgt * s * s;     // negative = up (y grows downward)
}

double World::groundSlope(double x)
{
    return (groundY(x + 2) - groundY(x - 2)) / 4.0;   // dy/dx, y grows downward
}

double World::pickupX(long long i)
{
    uint32_t h = uint32_t(i) * 2654435761u;
    h ^= h >> 15;
    return PICKUP_START + double(i) * PICKUP_SPACING + double(h % uint32_t(PICKUP_JITTER));
}

uint32_t World::nextRand()
{
    rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;   // xorshift32
    return rng_;
}

double World::randRange(double lo, double hi)
{
    return lo + (nextRand() % 100000u) / 100000.0 * (hi - lo);
}

void World::reset()
{
    car_ = {40.0, groundY(40.0) - 8.0, 0, 0, 0, 0};
    fuel_ = FUEL_MAX; nitro_ = NITRO_START; dist_ = 0; coins_ = 0; roofCt_ = 0;
    flips_ = 0; airRot_ = 0; chuteOut_ = false; chute_ = 0;
    over_ = false; grounded_ = false; boosting_ = false; surface_ = Surface::Normal;
    canActive_ = false;
    canTimer_ = int(randRange(FUEL_DELAY_MIN, FUEL_DELAY_MAX));
    taken_.clear();
    wOld_ = wNew_ = Weather::Sunny; wBlend_ = WEATHER_FADE;
    wTimer_ = int(randRange(WEATHER_MIN, WEATHER_MAX));
    flying_ = false; flyFuel_ = FLY_START;
    stones_.clear(); stoneHits_ = 0;
    bullets_.clear(); gunCool_ = 0; smashed_ = 0; shots_ = 0;
    stoneTimer_ = int(randRange(STONE_DELAY_MIN, STONE_DELAY_MAX));
}

void World::placeCar(double x)
{
    car_ = {x, groundY(x) - 8.0, 0, 0, 0, 0};
    roofCt_ = 0; over_ = false; chuteOut_ = false; chute_ = 0;
    flying_ = false;
}

void World::step(const Input &in)
{
    if (over_) return;
    const double prevX = car_.x;
    if (flying_) flyStep(in);
    else integrate(in);
    checkGameOver();
    updateFuelCan();
    updateStones();
    updateBullets(in);
    updateWeather();
    checkPickups(prevX);
    dist_ = std::max(dist_, int(car_.x / 10));
    best_ = std::max(best_, dist_);
}

// Each wheel is a spring-damper pushing along the ground normal. Forces on the
// wheels become linear and angular acceleration of the rigid body.
void World::integrate(const Input &in)
{
    const bool gas = in.gas && fuel_ > 0;
    const bool boost = in.nitro && nitro_ > 0;
    boosting_ = boost;
    double ax = 0, ay = GRAVITY, alpha = 0, excess = 0;
    grounded_ = false;
    double dragSum = 0, fuelSum = 0; int touching = 0;
    Surface under = Surface::Normal;

    const double wgrip = weatherGrip();
    const double c = std::cos(car_.a), s = std::sin(car_.a);
    for (int w = 0; w < 2; ++w) {
        const double lx = (w == 0 ? -0.5 : 0.5) * WHEEL_BASE;
        const double rx = c * lx, ry = s * lx;             // offset from centre
        const double wx = car_.x + rx, wy = car_.y + ry;
        if (World::inHole(wx)) continue;                    // no road under this wheel
        const double pen = wy - (groundY(wx) - WHEEL_RADIUS);
        if (pen <= 0) continue;
        grounded_ = true;

        const Surface sf = World::surfaceAt(wx);
        double grip = wgrip, drag = GROUND_DRAG, fuelMul = 1.0;
        if (sf == Surface::Sand)       { grip = SAND_GRIP * wgrip;  drag = SAND_DRAG;  fuelMul = SAND_FUEL;  }
        else if (sf == Surface::Clay)  { grip = CLAY_GRIP * wgrip;  drag = CLAY_DRAG;  fuelMul = CLAY_FUEL;  }
        else if (sf == Surface::Water) { grip = WATER_GRIP * wgrip; drag = WATER_DRAG; fuelMul = WATER_FUEL; }
        else if (sf == Surface::Stony) { grip = STONY_GRIP * wgrip; drag = STONY_DRAG; fuelMul = STONY_FUEL; }
        if (sf != Surface::Normal) under = sf;
        dragSum += drag; fuelSum += fuelMul; ++touching;

        const double g = groundSlope(wx), inv = 1.0 / std::sqrt(1.0 + g * g);
        const double tx = inv,   ty = g * inv;             // forward tangent
        const double nx = g * inv, ny = -inv;              // up normal

        const double wvx = car_.vx - car_.va * ry, wvy = car_.vy + car_.va * rx;
        const double vn = wvx * nx + wvy * ny;             // >0 = leaving ground
        double mag = SPRING_K * pen * inv - SPRING_C * vn;
        mag = std::min(SPRING_MAX, std::max(0.0, mag));

        double fd = 0;
        if (gas) fd += grip * DRIVE_FORCE / 2;
        if (boost) fd += grip * NITRO_FORCE / 2;
        if (in.brake && car_.vx > -MAX_REVERSE) fd -= BRAKE_FORCE / 2;

        // spring force acts at the wheel (makes torque); drive/brake act through
        // the centre of mass so throttle alone cannot flip the car backwards
        const double fx = nx * mag, fy = ny * mag;
        ax += fx + tx * fd; ay += fy + ty * fd;
        alpha += (rx * fy - ry * fx) / INERTIA;
        excess = std::max(excess, pen - MAX_COMPRESS);
    }

    if (grounded_) {
        if (gas) fuel_ -= FUEL_GROUND * (fuelSum / touching);
    } else {
        if (gas)      { car_.va += AIR_SPIN; fuel_ -= FUEL_AIR; }
        if (in.brake)   car_.va -= AIR_SPIN;
    }
    fuel_ = std::max(0.0, fuel_);
    if (boost) {
        nitro_ = std::max(0.0, nitro_ - NITRO_DRAIN);
        if (!grounded_) { ax += c * NITRO_FORCE; ay += s * NITRO_FORCE; }   // thrust along the nose
    }

    ax -= weatherWind();                                  // headwind (windy weather)
    car_.vx += ax; car_.vy += ay; car_.va += alpha;     // semi-implicit Euler
    updateChute();
    surface_ = grounded_ ? under : Surface::Normal;
    car_.vx *= grounded_ ? dragSum / touching : AIR_DRAG;
    car_.va *= SPIN_DAMPING;
    car_.x += car_.vx; car_.y += car_.vy; car_.a += car_.va;

    if (excess > 0) {                                   // bump stop
        car_.y -= excess;
        if (car_.vy > 0) car_.vy *= 0.5;
    }
    if (car_.a >  PI) car_.a -= 2 * PI;
    if (car_.a < -PI) car_.a += 2 * PI;

    // flip bonus: count full rotations made while airborne
    if (grounded_) airRot_ = 0;
    else {
        airRot_ += car_.va;
        if (std::fabs(airRot_) >= 2 * PI) {
            airRot_ -= (airRot_ > 0 ? 2 * PI : -2 * PI);
            ++flips_;
        }
    }
}

// Parachute: deploys automatically on a long drop. While it is out, the fall speed is pulled down to PARA_VY, the
// spin is damped and the car is turned parallel to the road below, so it lands on its wheels.
void World::updateChute()
{
    const bool hi = height() > PARA_MIN_HEIGHT;
    if (!chuteOut_ && !grounded_ && hi && car_.vy > PARA_TRIGGER_VY) chuteOut_ = true;
    if (chuteOut_ && (grounded_ || flying_ || height() < 1.0)) chuteOut_ = false;       // landed (or took off): fold up
    chute_ = chuteOut_ ? std::min(1.0, chute_ + PARA_OPEN_STEP) : std::max(0.0, chute_ - PARA_CLOSE_STEP);
    if (chute_ <= 0 || grounded_) return;
    car_.vy -= std::max(0.0, car_.vy - PARA_VY) * PARA_PULL * chute_;
    car_.vx *= 1.0 - (1.0 - PARA_DRAG) * chute_;
    car_.va *= 1.0 - (1.0 - PARA_SPIN_DAMP) * chute_;
    double err = std::atan(groundSlope(car_.x)) - car_.a;
    while (err >  PI) err -= 2 * PI;
    while (err < -PI) err += 2 * PI;
    car_.va += err * PARA_LEVEL * chute_;
}

void World::checkGameOver()
{
    if (flying_) { roofCt_ = 0; return; }              // no crashing while airborne under power
    const double roofX = car_.x - std::sin(car_.a) * ROOF_HEIGHT;
    const double roofY = car_.y - std::cos(car_.a) * ROOF_HEIGHT;
    if (roofY > groundY(roofX) - 1) { if (++roofCt_ > ROOF_GRACE) over_ = true; }
    else roofCt_ = 0;
    if (fuel_ <= 0 && std::fabs(car_.vx) < 0.05 && grounded_) over_ = true;
    if (car_.y > groundY(car_.x) + FALL_LIMIT) over_ = true;
    if (inHole(car_.x) && car_.y > groundY(car_.x) + HOLE_FALL) over_ = true;   // dropped into a hole
}

void World::checkPickups(double prevX)
{
    // Scan every pickup index inside the swept x range, so speed can't skip any.
    const double lo = std::min(prevX, car_.x) - PICKUP_REACH;
    const double hi = std::max(prevX, car_.x) + PICKUP_REACH;
    const long long i0 = std::max(1LL, (long long)std::floor((lo - PICKUP_START - PICKUP_JITTER) / PICKUP_SPACING));
    const long long i1 = (long long)std::floor((hi - PICKUP_START) / PICKUP_SPACING);
    for (long long i = i0; i <= i1; ++i) {
        if (taken_.count(i)) continue;
        const double px = pickupX(i);
        if (px < lo || px > hi) continue;
        if (std::fabs(groundY(px) - 8 - car_.y) >= PICKUP_HEIGHT) continue;
        taken_.insert(i);
        if (isNitro(i))      nitro_ = std::min(NITRO_MAX, nitro_ + NITRO_PICKUP);
        else                 ++coins_;
    }
    if (canActive_ && canX_ >= lo && canX_ <= hi
        && std::fabs(groundY(canX_) - 8 - car_.y) < PICKUP_HEIGHT) {
        fuel_ = std::min(FUEL_MAX, fuel_ + FUEL_PICKUP);
        flyFuel_ = std::min(FLY_TANK_MAX, flyFuel_ + FLY_CAN_BONUS);   // the can also tops up the flight tank
        canActive_ = false;
        canTimer_ = int(randRange(FUEL_DELAY_MIN, FUEL_DELAY_MAX));
    }
    if (taken_.size() > 200) {                          // forget pickups far behind
        const long long cur = (long long)std::floor((car_.x - PICKUP_START) / PICKUP_SPACING);
        for (auto it = taken_.begin(); it != taken_.end();)
            it = (*it < cur - 30) ? taken_.erase(it) : std::next(it);
    }
}

// A fuel can appears in front of the car after a random delay, or immediately when
// the tank is low. One can at a time; if you miss it, the next one is scheduled.
void World::updateFuelCan()
{
    if (canActive_ && car_.x - canX_ > FUEL_BEHIND) {
        canActive_ = false;
        canTimer_ = int(randRange(FUEL_DELAY_MIN, FUEL_DELAY_MAX));
    }
    if (!canActive_) {
        if (canTimer_ > 0) --canTimer_;
        if (canTimer_ <= 0 || fuel_ < FUEL_LOW) {
            canX_ = car_.x + randRange(FUEL_AHEAD_MIN, FUEL_AHEAD_MAX);
            canActive_ = true;
        }
    }
}

// Stones appear ahead of the car, slide downhill along the road and knock the car
// back if they touch it. They vanish in holes and when far away.
void World::updateStones()
{
    if (stoneTimer_ > 0) --stoneTimer_;
    if (stoneTimer_ <= 0) {
        const double x = car_.x + randRange(STONE_AHEAD_MIN, STONE_AHEAD_MAX);
        if (!inHole(x) && surfaceAt(x) != Surface::Water) {
            stones_.push_back({x, -randRange(STONE_SPEED_MIN, STONE_SPEED_MAX)});
            stoneTimer_ = int(randRange(STONE_DELAY_MIN, STONE_DELAY_MAX));
        }
    }
    for (size_t i = 0; i < stones_.size();) {
        Stone &s = stones_[i];
        const double g = groundSlope(s.x);
        s.vx += STONE_SLOPE_ACC * g / std::sqrt(1.0 + g * g);   // downhill is +x where the slope is positive
        s.vx *= STONE_FRICTION;
        s.x += s.vx;
        const double sy = groundY(s.x) - STONE_RADIUS;

        bool hit = false;
        if (std::hypot(car_.x - s.x, car_.y - sy) < STONE_HIT) hit = true;
        const double c = std::cos(car_.a), sn = std::sin(car_.a);
        for (int w = 0; w < 2 && !hit; ++w) {
            const double lx = (w == 0 ? -0.5 : 0.5) * WHEEL_BASE;
            if (std::hypot(car_.x + c * lx - s.x, car_.y + sn * lx - sy) < STONE_HIT_WHEEL) hit = true;
        }
        const bool gone = inHole(s.x) || s.x < car_.x - STONE_BEHIND || s.x > car_.x + STONE_FAR;
        if (hit) {
            car_.vx = car_.vx * STONE_KNOCK + std::min(0.0, s.vx);   // pushed back by the stone
            car_.vy -= STONE_KNOCK_VY;
            car_.va -= STONE_KNOCK_SPIN;                              // nose pops up
            ++stoneHits_;
        }
        if (hit || gone) { stones_[i] = stones_.back(); stones_.pop_back(); }
        else ++i;
    }
}

// Weather changes at random every 18-30 s (sunny, rainy, snowy, windy), never to the same kind twice in a row.
void World::updateWeather()
{
    if (wBlend_ < WEATHER_FADE) ++wBlend_;
    if (--wTimer_ > 0) return;
    const int pick = 1 + int(nextRand() % 3u);                   // 1..3 steps around the cycle: never the same twice
    wOld_ = wNew_;
    wNew_ = Weather((int(wNew_) + pick) % 4);
    wBlend_ = 0;
    wTimer_ = int(randRange(WEATHER_MIN, WEATHER_MAX));
}

// Bullets leave the nose along the car's heading, fly straight and are removed on terrain or after BULLET_LIFE.
// Each step's path is tested as a segment, so fast bullets cannot jump over a stone.
void World::updateBullets(const Input &in)
{
    if (gunCool_ > 0) --gunCool_;
    if (in.fire && gunCool_ <= 0 && bullets_.size() < BULLET_MAX) {
        const double c = std::cos(car_.a), s = std::sin(car_.a);
        const double lx = 9.5 * CAR_SCALE, ly = -1.0 * CAR_SCALE;
        bullets_.push_back({car_.x + c * lx - s * ly, car_.y + s * lx + c * ly,
                            c * BULLET_SPEED + car_.vx, s * BULLET_SPEED + car_.vy, 0});
        gunCool_ = BULLET_COOLDOWN; ++shots_;
    }
    for (size_t i = 0; i < bullets_.size();) {
        Bullet &b = bullets_[i];
        const double x0 = b.x, y0 = b.y;
        b.x += b.vx; b.y += b.vy; ++b.age;
        bool dead = b.age > BULLET_LIFE || b.y > groundY(b.x) - 0.5;
        const double dx = b.x - x0, dy = b.y - y0, len2 = dx * dx + dy * dy;
        for (size_t k = 0; k < stones_.size() && !dead; ++k) {
            const double sy = groundY(stones_[k].x) - STONE_RADIUS, sx = stones_[k].x;
            const double t = len2 > 1e-9 ? std::min(1.0, std::max(0.0, ((sx - x0) * dx + (sy - y0) * dy) / len2)) : 0.0;
            if (std::hypot(x0 + dx * t - sx, y0 + dy * t - sy) < STONE_RADIUS + BULLET_HIT) {
                smashX_ = sx; smashY_ = sy; ++smashed_;
                stones_[k] = stones_.back(); stones_.pop_back();
                dead = true;
            }
        }
        if (dead) { bullets_[i] = bullets_.back(); bullets_.pop_back(); }
        else ++i;
    }
}

double World::height() const { return groundY(car_.x) - car_.y - 8.0; }

bool World::toggleFly()
{
    if (over_) return false;
    if (flying_) { stopFly(); return true; }
    if (flyFuel_ < FLY_MIN_FUEL) return false;
    flying_ = true; car_.vy = std::min(car_.vy, -1.2);   // little hop as the rotor spins up
    return true;
}

void World::stopFly()
{
    chuteOut_ = false; chute_ = 0;
    flying_ = false; car_.va = 0; roofCt_ = 0; airRot_ = 0; boosting_ = false;
}

// Flying: no gravity. W/Up climb, S/Down descend, no key hovers; D/A change speed. Costs fuel; at 0 fuel the car drops.
void World::flyStep(const Input &in)
{
    const bool climb = in.nitro, dive = in.down;
    grounded_ = false; boosting_ = false; surface_ = Surface::Normal;
    if (in.gas)                   car_.vx += FLY_ACCEL;
    else if (in.brake)            car_.vx -= FLY_ACCEL;
    else                          car_.vx += (FLY_CRUISE - car_.vx) * 0.02;
    car_.vx = std::min(FLY_MAX_SPEED, std::max(FLY_MIN_SPEED, car_.vx));
    if (climb && !dive)           car_.vy -= FLY_LIFT;
    else if (dive && !climb)      car_.vy += FLY_LIFT;
    else                          car_.vy *= 0.9;                      // hover
    car_.vy = std::min(FLY_MAX_VY, std::max(-FLY_MAX_VY, car_.vy));
    const double ceil = groundY(car_.x) - 8.0 - FLY_CEILING;
    if (car_.y < ceil) { car_.y = ceil; car_.vy = std::max(0.0, car_.vy); }
    car_.x += car_.vx; car_.y += car_.vy;
    const double target = std::atan2(car_.vy, std::max(1.0, car_.vx)) * 0.7;   // nose follows the climb / dive
    car_.a += (target - car_.a) * 0.12; car_.va = 0; airRot_ = 0;
    flyFuel_ = std::max(0.0, flyFuel_ - FLY_FUEL - (climb ? FLY_FUEL_CLIMB : 0.0));

    const double gy = groundY(car_.x) - 8.0;                            // car centre when the wheels touch the road
    if (!dive && car_.y > gy - 5.0) { car_.y = gy - 5.0; car_.vy = std::min(car_.vy, 0.0); }   // rising hills lift the car, no landing unless S is held
    if (car_.y >= gy - (dive ? FLY_LAND_CLEAR : 0.0)) {                 // touched down, or dived low: land
        if (dive && car_.y < gy) car_.y = gy - 1.0;
        car_.a = std::atan(groundSlope(car_.x));
        car_.vy = std::min(car_.vy, 0.5);
        stopFly();
    } else if (flyFuel_ <= 0) {
        stopFly();                                                       // out of fuel: drops under gravity
    }
}
