// WWE '12 PC: OPTIONS > GRAPHICS > CPU AI, the CPU's settings (wwe12_cpu_ai.cpp, 2.0).
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

// Text id of the entry (the GRAPHICS sub-menu's fourth, wwe12_menu_patch.cpp) and of the page's title.
constexpr uint32_t kWwe12CpuAiText = 43104;

// Option page number (InitInGameOptions(100 + it)), next to GRAPHICS' 0-2 and JUKEBOX's 3-6.
constexpr int kWwe12CpuAiPage = 8;

// Called once by the app: the wwe12.toml the page saves to (changed rows only).
void Wwe12CpuAiInit(std::filesystem::path toml_path);

// True when the GRAPHICS sub-menu has the CPU AI entry (wwe12_cpu_ai_page).
bool Wwe12CpuAiMenuEnabled();

// True when the entry is BALANCING's 4th (wwe12_cpu_ai_balancing), else GRAPHICS' 4th.
bool Wwe12CpuAiInBalancing();

// The page script (compiled Lua 5.1, tools/graphics_pages.py).
const uint8_t *Wwe12CpuAiPageScript(size_t *size);

// yOption.InitInGameOptions / UpdateInGameOptions for the page (value i, enabled N+i, maximum 2N+i).
void Wwe12CpuAiPageInit(uint32_t array);
void Wwe12CpuAiPageUpdate(uint32_t array);

// The text of one of the page's ids in the player's language, or empty.
std::string Wwe12CpuAiText(uint32_t id);

// The CPU screen (wwe12_cpu_ai_screen): from the XInputGetState hook (wwe12_intros.cpp). -1 = open, the whole pad
// hidden; else the buttons to hide (held from the screen).
int Wwe12CpuAiPad(uint32_t user, uint16_t buttons, int16_t lx, int16_t ly);
// Player 1's buttons to press: B once the screen closed (leaves the page under it).
uint16_t Wwe12CpuAiPress();
