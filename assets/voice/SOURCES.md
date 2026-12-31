# Mission control call-outs

Real recordings, no synthetic voices. All were cut from audio and video published by NASA.
Only level, rumble below 170 Hz, length and fades were changed.

| File | Words | From |
|---|---|---|
| `ignition` | 5, 4, 3, 2, 1, ignition | Crew-11 countdown net, 1 Aug 2025 |
| `liftoff` | Engines full power and liftoff | Crew-11 |
| `pitch` | Vehicle is pitching downrange | Crew-11 |
| `telemetry` | Power and telemetry nominal | IM-2 countdown net, 26 Feb 2025 |
| `supersonic` | Vehicle is supersonic | Crew-10 countdown net, 14 Mar 2025 |
| `maxq` | Max Q | Crew-11 |
| `meco` | Main engine cutoff | Crew-11 |
| `staging` | Stage separation confirmed | Crew-11 |
| `trajectory` | Vehicles are on a nominal trajectory | IM-2 |
| `boostback` | PY boostback startup (a Falcon Heavy side booster) | Roman Space Telescope countdown net, 30 Aug 2026 |
| `landing_burn` | Stage 1 landing burn | IM-2 |
| `booster_caught` | Stage 1 landing confirmed | IM-2 |
| `booster_splash` | SpaceX copies splashdown | Crew-10 return, 9 Aug 2025 |
| `problem` | Okay Houston, we've had a problem here | Apollo 13, April 1970 |
| `seco` | SECO | Crew-11 |
| `orbit` | Nominal orbit insertion | Roman Space Telescope |
| `door` | Go for deploy | Space Shuttle Discovery |
| `deployed` | Separation confirmed | Roman Space Telescope |
| `tanker` | Go for docking | Crew Dragon Demo-2, 2020 |
| `docked` | Soft capture confirmed | Crew Dragon Demo-2, 2020 |
| `deorbit` | ... that the deorbit burn has begun | Crew-10 return |
| `entry` | Entry interface has begun | Artemis I, 11 Dec 2022 |
| `ship_caught` | Welcome back. A great ending to the new beginning | Space Shuttle Discovery |
| `ship_splash` | Splashdown | Artemis I |
| `moon_landed` | Houston, Tranquility Base here. The Eagle has landed | Apollo 11, 20 July 1969 |
| `moon_step` | That's one small step for man, one giant leap for mankind | Apollo 11 |

NASA ids (images.nasa.gov):
- `KSC-20250801-AU-LMM01-0001-SpaceX_Crew_11_Live_Launch_Coverage_Countdown_DragonToGround-M14833`
- `KSC-20250314-AU-ILW01-0001-SpaceX_Crew-10_Live_Launch_Countdown-L_D2G-R-M11808`
- `KSC-20250226-AU-ILW01-0003-SpaceX_CLPS_IM-2_Live_Launch_Coverage_TechFeed-1_Countdown-2`
- `KSC-20260830-AU-RTD01-0001-Roman_Space_Telescope_Live_Launch_Coverage_CH1_Countdown_CH2_Tech_Feed-M26246`
- `jsc2025m000145_NASA's_SpaceX_Crew-10_Re-Entry_and_Splashdown_250809`
- `jsc2023m000058_Artemis_I_Entry_Splashdown_Recovery_Coverage_221211_720`
- `jsc2020m000182_BTS_in_Space_During_Historic_DM2_Launch_and_Docking`, `jsc2020m000164_SpaceX_DM-2_Flight_Day_02_Highlights-`
- Apollo and Shuttle: https://www.nasa.gov/historical-sounds/

NASA material is generally free of copyright in the United States; credit NASA. Its guidelines do
not say anything about SpaceX voices heard in its launch coverage, so check that before selling or
publishing the game. Nothing here means that NASA or SpaceX endorses it.

Silent, because no real call was found: go for catch, booster and ship divert, booster and ship lost,
refuelled, peak heating, landing flip, "you have control", orbit not reached. Put a recording here
with the file name from `src/voice.cpp` to fill one, or copy one from `assets/voice_tts`.