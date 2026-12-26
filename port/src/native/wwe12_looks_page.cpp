// SUPERSTAR LOOKS, the native page (2.0, Gameplay): a superstar of the game, one of his attires, and the Create a
// Superstar parts he wears on it. It writes superstar_looks.txt (wwe12_superstar_looks.cpp), read at the next start.
//
// Where: CREATE MODES > SUPERSTAR > SUPERSTAR LOOKS, after SUPERSTAR THREADS. The game's own table has rows with an
// empty text there, hidden (labels 42110-42118): the first one is used, so no id of the table moves. Its link 1304 is
// the IN-GAME OPTIONS page's; its script is swapped as OPTIONS > GRAPHICS' are (wwe12_graphics_menu.cpp).
//
// The page (tools/graphics_pages.py looks_source, on the 6-row frame of the game's HUD page): SUPERSTAR, ATTIRE, PART,
// MODEL, COLOR, ENTRANCE HAT / GLASSES. A row changed: the script calls UpdateInGameOptions(100 + kWwe12LooksPage + 1)
// and reads every row again. Page array: value i, enabled 6 + i, maximum 12 + i, 18 the row changed (1-6), 19 not
// saved yet. The part worn is shown at the right of the rows, the picture of the game's own CREATE A SUPERSTAR menus
// (its original color), in our overlay: the game's page has no place for one. The script says each frame that the page
// is used (+ 3); no word for 250 ms (fading out, a warning, the help): no picture.
//
// The file: lines the page doesn't manage (comments, caw=) stay as they are; the ones of an attire changed here are
// written again. The file it had before is kept as superstar_looks.bak.txt. The game's save is never touched.
#include "wwe12_superstar_looks.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <utility>

#ifndef WWE12_LOOKS_OFFLINE
#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/runtime.h>

#include <imgui.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>
#include <rex/ui/immediate_drawer.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"
#endif

namespace looks_file {

struct Part {
  int category = 0, record = 0, side = 0;
  std::vector<uint32_t> colours;  // RRGGBB, one per zone
};
struct Attire {
  std::vector<Part> parts;
  bool keep_props = false, caw = false;  // caw: a caw= line gives him clothes too (left as it is)
};
using Key = std::pair<int, int>;  // superstar, attire 1-4

struct File {
  struct Line {
    std::string text;
    Key owner{0, 0};  // (0: a line the page leaves alone)
  };
  std::vector<Line> lines;
  std::map<Key, Attire> attires;

  void Read(std::istream &in) {
    lines.clear();
    attires.clear();
    for (std::string line; std::getline(in, line);) {
      if (!line.empty() && line.back() == '\r')
        line.pop_back();
      std::istringstream words(line);
      Key key{0, 1};
      Part part;
      bool has_part = false, caw = false;
      std::string props;
      for (std::string w; words >> w && w[0] != '#';) {
        const size_t eq = w.find('=');
        const std::string k = w.substr(0, eq), v = eq == std::string::npos ? "" : w.substr(eq + 1);
        if (k == "superstar")
          key.first = atoi(v.c_str());
        else if (k == "attire")
          key.second = atoi(v.c_str());
        else if (k == "part") {
          const size_t c = v.find(':');
          part.category = atoi(v.c_str());
          part.record = c == std::string::npos ? -1 : atoi(v.c_str() + c + 1);
          has_part = part.category > 0 && part.record >= 0;
        } else if (k == "side")
          part.side = atoi(v.c_str());
        else if (k == "caw")
          caw = true;
        else if (k == "entrance_props")
          props = v;
        else if (k == "colour") {
          std::istringstream cs(v);
          for (std::string c; std::getline(cs, c, ',') && part.colours.size() < 4;)
            part.colours.push_back(uint32_t(strtoul(c.c_str(), nullptr, 16)) & 0xFFFFFF);
        }
      }
      Line out{line, {0, 0}};
      if (key.first > 0 && key.second >= 1 && key.second <= 4) {
        Attire &a = attires[key];
        if (props == "keep" || props == "remove")
          a.keep_props = props == "keep";
        if (caw)
          a.caw = true;
        else if (has_part || !props.empty())
          out.owner = key;
        if (has_part && !caw)
          a.parts.push_back(part);
      }
      lines.push_back(std::move(out));
    }
  }

