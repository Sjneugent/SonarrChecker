#pragma once
#include "models.h"

namespace tvda {
bool ParseArgs(int argc, wchar_t* argv[], Config& cfg, bool& helpOnly);
void PrintUsage();
}