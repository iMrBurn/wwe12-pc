// WWE '12 Mod Maker ("WWE12 Mod Maker.exe", next to the game): makes mods (.svrmod, game=wwe12) and looks
// inside the game's files. The launcher installs and manages mods; the Mod Maker makes them (and installs what it
// makes, through the same mods::Manager). Based on Kaiko's SvR 2011 Mod Maker (port/modmaker of
// KaikoClanworth1/wwe-svr2011-pc, with his permission): its idea of pages on a rail, its USER MOVIES maker and its
// pac readers (svrfmt/). Plan and state: docs/mod_maker.md.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <new>
#include <d3d11.h>
#include <dxgi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cctype>
#include <filesystem>
#include <string>

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include "arena_page.h"
#include "backgrounds_page.h"
#include "caw_page.h"
#include "logo_page.h"
#include "file_drop.h"
#include "objects_page.h"
#include "game_discs.h"
#include "game_disc.h"
#include "media.h"
#include "look_page.h"
#include "media_page.h"
#include "mod_doctor.h"
#include "share_mod.h"
#include "scenes_page.h"
#include "staff_page.h"
#include "signs_page.h"
#include "mods.h"
#include "moves_page.h"
#include "menupics_page.h"
#include "pac_page.h"
#include "new_star_page.h"
#include "superstar_page.h"
#include "toml_file.h"
#include "ui_style.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;

namespace {

using namespace ui;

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
  HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2,
                                             D3D11_SDK_VERSION, &sd, &g_swapchain, &g_device, nullptr, &g_context);
  if (FAILED(hr))
    hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &sd,
                                       &g_swapchain, &g_device, nullptr, &g_context);
  if (FAILED(hr))
    return false;
  CreateRenderTarget();
  return true;
}

// The logo (resource 101, the launcher's PNG) through WIC.
ComPtr<ID3D11ShaderResourceView> LoadLogo(int &w, int &h) {
  ComPtr<ID3D11ShaderResourceView> srv;
  HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(101), MAKEINTRESOURCEW(10) /* RT_RCDATA */);
  if (!res)
    return srv;
  const void *bytes = LockResource(LoadResource(nullptr, res));
  const DWORD size = SizeofResource(nullptr, res);
  ComPtr<IWICImagingFactory> wic;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))))
    return srv;
  ComPtr<IWICStream> stream;
  wic->CreateStream(&stream);
  stream->InitializeFromMemory(static_cast<BYTE *>(const_cast<void *>(bytes)), size);
  ComPtr<IWICBitmapDecoder> decoder;
  if (FAILED(wic->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder)))
    return srv;
  ComPtr<IWICBitmapFrameDecode> frame;
  decoder->GetFrame(0, &frame);
  ComPtr<IWICFormatConverter> conv;
  wic->CreateFormatConverter(&conv);
  conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0,
                   WICBitmapPaletteTypeCustom);
  UINT uw = 0, uh = 0;
  conv->GetSize(&uw, &uh);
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

// The title screen's Randy Orton, from behind (MnLayHD.pac MLYE/EM00 or EL00, child 7001, "ortontex01", 512 x 1024
// cut out), read from the player's game files: drawn faintly behind the pages. Empty without the game.
ComPtr<ID3D11ShaderResourceView> LoadTitleOrton(const disc::GameDisc &disc, int &w, int &h) {
  ComPtr<ID3D11ShaderResourceView> srv;
  svrfmt::Bytes pac;
  svrfmt::Archive a;
  if (!disc.Read("pac/menu/MnLayHD.pac", pac) || !svrfmt::ArchiveOpen(pac, a, nullptr))
    return srv;
  for (auto &k : a.root.kids) {
    if (k.group != "MLYE" || (k.name != "EM00" && k.name != "EL00") || !svrfmt::ArchiveExpand(k))
      continue;
    for (auto &c : k.kids) {
      std::vector<svrfmt::BundleTexture> t;
      if (c.id != 7001 || !svrfmt::BundleRead(svrfmt::ArchiveData(c), t))
        continue;
      for (auto &x : t) {
        svrfmt::Image img;
        if (x.name != "ortontex01" || !svrfmt::DdsDecode(x.data, img) || img.w <= 0 || img.h <= 0)
          continue;
        D3D11_TEXTURE2D_DESC td{};
        td.Width = UINT(img.w);
        td.Height = UINT(img.h);
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA init{img.rgba.data(), UINT(img.w * 4), 0};
        ComPtr<ID3D11Texture2D> tex;
        if (SUCCEEDED(g_device->CreateTexture2D(&td, &init, &tex)))
          g_device->CreateShaderResourceView(tex.Get(), nullptr, &srv);
        w = img.w;
        h = img.h;
        return srv;
      }
    }
  }
  return srv;
}

fs::path ExeDir() {
  wchar_t buf[MAX_PATH];
  GetModuleFileNameW(nullptr, buf, MAX_PATH);
  return fs::path(buf).parent_path();
}

// Documents\wwe12: the game's own files (saves, the added superstars' numbers).
fs::path UserRoot() {
  PWSTR p = nullptr;
  fs::path out;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &p)))
    out = fs::path(p) / "wwe12";
  CoTaskMemFree(p);
  return out;
}

