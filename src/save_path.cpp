#include "save_path.h"

namespace savepath
{
static std::string g_folder;
void Use(const std::string &folder) { g_folder = folder; }
const std::string &Folder() { return g_folder; }
std::string Of(const char *file) { return g_folder.empty() ? std::string(file) : g_folder + "/" + file; }
}