// wwe12 - ReXGlue Recompiled Project
//
// Customize your app by overriding virtual hooks from rex::ReXApp.

#pragma once

#include <array>
#include <functional>
#include <cctype>
#include <cstdlib>
#include <string>
#include <filesystem>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging/macros.h>
#include <rex/rex_app.h>
#include <rex/filesystem/devices/host_path_device.h>
#include <rex/filesystem/vfs.h>
#include <rex/system/gpu_plugin.h>
#include <rex/system/kernel_state.h>

#if defined(SVR_NATIVE_RENDERER)
#include "core/threading.h"
#include "gpu/device.h"
#include "gpu/imgui_overlay_drawer.h"
#include "native/wwe12_display.h"
// I QUIT gauge (native/wwe12_iquit.cpp): the drawer and a way to the UI thread
void Wwe12IQuitOverlayInit(rex::ui::ImGuiDrawer* drawer, std::function<void(std::function<void()>)> post);
void Wwe12DisplaySetPoster(std::function<void(std::function<void()>)> post);  // wwe12_display.cpp: notices
namespace rex::ui {
class ImmediateDrawer;
}
void Wwe12OverlayPictures(rex::ui::ImmediateDrawer* drawer);  // to put pictures in the overlay (wwe12_looks_page.cpp)
void Wwe12IQuitFonts(ImFontAtlas* atlas);  // WWE '13's own I Quit images in the overlay's atlas (wwe12_iquit.cpp)
#include "native/wwe12_graphics_menu.h"
#include "native/wwe12_jukebox.h"
#include "native/wwe12_cpu_ai.h"
#include <rex/input/input_system.h>
#endif

#if defined(__ANDROID__)
// android/wwe12_gamecheck.cpp : fichiers du jeu lisibles ? Sinon message pour le launcher et arrêt.
void Wwe12AndroidCheckGameFiles(rex::filesystem::VirtualFileSystem* fs);
void Wwe12AndroidWriteError(const std::string& message);
#endif

#if defined(SVR_NATIVE_RENDERER)
void Wwe12MountMenuPatch(rex::filesystem::VirtualFileSystem* fs, const std::string& game_device,
                         const std::filesystem::path& user_root);
// Arènes ajoutées (native/wwe12_arena_pages.cpp) : fichiers servis avant le dossier mods.
void Wwe12MountArenaSlots(rex::filesystem::VirtualFileSystem* fs, const std::string& game_device,
                          const std::filesystem::path& user_root, const std::filesystem::path& mods);
// L'arène de l'Elimination Chamber avec ses écrans géants (même fichier, wwe12_chamber_screens).
void Wwe12MountChamberScreens(rex::filesystem::VirtualFileSystem* fs, const std::string& game_device,
                              const std::filesystem::path& user_root, const std::filesystem::path& mods);
// Entrées, victoires, rubans, murs et objets des catcheurs ajoutés (même fichier) : après Wwe12MountSuperstarMods, qui
// leur donne leurs numéros (sinon un catcheur ajouté ne les avait qu'au lancement suivant).
void Wwe12MountEntrances(rex::filesystem::VirtualFileSystem* fs, const std::string& game_device,
                         const std::filesystem::path& user_root, const std::filesystem::path& mods);
// Fond du menu principal tiré au sort (native/wwe12_superstar_mods.cpp), servi devant le dossier mods.
void Wwe12MountMenuBackground(rex::filesystem::VirtualFileSystem* fs, const std::string& game_device);
// Catcheurs ajoutés (native/wwe12_superstar_mods.cpp) : un pack DLC fait des mods au démarrage.
void Wwe12MountSuperstarMods(rex::filesystem::VirtualFileSystem* fs, const std::filesystem::path& user_root,
                             const std::filesystem::path& mods);