  std::string Write(const std::set<Key> &changed) const {
    std::string out;
    for (const auto &l : lines)
      if (!l.owner.first || !changed.count(l.owner))
        out += l.text + "\n";
    for (const Key &k : changed) {
      const auto it = attires.find(k);
      if (it == attires.end())
        continue;
      const Attire &a = it->second;
      char buf[96];
      const auto head = [&] {
        snprintf(buf, sizeof(buf), "superstar=%d attire=%d", k.first, k.second);
        return std::string(buf);
      };
      for (const Part &p : a.parts) {
        out += head();
        snprintf(buf, sizeof(buf), " part=%d:%d", p.category, p.record);
        out += buf;
        for (size_t c = 0; c < p.colours.size(); ++c) {
          snprintf(buf, sizeof(buf), "%s%06x", c ? "," : " colour=", unsigned(p.colours[c]));
          out += buf;
        }
        if (p.side)
          out += " side=" + std::to_string(p.side);
        out += "\n";
      }
      if ((!a.parts.empty() || a.caw) && a.keep_props)
        out += head() + " entrance_props=keep\n";
    }
    return out;
  }
};

}  // namespace looks_file

#ifndef WWE12_LOOKS_OFFLINE

REXCVAR_DECLARE(bool, wwe12_superstar_looks);
REXCVAR_DECLARE(uint32_t, user_language);
REX_EXTERN(__imp__sub_82A32DB8);  // a superstar: a woman?
REX_EXTERN(__imp__sub_82A339B0);  // a superstar's record: his overall (0: a referee, an announcer...)

rex::ui::ImGuiDrawer *Wwe12OverlayDrawer();      // wwe12_iquit.cpp
void Wwe12OverlayPost(std::function<void()> f);  // wwe12_iquit.cpp: runs f on the UI thread
void Wwe12DisplayNotice(std::string text, double seconds);  // wwe12_display.cpp: a text on screen

