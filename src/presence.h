#pragma once

// What Discord shows about the flight, in words (discord.cpp sends it). No names of saves, friends or people.

#include "simulation.h"
#include <string>

namespace presence
{
struct Where { bool menu = false, books = false, tunnel = false, inFlight = false, replaying = false; };       // books: the pages of a space program
void Words(const Simulation &s, const Where &w, std::string &details, std::string &state);
}