// Jouer sans mods (même fichier) : le pack mis de côté le temps de la partie, sauvegarde remise au démarrage suivant.
void Wwe12NoModsRestore(const std::filesystem::path& user_root);
void Wwe12NoModsHide(const std::filesystem::path& user_root);
// Écran de choix des arènes (native/wwe12_arena_pages.cpp) : « LB  PAGE 1 / 2  RB » au-dessus de la grille.
void Wwe12ArenaPagesInstallLabel(rex::ui::ImGuiDrawer* drawer, std::function<void(std::function<void()>)> post);
// Paint Tool : 10 pages de 20 logos (native/wwe12_paint_pages.cpp), LB / RB dans la grille, « PAGE n / 10 ».
void Wwe12PaintPagesInit(const std::filesystem::path& user_root, rex::ui::ImGuiDrawer* drawer,
                         std::function<void(std::function<void()>)> post);
#else
inline void Wwe12PaintPagesInit(const std::filesystem::path&, rex::ui::ImGuiDrawer*, std::function<void(std::function<void()>)>) {}
inline void Wwe12ArenaPagesInstallLabel(rex::ui::ImGuiDrawer*, std::function<void(std::function<void()>)>) {}
inline void Wwe12NoModsRestore(const std::filesystem::path&) {}
inline void Wwe12NoModsHide(const std::filesystem::path&) {}
inline void Wwe12MountMenuBackground(rex::filesystem::VirtualFileSystem*, const std::string&) {}
inline void Wwe12MountSuperstarMods(rex::filesystem::VirtualFileSystem*, const std::filesystem::path&,
                                    const std::filesystem::path&) {}
inline void Wwe12MountMenuPatch(rex::filesystem::VirtualFileSystem*, const std::string&,
                                const std::filesystem::path&) {}
inline void Wwe12MountArenaSlots(rex::filesystem::VirtualFileSystem*, const std::string&,
                                 const std::filesystem::path&, const std::filesystem::path&) {}
inline void Wwe12MountChamberScreens(rex::filesystem::VirtualFileSystem*, const std::string&,
                                     const std::filesystem::path&, const std::filesystem::path&) {}
inline void Wwe12MountEntrances(rex::filesystem::VirtualFileSystem*, const std::string&,
                                const std::filesystem::path&, const std::filesystem::path&) {}
#endif

// Défini dans main.cpp. ReXApp charge toujours le plugin GPU avec le backend « any »
// (D3D12 en priorité sous Windows) : ce réglage permet de forcer Vulkan.
REXCVAR_DECLARE(std::string, gpu_backend);
REXCVAR_DECLARE(bool, wwe12_precise_timer);
REXCVAR_DECLARE(bool, wwe12_no_mods);

// Fenêtre d'erreur quand Vulkan ne démarre pas (native/wwe12_vulkan_error.cpp).
void Wwe12ShowVulkanError();
// AUTO : démarre l'exe suivant (wwe12.exe -> wwe12_d3d12.exe -> wwe12_d3d11.exe) ; false sinon.
bool Wwe12TryNextBackend();
namespace rex::input { class InputSystem; }
void Wwe12ButtonsSetInput(rex::input::InputSystem* input);  // wwe12_buttons.cpp
void Wwe12KbdInit(rex::ui::Window* window);  // wwe12_kbd.cpp: keyboard typing in letter grids
void Wwe12MouseMenusInit(rex::ui::Window* window);  // wwe12_mouse_menus.cpp: the mouse in the menus

// Installe les DLC posés dans le dossier « dlc » à côté de l'exe (wwe12_dlc.cpp).
void Wwe12InstallDlc(const std::filesystem::path& user_data_root);
#if REX_PLATFORM_ANDROID
void Wwe12AndroidFreshCache(const std::filesystem::path& cache_dir);  // android/wwe12_replay.cpp
#endif
void Wwe12CheckDiscVersion(const std::filesystem::path& user_data_root);  // wwe12_disc.cpp
void Wwe12DiscordStart();  // wwe12_discord.cpp (nothing outside Windows)
void Wwe12ImportSaves(const std::filesystem::path& user_data_root);  // wwe12_saves.cpp
#if defined(__ANDROID__)
void Wwe12AndroidCaptureStderr();  // android/wwe12_android.cpp: plume's errors into the log
void Wwe12AndroidJoystickLog();    // android/wwe12_joystick_log.cpp: pads without a mapping into the log (#87)
#endif

