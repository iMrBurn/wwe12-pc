// The Story Designer's added scenes (wwe12_story_scenes.cpp), as MountEntrances (wwe12_arena_pages.cpp) takes them.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

struct StoryPart {
  std::string rel, group, name;  // "pac/evt/RSC0.pac", "EVPU", "4071"
  std::vector<uint8_t> data;
  bool replace = false;  // (in place of the game's entry: the library)
};

bool Wwe12StoryScenesOn();  // wwe12_story_scenes

// The game's scene whose picture an added scene shows in the list, 0: not an added one.
int Wwe12StoryPicture(int scene);

// The scenes' texts, given to the text lookup; with `parts`, also what to add to the game's files (`read_game`: a file
// as the game would get it without us).
std::vector<StoryPart> Wwe12StoryScenes(const std::filesystem::path &mods, bool parts,
                                        const std::function<bool(const std::string &, std::vector<uint8_t> &)> &read_game);
