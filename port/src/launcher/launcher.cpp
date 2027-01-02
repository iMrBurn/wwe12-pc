// WWE '12 PC launcher: settings (written to wwe12.toml next to the exe), saves, mods, and Play.
// Win32 + Direct3D 11 + Dear ImGui, so it runs anywhere the game does (Steam Deck via Proton too).

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <unordered_map>
#include <vector>

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include "changelog.h"
#include "diagnostics.h"
#include "disk_type.h"
#include "path_utf8.h"
#include "game_disc.h"
#include "rosters.h"
#include "game_process.h"
#include "keybinds.h"
#include "mods.h"
#include "discovery.h"
#include "mod_check.h"
#include "dlc_add.h"
#include "benchmark_run.h"
#include "machine_profile.h"
#include "saves.h"
#include "toml_file.h"
#include "ui_style.h"
#include "updater.h"
#include "vulkan_check.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;

namespace {

using namespace ui;  // ui_style.h: the look shared with the Mod Maker

// ---------------------------------------------------------------------------------------------
// Device
ComPtr<ID3D11Device> g_device;
ComPtr<ID3D11DeviceContext> g_context;
ComPtr<IDXGISwapChain> g_swapchain;
ComPtr<ID3D11RenderTargetView> g_rtv;
UINT g_resize_w = 0, g_resize_h = 0;

void CreateRenderTarget() {
  ComPtr<ID3D11Texture2D> back;
  g_swapchain->GetBuffer(0, IID_PPV_ARGS(&back));
  g_device->CreateRenderTargetView(back.Get(), nullptr, &g_rtv);
}

bool CreateDevice(HWND hwnd) {
  DXGI_SWAP_CHAIN_DESC sd{};
  sd.BufferCount = 2;
  sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  sd.OutputWindow = hwnd;
  sd.SampleDesc.Count = 1;
  sd.Windowed = TRUE;
  sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
  const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
  HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels,
                                             2, D3D11_SDK_VERSION, &sd, &g_swapchain, &g_device,
                                             nullptr, &g_context);
  if (FAILED(hr))  // no usable GPU driver: software rendering still shows the launcher
    hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2,
                                       D3D11_SDK_VERSION, &sd, &g_swapchain, &g_device, nullptr,
                                       &g_context);
  if (FAILED(hr))
    return false;
  CreateRenderTarget();
  return true;
}

// Picture bytes (PNG, JPG...) -> shader resource view, through WIC. max_side > 0 refuses a picture bigger than that
// (a picture from outside must not fill the memory).
ComPtr<ID3D11ShaderResourceView> SrvFromBytes(const void *bytes, DWORD size, int &w, int &h, UINT max_side = 0) {
  ComPtr<ID3D11ShaderResourceView> srv;
  ComPtr<IWICImagingFactory> wic;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&wic))))
    return srv;
  ComPtr<IWICStream> stream;
  wic->CreateStream(&stream);
  stream->InitializeFromMemory(static_cast<BYTE *>(const_cast<void *>(bytes)), size);
  ComPtr<IWICBitmapDecoder> decoder;
  if (FAILED(wic->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad,
                                          &decoder)))
    return srv;
  ComPtr<IWICBitmapFrameDecode> frame;
  if (FAILED(decoder->GetFrame(0, &frame)))
    return srv;
  ComPtr<IWICFormatConverter> conv;
  if (FAILED(wic->CreateFormatConverter(&conv)) ||
      FAILED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0,
                              WICBitmapPaletteTypeCustom)))
    return srv;
  UINT uw = 0, uh = 0;
  conv->GetSize(&uw, &uh);
  if (uw == 0 || uh == 0 || (max_side && (uw > max_side || uh > max_side)))
    return srv;
  std::vector<BYTE> pixels(size_t(uw) * uh * 4);
  conv->CopyPixels(nullptr, uw * 4, UINT(pixels.size()), pixels.data());
  D3D11_TEXTURE2D_DESC td{};
  td.Width = uw;
  td.Height = uh;
  td.MipLevels = 1;
  td.ArraySize = 1;
  td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  td.SampleDesc.Count = 1;
  td.Usage = D3D11_USAGE_DEFAULT;
  td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
  D3D11_SUBRESOURCE_DATA init{pixels.data(), uw * 4, 0};
  ComPtr<ID3D11Texture2D> tex;
  if (SUCCEEDED(g_device->CreateTexture2D(&td, &init, &tex)))
    g_device->CreateShaderResourceView(tex.Get(), nullptr, &srv);
  w = int(uw);
  h = int(uh);
  return srv;
}

// Embedded PNG resource (the logo) -> shader resource view.
ComPtr<ID3D11ShaderResourceView> LoadPngResource(int id, int &w, int &h) {
  HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10) /* RT_RCDATA */);
  if (!res)
    return {};
  HGLOBAL data = LoadResource(nullptr, res);
  return SrvFromBytes(LockResource(data), SizeofResource(nullptr, res), w, h);
}

// ---------------------------------------------------------------------------------------------
// Paths and helpers
fs::path ExeDir() {
  wchar_t buf[MAX_PATH];
  GetModuleFileNameW(nullptr, buf, MAX_PATH);
  return fs::path(buf).parent_path();
}

fs::path DocumentsDir() {
  PWSTR p = nullptr;
  fs::path out;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &p)))
    out = p;
  CoTaskMemFree(p);
  return out;
}

// The game's newest log (Documents\wwe12\logs or the logs folder next to the exe): when it says "graphics device lost on
// '<card>'", the graphics driver stopped last time. Returns the card ("?" if unnamed), or "" when there is no such line.
// Read once when the launcher starts: a later run without the crash writes a newer log, so the banner goes away.
std::string LastGraphicsCrash() {
  static bool done = false;
  static std::string card;
  if (done)
    return card;
  done = true;
  try {
    std::error_code ec;
    fs::path newest;
    fs::file_time_type when{};
    for (const fs::path &dir : {DocumentsDir() / "wwe12" / "logs", ExeDir() / "logs"})
      for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() != L".log")
          continue;
        const auto t = it->last_write_time(ec);
        if (!ec && (newest.empty() || t > when)) {
          newest = it->path();
          when = t;
        }
      }
    if (newest.empty())
      return card;
    std::ifstream f(newest, std::ios::binary | std::ios::ate);
    if (!f)
      return card;
    const std::streamoff size = f.tellg(), want = std::min<std::streamoff>(size, 16 << 20);  // the last 16 MB
    f.seekg(size - want);
    std::string text(size_t(want), '\0');
    f.read(text.data(), want);
    const std::string key = "graphics device lost on '";
    const size_t at = text.rfind(key);
    if (at != std::string::npos) {
      const size_t from = at + key.size(), to = text.find('\'', from);
      card = to == std::string::npos || to == from ? "?" : text.substr(from, std::min<size_t>(to - from, 80));
    }
  } catch (...) {
  }
  return card;
}

