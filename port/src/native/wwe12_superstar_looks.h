// SUPERSTAR LOOKS (2.0): what the native page (wwe12_looks_page.cpp) and the menus need from each other.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

struct PPCContext;

// Option page number (InitInGameOptions(100 + it)), next to GRAPHICS' 0-2, JUKEBOX's 3-6 and CPU AI's 8; + 1: a row
// changed, + 2: the changes undone, + 3: each frame while the page is used (its picture shows).
constexpr int kWwe12LooksPage = 20;
// Text ids: the entry and the page's title, the rows' labels (43501-43506), their values (43510-43515), the
// line under the title (43520).
constexpr uint32_t kWwe12LooksText = 43500;

// The page's side, wwe12_looks_page.cpp.
bool Wwe12LooksMenuEnabled();
const uint8_t *Wwe12LooksPageScript(size_t *size);
void Wwe12LooksPageInit(uint32_t array, const PPCContext &ctx, uint8_t *base);
void Wwe12LooksPageUpdate(int what, uint32_t array, const PPCContext &ctx, uint8_t *base);  // 0 save, 1 changed, 2 undo, 3 frame
std::string Wwe12LooksText(uint32_t id);
void Wwe12LooksMenu(PPCContext &ctx);  // CREATE MODES > SUPERSTAR: its row, in the menus' table (before it is parsed)

// The looks' side, wwe12_superstar_looks.cpp.
bool Wwe12LooksReadGame(const std::string &rel, std::vector<uint8_t> &out);  // a file as the game sees it
const std::filesystem::path &Wwe12LooksFolder();                             // the save's folder (superstar_looks.txt)
// The records (of the CAW's list of that category) a man's or a woman's look can use, in the list's order.
std::vector<int> Wwe12LooksRecords(int category, bool woman);
// The game's own picture of a record (RGBA), as in its CREATE A SUPERSTAR menus. Game thread.
bool Wwe12LooksPicture(int category, int record, int &w, int &h, std::vector<uint8_t> &rgba);
// The attires (0-3) a superstar of the game has, from his file's list; empty: no file.
std::vector<int> Wwe12LooksAttires(int superstar);