void OpenFolder(const fs::path &p) {
  std::error_code ec;
  fs::create_directories(p, ec);
  ShellExecuteW(nullptr, L"open", p.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

// ---------------------------------------------------------------------------------------------
// State

enum Page { kHome, kVideos, kTextures, kArenas, kStars, kNewStar, kMoves, kCaw, kObjects, kMedia, kSigns, kBackgrounds, kMenuPics, kLook, kFiles, kDiscs, kDoctor, kAbout, kLogos, kScenes, kStaff };
Page g_page = kHome;
bool g_fr = false;  // the game's language (wwe12.toml user_language = 4)
TomlFile g_toml;
disc::GameDisc g_disc;
mods::Manager g_mods;
media::EntranceVideos g_videos;
media::TextureMods g_texture_mods;
pac_page::Browser g_files;
menupics_page::Page g_menupics;
arena_page::Page g_arenas;
superstar_page::Page g_stars;
new_star_page::Page g_new_star;
moves_page::Page g_moves_page;
game_discs::Discs g_discs;
mod_doctor::Page g_doctor;
share_mod::Panel g_share;
media_page::Page g_media;
signs_page::Page g_signs;
backgrounds_page::Page g_backgrounds;
caw_page::Page g_caw;
logo_page::Page g_logos;
objects_page::Page g_objects;
scenes_page::Page g_scenes;
staff_page::Page g_staff_page;
look_page::Page g_look;
ComPtr<ID3D11ShaderResourceView> g_logo;
int g_logo_w = 0, g_logo_h = 0;
ComPtr<ID3D11ShaderResourceView> g_orton;  // (LoadTitleOrton)
int g_orton_w = 0, g_orton_h = 0;

// ---------------------------------------------------------------------------------------------
// Pages

// Simple mode (Kaiko's has one): the home page's FIRST STEPS, three things a beginner makes first, one numbered
// step per line with the button that opens its page and a tick when the Mod Maker can see it's done.
int g_first_goal = 0;

void FirstSteps() {
  const ImVec4 green(0.55f, 0.85f, 0.45f, 1.0f);
  if (!ImGui::CollapsingHeader(g_fr ? "PREMIERS PAS (mode simple)" : "FIRST STEPS (simple mode)",
                               ImGuiTreeNodeFlags_DefaultOpen))
    return;
  const char *goals_fr[] = {"Ajouter un catcheur d'un autre jeu", "Changer la tenue d'un catcheur",
                            "Une vidéo d'entrée à moi"};
  const char *goals_en[] = {"Add a superstar from another game", "Change a superstar's attire",
                            "My own entrance video"};
  for (int i = 0; i < 3; ++i) {
    if (i)
      ImGui::SameLine();
    if (ImGui::RadioButton(g_fr ? goals_fr[i] : goals_en[i], g_first_goal == i))
      g_first_goal = i;
  }
  struct Step {
    const char *fr, *en;
    Page page;   // kHome: no button
    int done;    // 1 done, 0 not, -1 can't tell
  };
  // A made mod ticks its goal's last step only when it is that goal's kind (an arena mod doesn't make a superstar).
  int mods = 0;
  for (const auto &m : g_mods.List())
    if (g_first_goal == 0 ? m.type == "superstar"
        : g_first_goal == 1 ? m.type == "attire"
                            : m.type == "media" && m.id.rfind("entrance_video_", 0) == 0)
      ++mods;
  const int discs = int(g_discs.Count());
  std::vector<Step> steps;
  steps.push_back({"Le Mod Maker est à côté de wwe12.exe et trouve le jeu.",
                   "The Mod Maker sits next to wwe12.exe and finds the game.", kHome, g_disc.Found() ? 1 : 0});
  if (g_first_goal == 0) {
    steps.push_back({"Ajoutez votre autre jeu (SvR 2007 à 2011, WWE '13, 2K14 à 2K17 : ISO ou dossier, et ses DLC) "
                     "dans MES DISQUES.",
                     "Add your other game (SvR 2007 to 2011, WWE '13, 2K14 to 2K17: ISO or folder, and its DLC) in MY "
                     "GAME DISCS.", kDiscs,
                     discs > 0 ? 1 : 0});
    steps.push_back({"NOUVEAU CATCHEUR, étape 1 : choisissez son jeu, puis le catcheur dans la liste.",
                     "NEW SUPERSTAR, step 1: choose its game, then the superstar in the list.", kNewStar, -1});
    steps.push_back({"Étape 2 : un catcheur de base (il donne prises, entrée, portraits) ; étape 3 : son nom.",
                     "Step 2: a base superstar (it gives moves, entrance, portraits); step 3: its name.",
                     kNewStar, -1});
    steps.push_back({"Étape 6 : « Créer le mod » ; il est installé tout de suite.",
                     "Step 6: \"Make the mod\"; it is installed at once.", kNewStar, mods > 0 ? 1 : -1});
  } else if (g_first_goal == 1) {
    steps.push_back({"CATCHEURS : cherchez le catcheur, choisissez la tenue.",
                     "SUPERSTARS: find the superstar, choose the attire.", kStars, -1});
    steps.push_back({"Exportez l'image « color » en PNG, retouchez-la dans votre logiciel de dessin.",
                     "Export the \"color\" picture as PNG, edit it in your drawing program.", kStars, -1});
    steps.push_back({"« Remplacer » avec votre PNG, regardez en 3D, puis « Créer le mod ».",
                     "\"Replace\" with your PNG, look in 3D, then \"Make the mod\".", kStars, mods > 0 ? 1 : -1});
  } else {
    steps.push_back({"VIDÉOS : choisissez le catcheur, puis votre vidéo ou une image (MP4, AVI, PNG...).",
                     "VIDEOS: choose the superstar, then your video or a picture (MP4, AVI, PNG...).", kVideos, -1});
    steps.push_back({"Regardez l'aperçu (titantron et minitron), puis créez le mod : il est installé tout de suite.",
                     "Look at the preview (titantron and minitron), then make the mod: it is installed at once.", kVideos,
                     mods > 0 ? 1 : -1});
  }
  steps.push_back({"Lancez le jeu par le launcher : le mod est déjà actif (page MODS pour le couper).",
                   "Start the game from the launcher: the mod is on already (MODS page to turn it off).", kHome, -1});
  for (size_t i = 0; i < steps.size(); ++i) {
    const Step &s = steps[i];
    ImGui::PushID(int(i));
    if (s.done == 1)
      ImGui::TextColored(green, "%zu. [OK]", i + 1);
    else
      ImGui::Text("%zu.", i + 1);
    ImGui::SameLine(70);
    if (s.page != kHome) {
      if (ImGui::SmallButton(g_fr ? "Ouvrir" : "Open"))
        g_page = s.page;
      ImGui::SameLine();
    }
    ImGui::TextWrapped("%s", g_fr ? s.fr : s.en);
    ImGui::PopID();
  }
  ImGui::Dummy(ImVec2(0, 6));
}

void PageHome() {
  Title("MOD MAKER");
  ImGui::TextWrapped("%s", g_fr ? "Créez vos mods pour WWE '12 PC. Chaque page fabrique un mod (.svrmod) que vous pouvez "
                                  "installer tout de suite et partager. Le launcher (page MODS) les active, les "
                                  "désactive et les supprime."
                                : "Make your own mods for WWE '12 PC. Each page makes a mod (.svrmod) that you can "
                                  "install at once and share. The launcher (MODS page) turns them on and off and "
                                  "removes them.");
  ImGui::Dummy(ImVec2(0, 6));
  if (g_disc.Found())
    ImGui::TextColored(ImVec4(0.55f, 0.85f, 0.45f, 1.0f), "%s", g_fr ? "Fichiers du jeu trouvés." : "Game files found.");
  else
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                       g_fr ? "Fichiers du jeu introuvables : mettez le Mod Maker à côté de wwe12.exe."
                            : "Game files not found: put the Mod Maker next to wwe12.exe.");
  ImGui::Dummy(ImVec2(0, 10));
  FirstSteps();
  struct Item {
    Page page;
    const char *en, *fr, *what_en, *what_fr;
  };
  const Item items[] = {
      {kVideos, "Entrance videos", "Vidéos d'entrée", "A superstar's titantron video from any video or picture.",
       "La vidéo de titantron d'un catcheur, à partir de n'importe quelle vidéo ou image."},
      {kTextures, "Textures", "Textures", "Change any picture of the game: menus, renders, logos, arenas...",
       "Changer n'importe quelle image du jeu : menus, renders, logos, arènes..."},
      {kArenas, "Arenas", "Arènes",
       "A new arena from your other games (SvR 2007-2011, WWE '13, 2K14-2K17, their DLC too), step by step, with its VS "
       "screen, plates and transition; or the game's own retextured.",
       "Une nouvelle arène depuis vos autres jeux (SvR 2007-2011, WWE '13, 2K14-2K17, leurs DLC aussi), étape par "
       "étape, avec son écran VS, ses plaques et sa transition ; ou celles du jeu retouchées."},
      {kStars, "Superstars", "Catcheurs", "Change an attire's pictures and see the superstar in 3D.",
       "Changer les images d'une tenue et voir le catcheur en 3D."},
      {kNewStar, "New superstar", "Nouveau catcheur",
       "Add a superstar to the game, next to the others (also from SvR 2007-2011, WWE '13 or 2K14-2K17, their DLC "
       "too), with portraits and titantron video.",
       "Ajouter un catcheur au jeu, à côté des autres (aussi depuis SvR 2007-2011, WWE '13 ou 2K14-2K17, leurs DLC "
       "aussi), avec ses portraits et sa vidéo de titantron."},
      {kMoves, "Moves & entrances", "Prises et entrées",
       "Give a superstar of the game the moves, entrance, victory scene and theme of a superstar of your other games.",
       "Donner à un catcheur du jeu les prises, l'entrée, la scène de victoire et la musique d'un catcheur de vos autres "
       "jeux."},
      {kCaw, "CAW", "CAW", "Your created superstars: their picture in the game's lists, export and import (share them).",
       "Vos catcheurs créés : leur image dans les listes du jeu, export et import (pour les partager)."},
      {kLogos, "Logos", "Logos", "The Paint Tool's logos, 10 pages of 20: import any picture as a logo, export one as a PNG.",
       "Les logos du Paint Tool, 10 pages de 20 : importer n'importe quelle image comme logo, en exporter un en PNG."},
      {kObjects, "Belts & weapons", "Ceintures et armes", "The pictures of the title belts, weapons and other objects; belts of other games.",
       "Les images des ceintures, des armes et des autres objets du jeu ; les ceintures des autres jeux."},
      {kMedia, "Media", "Média", "The game's superstars' portraits and entrance songs, in one pack.",
       "Les portraits et les musiques d'entrée des catcheurs du jeu, en un seul pack."},
      {kSigns, "Crowd signs", "Pancartes", "The signs the crowd holds up for a superstar during his match.",
       "Les pancartes que la foule brandit pour un catcheur pendant son match."},
      {kBackgrounds, "Menu backgrounds", "Fonds du menu", "The superstar on the main menu and title screen, drawn at each start.",
       "Le catcheur du menu principal et de l'écran-titre, tiré au sort à chaque lancement."},
      {kMenuPics, "Universe logos", "Logos de l'Univers",
       "The Universe's show and brand logos, match-up screen pictures and arena photos, replaced by yours.",
       "Les logos de show et de marque, les images des matchup screens et les photos d'arène de l'Univers, "
       "remplacés par les vôtres."},
      {kLook, "Look", "Regarder",
       "The game's pictures by what they are for (save one as PNG), the installed mods in 3D, and the game's "
       "animations played on a superstar.",
       "Les images du jeu rangées par usage (à enregistrer en PNG), les mods installés en 3D, et les animations du jeu "
       "jouées par un catcheur."},
      {kFiles, "Game files", "Fichiers du jeu", "Look inside the game's archives (.pac) and export what's in them.",
       "Regarder dans les archives du jeu (.pac) et exporter ce qu'elles contiennent."},
      {kDiscs, "My game discs", "Mes disques de jeu",
       "Your other WWE games (ISO or folder) and their DLC (Xbox 360 packages), added once: the ports read them.",
       "Vos autres jeux WWE (ISO ou dossier) et leurs DLC (paquets Xbox 360), ajoutés une fois : les portages les "
       "lisent."},
      {kDoctor, "Check mods", "Vérifier les mods", "The mod doctor: what will go wrong in the game with your mods, and a fix.",
       "Le docteur des mods : ce qui ira mal dans le jeu avec vos mods, et de quoi le réparer."},
      {kAbout, "Help", "Aide",
       "Start here: what can't go wrong, your first mod, each kind of mod step by step, what to do if something goes "
       "wrong.",
       "Commencez ici : ce qu'on ne peut pas casser, votre premier mod, chaque sorte de mod pas à pas, quoi faire si ça "
       "ne va pas."},
  };
  for (const auto &it : items) {
    if (ImGui::Button(g_fr ? it.fr : it.en, ImVec2(220, 0)))
      g_page = it.page;
    ImGui::SameLine();
    ImGui::TextDisabled("%s", g_fr ? it.what_fr : it.what_en);
  }
  ImGui::Dummy(ImVec2(0, 10));
  ImGui::TextDisabled("%s", g_fr ? "Bientôt : sons du jeu, une tenue de plus."
                                 : "Coming: the game's sounds, one more attire.");
  if (ImGui::Button(g_fr ? "Ouvrir le dossier mods" : "Open the mods folder"))
    OpenFolder(ExeDir() / "mods");
}

void PageVideos() {
  Title(g_fr ? "VIDÉOS D'ENTRÉE" : "ENTRANCE VIDEOS");
  g_videos.Draw(g_fr, g_device.Get(), ExeDir(), g_mods);
}

void PageTextures() {
  Title("TEXTURES");
  bool dump = g_toml.GetBool("wwe12_texture_dump", false);
  if (ImGui::Checkbox(g_fr ? "Dump des textures (pour faire des packs)" : "Dump textures (to make texture packs)",
                      &dump)) {
    g_toml.SetBool("wwe12_texture_dump", dump);
    g_toml.Save();
  }
  if (ImGui::Button(g_fr ? "Ouvrir texture_dumps" : "Open texture_dumps"))
    OpenFolder(ExeDir() / "texture_dumps");
  ImGui::SameLine();
  if (ImGui::Button(g_fr ? "Ouvrir textures" : "Open textures"))
    OpenFolder(ExeDir() / "textures");
  ImGui::Dummy(ImVec2(0, 6));
  g_texture_mods.Draw(g_fr);
}

void PageArenas() {
  Title(g_fr ? "ARÈNES" : "ARENAS");
  g_arenas.Draw(g_fr, g_device.Get(), g_disc, g_mods);
}

void PageStars() {
  Title(g_fr ? "CATCHEURS" : "SUPERSTARS");
  g_stars.Draw(g_fr, g_device.Get(), g_disc, g_mods);
}

void PageNewStar() {
  Title(g_fr ? "NOUVEAU CATCHEUR" : "NEW SUPERSTAR");
  g_new_star.Draw(g_fr, g_device.Get(), g_disc, g_mods);
  if (g_new_star.want_reset_) {  // ("Make another superstar": a clean page, its game discs kept)
    g_new_star.~Page();
    new (&g_new_star) new_star_page::Page();
    g_new_star.discs_ = &g_discs;
    g_new_star.user_root_ = UserRoot();
  }
}

void PageMoves() {
  Title(g_fr ? "PRISES & ENTRÉES" : "MOVES & ENTRANCES");
  g_moves_page.Draw(g_fr, g_device.Get(), g_disc, g_mods);
  if (g_moves_page.want_discs_) {  // ("Add it in MY GAME DISCS")
    g_moves_page.want_discs_ = false;
    g_page = kDiscs;
  }
}

void PageFiles() {
  Title(g_fr ? "FICHIERS DU JEU" : "GAME FILES");
  g_files.Draw(g_fr, g_device.Get(), g_disc, g_mods);
}

// The help: first what can't go wrong (for players new to modding), then short step-by-step guides (like the manual in
// Kaiko's Mod Maker), the words of modding, what to do when something goes wrong, then the credits. A search box shows
// the guides that have the words typed.
struct Guide {
  const char *title_en, *title_fr;
  const char *steps_en[9], *steps_fr[9];
};
const Guide kGuides[] = {
    {"Your first mod in 5 minutes",
     "Votre premier mod en 5 minutes",
     {"Close the game first (the Mod Maker writes files it uses).",
      "If you own another WWE game (SvR 2007 to 2011, WWE '13, 2K14 to 2K17), add it in MY GAME DISCS. No other "
      "game? Every page still works with WWE '12's own content.",
      "Go to NEW SUPERSTAR and pick a superstar of that game. Keep the proposed choices: click Next until Finish.",
      "Finish makes the mod and installs it: nothing else to do.",
      "Start the game: your superstar is on the superstar select screen, in the DLC tile, with his look, entrance, "
      "music and victory scene when his game has them.",
      "Not happy with it? In the launcher, MODS page, untick it: the game is as before."},
     {"Fermez d'abord le jeu (le Mod Maker écrit des fichiers qu'il utilise).",
      "Si vous avez un autre jeu WWE (SvR 2007 à 2011, WWE '13, 2K14 à 2K17), ajoutez-le dans MES DISQUES. Pas d'autre "
      "jeu ? Toutes les pages marchent aussi avec ce qu'il y a dans WWE '12.",
      "Allez dans NOUVEAU et choisissez un catcheur de ce jeu. Gardez les choix proposés : Suivant jusqu'à Terminer.",
      "Terminer crée le mod et l'installe : rien d'autre à faire.",
      "Lancez le jeu : votre catcheur est sur l'écran de choix, dans la case DLC, avec son apparence, son entrée, sa "
      "musique et sa scène de victoire quand son jeu en a.",
      "Pas content ? Dans le launcher, page MODS, décochez-le : le jeu redevient comme avant."}},
    {"Add your other games",
     "Ajouter vos autres jeux",
     {"Go to MY GAME DISCS.",
      "Add each WWE game you own (SvR 2007 to 2011, WWE '13, 2K14 to 2K17): its disc image (.iso) or its folder; "
      "their DLC with \"DLC folder...\".",
      "The Mod Maker reads them where they are: nothing is copied, nothing is sent anywhere.",
      "Added once, they are offered in every assistant."},
     {"Allez dans MES DISQUES.",
      "Ajoutez chaque jeu WWE que vous possédez (SvR 2007 à 2011, WWE '13, 2K14 à 2K17) : son image disque (.iso) ou "
      "son dossier ; leurs DLC avec « Dossier des DLC... ».",
      "Le Mod Maker les lit là où ils sont : rien n'est copié, rien n'est envoyé nulle part.",
      "Ajoutés une fois, ils sont proposés dans tous les assistants."}},
    {"A new superstar",
     "Un nouveau catcheur",
     {"NEW SUPERSTAR.",
      "1. Look: a superstar of your other games (with his portraits when the game has them), a file, a 3D model "
      "(.fbx: Mixamo, VRChat, Blender...), or the base. His portrait: his game's, a picture of yours, or the base's.",
      "2. Base: a WWE '12 superstar who lends what the new one lacks. A superstar WWE '12 also has is his own base.",
      "What comes from his own game, when it has it: his entrance (SvR 2007 to 2011, WWE '13, 2K14 to 2K17), his "
      "victory scene, his music, his ratings and height, his moves (all those games). Step 2 says what he brings.",
      "3. Name, 4. Entrance video: the base's, his own (SvR 2008 to 2011, WWE 2K15 to 2K17 with RAD Video Tools, see "
      "MY GAME DISCS), or one of yours (any video or picture).",
      "5. Look at him in 3D, then 6. Finish: a new superstar, or An attire of <base> (in place of one of his attires); "
      "the mod is made and installed.",
      "In the game: superstar select screen, DLC tile. Added superstars are everywhere (Universe, Create a Story).",
      "How many: up to 190 added superstars, all on the select screen (before this update: 64 shown)."},
     {"NOUVEAU.",
      "1. Apparence : un catcheur de vos autres jeux (avec ses portraits quand le jeu en a), un fichier, un modèle 3D "
      "(.fbx : Mixamo, VRChat, Blender...), ou la base. Son portrait : celui de son jeu, une image à vous, ou celui de la "
      "base.",
      "2. Base : un catcheur de WWE '12 qui prête ce qui manque au nouveau. Un catcheur qui existe aussi dans WWE '12 "
      "est sa propre base.",
      "Ce qui vient de son jeu, quand il l'a : son entrée (SvR 2007 à 2011, WWE '13, 2K14 à 2K17), sa scène de "
      "victoire, sa musique, ses notes et sa taille, ses prises (tous ces jeux). L'étape 2 dit ce qu'il apporte.",
      "3. Nom, 4. Vidéo d'entrée : celle de la base, la sienne (SvR 2008 à 2011, WWE 2K15 à 2K17 avec RAD Video Tools, "
      "voir MES DISQUES), ou une à vous (vidéo ou image).",
      "5. Regardez-le en 3D, puis 6. Terminer : un nouveau catcheur, ou Une tenue de <base> (à la place d'une de ses "
      "tenues) ; le mod est créé et installé.",
      "Dans le jeu : écran de choix des catcheurs, case DLC. Les catcheurs ajoutés sont partout (Univers, Créer un "
      "scénario).",
      "Combien : jusqu'à 190 catcheurs ajoutés, tous sur l'écran de choix (avant cette mise à jour : 64 visibles)."}},
    {"Moves & entrances for a superstar of the game",
     "Prises et entrées pour un catcheur du jeu",
     {"MOVES & ENTRANCES: a WWE '12 superstar gets what a superstar of your other games has: his moves, entrance, victory "
      "scene and theme.",
      "1. Game: the big tiles are your games; one without its disc sends you to MY GAME DISCS to add it.",
      "2. Superstar: search him in that game's list.",
      "3. What to take: each thing says whether his game has it. Untick what you don't want; the moves table shows "
      "each slot (a move WWE '12 hasn't keeps the superstar's own).",
      "4. For whom: the WWE '12 superstar who gets them (the one of the same name is proposed).",
      "5. Finish: the mod is made and installed. In the game, from the next start; turn it off in the launcher (MODS "
      "page) and he has his own back.",
      "While the mod is on, his moveset changed in the game goes back to the mod's at each start. Two mods for the same "
      "superstar: the last one in the list is used.",
      "His theme alone: under His entrance theme, Put his theme alone in the music folder. It is saved as a song (.wav) "
      "beside the game: pick it in CREATIONS > Create an Entrance (USER PLAYLIST), for anyone."},
     {"PRISES & ENTRÉES : un catcheur de WWE '12 reçoit ce qu'a un catcheur de vos autres jeux : ses prises, son entrée, "
      "sa scène de victoire et sa musique.",
      "1. Jeu : les grandes cases sont vos jeux ; un jeu sans son disque vous envoie dans MES DISQUES pour l'ajouter.",
      "2. Catcheur : cherchez-le dans la liste de ce jeu.",
      "3. Ce qu'on prend : chaque chose dit si son jeu l'a. Décochez ce que vous ne voulez pas ; le tableau des prises "
      "montre chaque case (une prise que WWE '12 n'a pas garde celle du catcheur).",
      "4. Pour qui : le catcheur de WWE '12 qui les reçoit (celui du même nom est proposé).",
      "5. Terminer : le mod est créé et installé. Dans le jeu, au lancement suivant ; coupez-le dans le launcher (page "
      "MODS) et il retrouve les siennes.",
      "Tant que le mod est actif, ses prises changées dans le jeu reviennent à celles du mod à chaque lancement. Deux mods "
      "pour le même catcheur : le dernier de la liste est utilisé.",
      "Sa musique seule : sous Sa musique d'entrée, Mettre sa musique seule dans le dossier music. Elle est enregistrée "
      "comme une chanson (.wav) à côté du jeu : choisissez-la dans CRÉATIONS > Créer une entrée (PLAYLIST UTILISATEUR), "
      "pour n'importe qui."}},
    {"An entrance alone (Create an Entrance)",
     "Une entrée seule (Créer une entrée)",
     {"MOVES & ENTRANCES, tab Add an entrance: an entrance of your other games, without porting a superstar.",
      "1. The game (SvR 2007 to 2011, WWE '13, 2K14 to 2K17), 2. the entrance in its full list (search a name; the "
      "entrances with a belt: search \"champ\"), 3. its name, then Finish.",
      "In the game: CREATIONS > Create an Entrance, under the name you gave it, for any superstar, as his entrance or "
      "his champion's. No superstar of the game is changed.",
      "A champion's entrance shows one belt for each title the superstar holds (not two of the same).",
      "A tag team's entrance (WWE '13, 2K: numbers 700 to 769, \"Enzo_and_Cassidy\") goes in the tag team list, for a "
      "team (up to 43 of them). One made before this update: make it again.",
      "An entrance brings no song: it isn't in the MUSIC list. For a song, see MOVES & ENTRANCES (His theme alone) or "
      "MEDIA: the music folder, USER PLAYLIST.",
      "Its props from SvR (MVP's tunnel, Kennedy's microphone) come with it; some still look off (see Not yet)."},
     {"PRISES & ENTRÉES, onglet Ajouter une entrée : une entrée de vos autres jeux, sans porter de catcheur.",
      "1. Le jeu (SvR 2007 à 2011, WWE '13, 2K14 à 2K17), 2. l'entrée dans sa liste complète (cherchez un nom ; les "
      "entrées avec ceinture : cherchez « champ »), 3. son nom, puis Terminer.",
      "Dans le jeu : CRÉATIONS > Créer une entrée, sous le nom donné, pour n'importe quel catcheur, comme son entrée ou "
      "son entrée de champion. Aucun catcheur du jeu n'est modifié.",
      "Une entrée de champion montre une ceinture par titre que le catcheur détient (pas deux fois la même).",
      "Une entrée d'équipe (WWE '13, 2K : numéros 700 à 769, « Enzo_and_Cassidy ») va dans la liste des équipes, pour "
      "une équipe (jusqu'à 43). Faite avant cette mise à jour : refaites-la.",
      "Une entrée n'apporte pas de chanson : elle n'est pas dans la liste MUSIC. Pour une chanson, voir PRISES & ENTRÉES "
      "(Sa musique seule) ou MÉDIA : le dossier music, PLAYLIST UTILISATEUR.",
      "Ses accessoires de SvR (le tunnel de MVP, le micro de Kennedy) viennent avec ; certains ne sont pas encore parfaits "
      "(voir Pas encore)."}},
    {"Universe logos and pictures",
     "Logos et images de l'Univers",
     {"UNIVERSE LOGOS: the Universe's show and brand logos, match-up pictures and arena photos (SHOW EDIT).",
      "Pick one, give your picture (PNG, JPG...), then make the pack: the game puts it everywhere it shows it.",
      "They can't be added yet (the game's lists are full): replace the ones you don't use."},
     {"LOGOS UNIVERS : les logos des shows et des marques, les images des affiches de match et les photos d'arène de "
      "l'Univers (SHOW EDIT).",
      "Choisissez-en un, donnez votre image (PNG, JPG...), puis créez le pack : le jeu la met partout où il la montre.",
      "On ne peut pas encore en ajouter (les listes du jeu sont pleines) : remplacez ceux dont vous ne vous servez pas."}},
    {"More scenes for Create a Story",
     "Plus de scènes pour Créer une histoire",
     {"STORY SCENES: 135 scenes WWE '13, 2K14 and 2K15 have and WWE '12 hasn't (attacks, betrayals, a handshake, a belt "
      "handed over...).",
      "Pick one of these games from your discs, untick what you don't want, then make the mod. It is for you alone: it "
      "can't be shared.",
      "You write the lines, there are no voices. Being tested: the game needs the option wwe12_story_scenes = true."},
     {"SCÈNES : 135 scènes que WWE '13, 2K14 et 2K15 ont et que WWE '12 n'a pas (attaques, trahisons, une poignée de main, "
      "une ceinture tendue...).",
      "Choisissez un de ces jeux parmi vos disques, décochez ce que vous ne voulez pas, puis créez le mod. Il est pour vous "
      "seul : il ne se partage pas.",
      "Vous écrivez les dialogues, il n'y a pas de voix. À l'essai : le jeu a besoin de l'option wwe12_story_scenes = "
      "true."}},
    {"An arena's own referee or ring announcer",
     "L'arbitre ou l'annonceur d'une arène",
     {"ARENA STAFF: pick one of your added arenas, the role, then the superstar whose look it gets.",
      "Only the look changes, in that arena only. The mod is for you alone: it can't be shared.",
      "Being tested: the game needs the option wwe12_arena_staff = true."},
     {"ARBITRES : choisissez une de vos arènes ajoutées, le rôle, puis le catcheur dont il prend l'apparence.",
      "Seule l'apparence change, dans cette arène seulement. Le mod est pour vous seul : il ne se partage pas.",
      "À l'essai : le jeu a besoin de l'option wwe12_arena_staff = true."}},
    {"A new arena (from another game)",
     "Une nouvelle arène (d'un autre jeu)",
     {"ARENAS, tab New arena.",
      "1. Start from: the game, then the arena (its apron is shown).",
      "2. Base arena: one of WWE '12's, used for what the other game lacks. One proposed; one base per arena is best.",
      "3. Name and banner: the name and the picture on the arena select screen.",
      "4. What comes with it: VS screen, plates, crowd, transition video (untick one if the game has trouble with it).",
      "5. Look at it in 3D, then 6. Finish: the mod is made and installed.",
      "In the game: arena select, then LB / RB for the next pages (also in Universe)."},
     {"ARÈNES, onglet Nouvelle arène.",
      "1. Départ : le jeu, puis l'arène (son tablier est montré).",
      "2. Arène de base : une arène de WWE '12, qui donne ce qui manque à l'autre jeu. Une est proposée ; mieux vaut "
      "une base par arène.",
      "3. Nom et bannière : le nom et l'image sur l'écran de choix des arènes.",
      "4. Ce qui vient avec : écran VS, plaques, public, vidéo de transition (décochez-en un si le jeu a du mal).",
      "5. Regardez-la en 3D, puis 6. Terminer : le mod est créé et installé.",
      "Dans le jeu : choix de l'arène, puis LB / RB pour les pages suivantes (aussi dans l'Univers)."}},
    {"An entrance video, pictures, textures",
     "Une vidéo d'entrée, des images, des textures",
     {"VIDEOS: a superstar's titantron (big screen) and minitron (stage screen) from any video or picture, or from "
      "his own in your other games (Look for his movie in my other games).",
      "Its ribbon around the arena and its stage wall: a picture of yours, his own in your other games, or a game "
      "superstar's (Natalya's wall for a Hart Dynasty video). A new video (Create an Entrance) can have them too.",
      "TEXTURES: change any picture of the game (menus, renders, logos) from the texture dumps.",
      "SUPERSTARS / ARENAS (Retexture): change an attire's or an arena's pictures and see them in 3D."},
     {"VIDÉOS : le titantron (grand écran) et le minitron (écran de la scène) d'un catcheur, depuis n'importe quelle "
      "vidéo ou image, ou depuis les siens dans vos autres jeux (Chercher sa vidéo dans mes autres jeux).",
      "Son ruban autour de l'arène et son mur de scène : une image à vous, les siens dans vos autres jeux, ou ceux d'un "
      "catcheur du jeu (le mur de Natalya pour une vidéo Hart Dynasty). Une nouvelle vidéo (Créer une entrée) peut en "
      "avoir aussi.",
      "TEXTURES : changer n'importe quelle image du jeu (menus, renders, logos) depuis les dumps de textures.",
      "CATCHEURS / ARÈNES (Retoucher) : changer les images d'une tenue ou d'une arène et les voir en 3D."}},
    {"Portraits, songs, crowd signs, menu backgrounds",
     "Portraits, musiques, pancartes, fonds du menu",
     {"MEDIA: the game's superstars' portraits (a picture each) and entrance songs, in one pack. The songs go to your "
      "music: pick them in CREATIONS > Create an Entrance (USER PLAYLIST).",
      "SIGNS: four signs a superstar, held up by the crowd during his match. Added superstars have their base's.",
      "BACKGROUNDS: the superstar on the main menu and title screen; the game draws one at each start (yours or its own).",
      "SUPERSTARS (Retexture) and NEW SUPERSTAR (An attire of...): an attire mod holds only its attire; several go "
      "together."},
     {"MÉDIA : les portraits des catcheurs du jeu (une image chacun) et leurs musiques d'entrée, en un pack. Les musiques "
      "vont dans vos musiques : choisissez-les dans CRÉATIONS > Créer une entrée (PLAYLIST UTILISATEUR).",
      "PANCARTES : quatre par catcheur, brandies par la foule pendant son match. Les catcheurs ajoutés ont celles de leur "
      "base.",
      "FONDS : le catcheur du menu principal et de l'écran-titre ; le jeu en tire un à chaque lancement (les vôtres ou le "
      "sien).",
      "CATCHEURS (Retoucher) et NOUVEAU (Une tenue de...) : un mod de tenue ne contient que sa tenue ; plusieurs vont "
      "ensemble."}},
    {"CAWs, belts, weapons, 3D objects, materials",
     "CAW, ceintures, armes, objets 3D, matières",
     {"CAW: your created superstars. Change the picture the game shows in its lists, export one to a .wwe12caw file to "
      "share it, import someone else's. Your save is copied first (SaveBackups); close the game before.",
      "BELTS & WEAPONS: the pictures of the title belts (stretched, folded and rolled: three objects), weapons and "
      "other objects. Replace some: a texture pack is made and installed (launcher's TEXTURES page). First of the belts: "
      "the belts' pictures in the menus (one per title, the champions' screens and mark, HD and SD).",
      "BELTS & WEAPONS, Port a belt from another game: a belt of another WWE game (2K14's 2013 WWE title...) in "
      "place of one of the game's, in the hands, on the shoulder and at the waist. Pick its game, its belt, then the "
      "game's belt it replaces. The game has 23 fixed titles: to add one, put it in place of a title you don't use "
      "(Hardcore, European...) and give that title to whoever you like.",
      "ARENAS, 3D editor: Add a 3D object (OBJ in metres, or FBX) put where the picked object is, then move it; Export "
      "as OBJ writes an object out (OBJ, MTL, PNG).",
      "SUPERSTARS, Materials: the shine and tint of the skin and of each attire part. Tick several parts to change "
      "them together."},
     {"CAW : vos catcheurs créés. Changer l'image que le jeu montre dans ses listes, en exporter un dans un fichier "
      ".wwe12caw pour le partager, importer celui d'un autre. Votre sauvegarde est copiée avant (SaveBackups) ; fermez "
      "le jeu avant.",
      "CEINTURES : les images des ceintures (dépliée, pliée et roulée : trois objets), des armes et des autres objets. "
      "Remplacez-en : un pack de textures est créé et installé (page TEXTURES du launcher). En tête des ceintures : les "
      "images des ceintures dans les menus (une par titre, écrans et marque des champions, HD et SD).",
      "CEINTURES, Porter une ceinture d'un autre jeu : une ceinture d'un autre jeu WWE (le titre WWE de 2013 de 2K14...) "
      "à la place d'une du jeu, dans les mains, sur l'épaule et à la taille. Choisissez son jeu, sa ceinture, puis la "
      "ceinture du jeu qu'elle remplace. Le jeu a 23 titres fixes : pour en ajouter un, mettez-la à la place d'un titre "
      "que vous n'utilisez pas (Hardcore, European...) et donnez ce titre à qui vous voulez.",
      "ARÈNES, éditeur 3D : Ajouter un objet 3D (OBJ en mètres, ou FBX), posé à la place de l'objet choisi, puis "
      "déplacez-le ; Exporter en OBJ écrit un objet (OBJ, MTL, PNG).",
      "CATCHEURS, Matières : la brillance et la teinte de la peau et de chaque partie de la tenue. Cochez plusieurs "
      "parties pour les changer ensemble."}},
    {"Entrance outfits (jacket, hat, armour...)",
     "Tenues d'entrée (veste, chapeau, armure...)",
     {"An entrance outfit is worn only during the entrance; then the superstar wrestles in his attire (as Animal's "
      "armour in WWE '12).",
      "NEW SUPERSTAR from WWE '13 or 2K14: tick With its entrance outfit (step 1): it is found by itself.",
      "NEW SUPERSTAR from 2K16 or 2K17: those games don't tell which attire is for the entrance. Look at each in 3D "
      "(Attire to port), put the wrestling one in Attire to port and the other in Its entrance outfit (from its "
      "file). Seth Rollins: attire 1, entrance outfit attire 2.",
      "NEW SUPERSTAR from SvR: no entrance outfit yet; the base's is taken out (no one else's jacket).",
      "A game superstar: in NEW SUPERSTAR, with him as the base, make An attire of <him> (Finish), then pick His "
      "entrance outfit (attire N) or An entrance outfit (attire N): the look you made is worn for his entrances in "
      "attire N (a vest for CM Punk).",
      "SUPERSTARS, an attire open, His entrance outfit: another attire of his, one of another game, a file, or a 3D "
      "model (.fbx). EXPERIMENTAL for a 3D model (on an attire or as an entrance outfit): not tried in the game yet; "
      "look at it in 3D, then in the game, and remove the mod if it looks wrong."},
     {"Une tenue d'entrée n'est portée que pendant l'entrée ; ensuite le catcheur combat dans sa tenue (comme l'armure "
      "d'Animal dans WWE '12).",
      "NOUVEAU depuis WWE '13 ou 2K14 : cochez Avec sa tenue d'entrée (étape 1) : elle est trouvée toute seule.",
      "NOUVEAU depuis 2K16 ou 2K17 : ces jeux ne disent pas quelle tenue sert à l'entrée. Regardez chacune en 3D "
      "(Tenue à porter), mettez celle de combat dans Tenue à porter et l'autre dans Sa tenue d'entrée (de son "
      "fichier). Seth Rollins : tenue 1, tenue d'entrée tenue 2.",
      "NOUVEAU depuis SvR : pas encore de tenue d'entrée ; celle de la base est retirée (pas la veste d'un autre).",
      "Un catcheur du jeu : dans NOUVEAU, avec lui comme base, faites Une tenue de <lui> (Terminer), puis choisissez "
      "Sa tenue d'entrée (tenue N) ou Une tenue d'entrée (tenue N) : l'apparence faite lui sert pour ses entrées en "
      "tenue N (une veste pour CM Punk).",
      "CATCHEURS, une tenue ouverte, Sa tenue d'entrée : une autre de ses tenues, celle d'un autre jeu, un fichier, ou "
      "un modèle 3D (.fbx). EXPÉRIMENTAL pour un modèle 3D (sur une tenue ou comme tenue d'entrée) : pas encore essayé "
      "en jeu ; regardez-le en 3D, puis en jeu, et retirez le mod s'il s'affiche mal."}},
    {"Your mods: turn on, off, share",
     "Vos mods : activer, désactiver, partager",
     {"Every mod is a .svrmod file, saved where you chose: share that file.",
      "The launcher (MODS page) turns mods on and off and removes them; a .svrmod received is installed there.",
      "A mod someone sends you holds what they made from their own games: install only mods you trust.",
      "Close the game before making or installing a mod (its files are in use)."},
     {"Chaque mod est un fichier .svrmod, enregistré où vous l'avez choisi : c'est ce fichier qu'on partage.",
      "Le launcher (page MODS) active, désactive et supprime les mods ; un .svrmod reçu s'y installe.",
      "Un mod reçu contient ce que son auteur a fait depuis ses jeux : n'installez que des mods de confiance.",
      "Fermez le jeu avant de créer ou d'installer un mod (ses fichiers sont utilisés)."}},
    {"When something goes wrong",
     "Quand quelque chose ne va pas",
     {"Don't worry: your game files are never changed, so everything can be undone.",
      "First: CHECK MODS. It reads your installed mods and says what will go wrong in the game, with a button when it "
      "can fix it.",
      "The game crashes or shows a black screen with a mod: in the launcher (MODS page), untick the last mod you "
      "added and start again. Then make that mod again, or with other choices (step 4 of NEW SUPERSTAR has boxes to "
      "untick).",
      "A black screen at a match with an added superstar: check his mod in CHECK MODS; an old number kept for a mod "
      "you removed can be forgotten (Forget them).",
      "Your save: a copy is made before every change the mods make (Documents\\wwe12\\SaveBackups); the launcher's "
      "SAVES page keeps its own copies and puts one back.",
      "To ask for help (Discord or GitHub): say what you did, and join the game's log (logs folder beside the game, "
      "the newest wwe12_NNN.log). A screenshot helps a lot."},
     {"Pas d'inquiétude : les fichiers de votre jeu ne sont jamais modifiés, tout peut donc être défait.",
      "D'abord : VÉRIFIER. Il lit vos mods installés et dit ce qui ira mal dans le jeu, avec un bouton quand il peut le "
      "réparer.",
      "Le jeu plante ou reste sur un écran noir avec un mod : dans le launcher (page MODS), décochez le dernier mod "
      "ajouté et relancez. Puis refaites ce mod, ou avec d'autres choix (l'étape 4 de NOUVEAU a des cases à décocher).",
      "Un écran noir au match avec un catcheur ajouté : vérifiez son mod dans VÉRIFIER ; un ancien numéro gardé pour un "
      "mod retiré peut être oublié (Les oublier).",
      "Votre sauvegarde : une copie est faite avant chaque changement des mods (Documents\\wwe12\\SaveBackups) ; la "
      "page SAUVEGARDES du launcher garde ses propres copies et en remet une.",
      "Pour demander de l'aide (Discord ou GitHub) : dites ce que vous avez fait, et joignez le journal du jeu (dossier "
      "logs à côté du jeu, le wwe12_NNN.log le plus récent). Une capture d'écran aide beaucoup."}},
    {"The words of modding",
     "Les mots du modding",
     {"Mod: what you add to the game (a superstar, an arena, pictures...), kept apart from its files, on or off at will.",
      "Base: a WWE '12 superstar or arena that lends what the added one lacks (moves, sounds, places).",
      "Port: taking a superstar or an arena from another WWE game and making it WWE '12's.",
      "Disc image (.iso): a copy of a game's disc in one file, made from your own disc.",
      "Launcher: WWE12 Launcher.exe, the window that starts the game, with its MODS, TEXTURES and SAVES pages.",
      "Titantron / minitron: the big screen and the stage screen during an entrance.",
      "Texture: a picture the game puts on a 3D model (a face, an attire, a ring apron)."},
     {"Mod : ce que vous ajoutez au jeu (un catcheur, une arène, des images...), rangé à part de ses fichiers, activé "
      "ou non à volonté.",
      "Base : un catcheur ou une arène de WWE '12 qui prête ce qui manque à celui qu'on ajoute (prises, sons, places).",
      "Portage : prendre un catcheur ou une arène d'un autre jeu WWE et en faire celui de WWE '12.",
      "Image disque (.iso) : la copie du disque d'un jeu en un seul fichier, faite depuis votre propre disque.",
      "Launcher : WWE12 Launcher.exe, la fenêtre qui lance le jeu, avec ses pages MODS, TEXTURES et SAUVEGARDES.",
      "Titantron / minitron : le grand écran et l'écran de la scène pendant une entrée.",
      "Texture : une image que le jeu pose sur un modèle 3D (un visage, une tenue, un tablier de ring)."}},
    {"Not yet",
     "Pas encore",
     {"The moves WWE '12 hasn't (a ported superstar's own finishers): those slots keep their base's move. Adding them "
      "changed other moves for everyone, so it is off (wwe12_added_moves = true in wwe12.toml to try, at your own risk).",
      "New match types (I Quit, Special Referee...): they are made in the game itself, not by mods.",
      "Some props of SvR entrances: they come now (MVP's tunnel, Kennedy's microphone), but MVP's crates are black, his "
      "curtain doesn't move, SvR 2008's fireworks and flames don't come, and Kennedy's face doesn't move as he speaks.",
      "Adding a fifth attire to a superstar of the game: replacing one works (a WWE '13 port brings up to 4 of its own).",
      "Moving hair and cloth on imported models (they follow the head and body)."},
     {"Les prises que WWE '12 n'a pas (les finishers propres d'un catcheur porté) : ces cases gardent celle de la base. "
      "Les ajouter changeait d'autres prises pour tout le monde, c'est donc coupé (wwe12_added_moves = true dans "
      "wwe12.toml pour essayer, à vos risques).",
      "Les nouveaux types de match (I Quit, Special Referee...) : ils se font dans le jeu lui-même, pas par des mods.",
      "Certains accessoires des entrées SvR : ils viennent maintenant (le tunnel de MVP, le micro de Kennedy), mais les "
      "caisses de MVP sont noires, son rideau ne bouge pas, les feux d'artifice et flammes de SvR 2008 ne viennent pas, et "
      "le visage de Kennedy ne bouge pas quand il parle.",
      "Ajouter une 5e tenue à un catcheur du jeu : en remplacer une marche (un catcheur porté de WWE '13 garde jusqu'à 4 "
      "tenues à lui).",
      "Les cheveux et vêtements qui bougent sur les modèles importés (ils suivent la tête et le corps)."}},
};

// Letters compared without case or accents (é = e), for the search box.
std::string HelpKey(const char *s) {
  std::string out;
  for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s); *p; ++p) {
    if (p[0] == 0xC3 && p[1]) {  // (UTF-8 Latin-1 letters: their plain letter)
      static const char kPlain[] = "aaaaaaaceeeeiiiidnooooo/ouuuuyty";
      out += kPlain[(p[1] - 0x80) & 0x1F];  // (upper and lower case alike)
      ++p;
    } else {
      out += char(tolower(*p));
    }
  }
  return out;
}

