# RuzShip 1 (1 January 2027)

The game gets its own name. It was "Starship simulator" until V50.

## New
- **Throttle trigger.** With a controller the throttle is exactly as far up as the right trigger is pressed: in free flight without the landing help, for RuzShip and Big Ruz by hand, and in the landing challenges. The left trigger keeps it where it is, so that the finger can rest. The way it was before ("gradual") is still there: Flight setup > Picture, sound and controls > Throttle trigger.
- A throttle bar on the screen when RuzShip or Big Ruz is flown by hand outside free flight.
- **Full screen** is remembered. A button at the top right of every menu page, a line in the settings, Y on the controller, and F11 now works in the menus too.
- **Discord** can show what is being flown. Needs an application ID in `assets/discord_id.txt`.
- An icon, made from a screenshot by RuzLanded.
- New names: RuzShip, Big Ruz, Komodo engines, BintangNet, RuzBase.

## Repaired
- The detailed RuzShip and Big Ruz models were rejected as "damaged" when the game started, and the old simple ones were shown instead. This was wrong in V50.
- A tent behind the base had corners that were not numbers.
- Alt+Enter in the quick menu also pressed the line that was chosen.
- A controller that reports half pressed triggers before they are touched no longer gives thrust.
- Signs in the world had no Z, X, J, Q and some digits.

## For builders
- raylib 6.2 is downloaded when it is not installed.
- New tests: `tools/lever_test.cpp`, `tools/model_test.cpp`.