class Wwe12App : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(
      rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<Wwe12App>(new Wwe12App(ctx, "wwe12",
        PPCImageConfig));
  }

  // GPU Xenos émulé par défaut ; --gpu_plugin=<nom> permet d'en choisir un autre,
  // et --gpu_backend=d3d12|vulkan le backend de rendu.
  void OnPreSetup(rex::RuntimeConfig& config) override {
#if defined(__ANDROID__)
    Wwe12AndroidCaptureStderr();
    // #87: SDL's controller database is read from the app's folder (the relative name of the SDK's default
    // pointed at no file there), written at each start by WWE12Activity.prepareFolder.
    if (const char* app_dir = std::getenv("REX_APP_DIR"); app_dir && *app_dir) {
      rex::cvar::SetFlagByName("hid_mappings_file", std::string(app_dir) + "/gamecontrollerdb.txt");
    }
    Wwe12AndroidJoystickLog();
#endif
    // Jouer sans mods : les mods restent sur le disque, ils ne sont simplement pas lus cette fois.
    if (REXCVAR_GET(wwe12_no_mods)) {
      for (const char* name : {"wwe12_texture_packs", "wwe12_superstar_mods", "wwe12_entrance_mods"})
        rex::cvar::SetFlagByName(name, "false");
      REXLOG_INFO("Mods : partie SANS mods (wwe12_no_mods)");
    }
    if (REXCVAR_GET(wwe12_precise_timer)) {
      bd::EnableHighResTimer();
      REXLOG_INFO("Horloge Windows : précision 1 ms");
    }
    if (config.gpu_plugin.empty()) {
      config.gpu_plugin = "xenos";
    }
#if defined(SVR_NATIVE_RENDERER)
    // Rendu natif : le backend « null » du plugin Xenos fait avancer le flux de commandes D3D
    // du jeu (fences, interruptions, vblank) sans rien dessiner ; les crochets de src/reblue
    // dessinent via plume.
    if (!config.graphics) {
      config.graphics = rex::system::LoadGpuPlugin(config.gpu_plugin, "null");
      REXLOG_INFO("Rendu natif : GPU invité {}", config.graphics ? "null (synchro seule)" : "ABSENT");
    }
    return;
#endif
    const std::string& backend = REXCVAR_GET(gpu_backend);
    if (!config.graphics && !backend.empty() && backend != "any") {
      config.graphics = rex::system::LoadGpuPlugin(config.gpu_plugin, backend);
      if (!config.graphics) {
        // ReXApp retentera avec le backend par défaut.
        REXLOG_ERROR("Backend GPU '{}' indisponible, retour au backend par défaut", backend);
      }
    }
  }

  // Sans --game_data_root (lancement par double-clic), cherche les fichiers du jeu
  // (default.xex) dans un dossier « assets » à côté de l'exe, puis dans port/assets en
  // remontant depuis le dossier de compilation (port/out/build/<preset>/wwe12.exe).
  void OnConfigurePaths(rex::PathConfig& paths) override {
    user_data_root_ = paths.user_data_root;
    if (!paths.game_data_root.empty()) {
      return;
    }
    const std::filesystem::path exe_dir = rex::filesystem::GetExecutableFolder();
    const std::array<std::filesystem::path, 3> candidates = {
        exe_dir / "assets",
        exe_dir / "game",
        exe_dir / ".." / ".." / ".." / "assets",
    };
    for (const auto& dir : candidates) {
      std::error_code ec;
      if (std::filesystem::exists(dir / "default.xex", ec)) {
        paths.game_data_root = std::filesystem::weakly_canonical(dir, ec);
        if (ec) {
          paths.game_data_root = dir;
        }
        return;
      }
    }
    // Sinon, l'image disque du jeu (.iso) posée dans game\ ou à côté de l'exe, lue sans extraction.
    for (const auto& dir : {exe_dir / "game", exe_dir}) {
      std::error_code ec;
      for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        std::string ext = rex::path_to_utf8(entry.path().extension());
        for (auto& c : ext)
          c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (entry.is_regular_file(ec) && ext == ".iso") {
          paths.game_data_root = entry.path();
          return;
        }
      }
    }
  }

  // Partition « cache » du disque dur Xbox : le jeu y recopie des données (Spectacular.rps,
  // EditEx.cac...) pour charger plus vite. Le runtime ne la monte pas (cache: sans
  // périphérique) : on la monte, comme Xenia, sur Documents/wwe12/xbox_cache.
  // Version du disque du joueur (journal, et avertissement si elle diffère de celle du portage).
  // Discord Rich Presence's thread (Windows, waits until wwe12_discord is on).
  void OnPostLoadXexImage() override {
    Wwe12CheckDiscVersion(user_data_root_);
    Wwe12DiscordStart();
  }

  void OnPostSetup() override {
    // Start-up: the Vulkan interface is made meanwhile (mods, DLC, menus: ~2 s), not after. Not
    // earlier: made before the guest memory is mapped, it held that mapping back as long (test of
    // 2026-11-10: the loader waking a hybrid laptop's other GPU).
    bd::gpu::Video::PrepareHostInterfaceEarly();
    REXLOG_INFO("WWE '12 PC version {}", WWE12_VERSION);
    if (user_data_root_.empty())
      return;
    const std::filesystem::path dir = user_data_root_ / "xbox_cache";
    std::error_code ec;
#if REX_PLATFORM_ANDROID
    Wwe12AndroidFreshCache(dir);  // android/wwe12_replay.cpp: stale cache = endless loading
#endif
    std::filesystem::create_directories(dir, ec);
    auto* fs = REX_KERNEL_FS();
    auto device = std::make_unique<rex::filesystem::HostPathDevice>("\\CACHE", dir, false);
    if (!fs || !device->Initialize() || !fs->RegisterDevice(std::move(device))) {
      REXLOG_WARN("Cache Xbox : impossible de monter {}", rex::path_to_utf8(dir));
      return;
    }
    fs->RegisterSymbolicLink("cache:", "\\CACHE");
    fs->RegisterSymbolicLink("cache0:", "\\CACHE");
    fs->RegisterSymbolicLink("cache1:", "\\CACHE");
    REXLOG_INFO("Cache Xbox monté sur {}", rex::path_to_utf8(dir));
    // Retour d'une partie sans mods : sauvegarde et pack des catcheurs ajoutés remis comme avant elle.
    Wwe12NoModsRestore(user_data_root_);
    MountModsOverlay(fs);
    // DLC : extraits une fois pour toutes dans Documents\wwe12\0000000000000000\, où le jeu
    // les trouve comme sur le disque dur de la console.
    Wwe12InstallDlc(user_data_root_);
    // Catcheurs ajoutés : les mods de catcheurs deviennent un pack DLC de plus, avant que le jeu liste les siens.
    ModsGuarded("catcheurs ajoutés", [&] {
      Wwe12MountSuperstarMods(fs, user_data_root_, rex::filesystem::GetExecutableFolder() / "mods");
    });
    {
      std::string game_device;
      if (fs->FindSymbolicLink("game:", game_device)) {
        if (!REXCVAR_GET(wwe12_no_mods))
          ModsGuarded("entrées", [&] {
            Wwe12MountEntrances(fs, game_device, user_data_root_, rex::filesystem::GetExecutableFolder() / "mods");
          });
        Wwe12MountMenuBackground(fs, game_device);
      }
    }
    // Sauvegardes Xbox 360 choisies dans le launcher (saves_import.txt).
    Wwe12ImportSaves(user_data_root_);
    // Jouer sans mods : les catcheurs ajoutés partent aussi, et ce que cette partie sauvegarde ne compte pas.
    if (REXCVAR_GET(wwe12_no_mods))
      Wwe12NoModsHide(user_data_root_);
  }

  // Filet de sécurité : un nom de fichier ou de dossier de mod illisible (caractères hors page de code,
  // path::string()) ou une erreur de fichier lève une exception ; sans ce filet, le jeu plantait au
  // démarrage à chaque lancement. Ces mods sont ignorés et le jeu démarre.
  template <typename F>
  static void ModsGuarded(const char* what, F&& mount) {
    try {
      mount();
    } catch (const std::exception& e) {
      REXLOG_ERROR("Mods ignorés ({}) : nom illisible ou erreur de fichier ({})", what, e.what());
    } catch (...) {
      REXLOG_ERROR("Mods ignorés ({}) : erreur inconnue", what);
    }
  }

  // Dossier « mods » à côté de l'exe : un fichier posé là au même chemin que sur le disque le
  // remplace (game:\movies\titantron\100.bik -> mods\movies\titantron\100.bik), pour des
  // vidéos HD, des textures, plus tard les fichiers de la mise à jour du jeu.
  void MountModsOverlay(rex::filesystem::VirtualFileSystem* fs) {
    std::string game_device;
    if (!fs->FindSymbolicLink("game:", game_device))
      return;
#if defined(__ANDROID__)
    Wwe12AndroidCheckGameFiles(fs);
#endif
    const std::filesystem::path mods = rex::filesystem::GetExecutableFolder() / "mods";
    std::error_code ec;
    std::filesystem::create_directories(mods, ec);
    if (REXCVAR_GET(wwe12_no_mods)) {
      Wwe12MountMenuPatch(fs, game_device, user_data_root_);  // (QUITTER : le portage, pas un mod)
      return;
    }
    // Arènes ajoutées : leurs fichiers passent avant ceux du dossier mods (wwe12_arena_pages.cpp).
    ModsGuarded("arènes ajoutées", [&] { Wwe12MountArenaSlots(fs, game_device, user_data_root_, mods); });
    ModsGuarded("écrans de la Chamber", [&] { Wwe12MountChamberScreens(fs, game_device, user_data_root_, mods); });
    auto overlay = std::make_unique<rex::filesystem::HostPathDevice>(game_device, mods, true);
    if (!overlay->Initialize() || !fs->RegisterOverlay(game_device, std::move(overlay))) {
      REXLOG_WARN("Mods : impossible d'utiliser {}", rex::path_to_utf8(mods));
      return;
    }
    REXLOG_INFO("Mods : les fichiers de {} remplacent ceux du jeu", rex::path_to_utf8(mods));
    // Le menu principal gagne une 8e entrée QUITTER (wwe12_menu_patch.cpp), servie après les
    // mods : un menu.pac posé dans mods\ garde la priorité.
    Wwe12MountMenuPatch(fs, game_device, user_data_root_);
  }

  // The overlay's font atlas, before it is built: the I Quit images of a motions mod ride in it.
  void OnConfigureFonts(ImFontAtlas* atlas) override { Wwe12IQuitFonts(atlas); }