void OpenFolder(const fs::path &p) {
  std::error_code ec;
  fs::create_directories(p, ec);
  ShellExecuteW(nullptr, L"open", p.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void OpenUrl(const wchar_t *url) {
  ShellExecuteW(nullptr, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
}

std::string Narrow(const std::wstring &w) {
  if (w.empty())
    return {};
  const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr,
                                    nullptr);
  std::string s(size_t(n), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), s.data(), n, nullptr, nullptr);
  return s;
}

std::vector<std::string> GpuNames() {
  std::vector<std::string> names;
  ComPtr<IDXGIFactory1> factory;
  if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
    return names;
  ComPtr<IDXGIAdapter1> adapter;
  for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
    DXGI_ADAPTER_DESC1 d{};
    adapter->GetDesc1(&d);
    if (!(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
      const std::string n = Narrow(d.Description);
      if (std::find(names.begin(), names.end(), n) == names.end())
        names.push_back(n);
    }
    adapter.Reset();
  }
  return names;
}

// The game finds its files as assets or game default.xex (or the project assets in a build
// folder), an .iso in game\, or an .iso next to the exe.
bool GameFilesFound(const fs::path &dir) {
  std::error_code ec;
  for (const auto &d : {dir / "assets", dir / "game", dir / ".." / ".." / ".." / "assets"})
    if (fs::exists(d / "default.xex", ec))
      return true;
  for (const auto &d : {dir / "game", dir}) {
    for (const auto &e : fs::directory_iterator(d, ec)) {
      auto ext = e.path().extension().wstring();
      std::transform(ext.begin(), ext.end(), ext.begin(), ::towlower);
      if (ext == L".iso")
        return true;
    }
  }
  return false;
}

// ---------------------------------------------------------------------------------------------
// Texts (French when the game language is French, English otherwise)
struct Texts {
  const char *play, *settings, *controls, *mods, *saves, *about;
  const char *play_button, *version, *game_found, *game_missing;
  const char *language, *resolution, *res_auto, *display, *fullscreen, *window, *vsync, *fps60,
      *fps60_hint, *sharpness, *off, *gpu, *gpu_auto, *exit_entry, *exit_hint, *saved_note;
  const char *keyboard, *keyboard_hint, *reset_keys, *pad_note;
  const char *mods_text, *open_mods, *mods_count;
  const char *about_text, *github;
  const char *updates, *checking, *up_to_date, *update_available, *install_update, *check_failed,
      *check_now, *check_at_start, *downloading, *update_failed;
  const char *whats_new;
  const char *vulkan_ok, *vulkan_missing;
  const char *support, *support_hint, *diag_copy, *diag_copied, *diag_failed, *open_logs;
  const char *include_beta, *update_game_running, *save_failed, *already_running, *wait_busy;
  const char *keys_howto, *keys_set, *keys_add, *keys_press, *keys_bad, *keys_dup, *keys_restart;
  const char *kb_player, *kb_player_hint, *kb_p1, *kb_p2, *kb_p3, *kb_p4;
  const char *tab_display, *tab_graphics, *tab_advanced, *borderless, *window_size, *screen_size, *custom,
      *fps_limit, *no_limit, *fps_limit_hint, *show_fps, *cpu_priority, *prio_normal, *prio_above, *prio_high,
      *prio_hint, *more_graphics, *window_note;
  const char *crowd, *crowd_hint, *msaa, *dof, *shadow_res, *shadow_dist, *edge_blur, *edge_blur_hint;
  const char *music, *music_text, *open_music, *music_count, *music_unread, *music_volume, *music_volume_hint,
      *music_empty;
  const char *icons, *icons_auto, *icons_xbox, *icons_ps, *icons_hint;
  const char *gpu_used, *gpu_dedicated, *gpu_integrated, *gpu_others;
  const char *keys_mod_alone;
  const char *api, *api_auto, *api_vulkan, *api_d3d12, *api_hint, *api_d3d12_missing;
  const char *defenses, *defenses_off, *defenses_hint, *qualifiers, *qualifiers_hint;
  const char *mc_unlock, *mc_unlock_hint;
  const char *aspect, *aspect_auto, *aspect_stretch, *aspect_hint;
  const char *lowend, *lowend_hint, *lowend_undo, *lowend_undo_hint;
  const char *api_d3d11, *api_d3d11_missing;
  const char *widescreen, *widescreen_hint, *widescreen_stretch;
  // Steam Deck / small PC profile offer (machine_profile.h).
  const char *prof_title_deck, *prof_title_small, *prof_why, *prof_res, *prof_off_all, *prof_off_two, *prof_wide,
      *prof_vulkan, *prof_apply, *prof_later, *prof_never, *prof_undo_note, *prof_guide;
};

const Texts kEnglish = {
    "PLAY", "SETTINGS", "CONTROLS", "MODS", "SAVES", "ABOUT",
    "PLAY", "Version", "Game files found.",
    "Game files missing: put your WWE '12 (Xbox 360) .iso, or its extracted files, in the \"game\" folder.",
    "Language", "Internal resolution", "Automatic", "Display mode", "Full screen", "Window", "V-Sync",
    "60 fps entrances and cutscenes",
    "The original game runs them at 30 fps.",
    "Texture sharpness", "Off", "Graphics card", "Automatic", "EXIT entry in the main menu",
    "Replaces SHOP (the closed Xbox LIVE store).", "Changes are saved right away.",
    "Keyboard",
    "Several keys per action, separated by commas. ZQSD and WASD both work.",
    "Default keys", "Xbox and PlayStation controllers work out of the box.",
    "Files put in the mods folder replace the game's own, at the same path as on the disc.\n"
    "Example: mods\\movies\\titantron\\100.bik replaces that titantron video.",
    "Open the mods folder", "file(s) in the mods folder",
    "WWE '12 PC is an unofficial native port of WWE '12 (Xbox 360), made by fans.\n"
    "Native renderer adapted from nefariousjosiah's SmackDown vs. Raw ports, on the ReXGlue SDK\n"
    "and re:Blue. DLC support by Banshee. Mod Maker and texture packs based on Kaiko's\n"
    "SmackDown vs. Raw 2011 port (Bink reader ported from FFmpeg, LGPL). Performance and stability ideas studied from\n"
    "Jarrodfeng's WWE 2K14 recomp (BSD-3-Clause), credited with the author's agreement. Free software under the GPL-3.0 licence.\n"
    "No game data is included.\n\n"
    "Not affiliated with WWE, THQ or Yuke's.",
    "Project page on GitHub",
    "Updates", "Checking for updates...", "Up to date.", "New version available:",
    "Download and install", "Could not check for updates.", "Check now", "Check at startup",
    "Downloading...", "Update failed:",
    "What's new in this version",
    "Graphics card: %s",
    "No Vulkan graphics driver found: the game cannot draw its picture (black window). "
    "Update your graphics drivers. Very old graphics chips (such as the Intel HD 5000 series) "
    "have no Vulkan driver and cannot run the game yet.",
    "Support",
    "Having a problem? Copy the diagnostic info and paste it in your bug report: it holds your "
    "graphics card, driver and settings, nothing personal. The game's logs are in the logs folder.",
    "Copy diagnostic info", "Copied. Paste it in your bug report.", "Could not copy.",
    "Open the logs folder",
    "Include beta versions", "The game is running: close it, then check again.",
    "Could not save your settings. Is the game folder read-only (for example inside Program Files)? "
    "Move the game folder to your Documents or Desktop.",
    "The game is already running.",
    "Please wait: a backup, an import or an update is in progress.",
    "Click Set, then press the key to use: it replaces the current ones. + adds a second key. "
    "You can also type key names separated by commas (for example Z,W).",
    "Set", "+", "Press a key...",
    "Key names the game does not know (they would do nothing): %s. Use Set and press the key instead.",
    "The same key is used for several actions: %s",
    "Changes apply the next time you start the game.",
    "Keyboard plays as",
    "To play with a friend: keep your controller as player 1 and set the keyboard to player 2, so they "
    "are two separate controllers. With player 2 and no controller plugged in, nobody is player 1.",
    "Player 1 (shares player 1 with controller 1)", "Player 2 (separate controller)", "Player 3", "Player 4",
    "DISPLAY", "GRAPHICS", "ADVANCED", "Borderless window", "Window size", "Screen size", "Custom",
    "Frame limit", "No limit",
    "The game already runs at 60 frames per second. A 60 limit only evens out short bursts above 60.",
    "Show the FPS counter (F2 shows or hides it in the game)", "CPU priority", "Normal", "Above normal", "High",
    "A higher priority can help on a busy PC; High may slow your other programs.",
    "Graphics options apply the next time you start the game.",
    "Window mode and size apply the next time you start the game.",
    "Crowd", "Fewer people = lighter on small PCs; Empty = empty stands.", "Anti-aliasing (smooth edges)",
    "Depth of field (blur behind the wrestlers)", "Shadows", "Shadow distance",
    "Edge blur filter", "The console's own anti-aliasing blur; off keeps the picture sharp.",
    "MUSIC",
    "Put your own tracks (mp3, m4a, aac, wma, wav, flac) in the music folder. In the game, pick them wherever "
    "it lets you choose the music of a created wrestler. Track names are cut to 39 characters in the game.",
    "Open the music folder", "track(s) found", "not read by the game (unsupported format):", "Volume of your tracks",
    "-20 dB matches the game's own music. Louder songs are lowered to this level. Applies the next time you start the game.",
    "No track yet: put some files in the music folder.",
    "Button icons in the game", "Automatic", "Xbox", "PlayStation",
    "Automatic shows PlayStation icons only if the PlayStation controller was already detected when the game "
    "started; if you still see Xbox icons with your PlayStation controller, pick PlayStation. Applies the next "
    "time you start the game.",
    "Graphics card used: %s", "dedicated", "integrated", "Cards found: %s",
    "Shift, Ctrl or Alt set on its own is a key of its own, so these combinations will do nothing: %s",
    "Graphics API", "Automatic", "Vulkan", "DirectX 12",
    "Vulkan by default; try DirectX 12 if you have graphics problems. DirectX 11: for older graphics cards "
    "without Vulkan 1.2 or DirectX 12. Automatic tries Vulkan, then DirectX 12, then DirectX 11. Applies the "
    "next time you start the game.",
    "The DirectX 12 version of the game (wwe12_d3d12.exe) was not found: the game starts with Vulkan instead.",
    "Title defenses in weekly shows", "Off (original game)",
    "In Universe mode, a match on the weekly card can become a title match. Percentage chance.",
    "Money in the Bank / Elimination Chamber qualifiers",
    "Qualifying matches and news before Money in the Bank and Elimination Chamber (Universe mode).",
    "Extended Match Creator",
    "Unlocks in the Match Creator: time limit everywhere, KO and Last Man Standing in Cage/Hell in a Cell, "
    "Over the Top Rope and Elimination with 3+ Superstars.",
    "Picture format", "Automatic (black bars)", "Stretch (fills the screen)",
    "Automatic keeps the game's 16:9 shape, with black bars on other screens (16:10, 21:9...), except in matches and entrances if the option below is on. Stretch fills the whole screen, but the picture is stretched: about 11 % on a 16:10 screen, more on wider screens.",
    "Low-end PC",
    "480p, no crowd, no shadows, no depth of field: for weak PCs. Nothing else changes.",
    "Undo the preset",
    "Puts back the resolution, crowd, shadows and depth of field you had before the preset (and the 16:10 option and "
    "the graphics API, if the Steam Deck / small PC profile changed them).",
    "DirectX 11",
    "The DirectX 11 version of the game (wwe12_d3d11.exe) was not found: the game starts with Vulkan instead.",
    "16:10 and ultrawide screens",
    "Fills 16:10 and ultrawide windows in matches and entrances; menus stay 16:9. Turn off for the old black bars.",
    "Not used with the Stretch picture format.",
    "This looks like a Steam Deck", "This looks like a small PC",
    "On this kind of machine the processor limits the game more than the graphics card: a lower resolution and "
    "fewer effects give a steadier speed.",
    "Resolution: %dp", "Crowd, shadows and depth of field: off", "Shadows and depth of field: off",
    "16:10 picture fill: on", "Graphics: Vulkan",
    "Apply the profile", "Not now", "No thanks, don't ask again",
    "Nothing is changed unless you apply it, and SETTINGS > Undo the preset puts your old values back.",
    "Steam Deck guide: see the FAQ (docs/FAQ.md on the project page), section \"Steam Deck\"."};

const Texts kFrench = {
    "JOUER", "RÉGLAGES", "CONTRÔLES", "MODS", "SAUVEGARDES", "À PROPOS",
    "JOUER", "Version", "Fichiers du jeu trouvés.",
    "Fichiers du jeu manquants : mettez l'image .iso de votre WWE '12 (Xbox 360), ou ses fichiers extraits, dans le "
    "dossier \"game\".",
    "Langue", "Résolution interne", "Automatique", "Mode d'affichage", "Plein écran", "Fenêtre", "V-Sync",
    "Entrées et cinématiques à 60 fps",
    "Le jeu d'origine les fait tourner à 30 images par seconde.",
    "Netteté des textures", "Désactivée", "Carte graphique", "Automatique",
    "Entrée QUITTER dans le menu principal", "Remplace SHOP (la boutique Xbox LIVE, fermée).",
    "Les changements sont enregistrés tout de suite.",
    "Clavier",
    "Plusieurs touches par action, séparées par des virgules. ZQSD et WASD marchent tous les deux.",
    "Touches par défaut", "Les manettes Xbox et PlayStation marchent d'office.",
    "Les fichiers posés dans le dossier mods remplacent ceux du jeu, au même chemin que sur le "
    "disque.\nExemple : mods\\movies\\titantron\\100.bik remplace cette vidéo de titantron.",
    "Ouvrir le dossier mods", "fichier(s) dans le dossier mods",
    "WWE '12 PC est un portage natif non officiel de WWE '12 (Xbox 360), fait par des fans.\n"
    "Rendu natif adapté des portages SmackDown vs. Raw de nefariousjosiah, sur le SDK ReXGlue\n"
    "et re:Blue. Support des DLC par Banshee. Mod Maker et packs de textures basés sur le\n"
    "portage SmackDown vs. Raw 2011 de Kaiko (lecteur Bink porté de FFmpeg, LGPL). Idées de performance et de stabilité\n"
    "étudiées dans le recomp de WWE 2K14 de Jarrodfeng (BSD-3-Clause), citées avec l'accord de l'auteur. Logiciel libre sous licence GPL-3.0.\n"
    "Aucune donnée du jeu n'est fournie.\n\n"
    "Sans lien avec WWE, THQ ou Yuke's.",
    "Page du projet sur GitHub",
    "Mises à jour", "Recherche de mises à jour...", "À jour.", "Nouvelle version disponible :",
    "Télécharger et installer", "Impossible de vérifier les mises à jour.", "Vérifier",
    "Vérifier au démarrage", "Téléchargement...", "Échec de la mise à jour :",
    "Nouveautés de cette version",
    "Carte graphique : %s",
    "Aucun pilote graphique Vulkan trouvé : le jeu ne peut pas afficher d'image (fenêtre noire). "
    "Mettez à jour les pilotes de votre carte graphique. Les très vieilles puces (comme la série "
    "Intel HD 5000) n'ont pas de pilote Vulkan et ne peuvent pas encore faire tourner le jeu.",
    "Aide",
    "Un problème ? Copiez les infos de diagnostic et collez-les dans votre rapport de bug : elles "
    "contiennent votre carte graphique, son pilote et vos réglages, rien de personnel. Les journaux "
    "du jeu sont dans le dossier des journaux.",
    "Copier les infos de diagnostic", "Copié. Collez-le dans votre rapport de bug.",
    "Copie impossible.", "Ouvrir le dossier des journaux",
    "Inclure les versions bêta", "Le jeu est lancé : fermez-le, puis vérifiez à nouveau.",
    "Impossible d'enregistrer vos réglages. Le dossier du jeu est-il en lecture seule (par exemple "
    "dans Program Files) ? Déplacez le dossier du jeu dans Documents ou sur le Bureau.",
    "Le jeu est déjà lancé.",
    "Patientez : une copie, un import ou une mise à jour est en cours.",
    "Cliquez sur Définir, puis appuyez sur la touche à utiliser : elle remplace les actuelles. + en ajoute "
    "une deuxième. Vous pouvez aussi taper des noms de touches séparés par des virgules (par exemple Z,W).",
    "Définir", "+", "Appuyez sur une touche...",
    "Noms de touches inconnus du jeu (ils ne feraient rien) : %s. Utilisez Définir puis appuyez sur la touche.",
    "La même touche sert à plusieurs actions : %s",
    "Les changements s'appliquent au prochain lancement du jeu.",
    "Le clavier joue comme",
    "Pour jouer avec un ami : gardez votre manette comme joueur 1 et mettez le clavier en joueur 2 : ce "
    "sont alors deux manettes séparées. Avec le joueur 2 et sans manette branchée, personne n'est joueur 1.",
    "Joueur 1 (partage le joueur 1 avec la manette 1)", "Joueur 2 (manette séparée)", "Joueur 3", "Joueur 4",
    "AFFICHAGE", "GRAPHISMES", "AVANCÉ", "Fenêtre sans bordure", "Taille de la fenêtre", "Taille de l'écran",
    "Personnalisée", "Limite d'images", "Aucune limite",
    "Le jeu tourne déjà à 60 images par seconde. Une limite à 60 sert seulement à lisser les courtes pointes au-dessus de 60.",
    "Afficher le compteur d'images par seconde (F2 l'affiche ou le cache dans le jeu)", "Priorité du processeur",
    "Normale", "Supérieure", "Haute",
    "Une priorité plus haute peut aider sur un PC chargé ; Haute peut ralentir vos autres programmes.",
    "Les options graphiques s'appliquent au prochain lancement du jeu.",
    "Le mode et la taille de la fenêtre s'appliquent au prochain lancement du jeu.",
    "Foule", "Moins de monde = plus léger sur les petits PC ; Vide = gradins vides.",
    "Anticrénelage (bords lissés)", "Profondeur de champ (flou derrière les catcheurs)", "Ombres",
    "Distance des ombres", "Filtre de flou des bords",
    "Le flou anticrénelage de la console ; désactivé garde l'image nette.",
    "MUSIQUE",
    "Mettez vos propres morceaux (mp3, m4a, aac, wma, wav, flac) dans le dossier music. Dans le jeu, choisissez-les "
    "là où il laisse choisir la musique d'un catcheur créé. Les noms sont coupés à 39 caractères dans le jeu.",
    "Ouvrir le dossier musique", "morceau(x) trouvé(s)", "non lus par le jeu (format non pris en charge) :",
    "Volume de vos morceaux",
    "-20 dB correspond à la musique du jeu. Les morceaux plus forts sont baissés à ce niveau. S'applique au prochain lancement du jeu.",
    "Aucun morceau : mettez des fichiers dans le dossier musique.",
    "Icônes des boutons dans le jeu", "Automatique", "Xbox", "PlayStation",
    "Automatique affiche les icônes PlayStation seulement si la manette PlayStation était déjà détectée au "
    "démarrage du jeu ; si vous voyez encore les icônes Xbox avec votre manette PlayStation, choisissez "
    "PlayStation. S'applique au prochain lancement du jeu.",
    "Carte graphique utilisée : %s", "dédiée", "intégrée", "Cartes détectées : %s",
    "Shift, Ctrl ou Alt réglé seul devient une touche à part entière : ces combinaisons ne marcheront donc pas : %s",
    "API graphique", "Automatique", "Vulkan", "DirectX 12",
    "Vulkan par défaut ; essayez DirectX 12 si vous avez des problèmes graphiques. DirectX 11 : pour les cartes "
    "graphiques plus anciennes, sans Vulkan 1.2 ni DirectX 12. Automatique essaie Vulkan, puis DirectX 12, puis "
    "DirectX 11. S'applique au prochain lancement du jeu.",
    "La version DirectX 12 du jeu (wwe12_d3d12.exe) est introuvable : le jeu démarre avec Vulkan à la place.",
    "Défenses de titre en weekly", "Désactivées (jeu d'origine)",
    "Dans le mode Univers, un match de la carte weekly peut devenir un match de titre. Pourcentage de chances.",
    "Qualifications Money in the Bank / Elimination Chamber",
    "Matchs de qualification et news avant Money in the Bank et Elimination Chamber (mode Univers).",
    "Match Creator étendu",
    "Débloque dans le Match Creator : limite de temps partout, K.O. et Last Man Standing en cage/Hell in a Cell, "
    "Over the Top Rope et Élimination à 3 catcheurs ou plus.",
    "Format de l'image", "Automatique (bandes noires)", "Étirer (remplit l'écran)",
    "Automatique garde la forme 16:9 du jeu, avec des bandes noires sur les autres écrans (16:10, 21:9...), sauf pendant les matchs et les entrées si l'option ci-dessous est cochée. Étirer remplit tout l'écran, mais l'image est étirée : d'environ 11 % sur un écran 16:10, davantage sur un écran plus large.",
    "PC modeste",
    "480p, sans foule, sans ombres, sans profondeur de champ : pour les PC peu puissants. Rien d'autre ne change.",
    "Annuler le préréglage",
    "Remet la résolution, la foule, les ombres et la profondeur de champ que vous aviez avant le préréglage (et "
    "l'option 16:10 et l'API graphique, si le profil Steam Deck / petit PC les a changées).",
    "DirectX 11",
    "La version DirectX 11 du jeu (wwe12_d3d11.exe) est introuvable : le jeu démarre avec Vulkan à la place.",
    "Écrans 16:10 et ultralarges",
    "Remplit les fenêtres 16:10 et ultralarges pendant les matchs et les entrées ; les menus restent en 16:9. "
    "Décochez pour retrouver les anciennes bandes noires.",
    "Sans effet avec le format d'image Étirer.",
    "Cela ressemble à un Steam Deck", "Cela ressemble à un petit PC",
    "Sur ce genre de machine, c'est le processeur qui limite le jeu plus que la carte graphique : une résolution "
    "plus basse et moins d'effets donnent une vitesse plus régulière.",
    "Résolution : %dp", "Foule, ombres et flou de profondeur : coupés", "Ombres et flou de profondeur : coupés",
    "Image 16:10 remplie : activée", "Graphismes : Vulkan",
    "Appliquer le profil", "Pas maintenant", "Non merci, ne plus demander",
    "Rien ne change si vous n'appliquez pas, et RÉGLAGES > Annuler le préréglage remet vos anciennes valeurs.",
    "Guide Steam Deck : voir la FAQ (docs/FAQ.md sur la page du projet), section « Steam Deck »."};

// ---------------------------------------------------------------------------------------------
// Settings
struct KeyBind {
  const char *key;
  const char *label;
  const char *def;
};
const KeyBind kBinds[] = {
    {"keybind_lstick_up", "Left stick up", "Z,W"},
    {"keybind_lstick_down", "Left stick down", "S"},
    {"keybind_lstick_left", "Left stick left", "Q,A"},
    {"keybind_lstick_right", "Left stick right", "D"},
    {"keybind_rstick_up", "Right stick up", "Up"},
    {"keybind_rstick_down", "Right stick down", "Down"},
    {"keybind_rstick_left", "Right stick left", "Left"},
    {"keybind_rstick_right", "Right stick right", "Right"},
    {"keybind_x", "X", "J"},
    {"keybind_a", "A", "K"},
    {"keybind_b", "B", "L"},
    {"keybind_y", "Y", "I"},
    {"keybind_left_shoulder", "LB", "U"},
    {"keybind_right_shoulder", "RB", "O"},
    {"keybind_left_trigger", "LT", "R"},
    {"keybind_right_trigger", "RT", "Space"},
    {"keybind_lstick_press", "L3", "C"},
    {"keybind_rstick_press", "R3", "N"},
    {"keybind_dpad_up", "D-pad up", "T"},
    {"keybind_dpad_down", "D-pad down", "G"},
    {"keybind_dpad_left", "D-pad left", "F"},
    {"keybind_dpad_right", "D-pad right", "H"},
    {"keybind_start", "Start", "Return,Escape"},
    {"keybind_back", "Back", "Tab,Backspace"},
};

// French names of the actions (same order as kBinds); the key names themselves (A, X, LB...) stay as on the pad.
const char *const kBindLabelsFr[] = {
    "Stick gauche haut", "Stick gauche bas", "Stick gauche gauche", "Stick gauche droite",
    "Stick droit haut", "Stick droit bas", "Stick droit gauche", "Stick droit droite",
    "X", "A", "B", "Y", "LB", "RB", "LT", "RT", "L3", "R3",
    "Croix haut", "Croix bas", "Croix gauche", "Croix droite", "Start", "Retour"};
static_assert(std::size(kBindLabelsFr) == 24, "one French label per binding");

struct Settings {
  int language = 1;  // 1 en, 3 de, 4 fr, 5 es, 6 it
  int scale = 0;
  bool fullscreen = true;
  bool borderless = false;  // with fullscreen off: a window without title bar
  int win_w = 0, win_h = 0;  // window size in pixels (0 = the game's default)
  int fps_limit = 0;         // 0 = none
  bool show_fps = false;
  int cpu_priority = 0;  // 0 normal, 1 above normal, 2 high
  bool vsync = true;
  int frame_mode = 0;  // wwe12_frame_mode: 0 "original", 1 "30" (experimental), 2 "60_entrances"
  int aniso = 16;
  int title_defenses = 0;    // wwe12_universe_title_defenses, percent 0..100 (0 = the original game)
  bool qualifiers = false;   // wwe12_universe_qualifiers
  bool widescreen = true;    // wwe12_widescreen: matches and entrances fill 16:10 / ultrawide
  int aspect = 5;            // bd_aspect_ratio: 5 automatic (black bars), 6 stretch
  bool mc_unlock = true;     // wwe12_mc_unlock (extended Match Creator), on by default
  int api = 0;  // gpu_backend: 0 automatic ("any"), 1 vulkan, 2 d3d12 (wwe12_d3d12.exe), 3 d3d11 (wwe12_d3d11.exe)
  bool crowd = true;
  int crowd_density = 100;  // wwe12_crowd_density: how many of the crowd are drawn (100 / 50 / 25 %, #113)
  bool shadows = true;
  bool dof = true;  // depth of field
  int icons = 0;       // wwe12_button_icons: 0 auto, 1 xbox, 2 playstation
  int music_db = -20;  // xmp_music_level_db, -40..-6
  std::string gpu;
  bool exit_entry = true;
  bool console_picture = false;  // wwe12_console_picture (Xbox 360 TV correction; false = PC picture)
  bool discord = false;  // wwe12_discord (Discord Rich Presence, opt-in)
  int match_camera = 0;           // wwe12_match_camera: 0 normal, 1 ramp view
  bool live_screen = false;       // wwe12_live_screen: the match's "mirror" on the big screen (off = the show's logo)
  bool titantron_logo = true;     // wwe12_titantron_logo: the show's logo on the big screen during matches
  bool skip_replay = false;       // wwe12_skip_replay: skip the instant replay after matches
  bool wine_replay = false;       // wwe12_wine_replay: keep the replay under Wine / CrossOver (it is skipped there by default)
  bool mc_unrestricted = false;   // wwe12_mc_unrestricted: Match Creator without restrictions
  bool match_timer = false;       // wwe12_match_timer: m:ss timer at the top of the screen in matches
  bool chamber_entrances = false;  // wwe12_chamber_entrances: entrances in the Elimination Chamber (experimental)
  bool keyboard = true;
  int keyboard_player = 1;  // 1..4: the player the keyboard plays as (2 = separate from pad 1)
  char binds[std::size(kBinds)][64] = {};
};

TomlFile g_toml;
bool g_settings_ok = true;  // false when wwe12.toml could not be written
Settings g_s;

void LoadSettings() {
  g_toml.Load(ExeDir() / "wwe12.toml");
  g_s.language = g_toml.GetInt("user_language", 1);
  g_s.scale = g_toml.GetInt("svr_render_scale", 0);
  g_s.fullscreen = g_toml.GetBool("fullscreen", true);
  g_s.borderless = g_toml.GetBool("borderless", false);
  g_s.win_w = g_toml.GetInt("window_width", 0);
  g_s.win_h = g_toml.GetInt("window_height", 0);
  g_s.fps_limit = g_toml.GetInt("wwe12_fps_limit", 0);
  g_s.show_fps = g_toml.GetBool("wwe12_show_fps", false);
  g_s.cpu_priority = std::clamp(g_toml.GetInt("wwe12_cpu_priority", 0), 0, 2);
  g_s.vsync = g_toml.GetBool("bd_vsync", true);
  {
    const std::string fm = g_toml.GetString("wwe12_frame_mode", "");
    g_s.frame_mode = fm == "30" ? 1 : fm == "60_entrances" ? 2 : fm == "original" ? 0
                     : g_toml.GetBool("wwe12_60fps", false) ? 2 : 0;  // (empty: the older setting decides)
  }
  g_s.aniso = g_toml.GetInt("bd_anisotropy", 16);
  {
    const std::string api = g_toml.GetString("gpu_backend", "any");
    g_s.api = api == "d3d11" ? 3 : api == "d3d12" ? 2 : api == "vulkan" ? 1 : 0;
  }
  g_s.title_defenses = std::clamp(g_toml.GetInt("wwe12_universe_title_defenses", 0), 0, 100);
  g_s.qualifiers = g_toml.GetBool("wwe12_universe_qualifiers", false);
  g_s.mc_unlock = g_toml.GetBool("wwe12_mc_unlock", true);
  g_s.aspect = g_toml.GetInt("bd_aspect_ratio", 5);
  g_s.widescreen = g_toml.GetBool("wwe12_widescreen", true);
  g_s.crowd = g_toml.GetBool("wwe12_crowd", true);
  g_s.crowd_density = std::clamp(g_toml.GetInt("wwe12_crowd_density", 100), 0, 100);
  g_s.shadows = g_toml.GetBool("wwe12_shadows", true);
  g_s.dof = g_toml.GetBool("wwe12_dof", true);
  {
    const std::string ic = g_toml.GetString("wwe12_button_icons", "auto");
    g_s.icons = ic == "xbox" ? 1 : ic == "playstation" ? 2 : 0;
  }
  g_s.music_db = std::clamp(g_toml.GetInt("xmp_music_level_db", -20), -40, -6);
  g_s.gpu = g_toml.GetString("svr_gpu_device", "");
  g_s.exit_entry = g_toml.GetBool("wwe12_quit_entry", true);
  g_s.discord = g_toml.GetBool("wwe12_discord", false);
  g_s.console_picture = g_toml.GetBool("wwe12_console_picture", false);
  g_s.match_camera = std::clamp(g_toml.GetInt("wwe12_match_camera", 0), 0, 1);
  g_s.live_screen = g_toml.GetBool("wwe12_live_screen", false);
  g_s.titantron_logo = g_toml.GetBool("wwe12_titantron_logo", true);
  g_s.skip_replay = g_toml.GetBool("wwe12_skip_replay", false);
  g_s.wine_replay = g_toml.GetBool("wwe12_wine_replay", false);
  g_s.mc_unrestricted = g_toml.GetBool("wwe12_mc_unrestricted", false);
  g_s.match_timer = g_toml.GetBool("wwe12_match_timer", false);
  g_s.chamber_entrances = g_toml.GetBool("wwe12_chamber_entrances", false);
  g_s.keyboard = g_toml.GetBool("mnk_mode", true);
  g_s.keyboard_player = std::clamp(g_toml.GetInt("mnk_player", 1), 1, 4);
  for (size_t i = 0; i < std::size(kBinds); ++i)
    snprintf(g_s.binds[i], sizeof(g_s.binds[i]), "%s",
             g_toml.GetString(kBinds[i].key, kBinds[i].def).c_str());
}

void SaveSettings() {
  g_toml.SetInt("user_language", g_s.language);
  g_toml.SetInt("svr_render_scale", g_s.scale);
  g_toml.SetBool("fullscreen", g_s.fullscreen);
  g_toml.SetBool("borderless", g_s.borderless);
  g_toml.SetInt("window_width", g_s.win_w);
  g_toml.SetInt("window_height", g_s.win_h);
  g_toml.SetInt("wwe12_fps_limit", g_s.fps_limit);
  g_toml.SetBool("wwe12_show_fps", g_s.show_fps);
  g_toml.SetInt("wwe12_cpu_priority", g_s.cpu_priority);
  g_toml.SetBool("bd_vsync", g_s.vsync);
  g_toml.SetString("wwe12_frame_mode", g_s.frame_mode == 1 ? "30" : g_s.frame_mode == 2 ? "60_entrances" : "original");
  g_toml.SetBool("wwe12_60fps", g_s.frame_mode == 2);  // (older setting, kept in step)
  g_toml.SetInt("bd_anisotropy", g_s.aniso);
  g_toml.SetString("gpu_backend", g_s.api == 3 ? "d3d11" : g_s.api == 2 ? "d3d12" : g_s.api == 1 ? "vulkan" : "any");
  g_toml.SetInt("wwe12_universe_title_defenses", g_s.title_defenses);
  g_toml.SetBool("wwe12_universe_qualifiers", g_s.qualifiers);
  g_toml.SetBool("wwe12_mc_unlock", g_s.mc_unlock);
  g_toml.SetInt("bd_aspect_ratio", g_s.aspect);
  g_toml.SetBool("wwe12_widescreen", g_s.widescreen);
  g_toml.SetBool("wwe12_crowd", g_s.crowd);
  if (g_s.crowd_density != 100 || g_toml.Raw("wwe12_crowd_density"))  // (absent = full: written once a level is chosen)
    g_toml.SetInt("wwe12_crowd_density", g_s.crowd_density);
  g_toml.SetBool("wwe12_shadows", g_s.shadows);
  g_toml.SetBool("wwe12_dof", g_s.dof);
  g_toml.SetString("wwe12_button_icons", g_s.icons == 1 ? "xbox" : g_s.icons == 2 ? "playstation" : "auto");
  g_toml.SetInt("xmp_music_level_db", g_s.music_db);
  g_toml.SetString("svr_gpu_device", g_s.gpu);
  g_toml.SetBool("wwe12_quit_entry", g_s.exit_entry);
  g_toml.SetBool("wwe12_discord", g_s.discord);
  g_toml.SetBool("wwe12_console_picture", g_s.console_picture);
  g_toml.SetInt("wwe12_match_camera", g_s.match_camera);
  g_toml.SetBool("wwe12_live_screen", g_s.live_screen);
  g_toml.SetBool("wwe12_titantron_logo", g_s.titantron_logo);
  g_toml.SetBool("wwe12_skip_replay", g_s.skip_replay);
  if (g_s.wine_replay || g_toml.Raw("wwe12_wine_replay"))  // (not shipped: written only once ticked, false only if the key exists)
    g_toml.SetBool("wwe12_wine_replay", g_s.wine_replay);
  g_toml.SetBool("wwe12_mc_unrestricted", g_s.mc_unrestricted);
  g_toml.SetBool("wwe12_match_timer", g_s.match_timer);
  if (g_s.chamber_entrances || g_toml.Raw("wwe12_chamber_entrances"))  // (experimental: written only once ticked)
    g_toml.SetBool("wwe12_chamber_entrances", g_s.chamber_entrances);
  g_toml.SetBool("mnk_mode", g_s.keyboard);
  g_toml.SetInt("mnk_player", g_s.keyboard_player);
  for (size_t i = 0; i < std::size(kBinds); ++i)
    g_toml.SetString(kBinds[i].key, g_s.binds[i]);
  g_settings_ok = g_toml.Save();
}

const Texts &T() { return g_s.language == 4 ? kFrench : kEnglish; }
const char *BindLabel(size_t i) { return g_s.language == 4 ? kBindLabelsFr[i] : kBinds[i].label; }

// ---------------------------------------------------------------------------------------------
// Pages
enum Page { kPlay, kSettings, kControls, kMods, kSaves, kMusic, kAbout, kRosters };
Page g_page = kPlay;
ComPtr<ID3D11ShaderResourceView> g_logo;
int g_logo_w = 0, g_logo_h = 0;
saves::Manager g_saves;
dlcadd::Adder g_dlc_add;
bench::Runner g_bench;
mods::Manager g_mods;
discovery::Browser g_discovery;                          // MODS > Discovery (community repositories)
std::vector<ComPtr<ID3D11ShaderResourceView>> g_discovery_textures;  // alive for the whole run
bool g_launch = false;
bool g_launch_no_mods = false;  // PLAY WITHOUT MODS: --wwe12_no_mods=true for this game only
int g_play_note = 0;  // 1 game already running, 2 something is busy
Updater g_updater;
VulkanCheck g_vulkan;
std::string g_changelog;  // CHANGELOG.md next to the exe (the notes of this version), prepared

std::string BuildDiagnostics();  // (defined with the ABOUT page)
void DrawModLight(bool fr);      // the traffic light on PLAY (defined after BuildDiagnostics)
void DrawModsCrashBanner(bool fr);
void DrawModsReportButton(bool fr);
void ModCheckTick();
int g_diag_msg = 0;              // 1 copied, 2 failed
bool g_deck = false;             // Steam Deck (SteamDeck=1): bigger controls, window kept inside the screen

// (defined further down, next to the low-end preset)
std::string ApplyBenchAdvice(const std::string &verdict, bool fr);
bool BenchBackupExists();
void UndoBenchAdvice();

void PagePlay() {
  const Texts &t = T();
  const bool fr = g_s.language == 4;
  Title("WWE '12 PC");
  ImGui::TextDisabled("%s %s", t.version, WWE12_VERSION);
  ImGui::Dummy(ImVec2(0, 10));
  const bool found = GameFilesFound(ExeDir());
  if (found) {
    ImGui::TextColored(ImVec4(0.55f, 0.85f, 0.45f, 1.0f), "%s", t.game_found);
  } else {
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", t.game_missing);
    // What to do, one click away: the folder where the game's files go.
    if (ImGui::Button(fr ? "Ouvrir le dossier du jeu" : "Open the game folder"))
      OpenFolder(ExeDir() / "game");
  }
  if (found) {
    // A hard disk makes loading slow: one discreet line, hidden for good with the box (a small file next to the launcher).
    static const disk::Kind kind = [] {
      std::error_code ec;
      const fs::path game = ExeDir() / "game";
      return disk::KindOf(fs::exists(game, ec) ? game : ExeDir());
    }();
    static bool hidden = [] {
      std::error_code ec;
      return fs::exists(ExeDir() / "hdd_warning_hidden.txt", ec);
    }();
    if (kind == disk::Kind::Hdd && !hidden) {
      ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s",
                         fr ? "Le jeu est sur un disque dur : les chargements seront longs. Le déplacer sur un SSD aide beaucoup."
                            : "The game is on a hard disk: loading will be slow. Moving it to an SSD helps a lot.");
      if (ImGui::Checkbox(fr ? "Ne plus afficher" : "Don't show again", &hidden) && hidden) {
        std::ofstream f(ExeDir() / "hdd_warning_hidden.txt", std::ios::trunc);
        f << "1\n";
      }
    }
  }
  {
    // The graphics API the PLAY button will start, and a plain warning when its program is not there.
    std::error_code ec;
    const bool d3d12 = g_s.api == 2, d3d11 = g_s.api == 3;
    const wchar_t *exe = d3d11 ? L"wwe12_d3d11.exe" : d3d12 ? L"wwe12_d3d12.exe" : L"wwe12.exe";
    const char *api = d3d11 ? "DirectX 11" : d3d12 ? "DirectX 12" : "Vulkan";
    if ((d3d12 || d3d11) && !fs::exists(ExeDir() / exe, ec))
      ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s",
                         fr ? "L'API choisie (DirectX) n'est pas installée : le jeu démarrera en Vulkan. Changez-la dans RÉGLAGES."
                            : "The chosen API (DirectX) is not installed: the game will start with Vulkan. Change it in SETTINGS.");
    else
      ImGui::TextDisabled(fr ? "API graphique : %s" : "Graphics API: %s", api);
  }
  if (const std::string crashed = LastGraphicsCrash(); !crashed.empty()) {
    ImGui::PushTextWrapPos(0);
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
                       fr ? "La dernière fois, le pilote graphique s'est arrêté (%s). Essayez : mettre à jour le pilote, une autre API "
                            "graphique, une résolution interne plus basse ; sur un portable, le brancher et choisir la carte dédiée. "
                            "Le bouton « Copier les infos de diagnostic » (À PROPOS) aide pour un rapport."
                          : "Last time, the graphics driver stopped (%s). Try: update the driver, another GRAPHICS API, a lower "
                            "INTERNAL RESOLUTION; on a laptop, plug it in and pick the dedicated card. \"Copy diagnostic "
                            "info\" (ABOUT) helps for a report.",
                       crashed.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, 4));
  }
  DrawModsCrashBanner(fr);
  switch (g_vulkan.GetState()) {
  case VulkanCheck::State::Ok:
    {
      // The card the game will use (like its own choice), then the others, if any.
      const auto used = g_vulkan.UsedDevice(g_s.gpu);
      if (!used.name.empty()) {
        std::string label = used.name;
        if (used.kind == 1)
          label += std::string(" (") + t.gpu_dedicated + ")";
        else if (used.kind == 2)
          label += std::string(" (") + t.gpu_integrated + ")";
        ImGui::TextDisabled(t.gpu_used, label.c_str());
        const std::string all = g_vulkan.Detail();
        if (all.find(", ") != std::string::npos)
          ImGui::TextDisabled(t.gpu_others, all.c_str());
      } else {
        ImGui::TextDisabled(t.vulkan_ok, g_vulkan.Detail().c_str());
      }
    }
    break;
  case VulkanCheck::State::Missing:
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 560.0f * ImGui::GetStyle().FontScaleDpi);
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", t.vulkan_missing);
    ImGui::PopTextWrapPos();
    break;
  default:
    break;
  }
  DrawModLight(fr);
  ImGui::Dummy(ImVec2(0, 20));
  if (BigButton(t.play_button, ImVec2(340, 90), kGold, IM_COL32(20, 20, 20, 255)))
    g_launch = true;
  {
    if (ImGui::Button(fr ? "Jouer sans mods" : "Play without mods")) {
      g_launch = true;
      g_launch_no_mods = true;
    }
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("%s", fr ? "Une partie sans aucun mod (dossier mods, arènes, packs de textures, catcheurs "
                                   "ajoutés), pour savoir si un problème vient d'un mod. Rien n'est supprimé. Ce que "
                                   "cette partie sauvegarde n'est PAS gardée dans votre sauvegarde : elle est remise "
                                   "comme avant au lancement suivant, et ce qui a été fait est mis de côté dans "
                                   "SaveBackups (page SAUVEGARDES)."
                                 : "One game without any mod (mods folder, arenas, texture packs, added superstars), to "
                                   "find out whether a problem comes from a mod. Nothing is deleted. What this game "
                                   "saves is NOT kept in your save: it is put back as it was at the next start, and "
                                   "what was done is saved apart in SaveBackups (SAVES page).");
  }
  {
    // The program the PLAY button would start (same choice as LaunchGame, without its message).
    std::error_code ec;
    fs::path bench_exe = ExeDir() / L"wwe12.exe";
    const fs::path api_exe = ExeDir() / (g_s.api == 3 ? L"wwe12_d3d11.exe" : L"wwe12_d3d12.exe");
    if ((g_s.api == 2 || g_s.api == 3) && fs::exists(api_exe, ec))
      bench_exe = api_exe;
    ImGui::Dummy(ImVec2(0, 4));
    g_bench.Draw(fr, bench_exe, ExeDir(), DocumentsDir(), found && !game::IsRunning(),
                {ApplyBenchAdvice, BenchBackupExists, UndoBenchAdvice});
  }
  if (g_play_note)
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", g_play_note == 1 ? t.already_running : t.wait_busy);
  // Copies DLC packages into the dlc folder (installed at the next game start); no other text on purpose.
  ImGui::Dummy(ImVec2(0, 6));
  g_dlc_add.Draw(g_s.language == 4, ExeDir());
  ImGui::Dummy(ImVec2(0, 20));
  ImGui::Separator();
  ImGui::Text("%s", t.updates);
  g_updater.Draw({t.checking, t.up_to_date, t.update_available, t.install_update, t.check_failed,
                  t.check_now, t.check_at_start, t.downloading, t.update_failed, t.include_beta,
                  t.update_game_running});
  // A problem? The most useful things for a bug report, within reach of the first page.
  ImGui::Dummy(ImVec2(0, 6));
  ImGui::Separator();
  ImGui::Text("%s", fr ? "Un problème ?" : "A problem?");
  if (ImGui::Button(t.diag_copy))
    g_diag_msg = diag::CopyToClipboard(BuildDiagnostics()) ? 1 : 2;
  ImGui::SameLine();
  if (ImGui::Button(fr ? "FAQ" : "FAQ"))
    OpenUrl(L"https://github.com/iMrBurn/wwe12-pc/blob/main/docs/FAQ.md");
  ImGui::SameLine();
  if (ImGui::Button(fr ? "Signaler sur GitHub" : "Report on GitHub"))
    OpenUrl(L"https://github.com/iMrBurn/wwe12-pc/issues");
  ImGui::SameLine();
  if (ImGui::Button("Discord"))
    OpenUrl(L"https://discord.gg/SJ8sMhMwNS");
  if (g_diag_msg == 1)
    ImGui::TextColored(ImVec4(0.55f, 0.85f, 0.45f, 1.0f), "%s", t.diag_copied);
  else if (g_diag_msg == 2)
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", t.diag_failed);
  if (!g_changelog.empty()) {
    ImGui::Dummy(ImVec2(0, 10));
    if (ImGui::CollapsingHeader(t.whats_new, ImGuiTreeNodeFlags_DefaultOpen)) {
      ImGui::BeginChild("##changelog", ImVec2(0, std::max(ImGui::GetTextLineHeight() * 9, ImGui::GetContentRegionAvail().y)),
                        ImGuiChildFlags_Borders);
      changelog::Draw(g_changelog);
      ImGui::EndChild();
    }
  }
}