namespace {

#include "wwe12_looks_page.inc"

using looks_file::Attire;
using looks_file::Key;
using looks_file::Part;

constexpr int kRows = 6;
enum Row { kStar, kAttire, kPart, kModel, kColour, kProps };
constexpr u32 kLabelText = kWwe12LooksText + 1, kValueText = kWwe12LooksText + 10;
constexpr u32 kHintText = kWwe12LooksText + 20;
constexpr u32 kRoster = 0x8317FA08u, kRosterIndex = 0x8307B5E0u;  // the save's records, number -> index

// ---- texts (EN, FR, DE, ES, IT) ----
struct Texts {
  const char *title, *label[kRows], *none, *original, *custom, *remove, *keep, *saved, *failed, *part[17], *hint;
};
constexpr Texts kTexts[] = {
    {"SUPERSTAR LOOKS",
     {"SUPERSTAR", "ATTIRE", "PART", "MODEL", "COLOR", "ENTRANCE HAT / GLASSES"},
     "NONE", "ORIGINAL", "CUSTOM", "REMOVE", "KEEP",
     "Superstar looks saved. Restart the game to see them.", "Superstar looks: the file could not be saved.",
     {"HATS", "GLASSES", "HORNS", "OTHER HEADWEAR", "PIERCINGS", "BEARDS", "SHIRTS", "JACKETS", "OUTFITS",
      "BODY ACCESSORIES", "ELBOW PADS", "ARMS & WRISTS", "HANDS", "PANTS", "BELTS", "KNEE PADS", "BOOTS & SHOES"},
     "SAVE, THEN RESTART THE GAME TO SEE IT"},
    {"LOOKS DES SUPERSTARS",
     {"SUPERSTAR", "TENUE", "PI\xC3\x88" "CE", "MOD\xC3\x88LE", "COULEUR", "CHAPEAU / LUNETTES D'ENTR\xC3\x89" "E"},
     "AUCUN", "D'ORIGINE", "PERSONNALIS\xC3\x89" "E", "RETIRER", "GARDER",
     "Looks enregistr\xC3\xA9s. Relancez le jeu pour les voir.", "Looks : le fichier n'a pas pu \xC3\xAAtre enregistr\xC3\xA9.",
     {"CHAPEAUX", "LUNETTES", "CORNES", "AUTRES COIFFES", "PIERCINGS", "BARBES", "HAUTS", "VESTES", "ENSEMBLES",
      "ACCESSOIRES DE CORPS", "COUDI\xC3\x88RES", "BRAS & POIGNETS", "MAINS", "PANTALONS", "CEINTURES",
      "GENOUILL\xC3\x88RES", "BOTTES & CHAUSSURES"},
     "ENREGISTREZ, PUIS RELANCEZ LE JEU"},
    {"SUPERSTAR-LOOKS",
     {"SUPERSTAR", "OUTFIT", "TEIL", "MODELL", "FARBE", "HUT / BRILLE BEIM EINZUG"},
     "KEINE", "ORIGINAL", "EIGENE", "ENTFERNEN", "BEHALTEN",
     "Looks gespeichert. Starte das Spiel neu, um sie zu sehen.", "Looks: Die Datei konnte nicht gespeichert werden.",
     {"H\xC3\x9CTE", "BRILLEN", "H\xC3\x96RNER", "ANDERE KOPFTEILE", "PIERCINGS", "B\xC3\x84RTE", "OBERTEILE", "JACKEN",
      "GANZE OUTFITS", "K\xC3\x96RPER-ACCESSOIRES", "ELLBOGENSCHONER", "ARME & HANDGELENKE", "H\xC3\x84NDE", "HOSEN",
      "G\xC3\x9CRTEL", "KNIESCHONER", "STIEFEL & SCHUHE"},
     "SPEICHERN, DANN DAS SPIEL NEU STARTEN"},
    {"LOOKS DE SUPERSTARS",
     {"SUPERSTAR", "TRAJE", "PIEZA", "MODELO", "COLOR", "SOMBRERO / GAFAS DE ENTRADA"},
     "NINGUNO", "ORIGINAL", "PERSONALIZADO", "QUITAR", "CONSERVAR",
     "Looks guardados. Reinicia el juego para verlos.", "Looks: no se pudo guardar el archivo.",
     {"SOMBREROS", "GAFAS", "CUERNOS", "OTROS (CABEZA)", "PIERCINGS", "BARBAS", "CAMISAS", "CHAQUETAS", "TRAJES",
      "ACCESORIOS", "CODERAS", "BRAZOS Y MU\xC3\x91" "ECAS", "MANOS", "PANTALONES", "CINTURONES", "RODILLERAS", "CALZADO"},
     "GUARDA Y REINICIA EL JUEGO PARA VERLO"},
    {"LOOK DELLE SUPERSTAR",
     {"SUPERSTAR", "TENUTA", "PEZZO", "MODELLO", "COLORE", "CAPPELLO / OCCHIALI D'ENTRATA"},
     "NESSUNO", "ORIGINALE", "PERSONALIZZATO", "TOGLI", "TIENI",
     "Look salvati. Riavvia il gioco per vederli.", "Look: impossibile salvare il file.",
     {"CAPPELLI", "OCCHIALI", "CORNA", "ALTRO (TESTA)", "PIERCING", "BARBE", "MAGLIE", "GIACCHE", "COMPLETI", "ACCESSORI",
      "GOMITIERE", "BRACCIA E POLSI", "MANI", "PANTALONI", "CINTURE", "GINOCCHIERE", "SCARPE"},
     "SALVA E RIAVVIA IL GIOCO PER VEDERLO"},
};
constexpr int kParts = 17;
constexpr int kCategory[2][kParts] = {  // men, women (the shirts' and the pants' lists differ)
    {16, 18, 19, 20, 44, 14, 22, 24, 25, 45, 26, 27, 28, 31, 48, 33, 35},
    {16, 18, 19, 20, 44, 14, 21, 24, 25, 45, 26, 27, 28, 32, 48, 33, 35}};

int Lang() {
  switch (REXCVAR_GET(user_language)) {
  case 3: return 2;
  case 4: return 1;
  case 5: return 3;
  case 6: return 4;
  default: return 0;
  }
}
const Texts &T() { return kTexts[Lang()]; }

struct Colour {
  uint32_t rgb;
  const char *name[5];
};
constexpr Colour kColours[] = {
    {0xF0F0F0, {"WHITE", "BLANC", "WEISS", "BLANCO", "BIANCO"}},
    {0x909090, {"GRAY", "GRIS", "GRAU", "GRIS", "GRIGIO"}},
    {0x303030, {"BLACK", "NOIR", "SCHWARZ", "NEGRO", "NERO"}},
    {0xA02020, {"RED", "ROUGE", "ROT", "ROJO", "ROSSO"}},
    {0x601818, {"DARK RED", "ROUGE FONC\xC3\x89", "DUNKELROT", "ROJO OSCURO", "ROSSO SCURO"}},
    {0xD07020, {"ORANGE", "ORANGE", "ORANGE", "NARANJA", "ARANCIONE"}},
    {0xD8C030, {"YELLOW", "JAUNE", "GELB", "AMARILLO", "GIALLO"}},
    {0xC09A40, {"GOLD", "DOR\xC3\x89", "GOLD", "DORADO", "ORO"}},
    {0x70C050, {"LIGHT GREEN", "VERT CLAIR", "HELLGR\xC3\x9CN", "VERDE CLARO", "VERDE CHIARO"}},
    {0x207030, {"GREEN", "VERT", "GR\xC3\x9CN", "VERDE", "VERDE"}},
    {0x60A0D8, {"LIGHT BLUE", "BLEU CLAIR", "HELLBLAU", "AZUL CLARO", "AZZURRO"}},
    {0x203F90, {"BLUE", "BLEU", "BLAU", "AZUL", "BLU"}},
    {0x602880, {"PURPLE", "VIOLET", "LILA", "MORADO", "VIOLA"}},
    {0xE080B0, {"PINK", "ROSE", "ROSA", "ROSA", "ROSA"}},
    {0x6A4424, {"BROWN", "MARRON", "BRAUN", "MARR\xC3\x93N", "MARRONE"}},
};
constexpr int kColourCount = int(std::size(kColours));

// ---- what the page shows (game thread) ----
struct Star {
  int number = 0;
  std::string name;
};
std::vector<Star> g_stars;
int g_star = 0, g_attire = 0, g_part = 0;  // indexes: g_stars, his attires, kCategory
bool g_woman = false;
std::vector<int> g_attires;  // of that superstar, 0-3
looks_file::File g_file;
std::set<Key> g_changed;
std::string g_value[kRows];

// ---- the picture of the part worn ----
struct Picture {
  int w = 0, h = 0;  // 0: none
  std::vector<uint8_t> rgba;
};
std::mutex g_picture_mutex;
Picture g_picture;                     // (g_picture_mutex)
// The textures no more shown, freed by the game thread at the page's next frame, never here in the overlay: freeing one
// takes the renderer's lock, which the frame being presented holds while it waits for the overlay (the game froze at
// the first MODEL changed, the user's test of 2026-12-23). Making one takes no lock. (g_picture_mutex; not destroyed)
std::vector<std::unique_ptr<rex::ui::ImmediateTexture>> &g_picture_old = *new std::vector<std::unique_ptr<rex::ui::ImmediateTexture>>;
std::atomic<int> g_picture_no{0};      // a new one: + 1
std::atomic<int64_t> g_frame_ms{0};    // the page's last frame
std::atomic<bool> g_picture_up{false};
std::atomic<rex::ui::ImmediateDrawer *> g_pictures{nullptr};

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

class PictureOverlay final : public rex::ui::ImGuiDialog {
 public:
  explicit PictureOverlay(rex::ui::ImGuiDrawer *drawer) : ImGuiDialog(drawer) {}
  ~PictureOverlay() override {
    std::lock_guard<std::mutex> lock(g_picture_mutex);
    if (picture_)
      g_picture_old.push_back(std::move(picture_));
  }