#if defined(SVR_NATIVE_RENDERER)
  // Le device plume dessine les overlays ImGui au moment du Present.
  std::unique_ptr<rex::ui::ImmediateDrawer> OnCreateImmediateDrawer() override {
    auto drawer = std::make_unique<bd::gpu::ImGuiOverlayDrawer>();
    Wwe12OverlayPictures(drawer.get());
    return drawer;
  }

  void OnPreLaunchModule() override {
    if (!bd::gpu::Video::CreateHostDevice(window())) {
      REXLOG_ERROR("Rendu natif : échec de création du device hôte");
      // Sans device le jeu tournait quand même, fenêtre noire et sans explication (Intel HD 5500 :
      // pas de Vulkan sous Windows). On le dit au joueur, puis on quitte.
      if (Wwe12TryNextBackend()) {
        REXLOG_ERROR("Rendu natif : API indisponible, AUTO passe à l'exe suivant");
      } else {
        Wwe12ShowVulkanError();
#if defined(__ANDROID__)
        Wwe12AndroidWriteError(
            "The game could not start the graphics.\n\nMost often the graphics driver lacks Vulkan "
            "features the game needs (bufferDeviceAddress and descriptorIndexing): the phone's own "
            "driver on many Snapdragon 845/855/870 phones does. Try a recent Turnip driver made for "
            "Adreno 6xx/7xx (Driver used by the game, in the launcher). Then tap SHARE LAST LOG and "
            "send the log with your phone model.");
#endif
        REXLOG_ERROR("Rendu natif : aucune API graphique disponible, arrêt");
      }
      std::_Exit(1);
    }
    // Present tourne sur le fil du jeu et ImGui sur le fil de l'interface : l'overlay est
    // dessiné de façon synchrone sur le fil de l'interface dans l'image présentée.
    bd::gpu::Video::SetOverlayDrawHook([this](plume::RenderCommandList* cmd,
                                              plume::RenderFramebuffer* fb, uint32_t w,
                                              uint32_t h) {
      if (!imgui_drawer() || !imgui_drawer()->HasDialogs())
        return;
      app_context().CallInUIThreadSynchronous([this, cmd, fb, w, h] {
        bd::gpu::ReblueUIDrawContext ctx(w, h, cmd, fb);
        imgui_drawer()->Draw(ctx);
      });
    });
    // OPTIONS > GRAPHICS (wwe12_graphics_menu.cpp): the game's own option pages, saved here.
    Wwe12GraphicsMenuInit(rex::filesystem::GetExecutableFolder() / "wwe12.toml");
    Wwe12JukeboxInit(rex::filesystem::GetExecutableFolder() / "wwe12.toml");  // OPTIONS > JUKEBOX
    Wwe12CpuAiInit(rex::filesystem::GetExecutableFolder() / "wwe12.toml");  // OPTIONS > GRAPHICS > CPU AI
    Wwe12DisplayInit(imgui_drawer());  // FPS counter (F2), CPU priority
    Wwe12DisplaySetPoster([this](std::function<void()> f) { app_context().CallInUIThread(std::move(f)); });
    Wwe12IQuitOverlayInit(imgui_drawer(), [this](std::function<void()> f) { app_context().CallInUIThread(std::move(f)); });  // I QUIT gauge (wwe12_iquit.cpp)
    Wwe12ArenaPagesInstallLabel(imgui_drawer(), [this](std::function<void()> f) { app_context().CallInUIThread(std::move(f)); });  // arena select: page label, LB / RB
    Wwe12PaintPagesInit(user_data_root_, imgui_drawer(), [this](std::function<void()> f) { app_context().CallInUIThread(std::move(f)); });  // Paint Tool: logo pages
    Wwe12KbdInit(window());  // physical keyboard in the game's letter grids (Create a Story...)
    Wwe12MouseMenusInit(window());  // the mouse in the menus (click A / B, wheel up / down)
    if (auto* input = static_cast<rex::input::InputSystem*>(runtime()->input_system())) {
      Wwe12ButtonsSetInput(input);
    }
  }

  void OnWindowPixelSizeChanged(uint32_t, uint32_t) override { bd::gpu::Video::RequestResize(); }
#endif

  // Override virtual hooks for customization:
  // void OnPostInitLogging() override {}
  // void OnLoadXexImage(std::string& xex_image) override {}
  // void OnPostSetup() override {}
  // void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {}
  // std::unique_ptr<rex::ui::ImGuiDialog> CreateAchievementsOverlay() override;
  // std::unique_ptr<rex::ui::AchievementNotificationDialog>
  // CreateAchievementNotificationDialog() override;
  // void OnShutdown() override {}

 private:
  std::filesystem::path user_data_root_;
};