// "Low-end PC" preset: 480p, no crowd, no shadows, no depth of field. The values from before are kept
// in lowend_preset_backup.txt (next to the launcher) so the preset can be undone; clicking the preset
// again never overwrites that backup.
fs::path LowEndBackupPath() { return ExeDir() / "lowend_preset_backup.txt"; }

bool LowEndBackupExists() {
  std::error_code ec;
  return fs::exists(LowEndBackupPath(), ec);
}

// The one preset logic: the low-end button and the Steam Deck / small PC profile (machine_profile.h) both go
// through it. `widescreen` / `api` are changed only when asked (api -1 = leave as is): the low-end button keeps
// them. A resolution the player already set lower than the preset's is kept (the preset never raises it).
struct Preset {
  int scale = 480;
  bool crowd = false, shadows = false, dof = false;
  bool set_widescreen = false, widescreen = true;
  int api = -1;
};

void ApplyPreset(const Preset &p) {
  if (!LowEndBackupExists()) {
    std::ofstream f(LowEndBackupPath(), std::ios::trunc);
    f << "svr_render_scale=" << g_s.scale << "\n"
      << "wwe12_crowd=" << (g_s.crowd ? 1 : 0) << "\n"
      << "wwe12_crowd_density=" << g_s.crowd_density << "\n"
      << "wwe12_shadows=" << (g_s.shadows ? 1 : 0) << "\n"
      << "wwe12_dof=" << (g_s.dof ? 1 : 0) << "\n"
      << "wwe12_widescreen=" << (g_s.widescreen ? 1 : 0) << "\n"
      << "gpu_backend=" << g_s.api << "\n";
    if (!f)
      return;  // no backup, no preset: the player could not get his settings back
  }
  if (g_s.scale == 0 || g_s.scale > p.scale)
    g_s.scale = p.scale;
  g_s.crowd = p.crowd;
  g_s.shadows = p.shadows;
  g_s.dof = p.dof;
  if (p.set_widescreen)
    g_s.widescreen = p.widescreen;
  if (p.api >= 0)
    g_s.api = p.api;
  SaveSettings();
}