 protected:
  void OnClose() override { g_picture_up = false; }
  void OnDraw(ImGuiIO &io) override {
    const int64_t idle = NowMs() - g_frame_ms.load();
    if (idle > 5000) {
      Close();
      return;
    }
    if (idle > 250)
      return;
    // (made here, while the frame is drawn, as the drawer asks)
    if (const int no = g_picture_no.load(); no != no_) {
      std::lock_guard<std::mutex> lock(g_picture_mutex);
      rex::ui::ImmediateDrawer *d = g_pictures.load();
      if (picture_)
        g_picture_old.push_back(std::move(picture_));
      picture_ = nullptr;
      if (d && g_picture.w)
        picture_ = d->CreateTexture(uint32_t(g_picture.w), uint32_t(g_picture.h), rex::ui::ImmediateTextureFilter::kLinear,
                                    false, g_picture.rgba.data());
      no_ = no;
    }
    if (!picture_)
      return;
    // The game's picture on screen (16:9, centered); there, the free place at the right of the rows (user's shot of
    // 2026-12-23: the rows end at 1385 of 1920, their lines from 640 to 930 of 1080, the frame at 1728).
    const float k = std::min(io.DisplaySize.x / 1920.f, io.DisplaySize.y / 1080.f);
    const float x0 = io.DisplaySize.x * 0.5f - 960.f * k, y0 = io.DisplaySize.y * 0.5f - 540.f * k;
    const ImVec2 a(x0 + 1425 * k, y0 + 645 * k), b(x0 + 1705 * k, y0 + 925 * k);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    dl->AddImage(ImTextureRef(reinterpret_cast<ImTextureID>(picture_.get())), a, b);
    dl->AddRect(a, b, IM_COL32(255, 255, 255, 200), 0.f, 0, std::max(1.f, 2.f * k));
  }

