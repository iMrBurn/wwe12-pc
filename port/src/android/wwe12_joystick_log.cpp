// Android: every joystick SDL sees that has NO gamepad mapping goes into the log (name, USB ids, SDL GUID, buttons,
// axes, hats). The game's input driver (sdl_input_driver.cpp) only reacts to SDL_EVENT_GAMEPAD_ADDED, which SDL sends
// only for devices it knows a mapping for: a pad without one (a PS2 adapter, an unknown USB pad, #87) was ignored
// without a trace. With the GUID from this line, a mapping line can be written for the pad in gamecontrollerdb.txt
// (the app's folder, see WWE12Activity.prepareFolder).
#include <SDL3/SDL.h>

#include <chrono>
#include <thread>

#include "core/logging.h"

namespace {

void LogJoystick(SDL_JoystickID id, const char *why) {
  if (SDL_IsGamepad(id))
    return;
  char guid[64] = {};
  SDL_GUIDToString(SDL_GetJoystickGUIDForID(id), guid, sizeof(guid));
  int buttons = -1, axes = -1, hats = -1;
  if (SDL_Joystick *j = SDL_OpenJoystick(id)) {
    buttons = SDL_GetNumJoystickButtons(j);
    axes = SDL_GetNumJoystickAxes(j);
    hats = SDL_GetNumJoystickHats(j);
    SDL_CloseJoystick(j);
  }
  const char *name = SDL_GetJoystickNameForID(id);
  BD_INFO("[input] joystick without a gamepad mapping ({}): \"{}\" | VID 0x{:04X} PID 0x{:04X} | GUID {} | "
          "{} buttons, {} axes, {} hats | add a line for this GUID to gamecontrollerdb.txt in the app's folder",
          why, name ? name : "?", SDL_GetJoystickVendorForID(id), SDL_GetJoystickProductForID(id), guid, buttons,
          axes, hats);
}

bool SDLCALL Watch(void *, SDL_Event *event) {
  if (event->type == SDL_EVENT_JOYSTICK_ADDED)
    LogJoystick(event->jdevice.which, "plugged in");
  return true;
}

}  // namespace

// Called once at start-up (wwe12_app.h): waits for the game's input driver to start SDL's gamepad subsystem, then
// logs the joysticks already plugged in and the ones that come later.
void Wwe12AndroidJoystickLog() {
  std::thread([] {
    for (int i = 0; i < 240 && !SDL_WasInit(SDL_INIT_GAMEPAD); ++i)
      std::this_thread::sleep_for(std::chrono::milliseconds(500));
    if (!SDL_WasInit(SDL_INIT_GAMEPAD))
      return;
    SDL_AddEventWatch(Watch, nullptr);
    int count = 0;
    if (SDL_JoystickID *ids = SDL_GetJoysticks(&count)) {
      for (int i = 0; i < count; ++i)
        LogJoystick(ids[i], "already plugged in");
      SDL_free(ids);
    }
  }).detach();
}
