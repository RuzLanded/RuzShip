# V42 - Made for a controller

## You always see what to press
- With a controller plugged in, every hint in the game shows its buttons as pictures: menus, minigames, free flight, docking,
  the map, the free camera, photo mode, the wind tunnel. Touch the keyboard or the mouse and the keys come back; touch the
  controller and the buttons come back.
- A BUTTON BAR above the readouts says what each button does right now. It changes with the flight: A is LAUNCH on the pad,
  HOT-STAGE NOW on the way up, SKIP in the highlights. What matters most lights up.
- The minigames show the button itself in the prompt.
- CONTROLS in the main menu shows the whole controller with everything it does, on four pages. Press a button and it lights up.
- Xbox or PlayStation pictures: found automatically, or choose under FLIGHT SETUP, BUTTON HINTS. BUTTON BAR turns the bar off.

## Everything can be reached
- QUICK MENU (the VIEW / SHARE button): four pages, flight, camera, world and sound, controller. It holds everything that only
  had a key before: time of day, weather, failures, landing place, autopilots, pause, replay, highlights, stream view, volume,
  full screen and more. The flight waits while it is open.
- A goes on after a pause, B stops a replay, X looks at the other rocket, and flies again when both are down.
- When there is something to do by hand (docking, landing, re-entry), X takes over or gives it back to the autopilot.
- Super Heavy and Starship by hand: triggers for thrust, left stick to steer.
- The triggers zoom whenever they are not the throttle. In the wind tunnel the left stick moves the sliders.
- The left stick also counts as arrows in the minigames that ask for arrows.
- Pull the plug while you fly by hand and the game pauses.

## Also fixed
- Fly a rocket by hand and the camera stays on it. The automatic camera used to cut to the other one.
- BOOSTER CHALLENGE: Starship flies home to the tower while you land Super Heavy. It used to come down in a field and blow up,
  even after a perfect catch.
- In the cockpit nothing covers the screens. The pause box shows why the game paused.

## Where it is
- `pad` (buttons, pictures inside texts, which device is in use), `pad_draw` (the pictures, the bar, the controller page),
  `pad_hints` (what each button does at this moment), `quick_menu`.
- `settings.txt` has two more numbers at the end: button hints and button bar. Older files still load.

## For testing
- `STARSHIP_TEST_PAD="14:A,0.5:RT+,2:RT-,0:LX=0.6,1:PIC"` presses the buttons of a controller that is not there: seconds to
  wait, then the button. `+` holds it, `-` lets go, `PIC` takes a picture, `OUT` and `IN` pull and plug.
- Captures: `STARSHIP_SHOT_PAD=1` (Xbox) or `2` (PlayStation), `STARSHIP_SHOT_QUICK="page,line"`, `STARSHIP_SHOT_PADPAGE=0-3`.
