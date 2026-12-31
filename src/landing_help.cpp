// Landing help for free flight (see landing_help.h).

#include "landing_help.h"
#include "free_flight.h"
#include "aero.h"
#include "orbit.h"
#include "util.h"

namespace
{
const float LIGHT = 0.90f;              // the engines burn once the hull is this near to upright (rad)
const float SHARE = 0.62f;              // of the thrust: what the braking is planned with
const float ABOVE_ARMS = 3.2f;          // it waits this far above them
const float OVER_TOWER = 38.0f;         // and this high when it comes from behind the tower
const float TOO_HIGH = 380.0f;          // light help: no flip further above the place where it would stop

float Full(const Simulation &s) { return ShipMaxAccel(s, s.shipFuel) * (1.0f - s.shipDeadEngines / 6.0f); }
bool ThickAir(const Simulation &s) { return AirOf(s) > 0.5f; }
bool AtTower(const Simulation &s) { return !s.shipRemote && fabsf(s.shipX) < HELP_REACH && fabsf(s.shipOut.z) < HELP_REACH; }
float GroundBelow(const Simulation &s)
{
    return !s.shipRemote && s.boosterCaught && fabsf(s.shipX) < 2.2f && fabsf(s.shipOut.z) < 2.2f ? BOOSTER_HEIGHT : GroundAt(s.shipX, s.planet);
}

// Flies ahead: upright as fast as it can, then this much of the thrust until it stands still. Returns the height
// where that is. shove: how far that takes it to the side.
float StopHeight(const Simulation &s, float share, float *shove = nullptr)
{
    const float h = 0.03f, full = Full(s), mass = ShipKg(s);
    float y = s.shipY, x = 0.0f, vx = (float)s.orbVt, vy = (float)s.orbVr, p = s.shipPitch, om = s.shipOmega;
    for (int i = 0; i < 900 && vy < -0.5f && y > -60.0f; ++i)
    {
        const aero::Load air = aero::On(aero::SHIP, s.planet, mass, y, vx, vy, p);
        const float push = fabsf(p) < LIGHT ? share * full : 0.0f, power = TurnPower(s, push, air.q), turn = TurnShare(WrapAngle(-p), om, power, HELP_RATE);
        const float moment = ClampF(air.spin, -6.0f, 6.0f), left = power * (1.0f - fabsf(turn));
        om = ClampF((om + (turn * power + moment + ClampF(-moment, -left, left)) * h) / (1.0f + std::min(air.damp, 8.0f) * h), -1.6f, 1.6f);
        p = WrapAngle(p + om * h);
        vx += (push * sinf(p) + air.ax) * h; vy += (push * cosf(p) - s.gravity + air.ay) * h;
        x += vx * h; y += vy * h;
    }
    if (shove) *shove = x;
    return y;
}

// Where it comes down if nobody does anything, from the tower. On its belly where there is air.
float ComesDown(const Simulation &s, std::vector<Vector2> *way = nullptr)
{
    const float far = 1e9f;
    if (s.orbitLow > 0.0f && s.orbitLow > EntryTop(s.planet)) return far;
    if (s.orbY > 15000.0 || fabs(s.orbVt) > 260.0) return s.freeImpact;             // the planet is round
    const double R = PlanetRadius(s.planet);
    const float mass = ShipKg(s), end = ThickAir(s) ? 30.0f : 0.0f;
    float y = (float)s.orbY, x = (float)DownrangeOf(s), vx = (float)s.orbVt, vy = (float)s.orbVr, told = y;
    const float every = std::max(0.04f * y, 3.0f);
    for (int i = 0; i < 4000 && (y > end || vy > 0.0f); ++i)
    {
        if (way && told - y > every) { told = y; way->push_back({x, y}); }
        const float v = hypotf(vx, vy), h = ClampF(12.0f / std::max(v, 1.0f), 0.04f, 0.30f);
        const aero::Load air = AirOf(s) > 0.0f && v > 1.0f ? aero::On(aero::SHIP, s.planet, mass, y, vx, vy, vy < 0.0f ? WrapAngle(atan2f(vx, vy) - 0.5f * MY_PI) : atan2f(vx, vy)) : aero::Load{};
        const float g = s.gravity * (float)((R / (R + y)) * (R / (R + y)));
        vy += ClampF(vx * vx / (float)(R + y) - g + air.ay, -400.0f, 400.0f) * h; vx += ClampF(air.ax, -400.0f, 400.0f) * h;
        y += vy * h; x += vx * h;
    }
    return x;
}

// Sideways speed the player asks for. Heading for the tower it slows down in time, close to it the last bit goes by itself.
float WantAlong(const Simulation &s, float most, float brake, bool low)
{
    const float x = s.shipX, stick = s.shipSteer;
    float v = stick * most;
    if (s.shipRemote) return v;
    if (!low && fabsf(x) < 20.0f && fabsf(stick) < 0.05f) return ClampF(-0.22f * x, -2.5f, 2.5f);       // nearly there: it finds the arms by itself
    if (low && fabsf(x) < 6.0f && fabsf(stick) < 0.05f) return ClampF((s.gravity < 5.0f ? -0.30f : -0.8f) * x, -2.5f, 2.5f);
    if (stick * x < 0.0f) v = (x > 0.0f ? -1.0f : 1.0f) * std::min(fabsf(v), std::min(sqrtf(2.0f * brake * fabsf(x)), low ? (s.gravity < 5.0f ? 0.35f : 1.1f) * fabsf(x) : 99.0f));
    else if (low && fabsf(x) < 2.6f) v = ClampF(v, -0.7f, 0.7f);        // it does not slip out from over the arms again by accident
    return v;
}
} // namespace