 private:
  std::unique_ptr<rex::ui::ImmediateTexture> picture_;
  int no_ = -1;
};

void ShowPicture(int category, int record) {  // record -1: none
  static std::pair<int, int> s_shown{-1, -1};
  if (s_shown == std::pair{category, record})
    return;
  s_shown = {category, record};
  Picture p;
  if (record >= 0 && !Wwe12LooksPicture(category, record, p.w, p.h, p.rgba)) {
    BD_WARN("[looks page] no picture of part {} {}", category, record);
    p = {};
  }
  std::lock_guard<std::mutex> lock(g_picture_mutex);
  g_picture = std::move(p);
  ++g_picture_no;
}

u32 OwnedState(u32 number) {  // (as the select screen reads it: wwe12_roster_probe.cpp)
  const u32 obj = bd::mem::try_load<u32>(0x8322E238u);
  if (!obj)
    return 0;
  const u32 entries = bd::mem::try_load<u32>(obj + 164 + 4), count = bd::mem::try_load<u32>(obj + 164 + 12);
  for (u32 i = 0; i < count && i < 4096 && entries; ++i) {
    const u32 e = entries + i * 16;
    if (bd::mem::try_load<u32>(e) == 1 && bd::mem::try_load<u32>(e + 4) == number && bd::mem::try_load<u32>(e + 8) == 0)
      return bd::mem::try_load<u32>(e + 12);
  }
  return 0;
}

std::string NameOf(u32 number) {
  const u32 roster = bd::mem::try_load<u32>(kRoster), index = bd::mem::try_load<u16>(kRosterIndex + number * 2);
  std::string name;
  for (u32 i = 0; roster && index < 373 && i < 40; ++i) {
    const char c = char(bd::mem::try_load<u8>(roster + index * 286 + 178 + i));
    if (!c)
      break;
    name += char(std::toupper(static_cast<unsigned char>(c)));
  }
  return name == "0" ? std::string() : name;
}

const std::vector<int> &AttiresOf(int number) {
  static std::map<int, std::vector<int>> s_known;
  const auto it = s_known.find(number);
  return it != s_known.end() ? it->second : (s_known[number] = Wwe12LooksAttires(number));
}

const std::vector<int> &Models() {
  static std::map<std::pair<int, bool>, std::vector<int>> s_known;
  const std::pair<int, bool> key{kCategory[g_woman][g_part], g_woman};
  const auto it = s_known.find(key);
  return it != s_known.end() ? it->second : (s_known[key] = Wwe12LooksRecords(key.first, g_woman));
}

void FindStars(const PPCContext &ctx, u8 *base) {
  g_stars.clear();
  for (u32 n = 50; n < 373; ++n) {
    const std::string name = NameOf(n);
    if (name.empty() || (n < 100 && OwnedState(n) != 2) || AttiresOf(int(n)).empty())
      continue;
    PPCContext x = ctx;
    x.r3.u64 = bd::mem::try_load<u32>(kRoster) + bd::mem::try_load<u16>(kRosterIndex + n * 2) * 286u;  // his record
    __imp__sub_82A339B0(x, base);
    if (!x.r3.u32)
      continue;
    g_stars.push_back({int(n), name});
  }
  std::stable_sort(g_stars.begin(), g_stars.end(), [](const Star &a, const Star &b) { return a.name < b.name; });
}

Key Now() { return {g_stars[g_star].number, g_attires.empty() ? 1 : g_attires[g_attire] + 1}; }

Part *Worn() {
  const auto it = g_file.attires.find(Now());
  if (it == g_file.attires.end())
    return nullptr;
  for (Part &p : it->second.parts)
    if (p.category == kCategory[g_woman][g_part])
      return &p;
  return nullptr;
}

void ChooseStar(const PPCContext &ctx, u8 *base) {
  g_attires = AttiresOf(g_stars[g_star].number);
  g_attire = 0;
  PPCContext x = ctx;
  x.r3.u64 = u32(g_stars[g_star].number);
  __imp__sub_82A32DB8(x, base);
  g_woman = x.r3.u32 != 0;
}

// The color row: 0 the part's own, then kColours; one more for a color typed in the file.
int ColourIndex(const Part &p) {
  if (p.colours.empty() || p.colours[0] == 0xFFFFFF)
    return 0;
  for (int i = 0; i < kColourCount; ++i)
    if (kColours[i].rgb == p.colours[0])
      return i + 1;
  return kColourCount + 1;
}

void Fill(u32 array) {
  int v[kRows] = {}, on[kRows] = {1, 1, 1, 1, 0, 0}, most[kRows] = {};
  if (g_stars.empty()) {
    std::fill(std::begin(on), std::end(on), 0);
    for (auto &s : g_value)
      s = "-";
  } else {
    const Texts &t = T();
    const auto &models = Models();
    const Part *p = Worn();
    v[kStar] = g_star, most[kStar] = int(g_stars.size()) - 1, g_value[kStar] = g_stars[g_star].name;
    v[kAttire] = g_attire, most[kAttire] = int(g_attires.size()) - 1, g_value[kAttire] = std::to_string(Now().second);
    v[kPart] = g_part, most[kPart] = kParts - 1, g_value[kPart] = t.part[g_part];
    most[kModel] = int(models.size());
    g_value[kModel] = t.none;
    g_value[kColour] = "-";
    if (p) {
      const auto at = std::find(models.begin(), models.end(), p->record);
      if (at == models.end()) {  // (one typed in the file, the other gender's...)
        v[kModel] = ++most[kModel];
        g_value[kModel] = t.custom;
      } else {
        v[kModel] = int(at - models.begin()) + 1;
        g_value[kModel] = std::to_string(v[kModel]) + " / " + std::to_string(models.size());
      }
      const int c = ColourIndex(*p);
      on[kColour] = 1, v[kColour] = c, most[kColour] = std::max(kColourCount, c);
      g_value[kColour] = c == 0 ? t.original : c <= kColourCount ? kColours[c - 1].name[Lang()] : t.custom;
    }
    const auto it = g_file.attires.find(Now());
    const bool any = it != g_file.attires.end() && (!it->second.parts.empty() || it->second.caw);
    on[kProps] = any, most[kProps] = 1, v[kProps] = any && it->second.keep_props;
    g_value[kProps] = !any ? "-" : it->second.keep_props ? t.keep : t.remove;
  }
  const Part *worn = g_stars.empty() ? nullptr : Worn();
  ShowPicture(worn ? worn->category : 0, worn ? worn->record : -1);
  for (u32 r = 0; r < kRows; ++r) {
    bd::mem::store<u32>(array + r * 4, u32(v[r]));
    bd::mem::store<u32>(array + (kRows + r) * 4, u32(on[r]));
    bd::mem::store<u32>(array + (2 * kRows + r) * 4, u32(most[r]));
  }
  bd::mem::store<u32>(array + (3 * kRows + 1) * 4, g_changed.empty() ? 0 : 1);
}

std::filesystem::path FilePath() { return Wwe12LooksFolder() / "superstar_looks.txt"; }

void ReadFile() {
  g_changed.clear();
  g_file = {};
  std::ifstream f(FilePath(), std::ios::binary);
  if (f)
    g_file.Read(f);
}

// The new file written beside, the one before kept, then put in its place.
bool SaveFile() {
  const auto path = FilePath(), fresh = Wwe12LooksFolder() / "superstar_looks.new.txt",
             before = Wwe12LooksFolder() / "superstar_looks.bak.txt";
  std::error_code ec;
  {
    std::ofstream f(fresh, std::ios::binary | std::ios::trunc);
    const std::string text = g_file.Write(g_changed);
    f.write(text.data(), std::streamsize(text.size()));
    f.flush();
    if (!f)
      return false;
  }
  if (std::filesystem::exists(path, ec)) {
    std::filesystem::copy_file(path, before, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec)
      return false;
  }
  std::filesystem::rename(fresh, path, ec);
  return !ec;
}

void Change(int row, int v, const PPCContext &ctx, u8 *base) {
  if (g_stars.empty())
    return;
  if (row == kStar) {
    g_star = std::clamp(v, 0, int(g_stars.size()) - 1);
    ChooseStar(ctx, base);
    return;
  }
  if (row == kAttire) {
    g_attire = std::clamp(v, 0, std::max(0, int(g_attires.size()) - 1));
    return;
  }
  if (row == kPart) {
    g_part = std::clamp(v, 0, kParts - 1);
    return;
  }
  Attire &a = g_file.attires[Now()];
  Part *p = Worn();
  if (row == kModel) {
    const auto &models = Models();
    if (v <= 0) {
      const int category = kCategory[g_woman][g_part];
      a.parts.erase(std::remove_if(a.parts.begin(), a.parts.end(), [&](const Part &q) { return q.category == category; }),
                    a.parts.end());
    } else if (v <= int(models.size())) {
      if (!p) {
        a.parts.push_back({});
        p = &a.parts.back();
        p->category = kCategory[g_woman][g_part];
      }
      p->record = models[v - 1];
    } else {
      return;
    }
  } else if (row == kColour && p) {
    if (v > kColourCount)
      return;
    if (v <= 0 && p->colours.size() <= 1)
      p->colours.clear();
    else if (p->colours.empty())
      p->colours.push_back(kColours[v - 1].rgb);
    else  // (the other zones' colors, typed in the file, stay)
      p->colours[0] = v <= 0 ? 0xFFFFFF : kColours[v - 1].rgb;
  } else if (row == kProps) {
    a.keep_props = v == 1;
  } else {
    return;
  }
  g_changed.insert(Now());
}

}  // namespace