void PageAbout() {
  Title(g_fr ? "AIDE" : "HELP");
  // First what can't go wrong: modding for the first time is less scary so.
  ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.16f, 0.30f, 0.20f, 0.55f));
  ImGui::BeginChild("##reassure", ImVec2(0, 0), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
  ImGui::TextColored(ImVec4(0.6f, 1.0f, 0.65f, 1.0f), "%s",
                     g_fr ? "Pas de panique : vous ne pouvez rien casser." : "No worries: you can't break anything.");
  const char *calm_fr[] = {
      "Le Mod Maker ne modifie jamais les fichiers de votre jeu : chaque mod est rangé à part.",
      "Un mod s'éteint d'un clic dans le launcher (page MODS) : le jeu redevient comme avant.",
      "Votre sauvegarde est copiée avant chaque changement des mods.",
      "Chaque assistant vous guide étape par étape et propose des choix qui marchent : en cas de doute, gardez-les."};
  const char *calm_en[] = {
      "The Mod Maker never changes your game's files: every mod is kept apart.",
      "One click in the launcher (MODS page) turns a mod off: the game is as before.",
      "Your save is copied before every change the mods make.",
      "Each assistant guides you step by step and proposes choices that work: when in doubt, keep them."};
  for (const char *t : g_fr ? calm_fr : calm_en) {
    ImGui::Bullet();
    ImGui::TextWrapped("%s", t);
  }
  ImGui::EndChild();
  ImGui::PopStyleColor();
  ImGui::Dummy(ImVec2(0, 6));
  static char find[64] = {};
  ImGui::SetNextItemWidth(320);
  ImGui::InputTextWithHint("##help_find", g_fr ? "Rechercher dans l'aide (ex. : musique, arène, écran noir)"
                                               : "Search the help (e.g. music, arena, black screen)",
                           find, sizeof(find));
  const std::string want = HelpKey(find);
  ImGui::Dummy(ImVec2(0, 4));
  int shown = 0;
  for (const auto &g : kGuides) {
    const char *const *steps = g_fr ? g.steps_fr : g.steps_en;
    if (!want.empty()) {  // (only the guides with the words: opened)
      bool has = HelpKey(g_fr ? g.title_fr : g.title_en).find(want) != std::string::npos;
      for (int i = 0; i < 9 && !has; ++i)
        has = steps[i] && HelpKey(steps[i]).find(want) != std::string::npos;
      if (!has)
        continue;
      ImGui::SetNextItemOpen(true);
    }
    ++shown;
    if (!ImGui::CollapsingHeader(g_fr ? g.title_fr : g.title_en, &g == kGuides ? ImGuiTreeNodeFlags_DefaultOpen : 0))
      continue;
    ImGui::Indent(12);
    for (int i = 0; i < 9; ++i)
      if (const char *t = steps[i]) {
        ImGui::Bullet();
        ImGui::TextWrapped("%s", t);
      }
    ImGui::Unindent(12);
    ImGui::Dummy(ImVec2(0, 4));
  }
  if (!shown)
    ImGui::TextDisabled("%s", g_fr ? "Rien trouvé : essayez un autre mot." : "Nothing found: try another word.");
  ImGui::Dummy(ImVec2(0, 10));
  ImGui::SeparatorText(g_fr ? "À propos" : "About");
  ImGui::TextWrapped("%s", g_fr ? "Mod Maker de WWE '12 PC, portage natif non officiel fait par des fans.\n\n"
                                  "Basé sur le Mod Maker du portage SmackDown vs. Raw 2011 de Kaiko, avec sa permission : "
                                  "format .svrmod, fabricant de vidéos d'entrée et encodeur Bink, lecteurs d'archives "
                                  ".pac (svrfmt), packs de textures ; ses outils d'entrées et de prises des autres jeux (banques YMBs, prises "
                                  "de SvR 2010). Entrées de SvR d'après "
                                  "SVR11_to_WWE12_Tool de LA Max (Monday Night Max). Lecteur Bink porté de FFmpeg "
                                  "(LGPL 2.1 ou plus "
                                  "récent). Logiciel libre sous licence GPL-3.0. Aucune donnée du jeu n'est fournie : "
                                  "le Mod Maker lit vos propres fichiers.\n\nSans lien avec WWE, THQ ou Yuke's."
                                : "WWE '12 PC Mod Maker, for the unofficial native port made by fans.\n\n"
                                  "Based on the Mod Maker of Kaiko's SmackDown vs. Raw 2011 port, with his permission: "
                                  "the .svrmod format, the entrance movie maker and Bink encoder, the .pac readers "
                                  "(svrfmt), texture packs; his other games' entrance and move tools (YMBs banks, SvR 2010 moves). SvR "
                                  "entrances after LA Max's "
                                  "(Monday Night Max) SVR11_to_WWE12_Tool. Bink reader ported from FFmpeg (LGPL 2.1 or "
                                  "later). Free "
                                  "software under the GPL-3.0 licence. No game data is included: the Mod Maker reads "
                                  "your own files.\n\nNot affiliated with WWE, THQ or Yuke's.");
  ImGui::Dummy(ImVec2(0, 8));
  if (ImGui::Button(g_fr ? "Page du projet sur GitHub" : "Project page on GitHub"))
    ShellExecuteW(nullptr, L"open", L"https://github.com/iMrBurn/wwe12-pc", nullptr, nullptr, SW_SHOWNORMAL);
  ImGui::SameLine();
  if (ImGui::Button(g_fr ? "Mod Maker de Kaiko (SvR 2011)" : "Kaiko's Mod Maker (SvR 2011)"))
    ShellExecuteW(nullptr, L"open", L"https://github.com/KaikoClanworth1/wwe-svr2011-pc", nullptr, nullptr,
                  SW_SHOWNORMAL);
  ImGui::Dummy(ImVec2(0, 8));
  ImGui::TextDisabled("Version %s", WWE12_VERSION);
}

