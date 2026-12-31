#ifndef APPROACH_H
#define APPROACH_H

// The last part of the way home of Starship, as on its first catch: in over Texas, high past the
// tower, out over the Gulf, and round in one long banked turn back to the arms from the sea.
//
// The flight itself is worked out in one upright plane: shipX is the way along the ground, 0 at the
// tower and negative before it. While s.swoop is set that plane is bent along the track below, and
// this says where that is in the world. Without it x is simply x, z is 0 and the heading is east.

#include "simulation.h"
#include "site.h"
#include "raylib.h"

struct ShipPlace
{
    float x = 0.0f, z = 0.0f;       // on the ground (x east, z south)
    float heading = 0.0f;           // of the way along: 0 = east, a quarter turn = south, half a turn = west
    float bend = 0.0f;              // turn per unit of way, to the right
    float c = 1.0f, s = 0.0f, from = 0.0f;
    // Out of that plane (side_flight.h): the hull is this far beside it, x and z have that in them already,
    // and leans over about its middle at px, py: round the axis k, that lies in the plane, across the hull.
    float aside = 0.0f, lean = 0.0f, px = 0.0f, py = 0.0f, kx = 1.0f, ky = 0.0f, cl = 1.0f, sl = 0.0f;

    Vector3 Turn(Vector3 v) const { return {v.x * c - v.z * s, v.y, v.x * s + v.z * c}; }                      // a direction in the plane of the flight
    Vector3 Tip(Vector3 v) const
    {
        if (lean == 0.0f) return v;
        const float d = (kx * v.x + ky * v.y) * (1.0f - cl);
        return {v.x * cl + ky * v.z * sl + kx * d, v.y * cl - kx * v.z * sl + ky * d, v.z * cl + (kx * v.y - ky * v.x) * sl};
    }
    Vector3 Aim(Vector3 v) const { return Turn(Tip(v)); }                                                                      // a direction that is fixed to the hull
    Vector3 At(Vector3 p) const                                                                                              // a point in it, or of the hull
    {
        if (lean != 0.0f) { const Vector3 t = Tip({p.x - px, p.y - py, p.z}); p = {px + t.x, py + t.y, t.z}; }
        const Vector3 v = Turn({p.x - from, p.y, p.z}); return {x + v.x, p.y, z + v.z};
    }
    Vector3 Back(Vector3 v) const { return {v.x * c + v.z * s, v.y, v.z * c - v.x * s}; }                                  // the other way round
    Vector3 Into(Vector3 p) const
    {
        const Vector3 v = Back({p.x - x, p.y, p.z - z}); p = {from + v.x, p.y, v.z};
        if (lean == 0.0f) return p;
        ShipPlace other = *this; other.lean = -lean; other.sl = -sl;
        const Vector3 t = other.Tip({p.x - px, p.y - py, p.z}); return {px + t.x, py + t.y, t.z};
    }
    // Beside the plane, leaning: rot = attitude in the plane, middle = height of the middle of the hull.
    void Out(float along, float middle, float rot, float side, float over)
    {
        px = along; py = middle; kx = cosf(rot); ky = -sinf(rot);
        aside = side; x -= s * side; z += c * side;
        lean = over; cl = cosf(over); sl = sinf(over);
    }
    ShipPlace Leaning(float more) const { ShipPlace p = *this; p.lean += more; p.cl = cosf(p.lean); p.sl = sinf(p.lean); return p; }
    ShipPlace Lower(float by) const { ShipPlace p = *this; p.py -= by; return p; }                     // for pictures whose zero lies higher
    ShipPlace Flat() const { ShipPlace p = *this; p.x += s * aside; p.z -= c * aside; p.aside = p.lean = p.sl = 0.0f; p.cl = 1.0f; return p; }        // the plane itself
};

ShipPlace TrackAt(float way, float size);           // way = shipX on the track, size = how wide it goes round
float SwoopLength(float size);                      // from right above the tower round to the arms
float SwoopSea(float size);                         // where on it the ship comes down when it may not go back to the tower

inline ShipPlace PlaceOf(const Simulation &s)
{
    ShipPlace p;
    if (s.swoop) p = TrackAt(s.shipX, s.swoopSize);
    else p.x = p.from = s.shipX;
    p.x += s.padShift * site::PAD1_X; p.z += s.padShift * site::PAD1_Z;
    if (s.shipOut.Any()) p.Out(s.shipX, (s.separated ? s.shipY : StackedShipY(s)) + 0.5f * SHIP_HEIGHT, s.separated ? s.shipPitch : s.boosterRotation, s.shipOut.z, s.shipOut.lean);
    return p;
}
// The same for Super Heavy, or the whole stack.
inline ShipPlace BoosterPlace(const Simulation &s)
{
    ShipPlace p;
    p.x = p.from = s.boosterX;
    if (s.boosterOut.Any()) p.Out(s.boosterX, (s.separated ? s.boosterY : s.stackY) + 0.5f * BOOSTER_HEIGHT, s.boosterRotation, s.boosterOut.z, s.boosterOut.lean);
    return p;
}
// The foot of the tower that catches Starship, seen from pad 2.
inline Vector3 ShipTower(const Simulation &s) { return s.twoTowers ? Vector3{site::PAD1_X, 0.0f, site::PAD1_Z} : Vector3{0, 0, 0}; }
// Which way along the track is to the right for somebody looking north: 1, or -1 on the way back.
inline float ShipSide(const Simulation &s) { return s.swoop && PlaceOf(s).c < 0.0f ? -1.0f : 1.0f; }
// How far the hull is turned about its own axis: heat shield to the viewer when it stands, down when it
// falls, and over to the side in a turn.
float RollOf(const Simulation &s);
// How far a camera goes round to stay behind it on that way: to the left at first, all the way round at the end.
float ChaseYaw(const Simulation &s);
float ChaseHigh(const Simulation &s);                // and how far above: 1 = looking down on the launch site ahead

#endif