void Wwe12OverlayPictures(rex::ui::ImmediateDrawer *drawer) { g_pictures = drawer; }

bool Wwe12LooksMenuEnabled() { return REXCVAR_GET(wwe12_superstar_looks) && !Wwe12LooksFolder().empty(); }

const uint8_t *Wwe12LooksPageScript(size_t *size) {
  *size = sizeof(kLooksPage);
  return kLooksPage;
}

void Wwe12LooksPageInit(uint32_t array, const PPCContext &ctx, uint8_t *base) {
  const int number = g_star < int(g_stars.size()) ? g_stars[g_star].number : 0, attire = g_attire;
  ReadFile();
  FindStars(ctx, base);
  // the superstar shown last time, else the first one with a look, else the first
  const int want = number ? number : g_file.attires.empty() ? 0 : g_file.attires.begin()->first.first;
  g_star = 0;
  for (int i = 0; i < int(g_stars.size()); ++i)
    if (g_stars[i].number == want)
      g_star = i;
  if (!g_stars.empty()) {
    ChooseStar(ctx, base);
    if (number == want)
      g_attire = std::clamp(attire, 0, std::max(0, int(g_attires.size()) - 1));
  }
  Fill(array);
  if (!g_stars.empty()) {  // (the pictures' file read now, not at the first part shown)
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
    Wwe12LooksPicture(kCategory[g_woman][0], 0, w, h, rgba);
  }
  BD_INFO("[looks page] open: {} superstars, {} attire(s) in superstar_looks.txt, {} shown", g_stars.size(),
          g_file.attires.size(), g_stars.empty() ? "nobody" : g_stars[g_star].name);
}