float TurnShare(float angle, float omega, float power, float rate)
{
    // The fastest turn that can still be stopped at the goal.
    const float want = std::min(std::min(1.6f * fabsf(angle), sqrtf(1.1f * power * fabsf(angle))), 1.5f * rate) * (angle < 0.0f ? -1.0f : 1.0f);
    return ClampF((want - omega) * 4.0f / std::max(power, 0.01f), -1.0f, 1.0f);
}
float TurnPower(const Simulation &, float thrust, float q)
{
    return 0.34f + 1.5f * std::min(thrust / 20.0f, 1.0f) + std::min(aero::Grip(aero::SHIP, q), 3.5f);
}

void HelpPath(const Simulation &s, std::vector<Vector2> &way)
{
    way.clear();
    ComesDown(s, &way);
}

float HelpGoal(const Simulation &s)
{
    return !s.shipRemote && std::max(fabsf(s.shipX), fabsf(s.shipOut.z)) < (s.help ? HELP_REACH : 14.0f) && s.shipY > CATCH_ZONE_BOTTOM ? CATCH_HEIGHT + 0.4f : GroundBelow(s);
}
float BrakeShare(const Simulation &s)
{
    const float v = (float)s.orbVr, room = std::max(s.shipY - HelpGoal(s) + 0.25f * v, 0.5f);         // the time to react
    return v > -1.0f ? 0.0f : (v * v / (2.0f * room) + s.gravity) / std::max(Full(s), 0.1f);
}

void HelpBegin(Simulation &s)
{
    s.help = false; s.helpStep = HELP_OFF; s.helpPush = 0.0f; s.helpTouched = s.helpCut = s.helpFlip = false;
    s.helpT = 0.0f; s.helpImpact = 1e9f; s.helpStop = 1e9f; s.helpDrift = 0.0f; s.helpLookT = 0.0f;
    s.helpLight = s.helpAsk = false; s.helpTrig = 0.0f; s.helpLast = 1e9f;
}
const char *HelpName(int level)
{
    static const char *N[HELP_LEVELS] = {"OFF", "FULL", "LIGHT"};
    return N[level];
}
bool HelpFlipNow(Simulation &s)
{
    if (!s.help || !s.helpLight || s.helpFlip || s.helpStep != HELP_FALL || s.helpStop > HelpGoal(s) + TOO_HIGH) return false;
    s.helpAsk = true;
    return true;
}
bool HelpSwitch(Simulation &s, bool on, bool light)
{
    if (!s.separated || s.orbit != ORB_FREE || s.shipCrashed) return false;
    s.helpTouched = true;
    if (s.help == on && (!on || s.helpLight == light)) return true;
    s.helpLight = on && light; s.helpAsk = false; s.helpTrig = 0.0f;
    if (s.help == on) return true;
    s.help = on; s.helpFlip = false; s.helpT = 0.0f; s.helpStep = on ? HELP_UP : HELP_OFF;
    s.helpCut = s.helpPush > 0.1f;              // what is held down right now was meant for something else
    if (!on) { s.sas = SAS_HOLD; s.sasHold = s.shipPitch; }
    return true;
}