void ApplyLowEndPreset() { ApplyPreset(Preset{}); }

void UndoLowEndPreset() {
  std::ifstream f(LowEndBackupPath());
  std::string line;
  while (std::getline(f, line)) {
    const size_t eq = line.find('=');
    if (eq == std::string::npos)
      continue;
    const std::string key = line.substr(0, eq);
    int value = 0;
    try {
      value = std::stoi(line.substr(eq + 1));
    } catch (...) {
      continue;
    }
    if (key == "svr_render_scale")
      g_s.scale = value;
    else if (key == "wwe12_crowd")
      g_s.crowd = value != 0;
    else if (key == "wwe12_crowd_density" && value >= 0 && value <= 100)
      g_s.crowd_density = value;
    else if (key == "wwe12_shadows")
      g_s.shadows = value != 0;
    else if (key == "wwe12_dof")
      g_s.dof = value != 0;
    else if (key == "wwe12_widescreen")  // only in backups made by the Steam Deck / small PC profile onwards
      g_s.widescreen = value != 0;
    else if (key == "gpu_backend" && value >= 0 && value <= 3)
      g_s.api = value;
  }
  f.close();
  std::error_code ec;
  fs::remove(LowEndBackupPath(), ec);
  SaveSettings();
}

// The small-PC / Steam Deck profile for this machine (machine_profile.h), looked at once the graphics check has
// answered. kind None = a normal PC (nothing to suggest). Used by the start-up offer and by the SETTINGS line.
const machine::Profile *SuggestedProfile() {
  static int state = 0;  // 0 not looked at yet, 1 done
  static machine::Profile prof;
  if (state == 0) {
    if (g_vulkan.GetState() == VulkanCheck::State::Checking)
      return nullptr;
    state = 1;
    const auto used = g_vulkan.UsedDevice(g_s.gpu);
    prof = machine::Choose(machine::Detect(), used.name, used.kind);
  }
  return &prof;
}

Preset PresetOf(const machine::Profile &prof) {
  Preset p;
  p.scale = prof.scale;
  p.crowd = prof.crowd;
  p.shadows = prof.shadows;
  p.dof = prof.dof;
  p.set_widescreen = true;
  p.widescreen = prof.widescreen;
  p.api = prof.api;
  return p;
}

// "Apply the advised settings" after the performance test (benchmark_run.h): only on the player's click. The values from
// before go to benchmark_advice_backup.txt (next to the launcher), the button "Undo" puts them back. cpu = 30 fps in
// matches (experimental) + no crowd; gpu = a lower resolution. On the Steam Deck / small-PC profile the 30 fps is never
// proposed (the profile has its own choices). A second click never overwrites the first backup.
fs::path BenchBackupPath() { return ExeDir() / "benchmark_advice_backup.txt"; }

bool BenchBackupExists() {
  std::error_code ec;
  return fs::exists(BenchBackupPath(), ec);
}

std::string ApplyBenchAdvice(const std::string &verdict, bool fr) {
  if (verdict != "cpu" && verdict != "gpu")
    return {};
  if (!BenchBackupExists()) {
    std::ofstream f(BenchBackupPath(), std::ios::trunc);
    f << "svr_render_scale=" << g_s.scale << "\n"
      << "wwe12_crowd=" << (g_s.crowd ? 1 : 0) << "\n"
      << "wwe12_crowd_density=" << g_s.crowd_density << "\n"
      << "wwe12_frame_mode=" << g_s.frame_mode << "\n";
    if (!f)
      return fr ? "Impossible de sauvegarder vos réglages : rien n'a été changé." : "Could not back up your settings: nothing was changed.";
  }
  std::string done;
  const auto add = [&done](const std::string &s) { done += (done.empty() ? "" : ", ") + s; };
  if (verdict == "cpu") {
    if (!g_deck && !LowEndBackupExists() && g_s.frame_mode != 1) {  // (not on the Deck / small-PC profile)
      g_s.frame_mode = 1;
      add(fr ? "30 images/s en match (expérimental)" : "30 fps in matches (experimental)");
    }
    if (g_s.crowd) {
      g_s.crowd = false;
      add(fr ? "foule retirée" : "no crowd");
    }
  } else {
    const int target = g_s.scale == 0 || g_s.scale > 720 ? 720 : g_s.scale > 480 ? 480 : 0;
    if (target) {
      g_s.scale = target;
      add(fr ? "résolution " + std::to_string(target) + "p" : "resolution " + std::to_string(target) + "p");
    }
  }
  if (done.empty()) {
    std::error_code ec;
    fs::remove(BenchBackupPath(), ec);
    return fr ? "Rien à changer : vos réglages sont déjà au plus bas pour ce conseil." : "Nothing to change: your settings are already as low as this advice goes.";
  }
  SaveSettings();
  return (fr ? "Réglages appliqués : " : "Settings applied: ") + done + ".";
}

void UndoBenchAdvice() {
  std::ifstream f(BenchBackupPath());
  std::string line;
  while (std::getline(f, line)) {
    const size_t eq = line.find('=');
    if (eq == std::string::npos)
      continue;
    const std::string key = line.substr(0, eq);
    int value = 0;
    try {
      value = std::stoi(line.substr(eq + 1));
    } catch (...) {
      continue;
    }
    if (key == "svr_render_scale")
      g_s.scale = value;
    else if (key == "wwe12_crowd")
      g_s.crowd = value != 0;
    else if (key == "wwe12_crowd_density" && value >= 0 && value <= 100)
      g_s.crowd_density = value;
    else if (key == "wwe12_frame_mode" && value >= 0 && value <= 2)
      g_s.frame_mode = value;
  }
  f.close();
  std::error_code ec;
  fs::remove(BenchBackupPath(), ec);
  SaveSettings();
}

