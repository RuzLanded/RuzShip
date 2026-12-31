#pragma once

// "Playing RuzShip" in Discord, with what is being flown (Rich Presence). Talks to the Discord app on
// the same computer through its local pipe; no library, nothing goes anywhere else. Without Discord, or
// without an application id in assets/discord_id.txt, nothing happens.

#include <string>

namespace discord
{
enum State { NO_ID, LOOKING, CONNECTED, REFUSED };      // LOOKING: Discord is not open
State Now();
void Show(const std::string &details, const std::string &state);        // the two lines. Call it as often as you like: Discord gets it when it has changed, and not too often
void Stop();                                                             // takes it away again
void Close();                                                            // the game ends
}