void HelpLook(Simulation &s, float dt)
{
    s.helpLookT -= dt;
    if (s.helpLookT > 0.0f) return;
    s.helpLookT = s.shipY < 700.0f ? 0.03f : 0.15f;
    s.helpImpact = ComesDown(s);
    s.helpStop = s.orbVr < -0.5 && s.shipY < 6000.0f ? StopHeight(s, SHARE, &s.helpDrift) : 1e9f;
    s.helpLast = s.helpLight && s.helpStop < 1e8f ? StopHeight(s, 0.90f) : 1e9f;
}

HelpOrder HelpFly(Simulation &s, float dt)
{
    s.helpT += dt;
    HelpOrder o;
    const float vx = (float)s.orbVt, vy = (float)s.orbVr, y = s.shipY, full = Full(s), g = s.gravity, path = PathAngle(s);
    const bool thick = ThickAir(s);
    const float more = std::max(s.helpPush, 0.0f), less = std::max(-s.helpPush, 0.0f);
    if (s.helpPush < 0.1f) s.helpCut = false;
    const float push = s.helpCut ? 0.0f : more;
    auto step = [&](HelpStep n) { if (s.helpStep != n) { s.helpStep = n; s.helpT = 0.0f; } };

    // ---- In orbit: only the engines get it out of there, and when is up to the player.
    if (s.orbitLow > (AirOf(s) > 0.0f ? EntryTop(s.planet) - 400.0f : 0.0f) && y > 1000.0f)
    {
        step(HELP_ORBIT);
        o.pitch = WrapAngle(path + MY_PI); o.throttle = push;
        return o;
    }

    // ---- What to do now
    const bool tower = AtTower(s);
    const float rest = tower && y > CATCH_ZONE_BOTTOM ? (s.shipOut.z < -2.4f && s.shipOut.z > -150.0f ? OVER_TOWER : CATCH_HEIGHT + ABOVE_ARMS) : GroundBelow(s), margin = thick ? 6.0f : 8.0f;
    const bool falling = vy < -1.0f;
    const bool light = s.helpLight, must = light ? s.helpAsk || s.helpLast < rest + 2.0f : s.helpStop < rest + margin;
    if (!s.helpFlip && falling && (must || (push > 0.5f && s.helpStop < rest + 70.0f) || y < rest + 12.0f)) s.helpFlip = true;
    if (s.helpFlip && (vy > 12.0f || s.helpStop > rest + (thick ? (light ? TOO_HIGH + 60.0f : 260.0f) : 1500.0f)) && y > rest + 60.0f) s.helpFlip = false;     // high up again
    if (y < rest + 14.0f) s.helpFlip = true;
    if (s.helpFlip) s.helpAsk = false;

    if (!s.helpFlip)
    {
        // Thrown up so hard that it takes minutes to come back: less of that first.
        const double R = PlanetRadius(s.planet);
        const float pull = g * (float)((R / (R + y)) * (R / (R + y))), up = vy / pull;
        if (y > 60.0f && up > (s.helpStep == HELP_SLOW ? 26.0f : 48.0f) && s.shipFuel > 20.0f)
        {
            step(HELP_SLOW);
            o.pitch = WrapAngle(path + MY_PI);
            o.throttle = fabsf(WrapAngle(o.pitch - s.shipPitch)) < 0.5f ? push : 0.0f;
            return o;
        }
        if (s.helpStep == HELP_SLOW && push > 0.1f) s.helpCut = true;
        // Back to the tower while it is still high up, or still climbing: later there is no way.
        const float d = s.helpImpact, enough = thick ? 45.0f : 10.0f + 0.01f * y, far = s.helpStep == HELP_BACK ? enough : thick ? 0.16f * std::min(y, 1500.0f) + 70.0f : 30.0f + 0.02f * y;
        const bool room = thick ? y > EntryEnd(s.planet) + 150.0f || vy > -14.0f : s.helpStop > rest + 60.0f - 9.0f * std::min(vy, 0.0f);
        if (fabsf(d) > far && fabsf(d) < 50000.0f && room && s.shipFuel > 14.0f && y > 40.0f)
        {
            step(HELP_BACK);
            o.pitch = (d > 0.0f ? -1.0f : 1.0f) * (thick && vy < -25.0f ? 0.95f : vy < -8.0f ? 1.15f : 1.35f);
            const float off = fabsf(WrapAngle(o.pitch - s.shipPitch));
            o.throttle = off < 0.5f ? push * ClampF(fabsf(d) / 260.0f, 0.15f, 1.0f) : 0.0f;       // gently at the end
            if (s.helpT < 0.4f) s.helpCut = s.helpCut && push > 0.0f;
            return o;
        }
        if (s.helpStep == HELP_BACK && push > 0.1f) s.helpCut = true;       // that was enough: the trigger means braking again when it is pulled the next time

        const float air = std::max(aero::Now(s, aero::SHIP).ay, 0.0f), speed = hypotf(vx, vy);
        if (!falling || (AirOf(s) <= 0.0f))
        {
            step(HELP_UP);
            o.pitch = vy > 4.0f && thick && y < 900.0f ? ClampF(path, -0.5f, 0.5f) : 0.0f;
            o.throttle = !falling ? push : 0.0f;
            return o;
        }
        // On its belly. Fast and shallow it keeps its angle to the wind, falling straight down it leans to glide.
        step(HELP_FALL);
        const float shallow = std::max(Smooth01((fabsf(vx) - 35.0f) / 40.0f), Smooth01((speed - 120.0f) / 120.0f)), down = atan2f(-vy, std::max(fabsf(vx), 0.01f));
        const float along = WantAlong(s, 24.0f, 1.7f, false), lean = ClampF(0.9f * (along - vx) - 0.5f * WindAccel(s.missionTime, y, WindOf(s)), -5.0f, 5.0f) / std::max(air, 3.0f);
        const float glide = BELLY_PITCH + ClampF(lean + 0.07f, -0.30f, 0.36f), wind = path - LerpF(1.13f, 1.50f, Smooth01(down / 1.5f));
        o.pitch = WrapAngle(glide + shallow * WrapAngle(wind - glide));
        return o;
    }

    // ---- Upright on the engines
    const bool over = tower && !s.shipRemote && fabsf(s.shipX) < 1.7f && fabsf(vx) < (g < 5.0f ? 1.0f : 2.2f) && fabsf(s.shipPitch) < 0.27f && !s.boosterCatching && fabsf(s.shipOut.z) < 1.2f && fabsf(s.shipOut.vz) < 2.2f && fabsf(s.shipOut.lean) < 0.27f;
    const bool busy = tower && s.boosterCatching && fabsf(s.shipX) < 3.0f && fabsf(s.shipOut.z) < 3.0f;       // Super Heavy is in the arms: whoever goes down now comes down on it
    const bool wait = tower && !over && y > CATCH_ZONE_BOTTOM + 1.0f && (less < 0.6f || busy) && s.shipFuel > 9.0f;         // LT all the way: down, wherever that is
    const bool behind = tower && !s.shipRemote && s.shipOut.z < -2.4f && s.shipOut.z > -40.0f && fabsf(s.shipX) < 14.0f && y > CATCH_HEIGHT + 4.0f;       // the tower is in the way: over it first
    const float goal = over && y > CATCH_ZONE_BOTTOM ? CATCH_HEIGHT + 0.2f : wait ? (behind ? OVER_TOWER : CATCH_HEIGHT + ABOVE_ARMS) : GroundBelow(s), h = y - goal;
    step(wait && h < 4.0f ? HELP_ARMS : HELP_DOWN);

    const aero::Load wind = aero::Now(s, aero::SHIP);
    const float brake = std::max(LerpF(SHARE - 0.06f, 0.86f, less) * full - g, 0.8f);
    const float touch = over ? 1.1f : wait ? 0.0f : 0.7f;
    float down = -(sqrtf(2.0f * brake * std::max(h - 0.15f, 0.0f)) + touch);
    if (wait && h < 1.0f) down = 1.4f * -h;             // hanging there
    const bool capped = down < -70.0f;
    down = std::max(down, -70.0f);
    down = LerpF(down, wait || h > 1.0f ? 5.0f : -0.4f, push);
    // How far it may lean, and with that how soon it can stop sideways. Just above the ground it stands straight.
    // Where little thrust is enough to hold it up, that turns it slowly too: gently then.
    const bool weak = g < 5.0f;
    const float widest = weak ? 0.42f : 0.38f, most = over ? 0.16f : LerpF(0.14f, widest, wait ? 1.0f : Smooth01(h / 9.0f));
    const float along = WantAlong(s, h > 40.0f ? 16.0f : 11.0f, (weak ? 0.30f : 0.42f) * g * tanf(widest), true);
    float ax = ClampF((weak ? 0.9f : 2.2f) * (along - vx), -5.0f, 5.0f) - ClampF(wind.ax, -4.0f, 4.0f);
    const float slowing = !capped && h > 0.3f && vy < -1.5f && push < 0.05f ? brake * ClampF(-vy / std::max(-down, 1.0f), 0.0f, 1.2f) : 0.0f;
    const float ay = ClampF(4.0f * (down - vy) + slowing + g - std::max(wind.ay, 0.0f), 0.0f, full);
    const float lift = std::max(ay, 0.55f * g);
    o.pitch = ClampF(atan2f(ax, lift), -most, most);
    const float lean = fabsf(s.shipPitch);
    if (lean < LIGHT) o.throttle = ClampF(ay / std::max(full * cosf(s.shipPitch), 0.1f), lean > 0.65f ? 0.30f : 0.0f, 1.0f);       // while it swings round the engines help to turn it
    if (light)
    {
        // It leans as far as the player steers; how much that pushes depends on the thrust there is right now.
        const float above = y - CATCH_HEIGHT - 1.2f;
        const bool arms = tower && fabsf(s.shipX) < 4.0f && y > CATCH_ZONE_BOTTOM && (less < 0.6f || busy);        // about to go in between them: straighter and straighter
        const float widest1 = arms ? std::min(most, LerpF(0.15f, widest, Smooth01((above - 0.5f) / 5.0f))) : most;
        o.pitch = ClampF(atan2f(ax, std::max(s.shipThrottleActual * full, 0.55f * g)), -widest1, widest1);
        // Half the trigger hovers, whatever it weighs. Nothing held: it sinks steadily. The computer only evens out
        // what is left of the speed; a burn that has to stop a fall is up to the player. The engines never go out
        // altogether, or nothing would steer it.
        const float hover = g / std::max(full * std::max(cosf(s.shipPitch), 0.5f), 0.1f), ask = s.helpPush, pace = weak ? 0.45f : 1.0f;
        // All of the trigger brakes with all there is while it falls. Once that is done it only climbs slowly: nobody
        // lets go fast enough to stop two g at the right moment.
        const float fall = Smooth01((-vy / pace - 0.5f) / 5.0f), most1 = LerpF(std::min(1.25f * hover, 1.0f), 1.0f, fall);
        const float base = ask < 0.0f ? LerpF(hover, 0.50f * hover, -ask) : ask < 0.5f ? hover : LerpF(hover, most1, 2.0f * ask - 1.0f);
        float sink = pace * (ask < 0.0f ? LerpF(-4.0f, -12.0f, -ask) : ask < 0.5f ? LerpF(-4.0f, 0.0f, 2.0f * ask) : LerpF(0.0f, 3.0f, 2.0f * ask - 1.0f));
        if (arms && wait) sink = std::max(sink, -1.2f * std::max(above, 0.0f));         // still crooked or beside them: it waits above
        const float want = std::max(base + ClampF(1.6f * (sink - vy) / std::max(full, 0.1f), -0.65f * hover, 0.45f * hover), 0.30f * hover);
        s.helpTrig += (want - s.helpTrig) * SmoothAlpha(9.0f, dt);
        const float need = BrakeShare(s);
        const bool late = need > 0.86f && vy < -2.0f;          // nearly too late: all it has
        o.throttle = lean < LIGHT ? ClampF(late ? std::max(s.helpTrig, 1.06f * need) : s.helpTrig, lean > 0.65f ? 0.30f : 0.0f, 1.0f) : 0.0f;
    }
    // Fast along the ground without air to brake it: the engines do it, leaning right over.
    if (!thick && fabsf(vx) > 14.0f && h > 40.0f && !(light && fabsf(s.shipSteer) > 0.2f))
    {
        const float a = ClampF(-vx * 0.9f, -0.8f * full, 0.8f * full);
        o.pitch = ClampF(atan2f(a, std::max(ay, g)), -1.25f, 1.25f);
        o.throttle = fabsf(WrapAngle(o.pitch - s.shipPitch)) < 0.6f ? ClampF(hypotf(a, std::max(ay, g)) / full, 0.0f, 1.0f) : 0.0f;
    }
    return o;
}