void Wwe12LooksPageUpdate(int what, uint32_t array, const PPCContext &ctx, uint8_t *base) {
  if (what == 1) {
    const int row = int(bd::mem::load<u32>(array + 3 * kRows * 4)) - 1;
    if (row >= 0 && row < kRows)
      Change(row, int(bd::mem::load<u32>(array + u32(row) * 4)), ctx, base);
    Fill(array);
    return;
  }
  if (what == 2) {
    ReadFile();
    Fill(array);
    return;
  }
  if (what == 3) {
    g_frame_ms = NowMs();
    std::vector<std::unique_ptr<rex::ui::ImmediateTexture>> old;
    {
      std::lock_guard<std::mutex> lock(g_picture_mutex);
      old.swap(g_picture_old);
    }
    old.clear();  // (their memory waits for the GPU, PlumeImmediateTexture)
    if (!g_picture_up.load() && Wwe12OverlayDrawer() && !g_picture_up.exchange(true))
      Wwe12OverlayPost([] {
        if (rex::ui::ImGuiDrawer *d = Wwe12OverlayDrawer())
          new PictureOverlay(d);  // deletes itself 5 s after the page's last frame
        else
          g_picture_up = false;
      });
    return;
  }
  if (g_changed.empty())
    return;
  const bool ok = SaveFile();
  BD_INFO("[looks page] {} attire(s) changed: superstar_looks.txt {}", g_changed.size(), ok ? "saved" : "NOT saved");
  Wwe12DisplayNotice(ok ? T().saved : T().failed, 5.0);
  if (ok)
    g_changed.clear();
}