void PageSettings() {
  const Texts &t = T();
  bool changed = false;
  Title(t.settings);
  ImGui::PushItemWidth(320);

  static const int kLangValues[] = {1, 3, 4, 5, 6};
  static const char *kLangNames[] = {"English", "Deutsch", "Français", "Español", "Italiano"};
  int li = 0;
  for (int i = 0; i < 5; ++i)
    if (kLangValues[i] == g_s.language)
      li = i;
  if (ImGui::Combo(t.language, &li, kLangNames, 5)) {
    g_s.language = kLangValues[li];
    changed = true;
  }
  ImGui::Dummy(ImVec2(0, 4));

  // One-click preset for weak PCs, and a way back.
  if (ImGui::Button(t.lowend)) {
    ApplyLowEndPreset();
    changed = true;
  }
  if (LowEndBackupExists()) {
    ImGui::SameLine();
    if (ImGui::Button(t.lowend_undo)) {
      UndoLowEndPreset();
      changed = true;
    }
  }
  ImGui::PushTextWrapPos(0);
  ImGui::TextDisabled("%s", t.lowend_hint);
  if (LowEndBackupExists())
    ImGui::TextDisabled("%s", t.lowend_undo_hint);
  // "Your PC looks limited": the same profile as the start-up offer, shown here for good (the offer can be dismissed).
  if (const machine::Profile *sp = SuggestedProfile(); sp && sp->kind != machine::Kind::None && !LowEndBackupExists()) {
    const bool fr_ = g_s.language == 4;
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s",
                       fr_ ? (sp->kind == machine::Kind::Deck ? "Votre appareil ressemble à un Steam Deck : appliquer le profil recommandé ?"
                                                              : "Votre PC semble limité : appliquer le profil « petit PC » ?")
                           : (sp->kind == machine::Kind::Deck ? "Your device looks like a Steam Deck: apply the recommended profile?"
                                                              : "Your PC looks limited: apply the small-PC profile?"));
    if (ImGui::Button(fr_ ? "Appliquer le profil recommandé" : "Apply the recommended profile")) {
      ApplyPreset(PresetOf(*sp));
      changed = true;
    }
    ImGui::TextDisabled("%s", fr_ ? "720p au plus, sans foule, ombres ni flou. « Annuler le préréglage » remet tout comme avant. "
                                    "Le 30 images/s en match reste un choix à part (ADVANCED)."
                                  : "720p at most, no crowd, shadows or depth of field. \"Undo the preset\" puts everything back. "
                                    "30 fps in matches stays a separate choice (ADVANCED).");
  }
  ImGui::PopTextWrapPos();
  ImGui::Dummy(ImVec2(0, 4));

  if (ImGui::BeginTabBar("settings_tabs")) {
    if (ImGui::BeginTabItem(t.tab_display)) {
      // Window mode: fullscreen, a window, or a window without title bar.
      int mode = g_s.fullscreen ? 0 : (g_s.borderless ? 2 : 1);
      const char *mode_names[] = {t.fullscreen, t.window, t.borderless};
      if (ImGui::Combo(t.display, &mode, mode_names, 3)) {
        g_s.fullscreen = mode == 0;
        g_s.borderless = mode == 2;
        changed = true;
      }

      // Window size (used when not fullscreen).
      struct Size {
        int w, h;
      };
      const Size sizes[] = {{0, 0},       {1280, 720},  {1600, 900}, {1920, 1080},
                            {2560, 1440}, {GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)}};
      char names[7][48];
      snprintf(names[0], sizeof(names[0]), "%s", t.res_auto);
      for (int i = 1; i < 5; ++i)
        snprintf(names[i], sizeof(names[i]), "%dx%d", sizes[i].w, sizes[i].h);
      snprintf(names[5], sizeof(names[5]), "%s (%dx%d)", t.screen_size, sizes[5].w, sizes[5].h);
      int count = 6, si = -1;
      for (int i = 0; i < 6; ++i)
        if (sizes[i].w == g_s.win_w && sizes[i].h == g_s.win_h) {
          si = i;
          break;
        }
      if (si < 0) {  // a size typed by hand in wwe12.toml: keep it, shown as custom
        snprintf(names[6], sizeof(names[6]), "%s (%dx%d)", t.custom, g_s.win_w, g_s.win_h);
        si = count++;
      }
      const char *size_names[7];
      for (int i = 0; i < count; ++i)
        size_names[i] = names[i];
      ImGui::BeginDisabled(g_s.fullscreen);
      if (ImGui::Combo(t.window_size, &si, size_names, count) && si < 6) {
        g_s.win_w = sizes[si].w;
        g_s.win_h = sizes[si].h;
        changed = true;
      }
      ImGui::EndDisabled();

      // svr_render_scale holds a height (360, 480, 540, 720, 1080, 1440, 2160) or, from older files, a multiple.
      static const int kResHeights[] = {0, 360, 480, 540, 720, 1080, 1440, 2160};
      int ri = 0;
      switch (g_s.scale) {
      case 360: ri = 1; break;
      case 480: ri = 2; break;
      case 540: ri = 3; break;
      case 1: case 720: ri = 4; break;
      case 1080: ri = 5; break;
      case 2: case 1440: ri = 6; break;
      case 3: case 4: case 2160: case 2880: ri = 7; break;
      default: ri = 0; break;
      }
      const char *res_names[] = {t.res_auto, "360p", "480p", "540p", "720p", "1080p", "1440p", "4K (2160p)"};
      if (ImGui::Combo(t.resolution, &ri, res_names, 8)) {
        g_s.scale = kResHeights[ri];
        changed = true;
      }

      // Picture format: bd_aspect_ratio 5 (automatic, black bars) or 6 (stretch to the screen).
      {
        int ai = g_s.aspect == 6 ? 1 : 0;
        char custom_aspect[48];
        const char *aspect_names[3] = {t.aspect_auto, t.aspect_stretch, custom_aspect};
        int aspect_count = 2;
        if (g_s.aspect != 5 && g_s.aspect != 6) {  // another ratio typed by hand in wwe12.toml
          snprintf(custom_aspect, sizeof(custom_aspect), "%s (%d)", t.custom, g_s.aspect);
          ai = aspect_count++;
        }
        if (ImGui::Combo(t.aspect, &ai, aspect_names, aspect_count) && ai < 2) {
          g_s.aspect = ai == 1 ? 6 : 5;
          changed = true;
        }
        ImGui::PushTextWrapPos(0);
        ImGui::TextDisabled("%s", t.aspect_hint);
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 4));

        // Matches and entrances take the shape of a 16:10 / ultrawide window (wwe12_widescreen). Not with
        // the Stretch format, which already fills the screen: grayed out then.
        ImGui::BeginDisabled(g_s.aspect == 6);
        changed |= ImGui::Checkbox(t.widescreen, &g_s.widescreen);
        ImGui::EndDisabled();
        ImGui::PushTextWrapPos(0);
        ImGui::TextDisabled("%s", t.widescreen_hint);
        if (g_s.aspect == 6)
          ImGui::TextDisabled("%s", t.widescreen_stretch);
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 4));
      }

      static std::vector<std::string> gpus = GpuNames();
      const char *preview = g_s.gpu.empty() ? t.gpu_auto : g_s.gpu.c_str();
      if (ImGui::BeginCombo(t.gpu, preview)) {
        if (ImGui::Selectable(t.gpu_auto, g_s.gpu.empty())) {
          g_s.gpu.clear();
          changed = true;
        }
        for (const auto &n : gpus)
          if (ImGui::Selectable(n.c_str(), g_s.gpu == n)) {
            g_s.gpu = n;
            changed = true;
          }
        ImGui::EndCombo();
      }

      // Frame limit: none or 60. The game paces itself at 60 (a lower limit would slow the game
      // down, so it is not offered; wwe12.toml still accepts any value).
      static const int kLimits[] = {0, 60};
      int fi = -1;
      for (int i = 0; i < 2; ++i)
        if (kLimits[i] == g_s.fps_limit)
          fi = i;
      char custom_limit[48];
      const char *limit_names[3] = {t.no_limit, "60", custom_limit};
      int limit_count = 2;
      if (fi < 0) {  // another value typed by hand in wwe12.toml
        snprintf(custom_limit, sizeof(custom_limit), "%s (%d)", t.custom, g_s.fps_limit);
        fi = limit_count++;
      }
      if (ImGui::Combo(t.fps_limit, &fi, limit_names, limit_count) && fi < 2) {
        g_s.fps_limit = kLimits[fi];
        changed = true;
      }
      ImGui::PopItemWidth();
      ImGui::TextDisabled("%s", t.fps_limit_hint);

      ImGui::Dummy(ImVec2(0, 6));
      changed |= ImGui::Checkbox(t.vsync, &g_s.vsync);
      ImGui::PushItemWidth(320);
      ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem(t.tab_graphics)) {
      {
        const char *api_names[] = {t.api_auto, t.api_vulkan, t.api_d3d12, t.api_d3d11};
        changed |= ImGui::Combo(t.api, &g_s.api, api_names, 4);
        ImGui::PushTextWrapPos(0);
        ImGui::TextDisabled("%s", t.api_hint);
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 6));
      }
      static const int kAniso[] = {0, 2, 4, 8, 16};
      int ai = 4;
      for (int i = 0; i < 5; ++i)
        if (kAniso[i] == g_s.aniso)
          ai = i;
      const char *aniso_names[] = {t.off, "2x", "4x", "8x", "16x"};
      if (ImGui::Combo(t.sharpness, &ai, aniso_names, 5)) {
        g_s.aniso = kAniso[ai];
        changed = true;
      }
      {  // the same four levels and thresholds as the game's OPTIONS > GRAPHICS (#113)
        const bool fr_ = g_s.language == 4;
        static const int kCrowd[] = {100, 50, 25, 0};
        const char *levels[] = {fr_ ? "Pleine" : "Full", fr_ ? "Moyenne" : "Medium", fr_ ? "Un quart" : "Quarter",
                                fr_ ? "Vide" : "Empty"};
        const int density = g_s.crowd ? g_s.crowd_density : 0;
        int level = density == 0 ? 3 : density < 38 ? 2 : density < 75 ? 1 : 0;
        ImGui::SetNextItemWidth(320);
        if (ImGui::Combo(t.crowd, &level, levels, 4)) {
          g_s.crowd = kCrowd[level] != 0;  // (Empty: the switch alone, the density stays)
          if (g_s.crowd)
            g_s.crowd_density = kCrowd[level];
          changed = true;
        }
        ImGui::TextDisabled("%s", t.crowd_hint);
      }
      changed |= ImGui::Checkbox(t.shadow_res, &g_s.shadows);
      changed |= ImGui::Checkbox(t.dof, &g_s.dof);
      {
        const bool fr_ = g_s.language == 4;
        changed |= ImGui::Checkbox(fr_ ? "Image console (Xbox 360 sur TV)" : "Console picture (Xbox 360 on a TV)",
                                   &g_s.console_picture);
        ImGui::TextDisabled("%s", fr_ ? "Applique la correction TV de la Xbox 360 (image plus sombre et plus contrastée). Défaut : image PC."
                                      : "Applies the Xbox 360's TV correction (darker, more contrasted picture). Default: PC picture.");
      }
      {
        const bool fr_ = g_s.language == 4;
        ImGui::Dummy(ImVec2(0, 6));
        const char *cams[] = {fr_ ? "Normale" : "Normal", fr_ ? "Rampe (façon Royal Rumble)" : "Ramp (Royal Rumble style)"};
        ImGui::SetNextItemWidth(320);
        changed |= ImGui::Combo(fr_ ? "Caméra de match" : "Match camera", &g_s.match_camera, cams, 2);
        changed |= ImGui::Checkbox(fr_ ? "Logo de l'émission sur le grand écran pendant les matchs"
                                       : "Show's logo on the big screen during matches",
                                   &g_s.titantron_logo);
        changed |= ImGui::Checkbox(fr_ ? "Image en direct sur le grand écran" : "Live picture on the big screen",
                                   &g_s.live_screen);
        ImGui::PushTextWrapPos(0);
        ImGui::TextDisabled("%s", fr_ ? "Image en direct : le « miroir » du match du jeu ; décoché, le grand écran montre le logo de l'émission."
                                      : "Live picture: the game's \"mirror\" of the match; off = the show's logo.");
        ImGui::TextDisabled("%s", fr_ ? "En match : F5 caméra de match, F6 caméra libre (F6 encore : la garder là et jouer), F7 cacher l'interface, F8 pause."
                                      : "In a match: F5 match camera, F6 free camera (F6 again: keep it there and play), F7 hide HUD, F8 pause.");
        ImGui::PopTextWrapPos();
      }
      ImGui::Dummy(ImVec2(0, 8));
      ImGui::TextDisabled("%s", t.more_graphics);
      ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem(t.tab_advanced)) {
      const char *prio_names[] = {t.prio_normal, t.prio_above, t.prio_high};
      if (ImGui::Combo(t.cpu_priority, &g_s.cpu_priority, prio_names, 3))
        changed = true;
      ImGui::TextDisabled("%s", t.prio_hint);
      ImGui::Dummy(ImVec2(0, 6));
      {
        const bool fr_ = g_s.language == 4;
        const char *modes[] = {fr_ ? "Original (entrées à 30)" : "Original (entrances at 30)",
                               fr_ ? "30 en match (expérimental)" : "30 in matches (experimental)",
                               fr_ ? "60 aux entrées" : "60 in entrances"};
        changed |= ImGui::Combo(fr_ ? "Fréquence d'images" : "Frame rate", &g_s.frame_mode, modes, 3);
        ImGui::TextDisabled("%s", fr_ ? "Original : 60 en match, entrées et scènes à 30 comme sur Xbox. « 30 en match » : plus stable "
                                        "sur un petit PC, mais certaines prises paraissent un peu bizarres. « 60 aux entrées » : 60 partout."
                                      : "Original: 60 in matches, entrances and cutscenes at 30 like the Xbox. \"30 in matches\": steadier on "
                                        "a small PC, but some moves look a little off. \"60 in entrances\": 60 everywhere.");
      }
      changed |= ImGui::Checkbox(t.exit_entry, &g_s.exit_entry);
      ImGui::SameLine();
      ImGui::TextDisabled("(%s)", t.exit_hint);
      changed |= ImGui::Checkbox(t.show_fps, &g_s.show_fps);
      {
        const bool fr_ = g_s.language == 4;
        changed |= ImGui::Checkbox(fr_ ? "Afficher à quoi je joue sur Discord" : "Show what I'm playing on Discord",
                                   &g_s.discord);
        ImGui::TextDisabled("%s", fr_ ? "Rien n'est envoyé à Discord si la case est décochée. Sinon, seuls « joue à WWE '12 PC », le mode de jeu et le type de match sont affichés (aucun nom)."
                                      : "Nothing is sent to Discord unless this is ticked. Only \"playing WWE '12 PC\", the game mode and the match type are shown (no names).");
      }

      // Universe mode (the same two settings are in the game's OPTIONS).
      ImGui::Dummy(ImVec2(0, 8));
      {
        static const int kDefenses[] = {0, 10, 25, 50, 100};
        int di = -1;
        for (int i = 0; i < 5; ++i)
          if (kDefenses[i] == g_s.title_defenses)
            di = i;
        char names[5][48], custom[48];
        snprintf(names[0], sizeof(names[0]), "%s", t.defenses_off);
        for (int i = 1; i < 5; ++i)
          snprintf(names[i], sizeof(names[i]), "%d %%", kDefenses[i]);
        const char *shown[6] = {names[0], names[1], names[2], names[3], names[4], custom};
        int count = 5;
        if (di < 0) {  // another value typed by hand in wwe12.toml
          snprintf(custom, sizeof(custom), "%s (%d %%)", t.custom, g_s.title_defenses);
          di = count++;
        }
        if (ImGui::Combo(t.defenses, &di, shown, count) && di < 5) {
          g_s.title_defenses = kDefenses[di];
          changed = true;
        }
        ImGui::PushTextWrapPos(0);
        ImGui::TextDisabled("%s", t.defenses_hint);
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 4));
        changed |= ImGui::Checkbox(t.qualifiers, &g_s.qualifiers);
        ImGui::PushTextWrapPos(0);
        ImGui::TextDisabled("%s", t.qualifiers_hint);
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 4));
        changed |= ImGui::Checkbox(t.mc_unlock, &g_s.mc_unlock);
        ImGui::PushTextWrapPos(0);
        ImGui::TextDisabled("%s", t.mc_unlock_hint);
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 4));
        const bool fr_ = g_s.language == 4;
        changed |= ImGui::Checkbox(fr_ ? "Sauter le replay après les matchs" : "Skip the instant replay after matches",
                                   &g_s.skip_replay);
        ImGui::PushTextWrapPos(0);
        ImGui::TextDisabled("%s", fr_ ? "Le replay qui suit un match n'est pas montré : on passe directement à la suite."
                                      : "The replay shown after a match is skipped: the game goes straight on.");
        ImGui::PopTextWrapPos();
        static const bool under_wine = machine::Detect().wine;  // (same test as the game: wine_get_version in ntdll.dll)
        if (under_wine) {
          ImGui::Dummy(ImVec2(0, 4));
          ImGui::BeginDisabled(g_s.skip_replay);  // (skipping everything already: nothing to keep)
          changed |= ImGui::Checkbox(fr_ ? "Garder le replay (peut figer le jeu sous CrossOver / Wine)"
                                         : "Keep the instant replay (may freeze the game under CrossOver / Wine)",
                                     &g_s.wine_replay);
          ImGui::EndDisabled();
          ImGui::PushTextWrapPos(0);
          ImGui::TextDisabled("%s", fr_ ? "Sous Wine / CrossOver le replay est sauté par défaut, car il peut figer le jeu. Cochez pour le garder."
                                        : "Under Wine / CrossOver the replay is skipped by default because it can freeze the game. Tick to keep it.");
          ImGui::PopTextWrapPos();
        }
        ImGui::Dummy(ImVec2(0, 4));
        changed |= ImGui::Checkbox(fr_ ? "Match Creator sans restrictions" : "Match Creator without restrictions",
                                   &g_s.mc_unrestricted);
        ImGui::PushTextWrapPos(0);
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s",
                           fr_ ? "Toutes les règles de tous les types de match peuvent être choisies. ATTENTION : des combinaisons "
                                 "pour lesquelles le jeu n'a pas été conçu peuvent figer ou faire planter le match."
                               : "Every rule of every match type can be chosen. WARNING: combinations the game was not made "
                                 "for may freeze or crash the match.");
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 4));
        changed |= ImGui::Checkbox(fr_ ? "Afficher un chronomètre de match (croissant)" : "Show a match timer (counts up)",
                                   &g_s.match_timer);
        ImGui::PushTextWrapPos(0);
        ImGui::TextDisabled("%s", fr_ ? "Un petit chronomètre m:ss en haut de l'écran dans chaque match."
                                      : "A small m:ss timer at the top of the screen in every match.");
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 4));
        changed |= ImGui::Checkbox(fr_ ? "Entrées en Elimination Chamber (expérimental)" : "Elimination Chamber entrances (experimental)",
                                   &g_s.chamber_entrances);
        ImGui::PushTextWrapPos(0);
        ImGui::TextDisabled("%s", fr_ ? "Les matchs Elimination Chamber permettent alors de choisir ENTRANCE ON / OFF. Expérimental : "
                                        "tout n'a pas été essayé, décochez en cas de problème."
                                      : "Elimination Chamber matches then offer ENTRANCE ON / OFF. Experimental: not everything "
                                        "has been tried, untick it if something goes wrong.");
        ImGui::PopTextWrapPos();
      }
      ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
  }
  ImGui::PopItemWidth();

  if (changed)
    SaveSettings();
  ImGui::Dummy(ImVec2(0, 12));
  ImGui::TextDisabled("%s", t.saved_note);
  ImGui::TextDisabled("%s", t.window_note);
  if (!g_settings_ok)
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", t.save_failed);
}

int g_capture_idx = -1;      // binding waiting for a key press (-1: none)
bool g_capture_add = false;  // the key is added to the current ones instead of replacing them

