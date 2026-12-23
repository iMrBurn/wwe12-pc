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
#include "show_page.h"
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

enum Page { kHome, kVideos, kTextures, kArenas, kStars, kNewStar, kMoves, kCaw, kObjects, kMedia, kSigns, kBackgrounds, kMenuPics, kLook, kFiles, kDiscs, kDoctor, kAbout, kLogos, kScenes, kStaff, kShows };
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
show_page::Page g_shows;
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
constexpr int kGuideSteps = 12;  // (at most)
struct Guide {
  const char *title_en, *title_fr;
  const char *steps_en[kGuideSteps], *steps_fr[kGuideSteps];
};
const Guide kGuides[] = {
    {"Your first mod in 5 minutes",
     "Votre premier mod en 5 minutes",
     {"Close the game first (the Mod Maker writes files it uses).",
      "Do you own another WWE game? Add it in MY GAME DISCS. No other game? You can still change pictures, videos, "
      "attires, moves and arenas with WWE '12's own content.",
      "Go to NEW SUPERSTAR and pick a superstar of that game. Keep the proposed choices and click \"Next\" until the "
      "last step.",
      "Click \"Make the mod and install it...\": the mod is saved where you want, then installed. Nothing else to do.",
      "Start the game: your superstar is on the superstar select screen, in the extra superstars' tile.",
      "Not happy with it? In the launcher, MODS page, untick it: the game is as before."},
     {"Fermez d'abord le jeu (le Mod Maker écrit des fichiers qu'il utilise).",
      "Vous avez un autre jeu WWE ? Ajoutez-le dans MES DISQUES. Pas d'autre jeu ? Vous pouvez quand même changer "
      "images, vidéos, tenues, prises et arènes avec ce qu'il y a dans WWE '12.",
      "Allez dans NOUVEAU et choisissez un catcheur de ce jeu. Gardez les choix proposés et cliquez sur « Suivant » "
      "jusqu'à la dernière étape.",
      "Cliquez sur « Créer le mod et l'installer... » : le mod est enregistré où vous voulez, puis installé. Rien "
      "d'autre à faire.",
      "Lancez le jeu : votre catcheur est sur l'écran de choix, dans la case des catcheurs en plus.",
      "Pas content ? Dans le launcher, page MODS, décochez-le : le jeu redevient comme avant."}},
    {"Which page for what?",
     "Quelle page pour quoi faire ?",
     {"CREATE. Someone new: NEW SUPERSTAR. A game superstar's moves or entrance: MOVES & ENTRANCES. His attires: "
      "SUPERSTARS. His portrait and song: MEDIA. His titantron: VIDEOS.",
      "CREATE, the rest: ARENAS, SIGNS (the crowd's), BACKGROUNDS (main menu), UNIVERSE LOGOS, BELTS & WEAPONS, "
      "STORY SCENES (Create a Story), ARENA STAFF (referees and ring announcers), and UNIVERSE SHOWS (being tested).",
      "PORTING. MY GAME DISCS: your other WWE games, added once for every page.",
      "SAVES. CAW: your created superstars. LOGOS: the Paint Tool's logos.",
      "LOOK. LOOK: the game's pictures, your mods in 3D and the animations. GAME FILES and TEXTURES: for those who "
      "want to go further.",
      "MODS. CHECK MODS: finds what's wrong with your mods, and gets one ready to share.",
      "On any button that takes a picture, you can also drop the picture's file from Windows."},
     {"CRÉER. Quelqu'un de nouveau : NOUVEAU. Les prises ou l'entrée d'un catcheur du jeu : PRISES & ENTRÉES. Ses "
      "tenues : CATCHEURS. Son portrait et sa musique : MÉDIA. Son titantron : VIDÉOS.",
      "CRÉER, le reste : ARÈNES, PANCARTES (celles du public), FONDS (menu principal), LOGOS UNIVERS, CEINTURES, "
      "SCÈNES (Créer une histoire), ARBITRES (et annonceurs de ring), et SHOWS (à l'essai).",
      "PORTAGE. MES DISQUES : vos autres jeux WWE, ajoutés une fois pour toutes les pages.",
      "SAUVEGARDES. CAW : vos catcheurs créés. LOGOS : les logos du Paint Tool.",
      "REGARDER. REGARDER : les images du jeu, vos mods en 3D et les animations. FICHIERS et TEXTURES : pour aller "
      "plus loin.",
      "MODS. VÉRIFIER : trouve ce qui ne va pas dans vos mods, et en prépare un pour le partager.",
      "Sur tout bouton qui prend une image, vous pouvez aussi déposer le fichier de l'image depuis Windows."}},
    {"Add your other games",
     "Ajouter vos autres jeux",
     {"MY GAME DISCS: \"Add an ISO...\" for a disc image, \"Add a game folder...\" for an extracted game, or \"Find my "
      "discs in a folder...\" to find them all at once.",
      "Xbox 360: SmackDown vs. Raw 2007 to 2011, Legends of WrestleMania, WWE '13, WWE 2K14 to 2K17. WWE All Stars "
      "gives its entrance videos only (\"Jumbotrons...\").",
      "PlayStation 2: Just Bring It, Shut Your Mouth, Here Comes the Pain, and SmackDown vs. Raw (the first one) to "
      "SmackDown vs. Raw 2011.",
      "The table says what each game can give: arenas, superstars, entrances.",
      "The Mod Maker reads your files where they are: nothing is copied, nothing is sent anywhere. If you move a file, "
      "click \"Change...\" on its line.",
      "Use only discs you own. What is made from a PS2 disc is for you alone: the Mod Maker won't share it.",
      "The entrance videos of WWE 2K15 to 2K17 need RAD Video Tools, a free program: MY GAME DISCS says whether it is "
      "found."},
     {"MES DISQUES : « Ajouter un ISO... » pour une image disque, « Ajouter un dossier de jeu... » pour un jeu "
      "extrait, ou « Chercher mes disques dans un dossier... » pour les trouver tous d'un coup.",
      "Xbox 360 : SmackDown vs. Raw 2007 à 2011, Legends of WrestleMania, WWE '13, WWE 2K14 à 2K17. WWE All Stars ne "
      "donne que ses vidéos d'entrée (« Jumbotrons... »).",
      "PlayStation 2 : Just Bring It, Shut Your Mouth, Here Comes the Pain, et de SmackDown vs. Raw (le premier) à "
      "SmackDown vs. Raw 2011.",
      "Le tableau dit ce que chaque jeu peut donner : arènes, catcheurs, entrées.",
      "Le Mod Maker lit vos fichiers là où ils sont : rien n'est copié, rien n'est envoyé nulle part. Si vous déplacez "
      "un fichier, cliquez sur « Changer... » sur sa ligne.",
      "Servez-vous seulement de disques que vous possédez. Ce qui est fait depuis un disque PS2 est pour vous seul : "
      "le Mod Maker ne le partage pas.",
      "Les vidéos d'entrée de WWE 2K15 à 2K17 demandent RAD Video Tools, un programme gratuit : MES DISQUES dit s'il "
      "est trouvé."}},
    {"A new superstar",
     "Un nouveau catcheur",
     {"NEW SUPERSTAR adds someone to the game, next to the others. Six steps; \"Save the project...\" keeps your work "
      "to finish it later.",
      "1. The look: a superstar of your other games, PS2 included, a file, a 3D model (.fbx: Mixamo, VRChat, "
      "Blender...), or the base's. The portrait too: his game's, a picture of yours, or the base's.",
      "2. The base: a WWE '12 superstar who lends what the new one lacks. This step also shows what comes from his own "
      "game: entrance, victory scene, music, moves. Untick what you don't want.",
      "3. The name, and if you like his attributes, size, abilities, gender and brand.",
      "4. The entrance video: the base's, his own when his game has it, or one of yours. Also the ribbon around the "
      "arena and the stage wall.",
      "5. Look at him in 3D. 6. Choose \"A new superstar\" or an attire of his base, then \"Make the mod and install "
      "it...\".",
      "With several attires (4 at most), each one can have its own entrance, music and video: they are chosen at steps "
      "2 and 4.",
      "In the game: superstar select screen, the extra superstars' tile. They can be used in Universe mode and in "
      "Create a Story too.",
      "You can add up to 190 superstars. Before you remove one's mod, stop using him in Universe mode and in your "
      "stories."},
     {"NOUVEAU ajoute quelqu'un au jeu, à côté des autres. Six étapes ; « Enregistrer le projet... » garde votre "
      "travail pour le finir plus tard.",
      "1. L'apparence : un catcheur de vos autres jeux, PS2 compris, un fichier, un modèle 3D (.fbx : Mixamo, VRChat, "
      "Blender...), ou celle de la base. Le portrait aussi : celui de son jeu, une image à vous, ou celui de la base.",
      "2. La base : un catcheur de WWE '12 qui prête ce qui manque au nouveau. Cette étape montre aussi ce qui vient "
      "de son jeu : entrée, scène de victoire, musique, prises. Décochez ce que vous ne voulez pas.",
      "3. Le nom, et si vous voulez ses attributs, sa taille, ses capacités, son genre et sa marque.",
      "4. La vidéo d'entrée : celle de la base, la sienne quand son jeu l'a, ou une à vous. Aussi le ruban autour de "
      "l'arène et le mur de la scène.",
      "5. Regardez-le en 3D. 6. Choisissez « Un nouveau catcheur » ou une tenue de sa base, puis « Créer le mod et "
      "l'installer... ».",
      "Avec plusieurs tenues (4 au plus), chacune peut avoir son entrée, sa musique et sa vidéo : elles se choisissent "
      "aux étapes 2 et 4.",
      "Dans le jeu : écran de choix des catcheurs, la case des catcheurs en plus. Ils servent aussi dans le mode "
      "Univers et dans Créer une histoire.",
      "Vous pouvez ajouter jusqu'à 190 catcheurs. Avant de retirer le mod de l'un d'eux, ne l'utilisez plus dans "
      "l'Univers ni dans vos histoires."}},
    {"Moves and entrance of a game superstar",
     "Prises et entrée d'un catcheur du jeu",
     {"MOVES & ENTRANCES changes a superstar who is already in the game. Pick him, then use the tabs.",
      "\"Moves\" and \"Taunts\": slot by slot. \"Change...\" shows the game's moves that fit that slot; \"Play\" shows "
      "one on him in 3D.",
      "\"Entrance\": another game superstar's entrance, with its music and its video.",
      "\"From another game\": the moves, entrance, victory scene and theme of a superstar of your other games, in 5 "
      "steps. What his game hasn't is greyed out, with why.",
      "A move WWE '12 hasn't isn't brought: his own stays in that slot. Legends of WrestleMania and the PS2 discs give "
      "no moves.",
      "\"Watch the entrance\" shows the whole entrance in 3D before you add it.",
      "Turn the mod off in the launcher and he gets his own back. While it is on, his moves changed in the game go "
      "back to the mod's at each start.",
      "Two mods for the same superstar: only the last one counts. CHECK MODS tells you."},
     {"PRISES & ENTRÉES change un catcheur déjà dans le jeu. Choisissez-le, puis servez-vous des onglets.",
      "« Prises » et « Provocations » : case par case. « Changer... » montre les prises du jeu qui vont dans cette "
      "case ; « Jouer » en montre une sur lui en 3D.",
      "« Entrée » : l'entrée d'un autre catcheur du jeu, avec sa musique et sa vidéo.",
      "« Depuis un autre jeu » : les prises, l'entrée, la scène de victoire et la musique d'un catcheur de vos autres "
      "jeux, en 5 étapes. Ce que son jeu n'a pas est grisé, avec pourquoi.",
      "Une prise que WWE '12 n'a pas n'est pas reprise : la sienne reste dans cette case. Legends of WrestleMania et "
      "les disques PS2 ne donnent pas de prises.",
      "« Regarder l'entrée » montre toute l'entrée en 3D avant de l'ajouter.",
      "Coupez le mod dans le launcher et il retrouve les siennes. Tant qu'il est actif, ses prises changées dans le "
      "jeu reviennent à celles du mod à chaque lancement.",
      "Deux mods pour le même catcheur : seul le dernier compte. VÉRIFIER vous le dit."}},
    {"Add an entrance to Create an Entrance",
     "Ajouter une entrée à Créer une entrée",
     {"MOVES & ENTRANCES, tab \"Add an entrance\": an entrance of your other games, for any superstar, without "
      "changing anyone.",
      "Pick the game, then the entrance (search a name; \"champ\" finds those with a belt), look at it with \"Watch "
      "the entrance\", name it, then \"Make the mod\".",
      "PS2 discs give entrances too, except SmackDown vs. Raw 2011's PS2 disc.",
      "In the game: CREATIONS, Create an Entrance, under the name you gave it. It can be a superstar's entrance or his "
      "champion's.",
      "Those marked [TAG TEAM] or [TRIO] in the list are for teams of two or three, and go in the game's team "
      "entrances.",
      "An entrance brings neither song nor video: choose them in Create an Entrance."},
     {"PRISES & ENTRÉES, onglet « Ajouter une entrée » : une entrée de vos autres jeux, pour n'importe quel catcheur, "
      "sans changer personne.",
      "Choisissez le jeu, puis l'entrée (cherchez un nom ; « champ » trouve celles avec une ceinture), regardez-la "
      "avec « Regarder l'entrée », donnez-lui un nom, puis « Créer le mod ».",
      "Les disques PS2 donnent aussi des entrées, sauf celui de SmackDown vs. Raw 2011.",
      "Dans le jeu : CREATIONS, Create an Entrance, sous le nom donné. Elle peut être l'entrée d'un catcheur ou son "
      "entrée de champion.",
      "Celles marquées [TAG TEAM] ou [TRIO] dans la liste sont pour des équipes de deux ou trois, et vont dans les "
      "entrées d'équipe du jeu.",
      "Une entrée n'apporte ni musique ni vidéo : choisissez-les dans Create an Entrance."}},
    {"Attires of a game superstar",
     "Les tenues d'un catcheur du jeu",
     {"SUPERSTARS: pick a superstar and one of his attires, then change its pictures (skin, clothes, tattoos...) and "
      "see him in 3D.",
      "To edit a picture: \"Export as PNG...\", change it in your drawing program, then \"Replace...\".",
      "\"Materials (shine, tint)\": the shine and colour of the skin and of each part. Tick several to change them "
      "together.",
      "\"Port an attire from another game (SvR, WWE '13, 2K)\": puts an attire of your other games on him.",
      "The mod replaces the attire, or adds one if he has fewer than 4. An added attire can have its name and its "
      "picture for the select screen.",
      "A mod holds only its attire: several mods for the same superstar go together, one per attire.",
      "Putting a 3D model (.fbx) on an attire is experimental: look at it in 3D, then in the game, and remove the mod "
      "if it looks wrong."},
     {"CATCHEURS : choisissez un catcheur et une de ses tenues, puis changez ses images (peau, vêtements, "
      "tatouages...) et regardez-le en 3D.",
      "Pour retoucher une image : « Exporter en PNG... », modifiez-la dans votre logiciel de dessin, puis « "
      "Remplacer... ».",
      "« Matières (brillance, teinte) » : la brillance et la couleur de la peau et de chaque partie. Cochez-en "
      "plusieurs pour les changer ensemble.",
      "« Porter une tenue d'un autre jeu (SvR, WWE '13, 2K) » : lui met une tenue de vos autres jeux.",
      "Le mod remplace la tenue, ou en ajoute une s'il en a moins de 4. Une tenue ajoutée peut avoir son nom et son "
      "image pour l'écran de choix.",
      "Un mod ne contient que sa tenue : plusieurs mods pour le même catcheur vont ensemble, un par tenue.",
      "Mettre un modèle 3D (.fbx) sur une tenue est expérimental : regardez-le en 3D, puis en jeu, et retirez le mod "
      "s'il s'affiche mal."}},
    {"Entrance outfits (jacket, hat, robe...)",
     "Tenues d'entrée (veste, chapeau, peignoir...)",
     {"An entrance outfit is worn during the entrance only; then the superstar wrestles in his attire.",
      "NEW SUPERSTAR, from WWE '13 or 2K14: tick \"With its entrance outfit (jacket, hat...), if it has one\" at step "
      "1.",
      "NEW SUPERSTAR, from 2K16 or 2K17: these games don't tell which attire is for the entrance. Look at them in 3D, "
      "then pick it in \"Its entrance outfit (from its file)\".",
      "A game superstar: SUPERSTARS, open an attire, then \"Entrance outfit of this attire (jacket, robe...)\": "
      "another of his attires, one of another game, or a file."},
     {"Une tenue d'entrée n'est portée que pendant l'entrée ; ensuite le catcheur combat dans sa tenue.",
      "NOUVEAU, depuis WWE '13 ou 2K14 : cochez « Avec sa tenue d'entrée (veste, chapeau...), s'il en a une » à "
      "l'étape 1.",
      "NOUVEAU, depuis 2K16 ou 2K17 : ces jeux ne disent pas quelle tenue sert à l'entrée. Regardez-les en 3D, puis "
      "choisissez-la dans « Sa tenue d'entrée (de son fichier) ».",
      "Un catcheur du jeu : CATCHEURS, ouvrez une tenue, puis « Tenue d'entrée de cette tenue (veste, peignoir...) » : "
      "une autre de ses tenues, celle d'un autre jeu, ou un fichier."}},
    {"Arenas from your other games",
     "Les arènes de vos autres jeux",
     {"ARENAS, button \"Make an arena step by step (Simple)\". Its six steps bring an arena of your other games, PS2 "
      "included.",
      "Pick the game and the arena, then the base arena: your arena plays in its place in memory. Take one whose ramp "
      "is like yours; one is proposed.",
      "Then its name, its banner for the select screen, and what comes with it: VS screen, entrance plates, transition "
      "video, crowd. Untick to keep the base's.",
      "Look at it in 3D, then \"Make the mod and install it...\".",
      "In the game: arena select screen, then LB / RB for the next pages.",
      "A PS2 arena made with an older Mod Maker: make it again, it now has its own banner, ring apron, VS screen and "
      "plates.",
      "An arena can also replace one of the game's. A PS2 arena can't replace SmackDown: add it as a new one."},
     {"ARÈNES, bouton « Faire une arène étape par étape (simple) ». Ses six étapes apportent une arène de vos autres "
      "jeux, PS2 compris.",
      "Choisissez le jeu et l'arène, puis l'arène de base : la vôtre prend sa place en mémoire. Prenez-en une dont la "
      "rampe ressemble à la vôtre ; une est proposée.",
      "Ensuite son nom, sa bannière pour l'écran de choix, et ce qui vient avec : écran VS, plaques d'entrée, vidéo de "
      "transition, public. Décochez pour garder ceux de la base.",
      "Regardez-la en 3D, puis « Créer le mod et l'installer... ».",
      "Dans le jeu : écran de choix de l'arène, puis LB / RB pour les pages suivantes.",
      "Une arène PS2 faite avec un ancien Mod Maker : refaites-la, elle a maintenant sa bannière, son tablier de ring, "
      "son écran VS et ses plaques.",
      "Une arène peut aussi en remplacer une du jeu. Une arène PS2 ne peut pas remplacer SmackDown : ajoutez-la comme "
      "nouvelle arène."}},
    {"Change an arena: pictures, objects, VS screen",
     "Changer une arène : images, objets, écran VS",
     {"ARENAS, tab \"Start\": pick one of the game's arenas, then what you want to do with it.",
      "\"Retexture\": its pictures (ring apron, mat, posters...). \"Ring colours\" tints the ropes, the turnbuckle "
      "pads or the posts.",
      "\"3D editor\": move, turn, hide or duplicate an object; add one of yours (OBJ in metres, or FBX); export one as "
      "OBJ.",
      "\"Layers\": group objects, and say when the game shows them: \"Always\", \"Entrance only\" or \"Match only\".",
      "\"VS screen\": the screen before the match, with your pictures. For an arena added as a new one only.",
      "\"Details\": its name, then a new arena or in place of the game's. The Mod Maker watches the size: too big an "
      "arena would crash the game."},
     {"ARÈNES, onglet « Départ » : choisissez une arène du jeu, puis ce que vous voulez en faire.",
      "« Retoucher » : ses images (tablier du ring, tapis, affiches...). « Couleurs du ring » teinte les cordes, les "
      "coins ou les poteaux.",
      "« Éditeur 3D » : déplacer, tourner, cacher ou dupliquer un objet ; ajouter le vôtre (OBJ en mètres, ou FBX) ; "
      "en exporter un en OBJ.",
      "« Calques » : regroupez des objets, et dites quand le jeu les montre : « Toujours », « Entrée seulement » ou « "
      "Match seulement ».",
      "« Écran VS » : l'écran d'avant-match, avec vos images. Seulement pour une arène ajoutée comme nouvelle.",
      "« Détails » : son nom, puis nouvelle arène ou à la place de celle du jeu. Le Mod Maker surveille la taille : "
      "une arène trop grande ferait planter le jeu."}},
    {"Entrance videos (titantron, minitron)",
     "Vidéos d'entrée (titantron, minitron)",
     {"VIDEOS: any video or picture of yours becomes a superstar's titantron (the big screen) and minitron (the stage "
      "screen).",
      "\"Look for its movie in my other games\" finds the superstar's video on your discs.",
      "The ribbon around the arena and the stage wall can change with it: your picture, his own in your other games, "
      "or another game superstar's.",
      "\"Add a new video (Create an Entrance)\" adds yours to the game's MOVIE list, without replacing any.",
      "WWE All Stars' videos: MY GAME DISCS, \"Jumbotrons...\", then use the saved videos here."},
     {"VIDÉOS : n'importe quelle vidéo ou image à vous devient le titantron (le grand écran) et le minitron (l'écran "
      "de la scène) d'un catcheur.",
      "« Chercher sa vidéo dans mes autres jeux » trouve la vidéo du catcheur sur vos disques.",
      "Le ruban autour de l'arène et le mur de la scène peuvent changer avec : une image à vous, les siens dans vos "
      "autres jeux, ou ceux d'un autre catcheur du jeu.",
      "« Ajouter une nouvelle vidéo (Créer une entrée) » ajoute la vôtre à la liste MOVIE du jeu, sans en remplacer.",
      "Les vidéos de WWE All Stars : MES DISQUES, « Jumbotrons... », puis prenez ici les vidéos enregistrées."}},
    {"Portraits, songs, crowd signs, menu backgrounds",
     "Portraits, musiques, pancartes, fonds du menu",
     {"MEDIA: portraits and entrance songs for the game's superstars, as many as you like in one pack.",
      "A song (mp3, m4a, wav, wma, flac) is added to your music. In the game: CREATIONS, Create an Entrance, pick the "
      "superstar, then the music in USER PLAYLIST.",
      "To take only the theme of another game's superstar: MOVES & ENTRANCES, \"From another game\", then \"Put his "
      "theme alone in the music folder (Create an Entrance, USER PLAYLIST)\".",
      "SIGNS: the signs the crowd holds up during a superstar's match, four each. Added superstars have their base's.",
      "BACKGROUNDS: the superstar on the main menu and the title screen. At each start, the game draws one of yours or "
      "its own."},
     {"MÉDIA : des portraits et des musiques d'entrée pour les catcheurs du jeu, autant que vous voulez dans un pack.",
      "Une musique (mp3, m4a, wav, wma, flac) est ajoutée aux vôtres. Dans le jeu : CREATIONS, Create an Entrance, "
      "choisissez le catcheur, puis la musique dans USER PLAYLIST.",
      "Pour prendre seulement la musique d'un catcheur d'un autre jeu : PRISES & ENTRÉES, « Depuis un autre jeu », "
      "puis « Mettre sa musique seule dans le dossier music (Créer une entrée, USER PLAYLIST) ».",
      "PANCARTES : celles que le public brandit pendant le match d'un catcheur, quatre chacun. Les catcheurs ajoutés "
      "ont celles de leur base.",
      "FONDS : le catcheur du menu principal et de l'écran-titre. À chaque lancement, le jeu en tire un des vôtres ou "
      "le sien."}},
    {"Belts, weapons, Universe logos",
     "Ceintures, armes, logos de l'Univers",
     {"BELTS & WEAPONS, \"Change the pictures\": the pictures of the belts (also in the menus), weapons, other objects "
      "and loading screens.",
      "BELTS & WEAPONS, \"Port a belt from another game\": a belt of your other games in place of one of the game's, "
      "in the hands, on the shoulder and at the waist.",
      "The game has 23 titles and can't have more. To have one more belt, put it in place of a title you don't use, "
      "then give that title to whoever you like.",
      "UNIVERSE LOGOS: the show and brand logos, the match-up pictures and the arena photos. The page gives each one's "
      "best size.",
      "Universe logos can't be added, only replaced: use those you don't need."},
     {"CEINTURES, « Changer les images » : les images des ceintures (dans les menus aussi), des armes, des autres "
      "objets et des écrans de chargement.",
      "CEINTURES, « Porter une ceinture d'un autre jeu » : une ceinture de vos autres jeux à la place d'une du jeu, "
      "dans les mains, sur l'épaule et à la taille.",
      "Le jeu a 23 titres et ne peut pas en avoir plus. Pour une ceinture de plus, mettez-la à la place d'un titre que "
      "vous n'utilisez pas, puis donnez ce titre à qui vous voulez.",
      "LOGOS UNIVERS : les logos des shows et des marques, les images des affiches de match et les photos d'arènes. La "
      "page donne la meilleure taille pour chacun.",
      "On ne peut pas ajouter de logo d'Univers, seulement en remplacer : prenez ceux qui ne vous servent pas."}},
    {"CAWs and Paint Tool logos (your save)",
     "CAW et logos du Paint Tool (votre sauvegarde)",
     {"Close the game before using these two pages.",
      "CAW: change the picture the game shows for a created superstar, \"Export...\" one to a file to share it, or "
      "\"Import a CAW...\" from another player.",
      "LOGOS: 10 pages of 20 logos for the Paint Tool. \"Import\" any picture into a place, save one as a PNG, or "
      "empty a place.",
      "In the game, LB / RB changes the logo page, in the Paint Tool and when you put a logo on a CAW.",
      "Your save is copied before each change to a CAW or to the first logo page (SaveBackups folder)."},
     {"Fermez le jeu avant de vous servir de ces deux pages.",
      "CAW : changez l'image que le jeu montre pour un catcheur créé, « Exporter... » en met un dans un fichier à "
      "partager, et « Importer un CAW... » prend celui d'un autre joueur.",
      "LOGOS : 10 pages de 20 logos pour le Paint Tool. « Importer » met une image dans une place ; vous pouvez aussi "
      "enregistrer un logo en PNG ou vider une place.",
      "Dans le jeu, LB / RB change de page de logos, dans le Paint Tool et quand vous posez un logo sur un CAW.",
      "Votre sauvegarde est copiée avant chaque changement d'un CAW ou de la première page de logos (dossier "
      "SaveBackups)."}},
    {"Any other picture of the game",
     "Toute autre image du jeu",
     {"LOOK, tab \"Game pictures\": find the picture (menus, select screen icons, logos...), then \"Replace with my "
      "picture...\", or drop yours on it.",
      "\"Make the pack and install it...\" makes a texture pack. The launcher's Textures tab (MODS page) turns it off.",
      "TEXTURES: the same from a folder of pictures dumped by the game, for those who already work that way.",
      "GAME FILES: opens the game's archives (.pac) to look, export or replace a part. For the curious: nothing guides "
      "you there."},
     {"REGARDER, onglet « Images du jeu » : trouvez l'image (menus, icônes de l'écran de choix, logos...), puis « "
      "Remplacer par mon image... », ou déposez la vôtre dessus.",
      "« Créer le pack et l'installer... » fait un pack de textures. L'onglet Textures du launcher (page MODS) "
      "l'éteint.",
      "TEXTURES : la même chose depuis un dossier d'images sorties par le jeu, pour ceux qui travaillent déjà ainsi.",
      "FICHIERS : ouvre les archives du jeu (.pac) pour regarder, exporter ou remplacer un morceau. Pour les curieux : "
      "rien ne vous guide là."}},
    {"See your mods and the animations in 3D",
     "Voir vos mods et les animations en 3D",
     {"LOOK, tab \"Installed mods in 3D\": your superstars, attires and arenas, without starting the game.",
      "LOOK, tab \"Animations\": plays the game's motions on the superstar you choose, with an opponent for the "
      "two-person moves.",
      "In every 3D view: left drag turns, right drag moves, the wheel zooms."},
     {"REGARDER, onglet « Mods installés en 3D » : vos catcheurs, tenues et arènes, sans lancer le jeu.",
      "REGARDER, onglet « Animations » : joue les mouvements du jeu sur le catcheur choisi, avec un adversaire pour "
      "les prises à deux.",
      "Dans toutes les vues 3D : clic gauche pour tourner, clic droit pour déplacer, molette pour zoomer."}},
    {"Give an arena its own referee and announcer",
     "Donner à une arène son arbitre et son annonceur",
     {"ARENA STAFF: the look of a referee or of a ring announcer, for the arenas you added. Give a name, a role, then "
      "\"Pick a model...\": a WWE '12 character's file (.pac) or a superstar mod (.svrmod). His attire 1 is taken.",
      "\"Make the mod and install it...\" puts it in the game.",
      "Then ARENAS, tab \"Start\": pick your added arena, and choose its referee and its ring announcer. An arena you are "
      "making has the same two lists.",
      "The game's own arenas keep theirs, and the commentators can't be changed.",
      "These mods are for you alone: they can't be shared."},
     {"ARBITRES : l'apparence d'un arbitre ou d'un annonceur de ring, pour les arènes que vous avez ajoutées. Donnez un "
      "nom, un rôle, puis « Choisir un modèle... » : le fichier d'un personnage de WWE '12 (.pac) ou un mod de catcheur "
      "(.svrmod). Sa tenue 1 est prise.",
      "« Créer le mod et l'installer... » le met dans le jeu.",
      "Ensuite ARÈNES, onglet « Départ » : choisissez votre arène ajoutée, puis son arbitre et son annonceur. Une arène en "
      "cours de création a les deux mêmes listes.",
      "Les arènes du jeu gardent les leurs, et les commentateurs ne peuvent pas être changés.",
      "Ces mods sont pour vous seul : ils ne se partagent pas."}},
    {"Add scenes to Create a Story",
     "Ajouter des scènes à Créer une histoire",
     {"135 more scenes, from your WWE '13, 2K14 or 2K15 disc. The three games have the same ones: one disc is enough.",
      "STORY SCENES: choose the game, tick the scenes you want, then make the mod.",
      "In the game, Create a Story: they are in the list of scenes, with the game's own. You write the lines, there are "
      "no voices.",
      "Keep the mod as long as one of your stories uses its scenes. Without it, one of the game's scenes plays instead.",
      "This mod is for you alone: it can't be shared."},
     {"135 scènes de plus, depuis votre disque de WWE '13, 2K14 ou 2K15. Les trois jeux ont les mêmes : un seul disque "
      "suffit.",
      "SCÈNES : choisissez le jeu, cochez les scènes voulues, puis créez le mod.",
      "Dans le jeu, Créer une histoire : elles sont dans la liste des scènes, avec celles du jeu. Vous écrivez les "
      "dialogues, il n'y a pas de voix.",
      "Gardez le mod tant qu'une de vos histoires s'en sert. Sans lui, une scène du jeu joue à la place.",
      "Ce mod est pour vous seul : il ne se partage pas."}},
    {"Being tested: a show of your own in Universe",
     "À l'essai : un show à vous dans l'Univers",
     {"This page is still being tested: the game offers these shows only with the option wwe12_universe_show_mods = true, "
      "a line to add to wwe12.toml, beside the game.",
      "UNIVERSE SHOWS: give the show a name and choose the game's show it borrows (its matches, roster and titles).",
      "Choose its arena if you like: one of the game's, or one you added.",
      "Pick a logo and a banner, any PNG or JPG. Without them, the base show's are shown.",
      "\"Make the mod and install it...\", then start the game: in the Universe's calendar, CREATE A SHOW offers it.",
      "If you remove the mod later, the show stays in your Universe with the base show's pictures."},
     {"Cette page est encore à l'essai : le jeu ne propose ces shows qu'avec l'option wwe12_universe_show_mods = true, "
      "une ligne à ajouter dans wwe12.toml, à côté du jeu.",
      "SHOWS : donnez un nom au show et choisissez le show du jeu qu'il emprunte (ses matchs, ses catcheurs, ses titres).",
      "Choisissez son arène si vous voulez : une du jeu, ou une que vous avez ajoutée.",
      "Choisissez un logo et une bannière, n'importe quel PNG ou JPG. Sans eux, ceux du show de base sont montrés.",
      "« Créer le mod et l'installer... », puis lancez le jeu : dans le calendrier de l'Univers, CREATE A SHOW le propose.",
      "Si vous retirez le mod plus tard, le show reste dans votre Univers avec les images du show de base."}},
    {"Your mods: turn on, off, share",
     "Vos mods : activer, désactiver, partager",
     {"A mod is a .svrmod file. The launcher (MODS page) installs the ones you receive, and turns each mod on or off "
      "or removes it.",
      "A mod counts from the game's next start. Close the game before making or installing one.",
      "To share one: CHECK MODS, \"Share a mod (.svrmod)...\". The Mod Maker checks it, makes its thumbnail and gets "
      "the folder ready, with a note that says how to send it.",
      "It refuses mods made from a PS2 disc, files copied from the game as they are, and mods over 50 MB.",
      "Share only your own creations, not what you took from another game. The shared mods are in the launcher: MODS "
      "page, Discovery tab.",
      "Install only mods from people you trust."},
     {"Un mod est un fichier .svrmod. Le launcher (page MODS) installe ceux que vous recevez, et active, coupe ou "
      "supprime chaque mod.",
      "Un mod compte au prochain lancement du jeu. Fermez le jeu avant d'en créer ou d'en installer un.",
      "Pour en partager un : VÉRIFIER, « Partager un mod (.svrmod)... ». Le Mod Maker le vérifie, fait sa vignette et "
      "prépare le dossier, avec une note qui dit comment l'envoyer.",
      "Il refuse les mods faits depuis un disque PS2, les fichiers copiés du jeu tels quels, et les mods de plus de 50 "
      "Mo.",
      "Partagez seulement vos propres créations, pas ce que vous avez pris dans un autre jeu. Les mods partagés sont "
      "dans le launcher : page MODS, onglet Découvrir.",
      "N'installez que des mods de personnes de confiance."}},
    {"When something goes wrong",
     "Quand quelque chose ne va pas",
     {"Don't worry: your game's files are never changed, so a mod can always be removed.",
      "First: CHECK MODS, \"Check the mods\". It says in plain words what will go wrong in the game, with a button "
      "when it can fix it.",
      "A crash or a black screen: in the launcher (MODS page), untick the last mod you added and start again. Then "
      "make that mod again with other choices.",
      "The mod isn't in the game: was the game closed when you made it? Is it ticked in the launcher? Start the game "
      "again.",
      "A page is empty or says the game files aren't found: the Mod Maker must be beside the game, with your WWE '12 "
      "in the game folder.",
      "Your save: it is copied to Documents\\wwe12\\SaveBackups, and the launcher's SAVES page can put a copy back.",
      "To ask for help (Discord or GitHub): say what you did, and join the newest log (logs folder, wwe12_NNN.log). A "
      "screenshot helps a lot."},
     {"Pas d'inquiétude : les fichiers de votre jeu ne sont jamais modifiés, un mod peut donc toujours être retiré.",
      "D'abord : VÉRIFIER, « Vérifier les mods ». Il dit en mots simples ce qui ira mal dans le jeu, avec un bouton "
      "quand il peut le réparer.",
      "Un plantage ou un écran noir : dans le launcher (page MODS), décochez le dernier mod ajouté et relancez. Puis "
      "refaites ce mod avec d'autres choix.",
      "Le mod n'est pas dans le jeu : le jeu était-il fermé quand vous l'avez créé ? Est-il coché dans le launcher ? "
      "Relancez le jeu.",
      "Une page est vide ou dit que les fichiers du jeu sont introuvables : le Mod Maker doit être à côté du jeu, avec "
      "votre WWE '12 dans le dossier game.",
      "Votre sauvegarde : elle est copiée dans Documents\\wwe12\\SaveBackups, et la page SAUVEGARDES du launcher peut "
      "en remettre une copie.",
      "Pour demander de l'aide (Discord ou GitHub) : dites ce que vous avez fait, et joignez le journal le plus récent "
      "(dossier logs, wwe12_NNN.log). Une capture d'écran aide beaucoup."}},
    {"The words of modding",
     "Les mots du modding",
     {"Mod: what you add to the game (a superstar, an arena, pictures...), kept apart from its files, on or off at "
      "will.",
      "Base: a WWE '12 superstar or arena that lends what the added one lacks.",
      "Port: taking a superstar, an arena or an entrance from another WWE game and making it work in WWE '12.",
      "Disc image (.iso): a copy of a game's disc in one file, made from your own disc.",
      "Texture: a picture the game puts on a 3D model (a face, an attire, a ring apron). A texture pack replaces some.",
      "Titantron, minitron: the big screen and the stage screen during an entrance.",
      "VS screen, plates: the picture of the two opponents before the match, and the name shown during an entrance.",
      "Launcher: WWE12 Launcher.exe, the window that starts the game, with its MODS and SAVES pages."},
     {"Mod : ce que vous ajoutez au jeu (un catcheur, une arène, des images...), rangé à part de ses fichiers, activé "
      "ou non à volonté.",
      "Base : un catcheur ou une arène de WWE '12 qui prête ce qui manque à celui qu'on ajoute.",
      "Portage : prendre un catcheur, une arène ou une entrée d'un autre jeu WWE et les faire marcher dans WWE '12.",
      "Image disque (.iso) : la copie du disque d'un jeu en un seul fichier, faite depuis votre propre disque.",
      "Texture : une image que le jeu pose sur un modèle 3D (un visage, une tenue, un tablier de ring). Un pack de "
      "textures en remplace.",
      "Titantron, minitron : le grand écran et l'écran de la scène pendant une entrée.",
      "Écran VS, plaques : l'image des deux adversaires avant le match, et le nom affiché pendant une entrée.",
      "Launcher : WWE12 Launcher.exe, la fenêtre qui lance le jeu, avec ses pages MODS et SAUVEGARDES."}},
    {"What mods can't do yet",
     "Ce que les mods ne font pas encore",
     {"The moves WWE '12 hasn't, such as a ported superstar's own finisher: that slot keeps his base's move. Adding "
      "them (wwe12_added_moves = true) is experimental and can change other moves.",
      "New match types: they are made in the game itself, not by mods.",
      "A fifth attire for a superstar, a 24th title, more Universe logos: the game has no room for them.",
      "Some props and effects of the SmackDown vs. Raw entrances: a few look wrong, and fireworks and flames may be "
      "missing.",
      "Moving hair and cloth on 3D models of yours (.fbx): they follow the head and the body."},
     {"Les prises que WWE '12 n'a pas, comme le finisher propre à un catcheur porté : cette case garde la prise de sa "
      "base. Les ajouter (wwe12_added_moves = true) est expérimental et peut changer d'autres prises.",
      "Les nouveaux types de match : ils se font dans le jeu lui-même, pas par des mods.",
      "Une cinquième tenue pour un catcheur, un 24e titre, plus de logos d'Univers : le jeu n'a pas la place.",
      "Certains accessoires et effets des entrées de SmackDown vs. Raw : quelques-uns s'affichent mal, et des feux "
      "d'artifice ou des flammes peuvent manquer.",
      "Les cheveux et vêtements qui bougent sur vos modèles 3D (.fbx) : ils suivent la tête et le corps."}},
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
      "Votre sauvegarde est copiée avant que le Mod Maker ou un mod la change.",
      "Chaque assistant vous guide étape par étape et propose des choix qui marchent : en cas de doute, gardez-les."};
  const char *calm_en[] = {
      "The Mod Maker never changes your game's files: every mod is kept apart.",
      "One click in the launcher (MODS page) turns a mod off: the game is as before.",
      "Your save is copied before the Mod Maker or a mod changes it.",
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
      for (int i = 0; i < kGuideSteps && !has; ++i)
        has = steps[i] && HelpKey(steps[i]).find(want) != std::string::npos;
      if (!has)
        continue;
      ImGui::SetNextItemOpen(true);
    }
    ++shown;
    if (!ImGui::CollapsingHeader(g_fr ? g.title_fr : g.title_en, &g == kGuides ? ImGuiTreeNodeFlags_DefaultOpen : 0))
      continue;
    ImGui::Indent(12);
    for (int i = 0; i < kGuideSteps; ++i)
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
      {kStaff, nullptr, nullptr},        {kShows, nullptr, nullptr},
      {-1, "PORTING", "PORTAGE"},        {kDiscs, nullptr, nullptr},
      {-1, "SAVES", "SAUVEGARDES"},      {kCaw, nullptr, nullptr},         {kLogos, nullptr, nullptr},
      {-1, "LOOK", "REGARDER"},          {kLook, nullptr, nullptr},        {kFiles, nullptr, nullptr},
      {kTextures, nullptr, nullptr},
      {-1, "MODS", "MODS"},              {kDoctor, nullptr, nullptr},
      {-1, "HELP", "AIDE"},              {kAbout, nullptr, nullptr}};
  int headers = 0;
  for (const auto &r : kRail)
    headers += r.page < 0;
  // The rail fits the window's height (22 pages, 6 headers): the buttons get lower first (40 down to 30), then the logo
  // smaller, then the buttons again (down to 20); a 1080p screen was too short for all of them (HELP cut off,
  // 2026-10-26). Buttons closer together than the page's items.
  constexpr int kPages = kShows + 1;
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
                            "NEW SUPERSTAR", "MOVES & ENTRANCES", "CAW", "BELTS & WEAPONS", "MEDIA", "SIGNS", "BACKGROUNDS", "UNIVERSE LOGOS", "LOOK", "GAME FILES", "MY GAME DISCS", "CHECK MODS", "HELP", "LOGOS", "STORY SCENES", "ARENA STAFF", "UNIVERSE SHOWS"};
  const char *names_fr[] = {"ACCUEIL", "VIDÉOS",   "TEXTURES",   "ARÈNES",  "CATCHEURS",
                            "NOUVEAU", "PRISES & ENTRÉES", "CAW", "CEINTURES", "MÉDIA", "PANCARTES", "FONDS", "LOGOS UNIVERS", "REGARDER", "FICHIERS", "MES DISQUES", "VÉRIFIER", "AIDE", "LOGOS", "SCÈNES", "ARBITRES", "SHOWS"};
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
    if (g_staff_page.want_arenas_) {
      g_staff_page.want_arenas_ = false;
      g_page = kArenas;
    }
    break;
  case kShows:
    Title(g_fr ? "SHOWS DE L'UNIVERS" : "UNIVERSE SHOWS");
    g_shows.Draw(g_fr, g_device.Get(), g_mods);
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
    g_page = Page(std::clamp(atoi(pg), 0, int(kShows)));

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
