# RuzShip

![RuzShip above the clouds at sunset](docs/art/cover_github.png)

A 3D rocket game for Windows: launch the biggest rocket ever built, bring both halves home and catch them with the arms of the tower.

## Why I made this

Welcome to my first game! It's about a journey: you start with a bad ship and work your way up until you have one that can fly all the way to Mars.

I made this game because I've been interested in Starship ever since IFT-1, when I watched it blow up with my dad. But I really liked how SpaceX kept trying, over and over again, until it could be caught.

What I'm most proud of is how the physics really works, and how the air really has an effect on the ship.

The hardest part was that I kept waiting too much and not starting. But when I thought about it again, I realised I could just brute-force it and add anything I really want. That's where the ideas came from, over and over again.

This is my test game. It was coded with Claude Code but designed by me.

*RuzLanded*

**Unofficial fan game, inspired by SpaceX's Starship. Not made, approved or endorsed by SpaceX or NASA.**

## What you can do

- Launch **RuzShip** on top of its booster **Big Ruz**, and catch both at the tower. Watch the computer do it, or fly by hand.
- Fly to orbit, to the Moon and to Mars, dock with a tanker, visit a space station.
- **Space Program:** a career with money, contracts, a tech tree and a base that grows.
- **Today's Flight:** a new challenge every day. Race the flights of your friends.
- Keyboard and mouse, or a controller. With a controller the right trigger is the throttle lever: half pressed is half thrust.
- Full screen with F11 or the button in the menu. The game remembers it.
- Discord shows your friends what you are flying (see below).

## Play

Look under **Releases** on this page for a zip: unpack it and start the game. If there is none yet, build it yourself.

You need 64-bit Windows 10 or 11 and a graphics card with OpenGL 3.3. Too slow? Set **Flight setup > Picture, sound and controls > Graphics** to FAST.

Tried on:

| PC | Result |
|---|---|
| Laptop with an RTX 3050 | The game was made and is played on this one |
| AMD A8 (6000 series) with a GTX 1660 Super | Starts, menu and minigames are smooth. Whole flights not tried yet |

## Build it yourself (Windows)

1. Install [MSYS2](https://www.msys2.org).
2. Open the **MSYS2 UCRT64** terminal and install the tools:
   ```
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
   ```
3. In the folder of the game:
   ```
   cmake -B build -G Ninja
   cmake --build build
   ```
4. Start `ruzship.exe`. It appears next to the `assets` folder and needs it there.

raylib 6.2 is downloaded by itself if you do not have it. Needs a graphics card with OpenGL 3.3.

The radio calls are not part of this repository. The game runs without them, it is only quieter. `assets/voice/SOURCES.md` lists where they came from.

## Discord

If the Discord app is open on the same computer, the game tells it which kind of flight you are on and how high you are, and your friends see that on your profile. Nothing else is sent, and no names. Switch it off under **Flight setup > Picture, sound and controls > Discord**.

It needs the application ID of a Discord application in `assets/discord_id.txt`. If you make your own version of the game, make your own application at [discord.com/developers](https://discord.com/developers/applications). Never put a client secret in this repository: the game does not need one.

## Where things are

| Folder | What |
|---|---|
| `src/` | the game (C++17, raylib) |
| `assets/` | models, engine sounds, font |
| `tools/` | tests that fly the physics without a window, and the scripts that made the models |
| `docs/` | notes from the development, and what changed in every version |

Some file names and the older notes still use the real names (Starship, Super Heavy, Starbase): the game was called "Starship simulator" while it was being made.

## How it was made

The idea, the direction and the playtesting are by RuzLanded. The code was written with Claude Code, an AI tool.

<!-- RuzLanded: when you write a part yourself, list it here. That is worth more than everything above. -->

## Licences

The code is under the [MIT licence](LICENSE). The models, the font and the sounds belong to other people and keep their own terms:

- RuzShip model: adapted from "Starship V2" by kain26 (MIT)
- Big Ruz and tower models: adapted from "As solid as the proof" by Machinist and the Tangle Discovery contributors (MIT)
- Launch pad: adapted from "Ship 42 / Pad 2 Reconstruction" by Jay1023CN ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/))
- Font: D-DIN (SIL Open Font License 1.1)
- Engine roar: recordings published by NASA. Five short effects were made with an AI tool. See `assets/sounds/SOURCES.md`

Links and the changes that were made are in [MODEL_ASSETS.md](MODEL_ASSETS.md). Keep these credits if you share the game.