void PageControls() {
  const Texts &t = T();
  bool changed = false;
  Title(t.controls);
  ImGui::TextDisabled("%s", t.pad_note);
  {
    const char *icon_names[] = {t.icons_auto, t.icons_xbox, t.icons_ps};
    ImGui::SetNextItemWidth(380);
    changed |= ImGui::Combo(t.icons, &g_s.icons, icon_names, 3);
    ImGui::PushTextWrapPos(0);
    ImGui::TextDisabled("%s", t.icons_hint);
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, 6));
  }
  changed |= ImGui::Checkbox(t.keyboard, &g_s.keyboard);
  ImGui::TextDisabled("%s", t.keyboard_hint);
  {
    const char *players[] = {t.kb_p1, t.kb_p2, t.kb_p3, t.kb_p4};
    int pi = g_s.keyboard_player - 1;
    ImGui::SetNextItemWidth(380);
    if (ImGui::Combo(t.kb_player, &pi, players, 4)) {
      g_s.keyboard_player = pi + 1;
      changed = true;
    }
    ImGui::TextDisabled("%s", t.kb_player_hint);
  }
  ImGui::TextWrapped("%s", t.keys_howto);

  // The key the player pressed after "Set" / "+": written with the game's exact name.
  if (g_capture_idx >= 0) {
    std::string key;
    if (keys::Capture(key)) {
      char *buf = g_s.binds[g_capture_idx];
      std::string now = key;
      if (g_capture_add) {
        const std::string current = keys::Normalize(buf).text;
        if (!current.empty())
          now = (("," + current + ",").find("," + key + ",") != std::string::npos) ? current : current + "," + key;
      }
      snprintf(buf, sizeof(g_s.binds[0]), "%s", now.c_str());
      g_capture_idx = -1;
      changed = true;
    }
  }

  std::string bad_list, dup_list;
  if (ImGui::BeginTable("binds", 4, ImGuiTableFlags_SizingStretchSame)) {
    ImGui::TableSetupColumn("a", ImGuiTableColumnFlags_WidthFixed, 150.0f);
    ImGui::TableSetupColumn("b", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("c", ImGuiTableColumnFlags_WidthFixed, 150.0f);
    ImGui::TableSetupColumn("d", ImGuiTableColumnFlags_WidthStretch);
    const ImGuiStyle &st = ImGui::GetStyle();
    const float set_w = ImGui::CalcTextSize(t.keys_set).x + st.FramePadding.x * 2;
    const float side_w = set_w + ImGui::GetFrameHeight() + st.ItemSpacing.x * 2;
    std::unordered_map<std::string, size_t> first_use;  // key -> first action using it
    for (size_t i = 0; i < std::size(kBinds); ++i) {
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(BindLabel(i));
      ImGui::TableNextColumn();
      ImGui::PushID(int(i));
      const keys::Result norm = keys::Normalize(g_s.binds[i]);
      for (const std::string &b : norm.bad)
        bad_list += (bad_list.empty() ? "" : ", ") + b + " (" + BindLabel(i) + ")";
      for (size_t from = 0; from < norm.text.size();) {  // same key for two actions?
        size_t comma = norm.text.find(',', from);
        if (comma == std::string::npos)
          comma = norm.text.size();
        const std::string key = norm.text.substr(from, comma - from);
        from = comma + 1;
        const auto it = first_use.emplace(key, i);
        if (!it.second && it.first->second != i)
          dup_list += (dup_list.empty() ? "" : ", ") + key + " (" + BindLabel(it.first->second) + " / " +
                      BindLabel(i) + ")";
      }
      const float field_w = ImGui::GetContentRegionAvail().x - side_w;
      if (g_capture_idx == int(i)) {  // waiting for a key: click to cancel
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.78f, 0.09f, 0.13f, 1.0f));
        if (ImGui::Button(t.keys_press, ImVec2(field_w, 0)))
          g_capture_idx = -1;
        ImGui::PopStyleColor();
      } else {
        if (!norm.bad.empty())
          ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.45f, 0.10f, 0.10f, 1.0f));
        ImGui::SetNextItemWidth(field_w);
        changed |= ImGui::InputText("##k", g_s.binds[i], sizeof(g_s.binds[i]));
        if (ImGui::IsItemDeactivatedAfterEdit()) {  // typed: write the names the way the game wants them
          const keys::Result fixed = keys::Normalize(g_s.binds[i]);
          if (fixed.bad.empty()) {
            snprintf(g_s.binds[i], sizeof(g_s.binds[i]), "%s", fixed.text.c_str());
            changed = true;
          }
        }
        if (!norm.bad.empty())
          ImGui::PopStyleColor();
      }
      ImGui::SameLine();
      if (ImGui::Button(t.keys_set)) {
        g_capture_idx = int(i);
        g_capture_add = false;
      }
      ImGui::SameLine();
      if (ImGui::Button(t.keys_add)) {
        g_capture_idx = int(i);
        g_capture_add = true;
      }
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  if (!bad_list.empty())
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), t.keys_bad, bad_list.c_str());
  if (!dup_list.empty())
    ImGui::TextColored(ImVec4(0.94f, 0.75f, 0.24f, 1.0f), t.keys_dup, dup_list.c_str());
  {
    std::vector<std::string> all;
    for (size_t i = 0; i < std::size(kBinds); ++i)
      all.push_back(keys::Normalize(g_s.binds[i]).text);
    const std::string conflicts = keys::ModifierConflicts(all);
    if (!conflicts.empty())
      ImGui::TextColored(ImVec4(0.94f, 0.75f, 0.24f, 1.0f), t.keys_mod_alone, conflicts.c_str());
  }
  if (ImGui::Button(t.reset_keys)) {
    for (size_t i = 0; i < std::size(kBinds); ++i)
      snprintf(g_s.binds[i], sizeof(g_s.binds[i]), "%s", kBinds[i].def);
    g_capture_idx = -1;
    changed = true;
  }
  if (changed)
    SaveSettings();
  ImGui::TextDisabled("%s", t.keys_restart);
  if (!g_settings_ok)
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", t.save_failed);
}

void PageModsTextures(bool fr);
std::string g_modmaker_error;

void OpenModMaker(bool fr) {
  const fs::path exe = ExeDir() / L"WWE12 Mod Maker.exe";
  g_modmaker_error.clear();
  if (reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", exe.wstring().c_str(), nullptr,
                                              ExeDir().wstring().c_str(), SW_SHOWNORMAL)) <= 32)
    g_modmaker_error = fr ? "« WWE12 Mod Maker.exe » est introuvable à côté du launcher."
                          : "\"WWE12 Mod Maker.exe\" was not found next to the launcher.";
}
void PageModsFolder(const Texts &t);

void PageMods() {
  const Texts &t = T();
  Title(t.mods);
  const bool fr = g_s.language == 4;
  // Making mods is the Mod Maker's job (entrance videos, texture mods, the game's files); the launcher
  // installs and manages them.
  if (ImGui::Button(fr ? "Ouvrir le Mod Maker" : "Open the Mod Maker"))
    OpenModMaker(fr);
  ImGui::SameLine();
  ImGui::TextDisabled("%s", fr ? "Créer des mods : vidéos d'entrée, textures..." : "Make mods: entrance videos, "
                                                                                   "textures...");
  if (!g_modmaker_error.empty())
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", g_modmaker_error.c_str());
  DrawModsReportButton(fr);
  if (!ImGui::BeginTabBar("modtabs"))
    return;
  if (ImGui::BeginTabItem(fr ? "Mods installés" : "Installed mods")) {
    ImGui::Dummy(ImVec2(0, 4));
    g_mods.Draw(fr);
    ImGui::Dummy(ImVec2(0, 10));
    PageModsFolder(t);
    ImGui::EndTabItem();
  }
  if (ImGui::BeginTabItem(fr ? "Découvrir" : "Discovery")) {
    ImGui::Dummy(ImVec2(0, 4));
    g_discovery.Draw(fr);
    ImGui::EndTabItem();
  }
  if (ImGui::BeginTabItem("Textures")) {
    ImGui::Dummy(ImVec2(0, 4));
    PageModsTextures(fr);
    ImGui::EndTabItem();
  }
  ImGui::EndTabBar();
}

// Texture dumps and packs (game: src/native/wwe12_texture_packs.h).
void PageModsTextures(bool fr) {
  bool dump = g_toml.GetBool("wwe12_texture_dump", false);
  if (ImGui::Checkbox(fr ? "Dump des textures (pour faire des packs)" : "Dump textures (to make texture packs)",
                      &dump)) {
    g_toml.SetBool("wwe12_texture_dump", dump);
    SaveSettings();
  }
  ImGui::TextDisabled("%s", fr ? "Chaque texture affichée en jeu est enregistrée une fois en PNG dans texture_dumps. "
                                 "Une image du dossier textures nommée ..._<empreinte>.png (ou .dds) la remplace, à "
                                 "n'importe quelle taille."
                               : "Every texture shown in the game is saved once as a PNG in texture_dumps. A picture "
                                 "in the textures folder named ..._<hash>.png (or .dds) replaces it, at any size.");
  if (ImGui::Button(fr ? "Ouvrir texture_dumps" : "Open texture_dumps")) {
    std::error_code tec;
    fs::create_directories(ExeDir() / "texture_dumps", tec);
    OpenFolder(ExeDir() / "texture_dumps");
  }
  ImGui::SameLine();
  if (ImGui::Button(fr ? "Ouvrir textures" : "Open textures")) {
    std::error_code tec;
    fs::create_directories(ExeDir() / "textures", tec);
    OpenFolder(ExeDir() / "textures");
  }
  ImGui::Dummy(ImVec2(0, 6));
  ImGui::TextDisabled("%s", fr ? "Pour retoucher une image pas à pas et en faire un mod : le Mod Maker."
                               : "To edit a picture step by step and make a mod of it: the Mod Maker.");
}

// The files the player put in the mods folder by hand.
void PageModsFolder(const Texts &t) {
  ImGui::TextWrapped("%s", t.mods_text);
  ImGui::Dummy(ImVec2(0, 8));
  const fs::path mods = ExeDir() / "mods";
  // The player's own files: not the installed .svrmod mods nor the files the launcher put in for them.
  std::vector<std::string> files;
  std::error_code ec;
  for (auto it = fs::recursive_directory_iterator(mods, ec); it != fs::recursive_directory_iterator();
       it.increment(ec)) {
    if (it->is_directory(ec) && it->path().filename() == ".svrmods") {
      it.disable_recursion_pending();
      continue;
    }
    if (!it->is_regular_file(ec) || it->path().filename() == "HOW_TO_USE_MODS.txt")
      continue;
    const std::u8string rel = fs::relative(it->path(), mods, ec).generic_u8string();
    if (!g_mods.IsDeployed(std::string(rel.begin(), rel.end())))
      files.push_back(pathutil::Utf8(fs::relative(it->path(), mods, ec)));
  }
  if (ImGui::Button(t.open_mods))
    OpenFolder(mods);
  ImGui::SameLine();
  ImGui::TextDisabled("%zu %s", files.size(), t.mods_count);
  ImGui::BeginChild("modlist", ImVec2(0, 0), ImGuiChildFlags_Borders);
  for (const auto &f : files)
    ImGui::TextUnformatted(f.c_str());
  ImGui::EndChild();
}

void PageMusic() {
  const Texts &t = T();
  Title(t.music);
  ImGui::TextWrapped("%s", t.music_text);
  ImGui::Dummy(ImVec2(0, 8));
  // Same folder as the game: xmp_music_folder, or "music" next to the exe when empty.
  const std::string custom = g_toml.GetString("xmp_music_folder", "");
  fs::path dir = ExeDir() / "music";
  if (!custom.empty()) {
    try {
      dir = fs::path(std::u8string(custom.begin(), custom.end()));  // (wwe12.toml is UTF-8)
    } catch (...) {
    }
  }
  std::error_code ec;
  // The folder is read once a second, not every frame, and no file can make this page fail: names are
  // converted to UTF-8 by hand (path::string() throws on a name the ANSI code page can't hold: Japanese,
  // emoji...), a file that can't be read is skipped.
  static std::vector<std::string> tracks, unread;
  static fs::path scanned_dir;
  static std::chrono::steady_clock::time_point scanned_at{};
  const auto now = std::chrono::steady_clock::now();
  if (scanned_dir != dir || now - scanned_at > std::chrono::seconds(1)) {
    scanned_dir = dir;
    scanned_at = now;
    tracks.clear();
    unread.clear();
    try {
      for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        try {
          std::error_code fec;
          if (!it->is_regular_file(fec) || fec)
            continue;
          std::wstring ext = it->path().extension().wstring();
          std::transform(ext.begin(), ext.end(), ext.begin(), [](wchar_t c) { return c < 128 ? (wchar_t)std::tolower(c) : c; });
          const std::string name = diag::Utf8(it->path().filename().wstring());
          if (ext == L".mp3" || ext == L".m4a" || ext == L".aac" || ext == L".wma" || ext == L".wav" || ext == L".flac")
            tracks.push_back(name);
          else if (ext == L".ogg" || ext == L".opus" || ext == L".mid" || ext == L".midi")
            unread.push_back(name);
        } catch (...) {  // (one odd file: skipped)
        }
      }
    } catch (...) {
    }
    std::sort(tracks.begin(), tracks.end());
  }
  if (ImGui::Button(t.open_music)) {
    try {
      fs::create_directories(dir, ec);
      OpenFolder(dir);
    } catch (...) {
    }
  }
  ImGui::SameLine();
  ImGui::TextDisabled("%zu %s", tracks.size(), t.music_count);

  ImGui::Dummy(ImVec2(0, 6));
  ImGui::SetNextItemWidth(320);
  if (ImGui::SliderInt(t.music_volume, &g_s.music_db, -40, -6, "%d dB")) {
    SaveSettings();
  }
  ImGui::TextDisabled("%s", t.music_volume_hint);
  ImGui::Dummy(ImVec2(0, 6));

  if (!unread.empty()) {
    ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%zu %s", unread.size(), t.music_unread);
    for (const auto &f : unread)
      ImGui::BulletText("%s", f.c_str());
  }
  ImGui::BeginChild("musiclist", ImVec2(0, 0), ImGuiChildFlags_Borders);
  if (tracks.empty())
    ImGui::TextDisabled("%s", t.music_empty);
  for (const auto &f : tracks)
    ImGui::TextUnformatted(f.c_str());
  ImGui::EndChild();
}

void PageSaves() {
  Title(T().saves);
  g_saves.Draw(g_s.language == 4);
}

// ROSTERS (1.3): moves wrestlers between RAW / SmackDown / no brand in the save.
rosters::Page g_rosters;
void PageRosters() {
  Title("ROSTERS");
  const char *override_file = std::getenv("WWE12_LAUNCHER_ROSTERS_FILE");  // (test aid: a COPY of a save)
  rosters::Page::Env env;
  env.can_write = !game::IsRunning() && !g_saves.Busy();
  static std::map<int, std::string> names;  // read once from the player's game files (chEtc.pac), read only
  static bool names_read = false;
  if (!names_read) {
    names_read = true;
    try {
      disc::GameDisc gd;
      gd.Open(ExeDir());
      if (gd.Found())
        names = disc::SuperstarNames(gd);
    } catch (...) {
    }
  }
  env.names = &names;
  if (override_file)  // test aid: the file is a COPY, nothing of the real saves is touched
    env.backup = [](std::string &) { return std::string("(test copy: no backup)"); };
  else
    env.backup = [](std::string &err) { return g_saves.BackupBeforeChange(err); };
  g_rosters.Draw(g_s.language == 4,
                 override_file ? fs::path(override_file)
                               : DocumentsDir() / "wwe12" / "B13EBABEBABEBABE" / "54510890" / "00000001" / "SaveData.dat" /
                                     "SaveData.Dat",
                 env);
}

