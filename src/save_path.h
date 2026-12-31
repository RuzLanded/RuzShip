#pragma once

// Where the files of a game are: next to the program for the classic one, in saves/<name>/ while a space
// program is being played (program.h). Money, boosters and the base on Mars then belong to that program.

#include <string>

namespace savepath
{
void Use(const std::string &folder);        // "" = the classic game. Ends without a slash
const std::string &Folder();
std::string Of(const char *file);
}