void DrawUi() {
  const ImGuiViewport *vp = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(vp->Pos);
  ImGui::SetNextWindowSize(vp->Size);
  ImGui::Begin("modmaker", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
                   ImGuiWindowFlags_NoSavedSettings);
  ImDrawList *dl = ImGui::GetWindowDrawList();
  const ImVec2 o = vp->Pos;
  const float W = vp->Size.x, H = vp->Size.y;
  constexpr float kSide = 260;
  dl->AddRectFilled(o, ImVec2(o.x + kSide, o.y + H), IM_COL32(8, 8, 9, 255));
  Stroke(dl, ImVec2(o.x - 30, o.y + H - 34), kSide + 40, 12, kRed, 30);
  Stroke(dl, ImVec2(o.x - 30, o.y + H - 16), kSide - 40, 5, kGold, 30);
  dl->AddRectFilledMultiColor(ImVec2(o.x + kSide, o.y), ImVec2(o.x + W, o.y + H), IM_COL32(26, 22, 14, 255),
                              IM_COL32(14, 14, 16, 255), IM_COL32(14, 14, 16, 255), IM_COL32(14, 14, 16, 255));
  if (g_orton) {  // the title screen's Orton, faint, against the right edge, as tall as the window
    const float oh = H, ow = oh * float(g_orton_w) / float(g_orton_h);
    const float x = std::max(o.x + kSide, o.x + W - ow);
    dl->AddImage(ImTextureRef(ImTextureID(reinterpret_cast<intptr_t>(g_orton.Get()))), ImVec2(x, o.y),
                 ImVec2(x + ow, o.y + oh), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 46));
  }

  // The rail, grouped under small headers as Kaiko's SvR 2011 Mod Maker (2026-11-03); the drawing order only: the
  // Page numbers stay (WWE12_MM_PAGE). A header (page -1, its English and French names), then its pages.
  struct RailItem {
    int page;  // -1: a header
    const char *en, *fr;
  };
  static constexpr RailItem kRail[] = {
      {kHome, nullptr, nullptr},
      {-1, "CREATE", "CRÉER"},           {kNewStar, nullptr, nullptr},     {kMoves, nullptr, nullptr},
      {kArenas, nullptr, nullptr},       {kStars, nullptr, nullptr},       {kVideos, nullptr, nullptr},
      {kMedia, nullptr, nullptr},        {kSigns, nullptr, nullptr},       {kBackgrounds, nullptr, nullptr},
      {kMenuPics, nullptr, nullptr},     {kObjects, nullptr, nullptr},     {kScenes, nullptr, nullptr},
      {kStaff, nullptr, nullptr},
      {-1, "PORTING", "PORTAGE"},        {kDiscs, nullptr, nullptr},
      {-1, "SAVES", "SAUVEGARDES"},      {kCaw, nullptr, nullptr},         {kLogos, nullptr, nullptr},
      {-1, "LOOK", "REGARDER"},          {kLook, nullptr, nullptr},        {kFiles, nullptr, nullptr},
      {kTextures, nullptr, nullptr},
      {-1, "MODS", "MODS"},              {kDoctor, nullptr, nullptr},
      {-1, "HELP", "AIDE"},              {kAbout, nullptr, nullptr}};
  int headers = 0;
  for (const auto &r : kRail)
    headers += r.page < 0;
  // The rail fits the window's height (21 pages, 6 headers): the buttons get lower first (40 down to 30), then the logo
  // smaller, then the buttons again (down to 20); a 1080p screen was too short for all of them (HELP cut off,
  // 2026-10-26). Buttons closer together than the page's items.
  constexpr int kPages = kStaff + 1;
  constexpr float kHeaderH = 20;
  const float gap = 5, title_h = 42, room = H - 18 - title_h - 48 - headers * kHeaderH;
  const float logo_full = g_logo ? (kSide - 60) * float(g_logo_h) / float(g_logo_w) : 0;
  float bh = std::clamp((room - logo_full) / kPages - gap, 30.0f, 40.0f);
  float logo_h = std::clamp(room - kPages * (bh + gap), 0.0f, logo_full);
  if (logo_h < 70) {  // (a logo that small is no use: none, and the buttons share its room)
    logo_h = 0;
    bh = std::clamp(room / kPages - gap, 20.0f, 40.0f);
  }
  ImGui::SetCursorPos(ImVec2(20, 18));
  if (g_logo && logo_h > 0) {
    const float lw = logo_h * float(g_logo_w) / float(g_logo_h);
    ImGui::SetCursorPosX(20 + (kSide - 60 - lw) / 2);
    ImGui::Image(ImTextureRef(ImTextureID(reinterpret_cast<intptr_t>(g_logo.Get()))), ImVec2(lw, logo_h));
  }
  ImGui::SetCursorPosX(20);
  ImGui::PushFont(g_font_title, 30.0f);
  ImGui::TextColored(ImVec4(0.94f, 0.75f, 0.24f, 1.0f), "MOD MAKER");
  ImGui::PopFont();
  ImGui::Dummy(ImVec2(0, 8));
  const char *names_en[] = {"HOME",       "VIDEOS",     "TEXTURES",     "ARENAS", "SUPERSTARS",
                            "NEW SUPERSTAR", "MOVES & ENTRANCES", "CAW", "BELTS & WEAPONS", "MEDIA", "SIGNS", "BACKGROUNDS", "UNIVERSE LOGOS", "LOOK", "GAME FILES", "MY GAME DISCS", "CHECK MODS", "HELP", "LOGOS", "STORY SCENES", "ARENA STAFF"};
  const char *names_fr[] = {"ACCUEIL", "VIDÉOS",   "TEXTURES",   "ARÈNES",  "CATCHEURS",
                            "NOUVEAU", "PRISES & ENTRÉES", "CAW", "CEINTURES", "MÉDIA", "PANCARTES", "FONDS", "LOGOS UNIVERS", "REGARDER", "FICHIERS", "MES DISQUES", "VÉRIFIER", "AIDE", "LOGOS", "SCÈNES", "ARBITRES"};
  static_assert(sizeof(names_en) / sizeof(*names_en) == kPages && sizeof(names_fr) / sizeof(*names_fr) == kPages);
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, gap));
  for (const auto &r : kRail) {
    ImGui::SetCursorPosX(16);
    if (r.page < 0) {  // (a small grey header, its line below)
      const ImVec2 p = ImGui::GetCursorScreenPos();
      ImGui::PushFont(g_font_body, 13.0f);
      dl->AddText(ImVec2(p.x + 4, p.y + kHeaderH - gap - 15), IM_COL32(130, 130, 136, 255), g_fr ? r.fr : r.en);
      ImGui::PopFont();
      ImGui::Dummy(ImVec2(kSide - 32, kHeaderH - gap));
      continue;
    }
    const int i = r.page;
    const bool sel = g_page == i;
    if (BigButton(g_fr ? names_fr[i] : names_en[i], ImVec2(kSide - 32, bh), sel ? kGold : IM_COL32(28, 28, 32, 255),
                  sel ? IM_COL32(20, 20, 20, 255) : IM_COL32(235, 235, 235, 255)))
      g_page = Page(i);
  }
  ImGui::PopStyleVar();

  ImGui::SetCursorPos(ImVec2(kSide + 36, 26));
  ImGui::BeginChild("page", ImVec2(W - kSide - 60, H - 50));
  switch (g_page) {
  case kHome: PageHome(); break;
  case kVideos: PageVideos(); break;
  case kTextures: PageTextures(); break;
  case kArenas: PageArenas(); break;
  case kStars: PageStars(); break;
  case kNewStar: PageNewStar(); break;
  case kMoves: PageMoves(); break;
  case kMedia:
    Title(g_fr ? "MÉDIA" : "MEDIA");
    g_media.Draw(g_fr, g_device.Get(), g_disc, g_mods);
    break;
  case kSigns:
    Title(g_fr ? "PANCARTES" : "CROWD SIGNS");
    g_signs.Draw(g_fr, g_device.Get(), g_disc, g_mods);
    break;
  case kCaw:
    Title("CAW");
    g_caw.Draw(g_fr, g_device.Get(), UserRoot());
    break;
  case kLogos:
    Title("LOGOS");
    g_logos.Draw(g_fr, g_device.Get(), UserRoot());
    break;
  case kObjects:
    Title(g_fr ? "CEINTURES ET ARMES" : "BELTS & WEAPONS");
    g_objects.Draw(g_fr, g_device.Get(), g_disc, g_mods);
    if (g_objects.want_discs_) {  // ("Add its disc": MY GAME DISCS)
      g_objects.want_discs_ = false;
      g_page = kDiscs;
    }
    break;
  case kScenes:
    Title(g_fr ? "SCÈNES D'HISTOIRE" : "STORY SCENES");
    g_scenes.Draw(g_fr, g_device.Get(), g_disc, g_mods);
    if (g_scenes.want_discs_) {
      g_scenes.want_discs_ = false;
      g_page = kDiscs;
    }
    break;
  case kStaff:
    Title(g_fr ? "ARBITRE ET ANNONCEUR D'ARÈNE" : "ARENA STAFF");
    g_staff_page.Draw(g_fr, g_disc, g_mods);
    break;
  case kBackgrounds:
    Title(g_fr ? "FONDS DU MENU" : "MENU BACKGROUNDS");
    g_backgrounds.Draw(g_fr, g_device.Get(), g_mods);
    break;
  case kMenuPics:
    Title(g_fr ? "LOGOS DE L'UNIVERS" : "UNIVERSE LOGOS");
    g_menupics.Draw(g_fr, g_device.Get(), g_disc, g_mods);
    break;
  case kLook:
    Title(g_fr ? "REGARDER" : "LOOK");
    g_look.Draw(g_fr, g_device.Get(), g_disc, ExeDir() / "mods", g_mods);
    break;
  case kFiles: PageFiles(); break;
  case kDiscs:
    Title(g_fr ? "MES DISQUES DE JEU" : "MY GAME DISCS");
    g_discs.Draw(g_fr);
    ImGui::Dummy(ImVec2(0, 12));
    bink2::DrawSetting(g_fr);
    break;
  case kDoctor:
    Title(g_fr ? "VÉRIFIER LES MODS" : "CHECK MODS");
    g_share.Draw(g_fr, g_disc, UserRoot());
    ImGui::Separator();
    g_doctor.Draw(g_fr, g_disc, g_mods, ExeDir() / "mods", UserRoot());
    break;
  case kAbout: PageAbout(); break;
  }
  ImGui::EndChild();
  ImGui::End();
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
    mm->ptMinTrackSize = {1000, 640};
    return 0;
  }
  case WM_DROPFILES: {  // (a picture dropped on the window: file_drop.h, the page under it takes it)
    HDROP drop = reinterpret_cast<HDROP>(wp);
    wchar_t file[MAX_PATH * 4] = {};
    POINT at{};
    if (DragQueryFileW(drop, 0, file, UINT(std::size(file))) && DragQueryPoint(drop, &at)) {
      file_drop::Last().file = file;
      file_drop::Last().x = float(at.x);
      file_drop::Last().y = float(at.y);
    }
    DragFinish(drop);
    SetForegroundWindow(hwnd);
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
  g_toml.Load(ExeDir() / "wwe12.toml");
  g_fr = g_toml.GetInt("user_language", 1) == 4;
  g_disc.Open(ExeDir());
  g_mods.Init(ExeDir() / "mods");
  // Without a window, for the launcher's traffic light on PLAY: --check-mods <result file> [--lang fr]. The mod doctor
  // runs and writes "mods<TAB>n" then one "level<TAB>mod<TAB>text" line per problem, then the program ends.
  {
    int argc = 0;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    fs::path result;
    bool fr = false, open_doctor = false;
    for (int i = 1; argv && i < argc; ++i) {
      const std::wstring a = argv[i];
      if (a == L"--check-mods" && i + 1 < argc)
        result = argv[++i];
      else if (a == L"--lang" && i + 1 < argc)
        fr = std::wstring(argv[++i]) == L"fr";
      else if (a == L"--page=check")
        open_doctor = true;
    }
    if (argv)
      LocalFree(argv);
    if (!result.empty()) {
      mod_doctor::Page doctor;
      doctor.Check(fr, g_disc, ExeDir() / "mods", UserRoot());
      std::ofstream out(result, std::ios::binary | std::ios::trunc);
      out << "mods\t" << doctor.Read() << "\n";
      for (const mod_doctor::Problem &p : doctor.Problems()) {
        std::string t = p.text, m = p.mod;
        for (std::string *s : {&t, &m})
          for (char &c : *s)
            if (c == '\t' || c == '\n' || c == '\r')
              c = ' ';
        out << p.level << "\t" << m << "\t" << t << "\n";
      }
      out << "end\n";
      return out ? 0 : 1;
    }
    if (open_doctor)
      g_page = kDoctor;
  }
  g_discs.Load(ExeDir() / "modmaker_discs.txt");
  // (each other game opened from My game discs gets its DLC over its disc)
  disc::GameDisc::on_open = [](disc::GameDisc &g, const fs::path &p) { g_discs.Attach(g, p); };
  g_arenas.discs_ = &g_discs;
  g_videos.discs_ = &g_discs;
  g_new_star.discs_ = &g_discs;
  g_moves_page.discs_ = &g_discs;
  g_objects.discs_ = &g_discs;
  g_scenes.discs_ = &g_discs;
  g_stars.discs_ = &g_discs;
  g_stars.user_root_ = UserRoot();
  g_new_star.user_root_ = UserRoot();
  g_media.user_root_ = UserRoot();
  g_moves_page.user_root_ = UserRoot();
  // (test aid: WWE12_MM_PAGE=<page number> opens on that page)
  if (const char *pg = getenv("WWE12_MM_PAGE"))
    g_page = Page(std::clamp(atoi(pg), 0, int(kLogos)));

  WNDCLASSEXW wc{sizeof(wc)};
  wc.style = CS_CLASSDC;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = inst;
  wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
  wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512) /* IDC_ARROW */);
  wc.lpszClassName = L"WWE12ModMaker";
  RegisterClassExW(&wc);
  const float dpi = ImGui_ImplWin32_GetDpiScaleForMonitor(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY));
  const int w = int(1240 * dpi), h = int(820 * dpi);
  HWND hwnd = CreateWindowW(wc.lpszClassName, L"WWE '12 Mod Maker", WS_OVERLAPPEDWINDOW,
                            (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h,
                            nullptr, nullptr, inst, nullptr);
  if (!CreateDevice(hwnd)) {
    MessageBoxW(hwnd, L"Direct3D 11 is not available.", L"WWE '12 Mod Maker", MB_ICONERROR);
    return 1;
  }
  DragAcceptFiles(hwnd, TRUE);
  ShowWindow(hwnd, SW_SHOWMAXIMIZED);  // (the whole screen at once, as the user asked, 2026-11-03)
  UpdateWindow(hwnd);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;
  SetupStyle();
  ImGui::GetStyle().ScaleAllSizes(dpi);
  ImGui::GetStyle().FontScaleDpi = dpi;
  LoadFonts();
  ImGui_ImplWin32_Init(hwnd);
  ImGui_ImplDX11_Init(g_device.Get(), g_context.Get());
  g_logo = LoadLogo(g_logo_w, g_logo_h);
  g_orton = LoadTitleOrton(g_disc, g_orton_w, g_orton_h);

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
    ImGui::NewFrame();
    ImGui::PushFont(g_font_body, 0.0f);
    DrawUi();
    file_drop::Forget();  // (a drop no page took)
    ImGui::PopFont();
    ImGui::Render();
    const float clear[4] = {0.05f, 0.05f, 0.06f, 1.0f};
    g_context->OMSetRenderTargets(1, g_rtv.GetAddressOf(), nullptr);
    g_context->ClearRenderTargetView(g_rtv.Get(), clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    g_swapchain->Present(1, 0);
  }

  ImGui_ImplDX11_Shutdown();
  ImGui_ImplWin32_Shutdown();
  ImGui::DestroyContext();
  DestroyWindow(hwnd);
  CoUninitialize();
  return 0;
}