// Facts a tester pastes into a bug report. Nothing personal: no user name, no folder paths.
std::string BuildDiagnostics() {
  std::string r = "WWE '12 PC diagnostic\n";
  r += std::string("Version: ") + WWE12_VERSION + "\n";
  r += "Windows: " + diag::WindowsVersion() + "\n";
  r += "CPU: " + diag::CpuName() + "\n";
  r += "RAM: " + diag::Memory() + "\n";
  r += "Graphics (Windows):\n" + diag::Adapters();
  switch (g_vulkan.GetState()) {
  case VulkanCheck::State::Ok: r += "Vulkan: OK\n"; break;
  case VulkanCheck::State::Missing: r += "Vulkan: MISSING\n"; break;
  default: r += "Vulkan: still checking\n"; break;
  }
  r += g_vulkan.Report();
  r += "Settings:";
  for (const char *key : {"user_language", "svr_render_scale", "fullscreen", "bd_vsync", "bd_anisotropy",
                          "wwe12_frame_mode", "wwe12_60fps", "svr_gpu_device", "wwe12_quit_entry", "wwe12_graphics_menu",
                          "mnk_mode", "wwe12_crowd", "wwe12_crowd_density", "wwe12_shadows", "wwe12_dof"}) {
    const auto v = g_toml.Raw(key);
    r += std::string(" ") + key + "=" + (v ? *v : "default");
  }
  r += "\n";
  std::error_code ec;
  int loose = 0, dlc = 0;  // loose: files the player put in the mods folder by hand
  const fs::path mods_dir = ExeDir() / "mods";
  for (auto it = fs::recursive_directory_iterator(mods_dir, ec); it != fs::recursive_directory_iterator();
       it.increment(ec)) {
    if (ec)
      break;
    if (!it->is_regular_file(ec) || it->path().filename() == "HOW_TO_USE_MODS.txt")
      continue;
    const std::u8string rel8 = fs::relative(it->path(), mods_dir, ec).generic_u8string();
    const std::string rel(rel8.begin(), rel8.end());
    if (rel.rfind(".svrmods/", 0) == 0 || g_mods.IsDeployed(rel))
      continue;  // an installed .svrmod's own files, or what the launcher put there for one
    ++loose;
  }
  // The game's real DLC packs: our own superstar pack (WWE12PCMODS) is not DLC.
  for (const auto &e : fs::directory_iterator(DocumentsDir() / "wwe12" / "0000000000000000" / "54510890" / "00000002", ec))
    if (e.is_directory(ec) && e.path().filename().string().find("WWE12PCMODS") == std::string::npos)
      ++dlc;
  const int mods = int(g_mods.List().size());
  {
    std::error_code e2;
    const bool d3d12_present = fs::exists(ExeDir() / L"wwe12_d3d12.exe", e2);
    const bool d3d11_present = fs::exists(ExeDir() / L"wwe12_d3d11.exe", e2);
    const bool use_d3d12 = g_s.api == 2 && d3d12_present;
    const bool use_d3d11 = g_s.api == 3 && d3d11_present;
    r += std::string("Graphics API: ") + (use_d3d11   ? "DirectX 11 (wwe12_d3d11.exe)"
                                          : use_d3d12 ? "DirectX 12 (wwe12_d3d12.exe)"
                                                      : "Vulkan (wwe12.exe)");
    r += std::string(", gpu_backend=") +
         (g_s.api == 3 ? "d3d11" : g_s.api == 2 ? "d3d12" : g_s.api == 1 ? "vulkan" : "any");
    r += std::string(", wwe12_d3d12.exe ") + (d3d12_present ? "present" : "missing");
    r += std::string(", wwe12_d3d11.exe ") + (d3d11_present ? "present" : "missing") + "\n";
  }
  r += std::string("Game files: ") + (GameFilesFound(ExeDir()) ? "found" : "missing") + "\n";
  {
    const machine::Facts f = machine::Detect();
    r += std::string("Environment: ") + (f.wine ? "Wine/Proton" : "Windows") + (f.deck_env ? ", Steam Deck" : "") +
         (f.battery ? ", battery" : "") + ", cores " + std::to_string(f.cores) + "/" + std::to_string(f.threads) + "\n";
    const auto used = g_vulkan.UsedDevice(g_s.gpu);
    if (!used.name.empty())
      r += "Game will use: " + used.name + (used.kind == 1 ? " (dedicated)" : used.kind == 2 ? " (integrated)" : "") + "\n";
  }
  r += "Mods installed: " + std::to_string(mods) + (loose ? " (+" + std::to_string(loose) + " loose files in mods)" : std::string()) +
       ", DLC installed: " + std::to_string(dlc) + "\n";
  return r;
}

// ---------------------------------------------------------------------------------------------
// The traffic light on PLAY, the "game stopped with mods" banner, and the mods report (docs/etude_mods_sans_problemes_launcher_2_0.md).
modcheck::Runner g_modcheck;
std::string g_modcheck_sig;     // the installed mods (ids, on / off, versions) the last check was started for
ULONGLONG g_modcheck_changed = 0;
bool g_modcheck_dirty = false, g_modcheck_open = false;
int g_modreport_msg = 0;        // 1 copied, 2 failed

// Runs a check a moment after the mods changed (and once at start when there are mods). Never while the game runs.
void ModCheckTick() {
  std::string sig;
  for (const auto &m : g_mods.List())
    sig += m.id + (m.on ? "+" : "-") + m.version + ";";
  if (sig != g_modcheck_sig) {
    g_modcheck_sig = sig;
    g_modcheck_changed = GetTickCount64();
    g_modcheck_dirty = true;
  }
  if (!g_modcheck_dirty || g_modcheck.Running() || GetTickCount64() - g_modcheck_changed < 1500)
    return;
  if (sig.empty() || !g_modcheck.Available(ExeDir()) || game::IsRunning()) {
    if (sig.empty() || !g_modcheck.Available(ExeDir()))
      g_modcheck_dirty = false;
    return;
  }
  g_modcheck_dirty = false;
  g_modcheck.Start(ExeDir(), g_s.language == 4);
}

std::string BuildModsReport() {
  std::string r = BuildDiagnostics() + "\nInstalled mods:\n";
  for (const auto &m : g_mods.List())
    r += (m.on ? "  on   " : "  off  ") + m.type + "  " + m.name + "  (" + m.id + " v" + m.version + ", " + m.author + ", " +
         std::to_string(m.files) + " files)\n";
  if (g_mods.List().empty())
    r += "  none\n";
  r += "\n" + modcheck::Runner::AsText(g_modcheck.Get());
  return r;
}

void DrawModsReportButton(bool fr) {
  if (ImGui::Button(fr ? "Copier le rapport des mods" : "Copy mods report"))
    g_modreport_msg = diag::CopyToClipboard(BuildModsReport()) ? 1 : 2;
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("%s", fr ? "Copie les infos de diagnostic, la liste des mods et les avertissements du contrôle, à coller dans un ticket GitHub ou sur Discord."
                               : "Copies the diagnostic info, the list of mods and the mod check's warnings, to paste in a GitHub issue or on Discord.");
  if (g_modreport_msg == 1)
    ImGui::SameLine(), ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "%s", fr ? "Copié. Collez-le dans votre message." : "Copied. Paste it in your message.");
  else if (g_modreport_msg == 2)
    ImGui::SameLine(), ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", fr ? "Impossible de copier." : "Could not copy.");
}

void DrawModLight(bool fr) {
  const modcheck::Snapshot s = g_modcheck.Get();
  if (g_mods.List().empty() || (s.state == modcheck::Snapshot::Unavailable && !g_modcheck.Running()))
    return;  // no mods (nothing to say), or the check cannot run (no Mod Maker next to the launcher)
  const ImVec4 red(1.0f, 0.45f, 0.35f, 1.0f), orange(1.0f, 0.65f, 0.2f, 1.0f), green(0.45f, 0.85f, 0.45f, 1.0f),
      grey(0.6f, 0.6f, 0.65f, 1.0f);
  const int bad = s.Count(2), maybe = s.Count(1);
  const bool running = g_modcheck.Running() || s.state == modcheck::Snapshot::Running;
  const ImVec4 col = running ? grey : bad ? red : maybe ? orange : green;
  ImGui::Dummy(ImVec2(0, 4));
  const ImVec2 p = ImGui::GetCursorScreenPos();
  const float r = ImGui::GetTextLineHeight() * 0.45f;
  ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + r, p.y + ImGui::GetTextLineHeight() * 0.5f), r, ImGui::GetColorU32(col));
  ImGui::Dummy(ImVec2(r * 2.0f + 4.0f, ImGui::GetTextLineHeight()));
  ImGui::SameLine();
  std::string text;
  if (running)
    text = fr ? "Contrôle des mods..." : "Checking your mods...";
  else if (bad)
    text = fr ? std::to_string(bad) + " problème(s) dans vos mods : le jeu risque de mal marcher ou de planter"
              : std::to_string(bad) + " problem(s) in your mods: the game may misbehave or crash";
  else if (maybe)
    text = fr ? std::to_string(maybe) + " avertissement(s) sur vos mods" : std::to_string(maybe) + " warning(s) about your mods";
  else
    text = fr ? std::to_string(s.mods) + " mod(s) : rien à signaler" : std::to_string(s.mods) + " mod(s): all good";
  ImGui::TextColored(col, "%s", text.c_str());
  if (!running && (bad || maybe || s.Count(0))) {
    ImGui::SameLine();
    if (ImGui::SmallButton(g_modcheck_open ? (fr ? "Masquer" : "Hide") : (fr ? "Détails" : "Details")))
      g_modcheck_open = !g_modcheck_open;
  }
  if (!running && g_modcheck_open) {
    ImGui::Dummy(ImVec2(0, 2));
    ImGui::BeginChild("modcheck_list", ImVec2(0, ImGui::GetTextLineHeightWithSpacing() * float(std::min<size_t>(s.items.size() + 2, 9))),
                      ImGuiChildFlags_Borders);
    std::string last;
    for (const modcheck::Item &i : s.items) {
      if (i.mod != last) {
        ImGui::TextUnformatted(i.mod.c_str());
        last = i.mod;
      }
      ImGui::PushTextWrapPos(0);
      ImGui::TextColored(i.level == 2 ? red : i.level == 1 ? orange : grey, "   - %s", i.text.c_str());
      ImGui::PopTextWrapPos();
    }
    ImGui::EndChild();
    if (ImGui::Button(fr ? "Ouvrir VÉRIFIER LES MODS (réparer)" : "Open CHECK MODS (fix)")) {
      std::wstring cmd = L"\"" + (ExeDir() / L"WWE12 Mod Maker.exe").wstring() + L"\" --page=check";
      STARTUPINFOW si{sizeof(si)};
      PROCESS_INFORMATION pi{};
      if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, ExeDir().wstring().c_str(), &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
      }
    }
    ImGui::SameLine();
    if (ImGui::Button(fr ? "Contrôler de nouveau" : "Check again"))
      g_modcheck.Start(ExeDir(), fr);
    ImGui::SameLine();
    DrawModsReportButton(fr);
    if (bad || maybe) {
      ImGui::PushTextWrapPos(0);
      ImGui::TextDisabled("%s", fr ? "Pour savoir si un mod est la cause d'un problème : « Jouer sans mods » (votre sauvegarde est remise comme avant)."
                                   : "To find out whether a mod is the cause of a problem: \"Play without mods\" (your save is put back as it was).");
      ImGui::PopTextWrapPos();
    }
  }
}

// The game stopped last time (a crash or hang trace newer than the one already seen) and mods are on: offer the check once.
long long NewestTraceTime() {
  long long newest = 0;
  for (const char *name : {"crash_trace.txt", "hang_trace.txt"}) {
    std::error_code ec;
    const fs::path p = DocumentsDir() / "wwe12" / "logs" / name;
    if (fs::exists(p, ec))
      newest = std::max<long long>(newest, fs::last_write_time(p, ec).time_since_epoch().count());
  }
  return newest;
}
long long g_trace_time = -1;  // read once at start
long long g_trace_seen = 0;   // the trace already handled (mods_crash_seen.txt next to the launcher: not a wwe12.toml key)

void DrawModsCrashBanner(bool fr) {
  const fs::path flag = ExeDir() / "mods_crash_seen.txt";
  if (g_trace_time < 0) {
    g_trace_time = NewestTraceTime();
    std::ifstream in(flag);
    if (!(in >> g_trace_seen)) {
      g_trace_seen = g_trace_time;  // first run with this feature: an old trace is not news
      std::ofstream(flag, std::ios::trunc) << g_trace_seen << "\n";
    }
  }
  if (g_trace_time <= g_trace_seen)
    return;
  bool any_on = false;
  for (const auto &m : g_mods.List())
    any_on |= m.on;
  if (!any_on)
    return;
  ImGui::PushTextWrapPos(0);
  ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s",
                     fr ? "La dernière fois, le jeu s'est arrêté alors que des mods étaient actifs. Lancer le contrôle des mods ?"
                        : "The game stopped last time with mods on. Run the mod check?");
  ImGui::PopTextWrapPos();
  auto done = [&] {
    g_trace_seen = g_trace_time;
    std::ofstream(flag, std::ios::trunc) << g_trace_seen << "\n";
  };
  if (ImGui::Button(fr ? "Contrôler mes mods" : "Check my mods")) {
    g_modcheck_open = true;
    g_modcheck.Start(ExeDir(), fr);
    done();
  }
  ImGui::SameLine();
  if (ImGui::Button(fr ? "Non merci" : "No thanks"))
    done();
  ImGui::SameLine();
  ImGui::TextDisabled("%s", fr ? "(ou « Jouer sans mods » pour voir si un mod est en cause)" : "(or \"Play without mods\" to see if a mod is the cause)");
  ImGui::Dummy(ImVec2(0, 4));
}

// REPORT A PROBLEM: one zip on the Desktop with what a bug report needs: the machine and settings (the diagnostics
// text), the installed mods, the game's 3 latest logs (the logs folder next to the exe) and its crash / hang traces
// (Documents\wwe12\logs). No game data. Returns the zip, or empty if it could not be written.
fs::path MakeReport() {
  std::vector<std::pair<std::string, std::vector<uint8_t>>> entries;
  auto text = [&](const std::string &name, const std::string &body) {
    entries.emplace_back(name, std::vector<uint8_t>(body.begin(), body.end()));
  };
  auto file = [&](const std::string &name, const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    if (f)
      entries.emplace_back(name, std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {}));
  };
  text("diagnostics.txt", BuildDiagnostics());
  std::string mods;
  for (const auto &m : g_mods.List())
    mods += (m.on ? "on   " : "off  ") + m.type + "  " + m.name + "  (" + m.id + " " + m.version + ", " +
            std::to_string(m.files) + " files)\n";
  text("mods.txt", mods.empty() ? "no mods installed\n" : mods);
  std::error_code ec;
  std::vector<fs::path> logs;
  for (const auto &e : fs::directory_iterator(ExeDir() / "logs", ec))
    if (e.is_regular_file(ec) && e.path().extension() == ".log")
      logs.push_back(e.path());
  std::sort(logs.begin(), logs.end(), [](const fs::path &a, const fs::path &b) {
    std::error_code e1;
    return fs::last_write_time(a, e1) > fs::last_write_time(b, e1);
  });
  for (size_t i = 0; i < logs.size() && i < 3; ++i)
    file("logs/" + pathutil::Utf8(logs[i].filename()), logs[i]);
  for (const char *name : {"crash_trace.txt", "hang_trace.txt", "stderr.txt"})
    file(std::string("traces/") + name, DocumentsDir() / "wwe12" / "logs" / name);
  PWSTR desk = nullptr;
  fs::path dir;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &desk)))
    dir = desk;
  CoTaskMemFree(desk);
  if (dir.empty())
    dir = ExeDir();
  SYSTEMTIME st;
  GetLocalTime(&st);
  char name[64];
  snprintf(name, sizeof(name), "WWE12-PC-report-%04u%02u%02u-%02u%02u.zip", st.wYear, st.wMonth, st.wDay, st.wHour,
           st.wMinute);
  const fs::path zip = dir / name;
  return mods::Manager::WriteZip(zip, entries) ? zip : fs::path();
}

int g_report_msg = 0;  // 1 written, 2 failed
fs::path g_report;

void PageAbout() {
  const Texts &t = T();
  Title(t.about);
  ImGui::TextWrapped("%s", t.about_text);
  ImGui::Dummy(ImVec2(0, 12));
  if (ImGui::Button(t.github))
    OpenUrl(L"https://github.com/iMrBurn/wwe12-pc");
  ImGui::Dummy(ImVec2(0, 14));
  ImGui::Separator();
  ImGui::Text("%s", t.support);
  ImGui::TextWrapped("%s", t.support_hint);
  if (ImGui::Button(t.diag_copy))
    g_diag_msg = diag::CopyToClipboard(BuildDiagnostics()) ? 1 : 2;
  ImGui::SameLine();
  if (ImGui::Button(t.open_logs))
    OpenFolder(DocumentsDir() / "wwe12" / "logs");
  const bool fr = g_s.language == 4;
  if (ImGui::Button(fr ? "Signaler un problème" : "Report a problem")) {
    g_report = MakeReport();
    g_report_msg = g_report.empty() ? 2 : 1;
    if (!g_report.empty())
      ShellExecuteW(nullptr, L"open", L"explorer.exe", (L"/select,\"" + g_report.wstring() + L"\"").c_str(), nullptr,
                    SW_SHOWNORMAL);
  }
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("%s", fr ? "Fait un zip sur le Bureau : la machine, les réglages, les mods installés et les "
                                 "derniers journaux du jeu. Joignez-le à votre message (GitHub ou Discord). Les "
                                 "journaux peuvent contenir votre nom d'utilisateur Windows (dans les chemins)."
                               : "Makes a zip on the Desktop: the machine, the settings, the installed mods and the "
                                 "game's latest logs. Attach it to your message (GitHub or Discord). The logs may "
                                 "hold your Windows user name (in folder paths).");
  if (g_report_msg == 1)
    ImGui::TextColored(ImVec4(0.55f, 0.85f, 0.45f, 1.0f), "%s %s", fr ? "Zip prêt :" : "Zip ready:",
                       Narrow(g_report.filename().wstring()).c_str());
  else if (g_report_msg == 2)
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                       fr ? "Le zip n'a pas pu être écrit." : "The zip could not be written.");
  if (g_diag_msg == 1)
    ImGui::TextColored(ImVec4(0.55f, 0.85f, 0.45f, 1.0f), "%s", t.diag_copied);
  else if (g_diag_msg == 2)
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", t.diag_failed);
  ImGui::Dummy(ImVec2(0, 8));
  ImGui::TextDisabled("%s %s", t.version, WWE12_VERSION);
}

