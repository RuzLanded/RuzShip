# V23.3
- Cold-gas RCS brake during booster ALIGNING (kills boostback overshoot, with vent puffs).
- Hot-stage fire/vent burst from the interstage ring during hot staging and at separation.
- Catch feedback: dust puff, sparks and a thud on successful catch.
- Distinct crash effect: bigger shake, debris fountain, tall smoke column.
- Reentry plasma already existed (DrawReentryPlasma + belly particles); unchanged.
- Not compiled here (no Raylib); rebuild from source.

## V23.4
- Boostback always shows fire: visual throttle envelope (floor 0.55) + horizontal exhaust particles (boosterVis in main.cpp). Physics throttle unchanged.
