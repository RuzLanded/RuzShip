# V43 - Fast to the tower

## The way in
- Super Heavy dives. It comes home with propellant left in the tanks, as the gauges always said, so it is heavier and falls much
  faster: 1260 km/h when the engines light, 660 m up (it was 900 km/h at 360 m). From there to the arms takes four seconds.
- One hard brake from thirteen engines down to three, right down between the arms. The last 90 m take 1.6 s instead of 3.6.
- The guidance looks ahead to the height where the burn will really start and aims its sloping path at that. While lift and thrust
  cancel out just after ignition, the engines swing sideways to keep it on the line.
- Starship falls faster too: from 3 km to the flip in 15 s instead of 25, and the flip starts at 550 km/h.
- No more slow motion at the landing burn, the flip and the relight. A short moment is left at both catches and at staging.
- The field cameras keep the rocket and the tower in the picture at the new speed.

## Fins and flaps that work
- Every grid fin and every flap moves by itself, with a motor that needs time to follow.
- Grid fins: the middle one steers, the outer two stop the roll that this causes, and all three fight gusts and the shaking near the
  speed of sound. High up, where the air is thin, they hardly move. A stuck fin (failure) really stays stuck.
- Flaps: like a skydiver in the belly-flop. Tail against nose holds the angle, left against right the roll. For the flip the tail
  flaps fold in and the nose flaps go out, then all four tuck in for the catch.
- A check of all fins and flaps in the countdown, and of the fins again after staging.
- New places for the cameras on board: over two grid fins on Super Heavy; on Starship above the nose flap and next to the tail flap.
- You hear the motors when they move. The drawings in the bottom bar show how the fins and flaps really stand, replays too.

## Also changed
- Minigames, HARD: the failure comes early enough to get ready for the landing burn after it.

## Where it is
- `surfaces` (fins and flaps; the autopilots fly the same without them, in free flight the air feels the flaps), `BurnHeight` and `LandingThrottle` in
  `booster_flight`, `BOOSTER_MASS` and `ShipMass` in `aero`, `BOOSTER_BRAKE`, `GLIDE_FAR` and `GLIDE_REACH` in `config.h`.