// Steam Deck / small PC profile (machine_profile.h): offered once, when the launcher opens and the graphics
// check has answered; never applied by itself. "Not now" asks again next time, "No thanks" (or applying it)
// writes profile_offer_done.txt next to the launcher so it is not offered again. Applying goes through the
// low-end preset's logic, so SETTINGS > "Undo the preset" puts everything back. Not offered if that preset
// (and its backup) already exists.
fs::path ProfileOfferMarker() { return ExeDir() / "profile_offer_done.txt"; }

void WriteProfileOfferMarker() {
  std::ofstream f(ProfileOfferMarker(), std::ios::trunc);
  f << "1\n";
}

void DrawProfileOffer() {
  static int state = 0;  // 0 not looked at yet, 1 nothing to offer (or answered), 2 offering
  static machine::Profile prof;
  const Texts &t = T();
  if (state == 0) {
    if (g_vulkan.GetState() == VulkanCheck::State::Checking)
      return;
    state = 1;
    std::error_code ec;
    if (fs::exists(ProfileOfferMarker(), ec) || LowEndBackupExists())
      return;
    const auto used = g_vulkan.UsedDevice(g_s.gpu);
    const machine::Facts facts = machine::Detect();
    prof = machine::Choose(facts, used.name, used.kind);
    if (std::getenv("WWE12_LAUNCHER_PROFILE_LOG")) {  // test aid: what the offer saw
      std::ofstream log(ExeDir() / "profile_offer_log.txt", std::ios::trunc);
      log << "gpu='" << used.name << "' kind=" << used.kind << " deck_env=" << facts.deck_env << " wine=" << facts.wine
          << " cores=" << facts.cores << " threads=" << facts.threads << " ram_gb=" << facts.ram_gb
          << " adapters=" << facts.adapters.size() << "\nprofile kind=" << int(prof.kind) << " scale=" << prof.scale
          << " crowd=" << prof.crowd << " api=" << prof.api << " score=" << prof.score << "\n";
    }
    if (prof.kind == machine::Kind::None)
      return;
    state = 2;
    ImGui::OpenPopup("##profile");
  }
  if (state != 2)
    return;
  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
  if (!ImGui::BeginPopupModal("##profile", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                                                 ImGuiWindowFlags_NoTitleBar))
    return;
  ImGui::Text("%s", prof.kind == machine::Kind::Deck ? t.prof_title_deck : t.prof_title_small);
  ImGui::Dummy(ImVec2(0, 4));
  ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30);
  ImGui::TextWrapped("%s", t.prof_why);
  ImGui::Dummy(ImVec2(0, 4));
  ImGui::BulletText(t.prof_res, prof.scale);
  ImGui::BulletText("%s", prof.crowd ? t.prof_off_two : t.prof_off_all);
  ImGui::BulletText("%s", t.prof_wide);
  if (prof.api == 1 && g_s.api != 1)
    ImGui::BulletText("%s", t.prof_vulkan);
  ImGui::Dummy(ImVec2(0, 4));
  ImGui::TextDisabled("%s", t.prof_undo_note);
  if (prof.kind == machine::Kind::Deck)
    ImGui::TextDisabled("%s", t.prof_guide);
  ImGui::PopTextWrapPos();
  ImGui::Dummy(ImVec2(0, 6));
  if (ImGui::Button(t.prof_apply)) {
    ApplyPreset(PresetOf(prof));
    WriteProfileOfferMarker();
    state = 1;
    ImGui::CloseCurrentPopup();
  }
  ImGui::SameLine();
  if (ImGui::Button(t.prof_later)) {
    state = 1;
    ImGui::CloseCurrentPopup();
  }
  ImGui::SameLine();
  if (ImGui::Button(t.prof_never)) {
    WriteProfileOfferMarker();
    state = 1;
    ImGui::CloseCurrentPopup();
  }
  ImGui::EndPopup();
}

void DrawUi() {
  const ImGuiViewport *vp = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(vp->Pos);
  ImGui::SetNextWindowSize(vp->Size);
  ImGui::Begin("launcher", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoSavedSettings);
  ImDrawList *dl = ImGui::GetWindowDrawList();
  const ImVec2 o = vp->Pos;
  const float W = vp->Size.x, H = vp->Size.y;
  constexpr float kSide = 280;
  // Sidebar: black, with gold and red brush strokes like the game's menus.
  dl->AddRectFilled(o, ImVec2(o.x + kSide, o.y + H), IM_COL32(8, 8, 9, 255));
  Stroke(dl, ImVec2(o.x - 30, o.y + H - 34), kSide + 40, 12, kRed, 30);
  Stroke(dl, ImVec2(o.x - 30, o.y + H - 16), kSide - 40, 5, kGold, 30);
  // Content: a soft gold glow in the corner.
  dl->AddRectFilledMultiColor(ImVec2(o.x + kSide, o.y), ImVec2(o.x + W, o.y + H),
                              IM_COL32(26, 22, 14, 255), IM_COL32(14, 14, 16, 255),
                              IM_COL32(14, 14, 16, 255), IM_COL32(14, 14, 16, 255));

  ImGui::SetCursorPos(ImVec2(20, 18));
  if (g_logo) {
    const float lw = kSide - 40, lh = lw * float(g_logo_h) / float(g_logo_w);
    ImGui::Image(ImTextureRef(ImTextureID(reinterpret_cast<intptr_t>(g_logo.Get()))),
                 ImVec2(lw, lh));
  }
  ImGui::Dummy(ImVec2(0, 14));
  const Texts &t = T();
  // The pages in the order of the sidebar.
  std::vector<std::pair<Page, const char *>> items = {{kPlay, t.play},   {kSettings, t.settings}, {kControls, t.controls},
                                                      {kMods, t.mods},   {kSaves, t.saves},       {kRosters, "ROSTERS"},
                                                      {kMusic, t.music}, {kAbout, t.about}};
  const int n_items = int(items.size());
  // Controller: LB / RB change page (the sticks and D-pad move between buttons, A presses, B goes back).
  if (g_capture_idx < 0) {
    int cur = 0;
    for (int i = 0; i < n_items; ++i)
      if (items[i].first == g_page)
        cur = i;
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false))
      g_page = items[(cur + n_items - 1) % n_items].first;
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false))
      g_page = items[(cur + 1) % n_items].first;
  }
  for (int i = 0; i < n_items; ++i) {
    ImGui::SetCursorPosX(16);
    const bool sel = g_page == items[i].first;
    if (BigButton(items[i].second, ImVec2(kSide - 32, g_deck || H < 800 ? 44 : 52), sel ? kGold : IM_COL32(28, 28, 32, 255),
                  sel ? IM_COL32(20, 20, 20, 255) : IM_COL32(235, 235, 235, 255)))
      g_page = items[i].first;
  }

  if (g_page != kControls)
    g_capture_idx = -1;  // never keep waiting for a key on another page
  ImGui::SetCursorPos(ImVec2(kSide + 40, 30));
  ImGui::BeginChild("page", ImVec2(W - kSide - 70, H - 60), ImGuiChildFlags_NavFlattened);  // (flattened: the pad can reach its buttons)
  ModCheckTick();
  switch (g_page) {
  case kPlay: PagePlay(); break;
  case kSettings: PageSettings(); break;
  case kControls: PageControls(); break;
  case kMods: PageMods(); break;
  case kSaves: PageSaves(); break;
  case kMusic: PageMusic(); break;
  case kAbout: PageAbout(); break;
  case kRosters: PageRosters(); break;
  }
  ImGui::EndChild();
  DrawProfileOffer();
  ImGui::End();
}

// wwe12_d3d12.exe / wwe12_d3d11.exe when the player chose DirectX 12 / 11 (gpu_backend = "d3d12" /
// "d3d11") and it is there, wwe12.exe (Vulkan) otherwise, with a message if that build is missing.
bool LaunchGame(HWND hwnd, bool no_mods) {
  const fs::path dir = ExeDir();
  fs::path exe_path = dir / L"wwe12.exe";
  if (g_s.api == 2 || g_s.api == 3) {
    std::error_code ec;
    const fs::path api_exe = dir / (g_s.api == 3 ? L"wwe12_d3d11.exe" : L"wwe12_d3d12.exe");
    if (fs::exists(api_exe, ec)) {
      exe_path = api_exe;
    } else {
      const std::string msg = g_s.api == 3 ? T().api_d3d11_missing : T().api_d3d12_missing;
      std::wstring wide(msg.size() + 1, L'\0');
      const int n = MultiByteToWideChar(CP_UTF8, 0, msg.c_str(), -1, wide.data(), int(wide.size()));
      wide.resize(n > 0 ? size_t(n - 1) : 0);
      MessageBoxW(hwnd, wide.c_str(), L"WWE '12 PC", MB_ICONINFORMATION);
    }
  }
  const std::wstring exe = exe_path.wstring();
  std::wstring cmd = L"\"" + exe + L"\"";
  if (no_mods)
    cmd += L" --wwe12_no_mods=true";
  STARTUPINFOW si{sizeof(si)};
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr,
                      dir.wstring().c_str(), &si, &pi))
    return false;
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp))
    return TRUE;
  switch (msg) {
  case WM_SIZE:
    if (wp != SIZE_MINIMIZED) {
      g_resize_w = LOWORD(lp);
      g_resize_h = HIWORD(lp);
    }
    return 0;
  case WM_GETMINMAXINFO: {
    auto *mm = reinterpret_cast<MINMAXINFO *>(lp);
    mm->ptMinTrackSize = {960, 600};
    return 0;
  }
  case WM_DESTROY:
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  ImGui_ImplWin32_EnableDpiAwareness();
  LoadSettings();
  g_saves.Init(DocumentsDir() / "wwe12", ExeDir());
  g_mods.Init(ExeDir() / "mods");
  {
    discovery::Hooks hooks;
    hooks.make_texture = [](const std::vector<uint8_t> &bytes, intptr_t &tex, int &w, int &h) {
      if (!g_device || bytes.empty())
        return false;
      ComPtr<ID3D11ShaderResourceView> srv = SrvFromBytes(bytes.data(), DWORD(bytes.size()), w, h, 4096);
      if (!srv)
        return false;
      tex = reinterpret_cast<intptr_t>(srv.Get());
      g_discovery_textures.push_back(std::move(srv));
      return true;
    };
    hooks.install = [](const fs::path &file, std::string &message) {
      const bool ok = g_mods.InstallDownloaded(g_s.language == 4, file);
      message = g_mods.Message();
      return ok;
    };
    hooks.game_running = [] { return game::IsRunning(); };
    hooks.installed = [](const std::string &id) {
      for (const auto &m : g_mods.List())
        if (m.id == id)
          return true;
      return false;
    };
    g_discovery.Init(ExeDir(), std::move(hooks));
  }
  g_vulkan.Start();
  g_updater.Start(ExeDir());
  {
    std::ifstream f(ExeDir() / "CHANGELOG.md", std::ios::binary);
    g_changelog = changelog::Prepare(std::string(std::istreambuf_iterator<char>(f), {}));
  }

  WNDCLASSEXW wc{sizeof(wc)};
  wc.style = CS_CLASSDC;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = inst;
  wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
  wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512) /* IDC_ARROW */);
  wc.lpszClassName = L"WWE12Launcher";
  RegisterClassExW(&wc);
  const float dpi = ImGui_ImplWin32_GetDpiScaleForMonitor(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY));
  {
    const char *sd = std::getenv("SteamDeck");  // set by Steam, passed on by Proton
    g_deck = (sd && sd[0] == '1') || std::getenv("WWE12_LAUNCHER_DECK");  // (second one: test aid)
  }
  // The window is never bigger than the screen's work area (Steam Deck 1280x800, 1366x768 laptops); when the
  // usual size does not fit, it starts maximized.
  RECT work{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
  const int work_w = work.right - work.left, work_h = work.bottom - work.top;
  int w = int(1120 * dpi), h = int(780 * dpi);
  const bool too_big = w > work_w || h > work_h;
  w = std::min(w, work_w);
  h = std::min(h, work_h);
  HWND hwnd = CreateWindowW(wc.lpszClassName, L"WWE '12 PC", WS_OVERLAPPEDWINDOW,
                            work.left + (work_w - w) / 2, work.top + (work_h - h) / 2, w, h, nullptr, nullptr, inst,
                            nullptr);
  if (!CreateDevice(hwnd)) {
    MessageBoxW(hwnd, L"Direct3D 11 is not available.", L"WWE '12 PC", MB_ICONERROR);
    return 1;
  }
  ShowWindow(hwnd, (too_big || g_deck) ? SW_SHOWMAXIMIZED : SW_SHOWDEFAULT);
  UpdateWindow(hwnd);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;
  // Controller (XInput, also under Proton through Steam Input) and keyboard moving between buttons.
  ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad | ImGuiConfigFlags_NavEnableKeyboard;
  SetupStyle();
  ImGui::GetStyle().ScaleAllSizes(dpi);
  ImGui::GetStyle().FontScaleDpi = dpi * (g_deck ? 1.15f : 1.0f);
  if (g_deck) {  // finger-sized controls
    ImGui::GetStyle().FramePadding = ImVec2(14 * dpi, 11 * dpi);
    ImGui::GetStyle().ItemSpacing = ImVec2(12 * dpi, 12 * dpi);
  }
  LoadFonts();
  ImGui_ImplWin32_Init(hwnd);
  ImGui_ImplDX11_Init(g_device.Get(), g_context.Get());
  g_logo = LoadPngResource(101, g_logo_w, g_logo_h);

  bool done = false;
  while (!done) {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
      if (msg.message == WM_QUIT)
        done = true;
    }
    if (done)
      break;
    if (g_resize_w && g_resize_h) {
      g_rtv.Reset();
      g_swapchain->ResizeBuffers(0, g_resize_w, g_resize_h, DXGI_FORMAT_UNKNOWN, 0);
      g_resize_w = g_resize_h = 0;
      CreateRenderTarget();
    }
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    // While a key is being captured (CONTROLS), the keyboard must not also move the focus.
    if (g_capture_idx >= 0)
      ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
    else
      ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::NewFrame();
    ImGui::PushFont(g_font_body, 0.0f);
    DrawUi();
    ImGui::PopFont();
    ImGui::Render();
    const float clear[4] = {0.05f, 0.05f, 0.06f, 1.0f};
    g_context->OMSetRenderTargets(1, g_rtv.GetAddressOf(), nullptr);
    g_context->ClearRenderTargetView(g_rtv.Get(), clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    g_swapchain->Present(1, 0);

    if (g_launch) {
      g_launch = false;
      const bool no_mods = g_launch_no_mods;
      g_launch_no_mods = false;
      g_play_note = 0;
      if (game::IsRunning())
        g_play_note = 1;  // one game at a time
      else if (g_saves.Busy() || g_dlc_add.Busy() || g_updater.Busy() || g_bench.Busy())
        g_play_note = 2;  // closing now would cut it short
      else if (LaunchGame(hwnd, no_mods))
        done = true;
      else
        MessageBoxW(hwnd, L"The game could not be started.", L"WWE '12 PC", MB_ICONERROR);
    }
    if (g_updater.RestartRequested())
      done = true;
  }

  g_saves.Wait();
  g_dlc_add.Wait();
  g_updater.Shutdown();
  ImGui_ImplDX11_Shutdown();
  ImGui_ImplWin32_Shutdown();
  ImGui::DestroyContext();
  DestroyWindow(hwnd);
  CoUninitialize();
  return 0;
}