std::string Wwe12LooksText(uint32_t id) {
  if (id == kWwe12LooksText)
    return T().title;
  if (id == kHintText)
    return T().hint;
  if (id >= kLabelText && id < kLabelText + kRows)
    return T().label[id - kLabelText];
  if (id >= kValueText && id < kValueText + kRows)
    return g_value[id - kValueText];
  return {};
}

void Wwe12LooksMenu(PPCContext &ctx) {
  if (!Wwe12LooksMenuEnabled() || !bd::mem::ready())
    return;
  // (the table's layout: wwe12_cpu_ai.cpp Wwe12CpuAiBalancingMenu)
  constexpr u32 kRec = 0x74, kHead = 0x28;
  constexpr u32 kLabel = 0x00, kParent = 0x38, kHide = 0x40, kLink = 0x54, kLink2 = 0x58;
  const u32 table = ctx.r4.u32, size = ctx.r5.u32;
  if (!table || size < kHead + 2 * kRec)
    return;
  const u32 n = std::min(bd::mem::load<u32>(table + 4), (size - kHead) / kRec);
  for (u32 i = 0; i + 1 < n; ++i) {
    const u32 threads = table + kHead + i * kRec, row = threads + kRec;
    if (bd::mem::load<u32>(threads + kLabel) != 41111 || bd::mem::load<u32>(row + kLabel) != 42110 ||
        bd::mem::load<u32>(row + kParent) != bd::mem::load<u32>(threads + kParent) ||
        !(bd::mem::load<u32>(row + kHide) & 0x00010000))
      continue;
    bd::mem::store<u32>(row + kLabel, kWwe12LooksText);
    bd::mem::store<u32>(row + kHide, 0);
    bd::mem::store<u32>(row + kLink, 1304);
    bd::mem::store<u32>(row + kLink2, 2);
    BD_INFO("[looks page] menu: SUPERSTAR LOOKS after SUPERSTAR THREADS (record {})", i + 1);
    return;
  }
}

#endif
