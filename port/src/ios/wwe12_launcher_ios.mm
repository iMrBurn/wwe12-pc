// iOS launcher: the screen shown before the game starts, with the PC launcher's look (ios_ui.h): a home
// page (logo, PLAY, menu) and pages for the game's installation, settings, controls, saves and mods
// (DISCOVERY, installed .svrmod mods, textures, DLC: ios_mods.h and ios_community.h).
// Adapted from the launcher of Ke619's SvR 2011 iOS port (MIT, https://github.com/Ke619/WWE-SvR11-IOS),
// whose Import-folder idea is kept on purpose: LiveContainer users can't rely on the Files app picker
// inside the container, so a disc image or DLC package copied to Documents/Import shows up here with
// an Install / Add button. The same actions are also offered through the system file picker.
// A file named skip_launcher in Documents turns the launcher off.
//
// What the game itself reads (port/src/wwe12_app.h, wwe12_dlc.cpp): the disc image as
// Documents/game/<name>.iso, DLC packages in Documents/dlc, installed by the game at its next start.
#import <AVFoundation/AVFoundation.h>
#import <Metal/Metal.h>
#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <dirent.h>
#include <fcntl.h>
#include <strings.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <unistd.h>

#include "ios_community.h"
#include "ios_mods.h"
#include "ios_ui.h"

static const uint32_t kTitleId = 0x54510890;  // WWE '12
static const uint64_t kSector = 2048;
static const uint64_t kBases[] = {0, 0x18300000ULL, 0xFD90000ULL, 0x2080000ULL};  // XISO, XGD2, XGD1, XGD3

// ---- paths and small helpers ----

static std::string Docs() {
  const char* home = getenv("HOME");
  return std::string(home ? home : "") + "/Documents";
}
static std::string GameDir() { return Docs() + "/game"; }
static std::string DlcDir() { return Docs() + "/dlc"; }
static std::string ImportDir() { return Docs() + "/Import"; }
static NSString* NS(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()]; }

static bool IsFile(const std::string& p, uint64_t* size = nullptr) {
  struct stat st;
  if (stat(p.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return false;
  if (size) *size = static_cast<uint64_t>(st.st_size);
  return true;
}
static bool EndsWith(const std::string& s, const char* suffix) {
  const size_t n = std::strlen(suffix);
  return s.size() >= n && strcasecmp(s.c_str() + s.size() - n, suffix) == 0;
}
static std::string SafeName(std::string n) {
  for (char& c : n) {
    if (c == '/' || c == '\\' || c == ':') c = '_';
  }
  if (n.empty() || n[0] == '.') n = "_" + n;
  return n;
}
static NSString* Human(uint64_t bytes) {
  if (bytes >= (1ULL << 30)) return [NSString stringWithFormat:@"%.1f GB", static_cast<double>(bytes) / 1073741824.0];
  if (bytes >= (1ULL << 20)) return [NSString stringWithFormat:@"%.0f MB", static_cast<double>(bytes) / 1048576.0];
  return [NSString stringWithFormat:@"%.0f KB", static_cast<double>(bytes) / 1024.0];
}
static uint64_t FreeBytes(const std::string& dir) {
  struct statfs s;
  if (statfs(dir.c_str(), &s) != 0) return 0;
  return static_cast<uint64_t>(s.f_bavail) * static_cast<uint64_t>(s.f_bsize);
}
static void MakeDir(const std::string& p) {
  [[NSFileManager defaultManager] createDirectoryAtPath:NS(p) withIntermediateDirectories:YES attributes:nil error:nil];
}

// Regular files directly in `dir`, sorted by name; ".part" and hidden files left out.
static std::vector<std::string> ListFiles(const std::string& dir) {
  std::vector<std::string> out;
  if (DIR* d = opendir(dir.c_str())) {
    while (const struct dirent* e = readdir(d)) {
      const std::string n = e->d_name;
      if (n.empty() || n[0] == '.' || EndsWith(n, ".part")) continue;
      if (IsFile(dir + "/" + n)) out.push_back(n);
    }
    closedir(d);
  }
  std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
    return strcasecmp(a.c_str(), b.c_str()) < 0;
  });
  return out;
}

static uint32_t Le16(const uint8_t* b) { return uint32_t(b[0]) | uint32_t(b[1]) << 8; }
static uint32_t Le32(const uint8_t* b) { return uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24; }
static uint32_t Be32(const uint8_t* b) { return uint32_t(b[3]) | uint32_t(b[2]) << 8 | uint32_t(b[1]) << 16 | uint32_t(b[0]) << 24; }

static bool Pread(int fd, uint64_t at, void* buf, size_t n) {
  uint8_t* p = static_cast<uint8_t*>(buf);
  while (n > 0) {
    const ssize_t r = pread(fd, p, n, static_cast<off_t>(at));
    if (r <= 0) return false;
    p += r;
    at += static_cast<uint64_t>(r);
    n -= static_cast<size_t>(r);
  }
  return true;
}

// ---- checking what the player picked ----

// An Xbox 360 disc image holding WWE '12: the XDVDFS partition (its magic at sector 32, at one of the
// usual offsets of a plain / XGD1 / XGD2 / XGD3 image), then default.xex's title ID in the root folder.
// Returns an error text, or "" when it is the game.
static std::string CheckDisc(int fd) {
  struct stat st;
  if (fstat(fd, &st) != 0) return "the file can't be read";
  const uint64_t size = static_cast<uint64_t>(st.st_size);
  for (uint64_t base : kBases) {
    const uint64_t at = base + 32 * kSector;
    uint8_t vd[28];
    if (at + sizeof(vd) > size || !Pread(fd, at, vd, sizeof(vd))) continue;
    if (std::memcmp(vd, "MICROSOFT*XBOX*MEDIA", 20) != 0) continue;
    const uint32_t rootSector = Le32(vd + 20), rootSize = Le32(vd + 24);
    if (rootSize == 0 || rootSize > (16u << 20)) return "the disc's file table is unreadable";
    std::vector<uint8_t> t(rootSize);
    if (!Pread(fd, base + uint64_t(rootSector) * kSector, t.data(), t.size())) return "the disc's file table is unreadable";
    size_t pos = 0;
    while (pos + 14 <= t.size()) {
      const size_t nameLen = t[pos + 13];
      if (Le16(&t[pos]) == 0xFFFF || nameLen == 0) {
        pos = (pos / kSector + 1) * kSector;
        continue;
      }
      if (pos + 14 + nameLen > t.size()) break;
      const std::string name(reinterpret_cast<const char*>(&t[pos + 14]), nameLen);
      if (strcasecmp(name.c_str(), "default.xex") == 0) {
        const uint64_t xexAt = base + uint64_t(Le32(&t[pos + 4])) * kSector;
        std::vector<uint8_t> h(4096);
        if (!Pread(fd, xexAt, h.data(), h.size()) || std::memcmp(h.data(), "XEX2", 4) != 0)
          return "default.xex can't be read";
        const uint32_t count = Be32(&h[20]);
        for (uint32_t i = 0; i < count && 24 + size_t(i) * 8 + 8 <= h.size(); ++i) {
          if (Be32(&h[24 + i * 8]) != 0x00040006) continue;  // execution info
          uint8_t info[24];
          if (!Pread(fd, xexAt + Be32(&h[24 + i * 8 + 4]), info, sizeof(info))) return "default.xex can't be read";
          const uint32_t id = Be32(info + 12);
          if (id == kTitleId) return "";
          char buf[96];
          std::snprintf(buf, sizeof(buf), "this is another game (its title ID is %08X)", id);
          return buf;
        }
        return "default.xex has no title ID";
      }
      pos = (pos + 14 + nameLen + 3) & ~size_t(3);
    }
    return "the image has no default.xex";
  }
  return "this isn't an Xbox 360 disc image";
}

// A WWE '12 DLC package (STFS: "CON " / "LIVE" / "PIRS", the title ID at 0x360, content type at 0x344;
// type 1 is a save, which is not DLC). Returns an error text, or "".
static std::string CheckDlc(int fd) {
  uint8_t h[0x364];
  if (!Pread(fd, 0, h, sizeof(h))) return "not a package";
  if (std::memcmp(h, "CON ", 4) != 0 && std::memcmp(h, "LIVE", 4) != 0 && std::memcmp(h, "PIRS", 4) != 0)
    return "not an Xbox 360 package";
  if (Be32(h + 0x360) != kTitleId) return "not a WWE '12 package";
  if (Be32(h + 0x344) == 1) return "that's a save, not DLC";
  return "";
}

// ---- copying ----

typedef void (^Report)(double fraction, NSString* text);

// Copies `from` (an open descriptor) to `to` through <to>.part. Returns "" or an error text.
static std::string CopyFd(int from, uint64_t size, const std::string& to, NSString* what, Report report) {
  MakeDir(to.substr(0, to.rfind('/')));
  const std::string part = to + ".part";
  const int out = open(part.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (out < 0) return "can't write " + to;
  std::vector<uint8_t> buf(8u << 20);
  uint64_t done = 0;
  while (done < size) {
    const size_t n = static_cast<size_t>(std::min<uint64_t>(buf.size(), size - done));
    if (!Pread(from, done, buf.data(), n)) {
      close(out);
      unlink(part.c_str());
      return "the file can't be read";
    }
    size_t off = 0;
    while (off < n) {
      const ssize_t w = write(out, buf.data() + off, n - off);
      if (w <= 0) {
        close(out);
        unlink(part.c_str());
        return "can't write (is the phone full?)";
      }
      off += static_cast<size_t>(w);
    }
    done += n;
    if (report) report(double(done) / double(size), [NSString stringWithFormat:@"%@ %d%% (%@ of %@)", what, int(done * 100 / size), Human(done), Human(size)]);
  }
  close(out);
  unlink(to.c_str());
  if (rename(part.c_str(), to.c_str()) != 0) return "can't write " + to;
  return "";
}

// ---- UI pieces ----

static UILabel* Label(NSString* text, CGFloat size, UIColor* color, BOOL bold) {
  UILabel* l = [[UILabel alloc] init];
  l.text = text;
  l.numberOfLines = 0;
  l.textColor = color;
  l.font = bold ? [UIFont boldSystemFontOfSize:size] : [UIFont systemFontOfSize:size];
  return l;
}

static UIButton* Button(NSString* title, BOOL filled, void (^onTap)(void)) {
  return Bar([title uppercaseString], 16.0, 38.0, filled ? W12_GOLD : W12_SURFACE2, filled ? W12_INK : W12_TEXT, onTap);
}

// The red brush stroke under a title.
static UIView* Brush(CGFloat width) {
  UIView* v = [[UIView alloc] init];
  v.backgroundColor = W12_RED;
  [v.widthAnchor constraintEqualToConstant:width].active = YES;
  [v.heightAnchor constraintEqualToConstant:4.0].active = YES;
  return v;
}

// ---- settings: Documents/wwe12.toml (flat "key = value" lines, the file the game reads; same keys as PC) ----

static std::string TomlPath() { return Docs() + "/wwe12.toml"; }

static std::string Trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
}

static std::vector<std::string> TomlLines() {
  std::vector<std::string> out;
  if (FILE* f = std::fopen(TomlPath().c_str(), "r")) {
    char line[1024];
    while (std::fgets(line, sizeof(line), f)) {
      std::string s(line);
      while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
      out.push_back(s);
    }
    std::fclose(f);
  }
  return out;
}

// True and the key's text of a line "key = value" (comments and sections do not count).
static bool TomlSplit(const std::string& line, std::string* key, std::string* value) {
  const std::string t = Trim(line);
  if (t.empty() || t[0] == '#' || t[0] == '[') return false;
  const size_t eq = t.find('=');
  if (eq == std::string::npos) return false;
  *key = Trim(t.substr(0, eq));
  *value = Trim(t.substr(eq + 1));
  return true;
}

static std::string TomlGet(const char* key, const char* fallback) {
  for (const std::string& l : TomlLines()) {
    std::string k, v;
    if (TomlSplit(l, &k, &v) && k == key) {
      if (v.size() >= 2 && v.front() == '"' && v.back() == '"') v = v.substr(1, v.size() - 2);
      return v;
    }
  }
  return fallback;
}

static void TomlSet(const char* key, const std::string& value) {
  std::vector<std::string> lines = TomlLines();
  bool done = false;
  for (std::string& l : lines) {
    std::string k, v;
    if (TomlSplit(l, &k, &v) && k == key) {
      l = std::string(key) + " = " + value;
      done = true;
    }
  }
  if (!done) lines.push_back(std::string(key) + " = " + value);
  if (FILE* f = std::fopen(TomlPath().c_str(), "w")) {
    for (const std::string& l : lines) std::fprintf(f, "%s\n", l.c_str());
    std::fclose(f);
  }
}

// Launchers up to 2.0 wrote wwe12_frame_mode without quotes. "original" and "60_entrances" then made the
// whole wwe12.toml unreadable to the game (every setting ignored, iPhone ones included: user logs
// 2026-12-27). Also puts the bundled file back when there is none ("Reset the settings", or a first
// start), so that PLAY never runs without the iPhone defaults. Called when the launcher opens a page
// and before PLAY.
static void TomlRepair() {
  NSFileManager* fm = [NSFileManager defaultManager];
  if (![fm fileExistsAtPath:NS(TomlPath())]) {
    NSString* bundled = [[NSBundle mainBundle] pathForResource:@"wwe12" ofType:@"toml"];
    if (bundled) [fm copyItemAtPath:bundled toPath:NS(TomlPath()) error:nil];
    return;
  }
  const std::string mode = TomlGet("wwe12_frame_mode", "");
  if (!mode.empty() && mode.find('"') == std::string::npos) TomlSet("wwe12_frame_mode", "\"" + mode + "\"");
}

// App-only settings (the on-screen controller): read by wwe12_touch_ios.mm.
static NSInteger PrefInt(NSString* key, NSInteger fallback) {
  NSNumber* n = [[NSUserDefaults standardUserDefaults] objectForKey:key];
  return n ? [n integerValue] : fallback;
}

// ---- cards, rows and controls ----

static UIStackView* Card(UIStackView* page, NSString* title) {
  UIStackView* inner = [[UIStackView alloc] init];
  inner.axis = UILayoutConstraintAxisVertical;
  inner.spacing = 12.0;
  inner.layoutMargins = UIEdgeInsetsMake(14, 16, 16, 16);
  inner.layoutMarginsRelativeArrangement = YES;
  inner.backgroundColor = [W12_SURFACE colorWithAlphaComponent:0.92];
  inner.layer.borderWidth = 1.0;
  inner.layer.borderColor = W12_LINE.CGColor;
  inner.clipsToBounds = YES;
  if (title.length) {
    UILabel* head = [[UILabel alloc] init];
    head.text = [title uppercaseString];
    head.font = Heading(18.0);
    head.textColor = W12_GOLD;
    [inner addArrangedSubview:head];
  }
  [page addArrangedSubview:inner];
  return inner;
}

static UIView* Row(NSString* title, UIView* control) {
  UILabel* l = Label(title, 15.0, W12_TEXT, NO);
  [l setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
  [control setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
  UIStackView* row = [[UIStackView alloc] initWithArrangedSubviews:@[ l, control ]];
  row.spacing = 12.0;
  row.alignment = UIStackViewAlignmentCenter;
  return row;
}

static UISegmentedControl* Segment(NSArray<NSString*>* items, NSInteger selected, void (^onChange)(NSInteger)) {
  UISegmentedControl* s = [[UISegmentedControl alloc] initWithItems:items];
  s.selectedSegmentIndex = selected;
  s.selectedSegmentTintColor = W12_GOLD;
  [s setTitleTextAttributes:@{NSForegroundColorAttributeName : W12_TEXT} forState:UIControlStateNormal];
  [s setTitleTextAttributes:@{NSForegroundColorAttributeName : W12_INK} forState:UIControlStateSelected];
  [s addAction:[UIAction actionWithHandler:^(__kindof UIAction* a) { onChange(((UISegmentedControl*)a.sender).selectedSegmentIndex); }]
      forControlEvents:UIControlEventValueChanged];
  return s;
}

static UISwitch* Toggle(BOOL on, void (^onChange)(BOOL)) {
  UISwitch* s = [[UISwitch alloc] init];
  s.on = on;
  s.onTintColor = W12_GOLD;
  [s addAction:[UIAction actionWithHandler:^(__kindof UIAction* a) { onChange(((UISwitch*)a.sender).isOn); }]
      forControlEvents:UIControlEventValueChanged];
  return s;
}

// Frame rate, the same three modes as the PC's GRAPHICS menu (native/wwe12_fps.cpp): the game's own
// rates, 60 fps in entrances and victory scenes, or its own 30 fps mode everywhere. On the iPhone 30
// is the steady one: the phone lowers its clocks after a couple of minutes of play (log 019,
// 2026-11-18: the same frame cost 1.8x more CPU time after two minutes), and half the frames leaves
// room for that. Both keys are written, as the PC menu does, since wwe12_frame_mode wins over
// wwe12_60fps and an older wwe12.toml may hold either.
static UIView* FrameRateRow() {
  const std::string mode = TomlGet("wwe12_frame_mode", "");
  NSInteger sel = 0;
  if (mode == "30") {
    sel = 2;
  } else if (mode == "60_entrances" || mode == "60") {
    sel = 1;
  } else if (mode != "original" && TomlGet("wwe12_60fps", "false") == "true") {
    sel = 1;
  }
  return Row(@"Frame rate", Segment(@[ @"Original", @"60 in scenes", @"30 everywhere" ], sel, ^(NSInteger i) {
               static const char* kModes[] = {"\"original\"", "\"60_entrances\"", "\"30\""};
               TomlSet("wwe12_frame_mode", kModes[i]);
               TomlSet("wwe12_60fps", i == 1 ? "true" : "false");
             }));
}

// A row with a choice stored in wwe12.toml: `values` are the toml texts, in the order of `names`.
static UIView* TomlChoice(NSString* title, const char* key, NSArray<NSString*>* names, NSArray<NSString*>* values,
                          const char* fallback) {
  const std::string now = TomlGet(key, fallback);
  NSInteger sel = -1;
  for (NSUInteger i = 0; i < values.count; ++i) {
    if (now == [values[i] UTF8String]) sel = static_cast<NSInteger>(i);
  }
  const std::string k = key;
  return Row(title, Segment(names, sel, ^(NSInteger i) { TomlSet(k.c_str(), [values[i] UTF8String]); }));
}

static UIView* TomlSwitch(NSString* title, const char* key, bool fallback) {
  const std::string now = TomlGet(key, fallback ? "true" : "false");
  const std::string k = key;
  return Row(title, Toggle(now == "true", ^(BOOL on) { TomlSet(k.c_str(), on ? "true" : "false"); }));
}

// One line under the game's name on the Play page: what PLAY will start with.
static NSString* SettingsSummary() {
  const std::string mode = TomlGet("wwe12_frame_mode", "original");
  NSString* rate = mode == "30" ? @"30 fps"
                   : (mode == "60" || mode == "60_entrances" || TomlGet("wwe12_60fps", "false") == "true")
                       ? @"60 fps in scenes"
                       : @"original frame rate";
  const std::string scale = TomlGet("svr_render_scale", "0");
  NSString* res = scale == "0" ? @"auto resolution" : [NSString stringWithFormat:@"%sp", scale.c_str()];
  return [NSString stringWithFormat:@"%@  ·  %@", res, rate];
}

// Turbo loading screens and fast start-up. The game keeps both for processors with 8 threads or more
// (on 2 and 4, Windows tests stayed on NOW LOADING: native/wwe12_load_turbo.cpp); an iPhone has 6,
// never tried. Off unless the player asks: the switch lowers the game's own limit to 6.
static UIView* TurboRow() {
  const int need = std::atoi(TomlGet("wwe12_fast_boot_min_threads", "8").c_str());
  return Row(@"Turbo loading (experimental)", Toggle(need <= 6, ^(BOOL on) {
               TomlSet("wwe12_fast_boot_min_threads", on ? "6" : "8");
             }));
}

// What the game will find: an .iso in game/ (or next to the saves), or an extracted game folder.
static std::string FindGame() {
  for (const std::string& dir : {GameDir(), Docs()}) {
    for (const std::string& n : ListFiles(dir)) {
      if (EndsWith(n, ".iso")) return dir + "/" + n;
    }
  }
  if (IsFile(GameDir() + "/default.xex")) return GameDir() + "/default.xex";
  return "";
}

// Installed name of a package (the game keeps 42 characters) and what it installed.
static std::string DlcInstallName(const std::string& file) { return file.size() > 42 ? file.substr(0, 42) : file; }
static std::string DlcInstalledDir(const std::string& file) {
  return Docs() + "/wwe12/0000000000000000/54510890/00000002/" + DlcInstallName(file);
}

// ---- saves: Documents/wwe12/<profile>/54510890 and the achievements file; a backup mirrors both
// under wwe12/SaveBackups/<date>/ (the same layout as the PC and Android versions) ----

static std::string SaveDir() { return Docs() + "/wwe12/B13EBABEBABEBABE/54510890"; }
static std::string AchFile() { return Docs() + "/wwe12/achievements/54510890.toml"; }
static std::string BackupsDir() { return Docs() + "/wwe12/SaveBackups"; }

static bool PathExists(const std::string& p) { return [[NSFileManager defaultManager] fileExistsAtPath:NS(p)]; }

static void CopyReplace(const std::string& from, const std::string& to) {
  NSFileManager* fm = [NSFileManager defaultManager];
  [fm removeItemAtPath:NS(to) error:nil];
  MakeDir(to.substr(0, to.rfind('/')));
  [fm copyItemAtPath:NS(from) toPath:NS(to) error:nil];
}

// Backup names, newest first.
static std::vector<std::string> BackupNames() {
  std::vector<std::string> out;
  NSArray* names = [[NSFileManager defaultManager] contentsOfDirectoryAtPath:NS(BackupsDir()) error:nil];
  for (NSString* n in names) {
    if (![n hasPrefix:@"."]) out.push_back(std::string([n UTF8String]));
  }
  std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) { return a > b; });
  return out;
}

// Copies the save and the achievements. Returns the backup's name, or "" when there is nothing yet.
static std::string MakeBackup(const std::string& label, bool automatic) {
  if (!PathExists(SaveDir()) && !PathExists(AchFile())) return "";
  NSDateFormatter* fmt = [[NSDateFormatter alloc] init];
  fmt.dateFormat = @"yyyy-MM-dd_HHmmss";
  fmt.locale = [NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"];
  std::string name = std::string([[fmt stringFromDate:[NSDate date]] UTF8String]);
  if (automatic) name += "_auto";
  else if (!label.empty()) name += "_" + SafeName(label);
  const std::string dest = BackupsDir() + "/" + name;
  if (PathExists(SaveDir())) CopyReplace(SaveDir(), dest + "/B13EBABEBABEBABE/54510890");
  if (PathExists(AchFile())) CopyReplace(AchFile(), dest + "/achievements/54510890.toml");
  if (automatic) {  // only the latest 10 automatic ones are kept
    int seen = 0;
    for (const std::string& n : BackupNames()) {
      if (!EndsWith(n, "_auto")) continue;
      if (++seen > 10) [[NSFileManager defaultManager] removeItemAtPath:NS(BackupsDir() + "/" + n) error:nil];
    }
  }
  return name;
}

enum { kPickDisc, kPickDlc, kPickMod, kPickGameFiles, kPickTextures, kPickMusic };

@interface Wwe12LauncherViewController : UIViewController <UIDocumentPickerDelegate>
@property(nonatomic, copy) void (^onPlay)(void);
@end

@implementation Wwe12LauncherViewController {
  UIView* _content;          // everything over the flames, rebuilt at each page
  NSInteger _page;           // kHome ... kMods
  BOOL _busy;
  int _picking;              // what the file picker was opened for (kPickDisc ...)
  NSString* _message;        // result of the last action
  UILabel* _progressLabel;   // live text while copying or downloading
  UIProgressView* _bar;
  UITextField* _backupName;
  UIScrollView* _scroll;     // the page's, to keep its place when it is drawn again
  NSInteger _shown;          // which page _scroll is
  NSInteger _modsTab;        // 0 DISCOVERY, 1 INSTALLED, 2 TEXTURES (DLC is page kDlc)
  // DISCOVERY
  W12Index* _index;
  BOOL _loading;
  NSString* _problem;
  NSString* _search;
  NSString* _type;
  NSInteger _sort;
  NSInteger _resultPage;
  W12Entry* _open;
  UIStackView* _results;
  NSCache* _pictures;
  // MUSIC
  AVAudioPlayer* _player;
  NSString* _playing;
}

- (UIScrollView*)scrollPage:(UIStackView**)outStack {
  UIScrollView* scroll = [[UIScrollView alloc] init];
  UIStackView* stack = [[UIStackView alloc] init];
  stack.axis = UILayoutConstraintAxisVertical;
  stack.spacing = 12.0;
  stack.translatesAutoresizingMaskIntoConstraints = NO;
  [scroll addSubview:stack];
  [NSLayoutConstraint activateConstraints:@[
    [stack.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor constant:8.0],
    [stack.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor constant:-8.0],
    [stack.leadingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.leadingAnchor],
    [stack.trailingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.trailingAnchor],
    [stack.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor],
  ]];
  *outStack = stack;
  scroll.keyboardDismissMode = UIScrollViewKeyboardDismissModeOnDrag;
  _scroll = scroll;
  return scroll;
}

- (void)addProgressTo:(UIStackView*)stack {
  _progressLabel = Label(_message ? _message : (_busy ? @"Working..." : @""), 14.0, W12_GOLD, NO);
  _bar = [[UIProgressView alloc] initWithProgressViewStyle:UIProgressViewStyleDefault];
  _bar.hidden = !_busy;
  [stack addArrangedSubview:_progressLabel];
  [stack addArrangedSubview:_bar];
}

// ---- home: logo, PLAY, status, menu ----

- (void)play {
  if (_busy || FindGame().empty()) return;
  [self stopSong];
  TomlRepair();
  if (self.onPlay) self.onPlay();
}

- (void)open:(NSInteger)page {
  _message = nil;
  _open = nil;
  [self showPage:page];
}

- (UIView*)buildHomePage {
  const std::string game = FindGame();
  __weak Wwe12LauncherViewController* weakSelf = self;

  UIImageView* logo = [[UIImageView alloc] initWithImage:LogoPicture()];
  logo.contentMode = UIViewContentModeScaleAspectFit;
  [logo setContentCompressionResistancePriority:UILayoutPriorityDefaultLow - 1 forAxis:UILayoutConstraintAxisVertical];
  [logo setContentCompressionResistancePriority:UILayoutPriorityDefaultLow - 1 forAxis:UILayoutConstraintAxisHorizontal];
  [logo setContentHuggingPriority:UILayoutPriorityDefaultLow - 1 forAxis:UILayoutConstraintAxisVertical];
  UIButton* play = Bar(game.empty() ? @"CHOOSE MY GAME" : @"PLAY", game.empty() ? 28.0 : 40.0, 66.0, W12_GOLD, W12_INK, ^{
    if (FindGame().empty()) [weakSelf open:1];
    else [weakSelf play];
  });
  play.enabled = !_busy;
  UIStackView* left = [[UIStackView alloc] initWithArrangedSubviews:@[ logo, play ]];
  left.axis = UILayoutConstraintAxisVertical;
  left.spacing = 10.0;

  NSArray<NSArray<NSString*>*>* names = @[ @[ @"SETTINGS", @"CONTROLS" ], @[ @"MODS", @"SAVES" ], @[ @"MUSIC", @"GAME" ], @[ @"ABOUT", @"SHARE LOG" ] ];
  NSDictionary<NSString*, NSNumber*>* pages = @{@"SETTINGS" : @3, @"CONTROLS" : @4, @"MODS" : @7, @"SAVES" : @6, @"GAME" : @1, @"ABOUT" : @5, @"MUSIC" : @8};
  UIStackView* menu = [[UIStackView alloc] init];
  menu.axis = UILayoutConstraintAxisVertical;
  menu.spacing = 8.0;
  for (NSArray<NSString*>* line in names) {
    UIStackView* row = [[UIStackView alloc] init];
    row.spacing = 2.0;
    row.distribution = UIStackViewDistributionFillEqually;
    for (NSString* name in line) {
      NSNumber* page = pages[name];
      W12Button* b = Bar(name, 22.0, 46.0, [W12_SURFACE2 colorWithAlphaComponent:0.9], W12_TEXT, ^{
        if (page) [weakSelf open:page.integerValue];
        else [weakSelf shareLogs];
      });
      b.edge = YES;
      [row addArrangedSubview:b];
    }
    [menu addArrangedSubview:row];
  }

  // The port's own number (the VERSION file, a compile definition from port/CMakeLists.txt), not the
  // bundle's: Info.plist is written by the workflow with a fixed 0.1.
  NSString* info = game.empty() ? @"Game: NOT found. Tap CHOOSE MY GAME to add your disc image."
                                : [NSString stringWithFormat:@"Game: %@", NS(game.substr(game.rfind('/') + 1))];
  UILabel* status = Label([NSString stringWithFormat:@"iPhone port %@  ·  %@\n%@", @"" WWE12_VERSION, SettingsSummary(), info], 12.0,
                          W12_SOFT, NO);
  status.numberOfLines = 3;
  UILabel* said = Label(_message ? _message : @"", 12.0, W12_GOLD, NO);

  UIView* page = [[UIView alloc] init];
  for (UIView* v in @[ left, menu, status, said ]) {
    v.translatesAutoresizingMaskIntoConstraints = NO;
    [page addSubview:v];
  }
  [NSLayoutConstraint activateConstraints:@[
    [left.leadingAnchor constraintEqualToAnchor:page.leadingAnchor constant:20.0],
    [left.widthAnchor constraintEqualToAnchor:page.widthAnchor multiplier:0.42],
    [left.centerYAnchor constraintEqualToAnchor:page.centerYAnchor constant:-18.0],
    [left.heightAnchor constraintEqualToConstant:250.0],
    [menu.leadingAnchor constraintEqualToAnchor:left.trailingAnchor constant:34.0],
    [menu.trailingAnchor constraintEqualToAnchor:page.trailingAnchor constant:-20.0],
    [menu.centerYAnchor constraintEqualToAnchor:left.centerYAnchor],
    [status.leadingAnchor constraintEqualToAnchor:left.leadingAnchor],
    [status.trailingAnchor constraintEqualToAnchor:page.trailingAnchor constant:-20.0],
    [status.bottomAnchor constraintEqualToAnchor:page.bottomAnchor constant:-4.0],
    [said.leadingAnchor constraintEqualToAnchor:menu.leadingAnchor],
    [said.trailingAnchor constraintEqualToAnchor:menu.trailingAnchor],
    [said.topAnchor constraintEqualToAnchor:menu.bottomAnchor constant:6.0],
  ]];
  return page;
}

// ---- Install ----

- (UIView*)buildInstallPage {
  UIStackView* stack = nil;
  UIScrollView* page = [self scrollPage:&stack];
  __weak Wwe12LauncherViewController* weakSelf = self;

  const std::string game = FindGame();
  [stack addArrangedSubview:Label(game.empty() ? @"No game installed yet." : [NSString stringWithFormat:@"Installed: %@", NS(game.substr(game.rfind('/') + 1))],
                                  14.0, W12_DIM, NO)];
  [self addProgressTo:stack];

  [stack addArrangedSubview:Button(@"Choose a disc image (.iso)", YES, ^{ [weakSelf pickFiles:NO]; })];
  [stack addArrangedSubview:Label(@"Or copy the .iso into the Import folder (works in LiveContainer too), then press Install next to it:", 13.0, W12_DIM, NO)];
  UILabel* path = Label(NS(ImportDir()), 11.0, W12_DIM, NO);
  path.font = [UIFont monospacedSystemFontOfSize:11.0 weight:UIFontWeightRegular];
  [stack addArrangedSubview:path];

  MakeDir(ImportDir());
  BOOL any = NO;
  for (const std::string& name : ListFiles(ImportDir())) {
    if (!EndsWith(name, ".iso")) continue;
    any = YES;
    uint64_t size = 0;
    IsFile(ImportDir() + "/" + name, &size);
    NSString* ns = NS(name);
    UIStackView* row = [[UIStackView alloc] init];
    row.spacing = 8.0;
    row.alignment = UIStackViewAlignmentCenter;
    UILabel* l = Label([NSString stringWithFormat:@"%@  (%@)", ns, Human(size)], 14.0, W12_TEXT, NO);
    [l setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    [row addArrangedSubview:l];
    [row addArrangedSubview:Button(@"Install", YES, ^{ [weakSelf installImported:ns]; })];
    [row addArrangedSubview:Button(@"Delete", NO, ^{
      unlink((ImportDir() + "/" + std::string([ns UTF8String])).c_str());
      [weakSelf showPage:1];
    })];
    [stack addArrangedSubview:row];
  }
  if (!any) [stack addArrangedSubview:Label(@"No .iso in the Import folder yet.", 13.0, W12_DIM, NO)];

  if (!game.empty()) {
    [stack addArrangedSubview:Button(@"Remove the installed game", NO, ^{
      const std::string g = FindGame();
      if (!g.empty()) unlink(g.c_str());
      [weakSelf setMessage:@"Game removed."];
    })];
  }
  return page;
}

- (void)setMessage:(NSString*)m {
  _message = m;
  [self showPage:_page];
}

- (void)setProgress:(double)f text:(NSString*)t {
  dispatch_async(dispatch_get_main_queue(), ^{
    self->_progressLabel.text = t;
    self->_bar.hidden = NO;
    self->_bar.progress = static_cast<float>(f);
  });
}

// A disc image from the Import folder: moved into game/ (same volume, so no second copy of 7 GB).
- (void)installImported:(NSString*)name {
  if (_busy) return;
  _busy = YES;
  _message = nil;
  [self showPage:1];
  const std::string src = ImportDir() + "/" + std::string([name UTF8String]);
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
    std::string err;
    const int fd = open(src.c_str(), O_RDONLY);
    if (fd < 0) err = "can't open the file";
    else {
      err = CheckDisc(fd);
      close(fd);
    }
    if (err.empty()) {
      MakeDir(GameDir());
      for (const std::string& old : ListFiles(GameDir())) {
        if (EndsWith(old, ".iso")) unlink((GameDir() + "/" + old).c_str());
      }
      if (rename(src.c_str(), (GameDir() + "/" + SafeName(src.substr(src.rfind('/') + 1))).c_str()) != 0) err = "can't move the file into the game folder";
    }
    dispatch_async(dispatch_get_main_queue(), ^{
      self->_busy = NO;
      [self setMessage:err.empty() ? @"Installed. Go back and press PLAY." : [NSString stringWithFormat:@"Can't install: %@.", NS(err)]];
    });
  });
}

// ---- DLC ----

- (UIView*)buildDlcPage {
  UIStackView* stack = nil;
  UIScrollView* page = [self scrollPage:&stack];
  __weak Wwe12LauncherViewController* weakSelf = self;

  [self addProgressTo:stack];

  const std::vector<std::string> have = ListFiles(DlcDir());
  [stack addArrangedSubview:Label(have.empty() ? @"No DLC yet." : [NSString stringWithFormat:@"%lu DLC package(s):", (unsigned long)have.size()], 14.0, W12_TEXT, NO)];
  for (const std::string& name : have) {
    const BOOL installed = [[NSFileManager defaultManager] fileExistsAtPath:NS(DlcInstalledDir(name))];
    NSString* ns = NS(name);
    UIStackView* row = [[UIStackView alloc] init];
    row.spacing = 8.0;
    row.alignment = UIStackViewAlignmentCenter;
    UILabel* l = Label([NSString stringWithFormat:@"%@%@", ns, installed ? @"  (installed)" : @"  (installed at next start)"], 12.0, W12_TEXT, NO);
    [l setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    [row addArrangedSubview:l];
    [row addArrangedSubview:Button(@"Remove", NO, ^{
      const std::string n = std::string([ns UTF8String]);
      [[NSFileManager defaultManager] removeItemAtPath:NS(DlcInstalledDir(n)) error:nil];
      unlink((Docs() + "/wwe12/0000000000000000/54510890/Headers/00000002/" + DlcInstallName(n) + ".header").c_str());
      unlink((DlcDir() + "/" + n).c_str());
      [weakSelf setMessage:@"DLC removed."];
    })];
    [stack addArrangedSubview:row];
  }

  [stack addArrangedSubview:Button(@"Add DLC files", YES, ^{ [weakSelf pickFiles:YES]; })];
  [stack addArrangedSubview:Label(@"Pick the DLC packages of your Xbox 360 (files with long names such as 961C4A43...54, from Content/0000000000000000/54510890/00000002). Only WWE '12 packages are taken. Or copy them into the Import folder:", 12.0, W12_DIM, NO)];
  UILabel* path = Label(NS(ImportDir()), 11.0, W12_DIM, NO);
  path.font = [UIFont monospacedSystemFontOfSize:11.0 weight:UIFontWeightRegular];
  [stack addArrangedSubview:path];

  MakeDir(ImportDir());
  std::vector<std::string> others;
  for (const std::string& n : ListFiles(ImportDir())) {
    if (!EndsWith(n, ".iso")) others.push_back(n);
  }
  if (others.empty()) {
    [stack addArrangedSubview:Label(@"Nothing in the Import folder yet.", 13.0, W12_DIM, NO)];
  } else {
    [stack addArrangedSubview:Button([NSString stringWithFormat:@"Add all %lu file(s) from Import", (unsigned long)others.size()], YES, ^{
      [weakSelf addImportedDlc];
    })];
  }
  return page;
}

// Every package of the Import folder, moved into dlc/ (files that are not WWE '12 DLC stay).
- (void)addImportedDlc {
  if (_busy) return;
  _busy = YES;
  _message = nil;
  [self showPage:2];
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
    int added = 0, skipped = 0, failed = 0;
    for (const std::string& n : ListFiles(ImportDir())) {
      if (EndsWith(n, ".iso")) continue;
      const std::string src = ImportDir() + "/" + n;
      const int fd = open(src.c_str(), O_RDONLY);
      if (fd < 0) { ++failed; continue; }
      const std::string err = CheckDlc(fd);
      close(fd);
      if (!err.empty()) { ++skipped; continue; }
      MakeDir(DlcDir());
      if (rename(src.c_str(), (DlcDir() + "/" + SafeName(n)).c_str()) == 0) ++added; else ++failed;
    }
    dispatch_async(dispatch_get_main_queue(), ^{
      self->_busy = NO;
      [self setMessage:[self dlcReport:added skipped:skipped failed:failed]];
    });
  });
}

- (NSString*)dlcReport:(int)added skipped:(int)skipped failed:(int)failed {
  NSMutableString* r = [NSMutableString stringWithFormat:@"%d DLC added", added];
  if (skipped > 0) [r appendFormat:@", %d file(s) skipped (not a WWE '12 DLC package)", skipped];
  if (failed > 0) [r appendFormat:@", %d failed (storage full?)", failed];
  [r appendString:added > 0 ? @". They are installed the next time you start the game." : @"."];
  return r;
}

// ---- the system file picker ----

- (void)pick:(int)what {
  if (_busy) return;
  _picking = what;
  // Mods, files and textures: iOS gives a copy of its own (deleted with the app's temporary files).
  UIDocumentPickerViewController* picker =
      [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:@[ UTTypeData ] asCopy:what >= kPickMod];
  picker.allowsMultipleSelection = what != kPickDisc && what != kPickMod;
  picker.delegate = self;
  [self presentViewController:picker animated:YES completion:nil];
}

- (void)pickFiles:(BOOL)dlc { [self pick:dlc ? kPickDlc : kPickDisc]; }

- (void)documentPicker:(UIDocumentPickerViewController*)controller didPickDocumentsAtURLs:(NSArray<NSURL*>*)urls {
  if (_busy || urls.count == 0) return;
  if (_picking >= kPickMod) {
    std::vector<std::filesystem::path> files;
    for (NSURL* url in urls) files.emplace_back(url.path.UTF8String);
    [self addPicked:files what:_picking];
    return;
  }
  _busy = YES;
  _message = nil;
  const BOOL dlc = _picking == kPickDlc;
  [self showPage:dlc ? 2 : 1];
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
    NSString* report = nil;
    int added = 0, skipped = 0, failed = 0;
    for (NSURL* url in urls) {
      const BOOL scoped = [url startAccessingSecurityScopedResource];
      const std::string path = std::string([url.path UTF8String]);
      const std::string name = SafeName(path.substr(path.rfind('/') + 1));
      uint64_t size = 0;
      const int fd = open(path.c_str(), O_RDONLY);
      if (fd < 0 || !IsFile(path, &size)) {
        if (fd >= 0) close(fd);
        ++failed;
        if (scoped) [url stopAccessingSecurityScopedResource];
        continue;
      }
      std::string err = dlc ? CheckDlc(fd) : CheckDisc(fd);
      if (err.empty()) {
        const std::string dest = (dlc ? DlcDir() : GameDir()) + "/" + (dlc || EndsWith(name, ".iso") ? name : name + ".iso");
        if (!dlc && size + (64ULL << 20) > FreeBytes(Docs())) {
          err = "not enough free space (" + std::string([[Human(size) description] UTF8String]) + " needed)";
        } else {
          if (!dlc) {
            MakeDir(GameDir());
            for (const std::string& old : ListFiles(GameDir())) {
              if (EndsWith(old, ".iso")) unlink((GameDir() + "/" + old).c_str());
            }
          }
          err = CopyFd(fd, size, dest, dlc ? NS(name) : @"Installing", ^(double f, NSString* t) { [self setProgress:f text:t]; });
        }
        if (err.empty()) ++added;
        else ++failed;
        if (!err.empty() && !dlc) report = [NSString stringWithFormat:@"Can't install: %@.", NS(err)];
      } else if (dlc) {
        ++skipped;
      } else {
        report = [NSString stringWithFormat:@"Can't install: %@.", NS(err)];
      }
      close(fd);
      if (scoped) [url stopAccessingSecurityScopedResource];
    }
    NSString* finalReport = dlc ? [self dlcReport:added skipped:skipped failed:failed]
                                : (report ? report : @"Installed. Go back and press PLAY.");
    dispatch_async(dispatch_get_main_queue(), ^{
      self->_busy = NO;
      [self setMessage:finalReport];
    });
  });
}

// ---- Settings (the same keys as the PC version's wwe12.toml) ----

- (UIView*)buildSettingsPage {
  UIStackView* stack = nil;
  UIScrollView* page = [self scrollPage:&stack];
  __weak Wwe12LauncherViewController* weakSelf = self;

  // One tap sets resolution, shadows, crowd, blur and texture sharpness.
  UIStackView* presets = Card(stack, @"Quick presets");
  [presets addArrangedSubview:Label(@"Sets resolution, shadows, crowd, blur and texture sharpness in one tap.", 12.0, W12_DIM, NO)];
  struct Preset { const char* name; const char* res; const char* shadows; const char* crowd; const char* dof; const char* aniso; };
  static const Preset kPresets[] = {
      {"Fastest", "540", "false", "false", "false", "0"},
      {"Balanced", "720", "true", "false", "false", "4"},
      {"Quality", "1080", "true", "true", "true", "16"},
  };
  UIStackView* presetRow = [[UIStackView alloc] init];
  presetRow.spacing = 10.0;
  presetRow.distribution = UIStackViewDistributionFillEqually;
  for (const Preset& p : kPresets) {
    const Preset* pp = &p;
    [presetRow addArrangedSubview:Button([NSString stringWithUTF8String:p.name], NO, ^{
      TomlSet("svr_render_scale", pp->res);
      TomlSet("wwe12_shadows", pp->shadows);
      TomlSet("wwe12_crowd", pp->crowd);
      TomlSet("wwe12_dof", pp->dof);
      TomlSet("bd_anisotropy", pp->aniso);
      [weakSelf setMessage:@"Preset applied."];
    })];
  }
  [presets addArrangedSubview:presetRow];
  if (_message) [presets addArrangedSubview:Label(_message, 13.0, W12_GOLD, NO)];

  UIStackView* game = Card(stack, @"Game");
  [game addArrangedSubview:TomlChoice(@"Language", "user_language", @[ @"EN", @"DE", @"FR", @"ES", @"IT" ],
                                      @[ @"1", @"3", @"4", @"5", @"6" ], "1")];
  [game addArrangedSubview:TomlChoice(@"Loading screens", "wwe12_load_slice_ms", @[ @"Console pace", @"Faster" ], @[ @"0", @"12" ], "12")];
  [game addArrangedSubview:TurboRow()];
  [game addArrangedSubview:Label(@"Turbo loading is the PC version's fast loading and start-up. Never tried on iPhones: if the game stays on NOW LOADING or on a black screen, close the app and switch it off.", 12.0, W12_DIM, NO)];

  UIStackView* gfx = Card(stack, @"Graphics");
  [gfx addArrangedSubview:TomlChoice(@"Resolution (lower = faster)", "svr_render_scale", @[ @"540p", @"720p", @"1080p", @"Auto" ],
                                     @[ @"540", @"720", @"1080", @"0" ], "0")];
  [gfx addArrangedSubview:TomlChoice(@"Picture", "bd_aspect_ratio", @[ @"16:9 + bars", @"Stretch" ], @[ @"5", @"6" ], "5")];
  [gfx addArrangedSubview:TomlChoice(@"Texture sharpness at an angle", "bd_anisotropy", @[ @"Off", @"2x", @"4x", @"8x", @"16x" ],
                                     @[ @"0", @"2", @"4", @"8", @"16" ], "16")];
  [gfx addArrangedSubview:TomlSwitch(@"Shadows", "wwe12_shadows", true)];
  [gfx addArrangedSubview:TomlSwitch(@"Crowd", "wwe12_crowd", true)];
  [gfx addArrangedSubview:TomlSwitch(@"Depth of field (blur, heavier)", "wwe12_dof", true)];
  [gfx addArrangedSubview:FrameRateRow()];
  [gfx addArrangedSubview:Label(@"30 everywhere stays steadier when the phone gets warm.", 12.0, W12_DIM, NO)];
  [gfx addArrangedSubview:TomlSwitch(@"V-sync", "bd_vsync", true)];
  [gfx addArrangedSubview:TomlSwitch(@"FPS counter", "wwe12_show_fps", false)];
  [stack addArrangedSubview:Label(@"Changes apply the next time you press PLAY.", 12.0, W12_DIM, NO)];
  return page;
}

// ---- Controls (the on-screen buttons) ----

- (UIView*)buildControlsPage {
  UIStackView* stack = nil;
  UIScrollView* page = [self scrollPage:&stack];
  UIStackView* card = Card(stack, @"On-screen buttons");
  [card addArrangedSubview:Row(@"Show the buttons", Toggle(PrefInt(@"touch_controls", 1) != 0, ^(BOOL on) {
                                 [[NSUserDefaults standardUserDefaults] setInteger:on ? 1 : 0 forKey:@"touch_controls"];
                               }))];
  static const NSInteger kOpacity[] = {30, 50, 70, 90};
  NSInteger now = PrefInt(@"touch_opacity", 50), sel = 1;
  for (int i = 0; i < 4; ++i) {
    if (kOpacity[i] == now) sel = i;
  }
  [card addArrangedSubview:Row(@"Opacity", Segment(@[ @"30%", @"50%", @"70%", @"90%" ], sel, ^(NSInteger i) {
                                 [[NSUserDefaults standardUserDefaults] setInteger:kOpacity[i] forKey:@"touch_opacity"];
                               }))];
  [stack addArrangedSubview:Label(@"A Bluetooth controller (Xbox, PlayStation...) works too: connect it in the iPhone's Settings before pressing PLAY.", 12.0, W12_DIM, NO)];
  return page;
}

// ---- Support: the logs, to send with a bug report ----

// The newest file named like `prefix*.log` in Documents and its wwe12 / logs sub-folders.
static std::string NewestLog(const char* prefix) {
  std::string best;
  time_t bestTime = 0;
  for (const std::string& dir : {Docs(), Docs() + "/logs", Docs() + "/wwe12", Docs() + "/wwe12/logs"}) {
    for (const std::string& n : ListFiles(dir)) {
      if (n.compare(0, std::strlen(prefix), prefix) != 0 || !EndsWith(n, ".log")) continue;
      struct stat st;
      if (stat((dir + "/" + n).c_str(), &st) == 0 && st.st_mtime >= bestTime) {
        bestTime = st.st_mtime;
        best = dir + "/" + n;
      }
    }
  }
  return best;
}

- (void)shareLogs {
  NSMutableArray* items = [NSMutableArray array];
  for (const char* prefix : {"wwe12_", "boot"}) {
    const std::string f = NewestLog(prefix);
    if (!f.empty()) [items addObject:[NSURL fileURLWithPath:NS(f)]];
  }
  if (items.count == 0) {
    [self setMessage:@"No log yet: play once first."];
    return;
  }
  UIActivityViewController* share = [[UIActivityViewController alloc] initWithActivityItems:items applicationActivities:nil];
  share.popoverPresentationController.sourceView = self.view;
  [self presentViewController:share animated:YES completion:nil];
}

- (UIView*)buildSupportPage {
  UIStackView* stack = nil;
  UIScrollView* page = [self scrollPage:&stack];
  __weak Wwe12LauncherViewController* weakSelf = self;
  UIStackView* logs = Card(stack, @"Bug report");
  [logs addArrangedSubview:Label(@"After a problem, send the last game log and the start-up log.", 13.0, W12_DIM, NO)];
  [logs addArrangedSubview:Button(@"Share the last logs", YES, ^{ [weakSelf shareLogs]; })];
  if (_message) [logs addArrangedSubview:Label(_message, 13.0, W12_GOLD, NO)];

  UIStackView* upd = Card(stack, @"Updates");
  [upd addArrangedSubview:Label(@"Looks at the latest public release (PC and Android). Needs internet.", 13.0, W12_DIM, NO)];
  [upd addArrangedSubview:Button(@"Check for updates", NO, ^{
    NSURL* url = [NSURL URLWithString:@"https://api.github.com/repos/iMrBurn/wwe12-pc/releases/latest"];
    NSURLSessionDataTask* task = [[NSURLSession sharedSession]
        dataTaskWithURL:url
      completionHandler:^(NSData* data, NSURLResponse*, NSError* error) {
        NSString* text = @"Couldn't reach the server.";
        if (!error && data) {
          NSDictionary* json = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
          NSString* tag = [json isKindOfClass:[NSDictionary class]] ? json[@"tag_name"] : nil;
          if (tag) text = [NSString stringWithFormat:@"Latest public release: %@.", tag];
        }
        dispatch_async(dispatch_get_main_queue(), ^{ [weakSelf setMessage:text]; });
      }];
    [task resume];
  })];

  struct utsname un;
  uname(&un);
  UIStackView* about = Card(stack, @"About");
  [about addArrangedSubview:Row(@"Game version", Label(@"" WWE12_VERSION, 14.0, W12_DIM, NO))];
  [about addArrangedSubview:Row(@"Device", Label([NSString stringWithFormat:@"%s, iOS %@", un.machine, [[UIDevice currentDevice] systemVersion]], 14.0, W12_DIM, NO))];
  [about addArrangedSubview:Row(@"Free space", Label(Human(FreeBytes(Docs())), 14.0, W12_DIM, NO))];
  [about addArrangedSubview:Label(@"iOS build method and launcher base by Ke619 (MIT). Title font: Anton (SIL Open Font License). Needs your own legal copy of the game.", 12.0, W12_DIM, NO)];

  UIStackView* reset = Card(stack, @"Reset");
  [reset addArrangedSubview:Label(@"Puts every setting back to its default (your saves and DLC are not touched).", 13.0, W12_DIM, NO)];
  [reset addArrangedSubview:Button(@"Reset the settings", NO, ^{
    unlink(TomlPath().c_str());
    TomlRepair();  // the bundled defaults, at once
    NSUserDefaults* d = [NSUserDefaults standardUserDefaults];
    [d removeObjectForKey:@"touch_controls"];
    [d removeObjectForKey:@"touch_opacity"];
    [weakSelf setMessage:@"Settings reset."];
  })];
  return page;
}

// ---- Mods: DISCOVERY, installed mods and own files, textures (DLC is its own page above) ----

static wwe12ios::Mods MakeMods() { return wwe12ios::Mods(Docs(), Docs() + "/wwe12"); }

// One action on the mods, off the main thread; the job returns what to say.
- (void)work:(NSString*)doing job:(NSString* (^)(void))job {
  if (_busy) return;
  _busy = YES;
  _message = doing;
  [self showPage:_page];
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
    NSString* said = job();
    dispatch_async(dispatch_get_main_queue(), ^{
      self->_busy = NO;
      [self setMessage:said];
    });
  });
}

- (void)ask:(NSString*)title text:(NSString*)text yes:(NSString*)yes action:(void (^)(void))action {
  UIAlertController* a = [UIAlertController alertControllerWithTitle:title message:text preferredStyle:UIAlertControllerStyleAlert];
  [a addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]];
  [a addAction:[UIAlertAction actionWithTitle:yes style:UIAlertActionStyleDefault handler:^(UIAlertAction*) { action(); }]];
  [self presentViewController:a animated:YES completion:nil];
}

- (void)installModFile:(const std::filesystem::path&)file {
  const std::string path = file.string();
  [self work:@"Installing..." job:^NSString*(void) {
    wwe12ios::Mods mods = MakeMods();
    const std::filesystem::path f = path;
    std::string name, err;
    if (!mods.Install(f, f.stem().string(), true, name, err)) return NS(err);
    return [NSString stringWithFormat:@"Installed: %@. It is in the game at its next start.", NS(name)];
  }];
}

- (void)addPicked:(const std::vector<std::filesystem::path>&)files what:(int)what {
  if (what == kPickMusic) {
    [self addSongs:files];
    return;
  }
  if (what == kPickMod) {
    [self installModFile:files.front()];
    return;
  }
  const std::vector<std::filesystem::path> picked = files;
  [self work:@"Adding..." job:^NSString*(void) {
    wwe12ios::Mods mods = MakeMods();
    std::string report;
    mods.AddOwn(picked, what == kPickTextures, report);
    return NS(report);
  }];
}

// The player's own files (pictures = textures/, else mods/), each with REMOVE.
- (void)ownList:(UIStackView*)card pictures:(BOOL)pictures {
  __weak Wwe12LauncherViewController* weakSelf = self;
  const std::vector<std::string> files = MakeMods().Own(pictures);
  if (files.empty()) {
    [card addArrangedSubview:Label(@"None yet.", 13.0, W12_DIM, NO)];
    return;
  }
  for (size_t i = 0; i < files.size() && i < 40; ++i) {
    NSString* rel = NS(files[i]);
    UILabel* l = Label(rel, 12.0, W12_TEXT, NO);
    [l setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    UIStackView* row = [[UIStackView alloc] initWithArrangedSubviews:@[ l, Button(@"Remove", NO, ^{
      [weakSelf ask:@"Remove this file?" text:rel yes:@"Remove" action:^{
        std::string err;
        wwe12ios::Mods mods = MakeMods();
        const bool ok = mods.RemoveOwn(pictures, rel.UTF8String, err);
        [weakSelf setMessage:ok ? @"Removed." : NS(err)];
      }];
    }) ]];
    row.spacing = 8.0;
    row.alignment = UIStackViewAlignmentCenter;
    [card addArrangedSubview:row];
  }
  if (files.size() > 40)
    [card addArrangedSubview:Label([NSString stringWithFormat:@"... and %lu more (see the Files app).", (unsigned long)(files.size() - 40)],
                                   12.0, W12_DIM, NO)];
}

// Files of one kind waiting in Documents/Import (LiveContainer can't use the file picker).
- (void)importRows:(UIStackView*)card suffix:(const char*)suffix {
  __weak Wwe12LauncherViewController* weakSelf = self;
  MakeDir(ImportDir());
  for (const std::string& name : ListFiles(ImportDir())) {
    if (!EndsWith(name, suffix)) continue;
    NSString* ns = NS(name);
    UILabel* l = Label([NSString stringWithFormat:@"In Import: %@", ns], 13.0, W12_TEXT, NO);
    [l setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    UIStackView* row = [[UIStackView alloc] initWithArrangedSubviews:@[ l, Button(@"Install", YES, ^{
      [weakSelf installModFile:std::filesystem::path(ImportDir() + "/" + ns.UTF8String)];
    }) ]];
    row.spacing = 8.0;
    row.alignment = UIStackViewAlignmentCenter;
    [card addArrangedSubview:row];
  }
}

- (void)buildInstalledMods:(UIStackView*)stack {
  __weak Wwe12LauncherViewController* weakSelf = self;
  wwe12ios::Mods mods = MakeMods();
  mods.Check();  // the files of the mods that are on are in place; finds the conflicts
  const std::vector<wwe12ios::Mod> list = mods.List();

  UIStackView* card = Card(stack, @"Installed mods");
  [card addArrangedSubview:Button(@"Install a mod file (.svrmod)", YES, ^{ [weakSelf pick:kPickMod]; })];
  [self importRows:card suffix:".svrmod"];
  const std::string warning = mods.PackWarning();
  if (!warning.empty())
    [card addArrangedSubview:Label([NSString stringWithFormat:@"Added superstars removed but kept by the game (your save may use them): %@",
                                                              NS(warning)],
                                   13.0, W12_WARN, NO)];
  for (const std::string& c : mods.conflicts) [card addArrangedSubview:Label(NS(c), 12.0, W12_WARN, NO)];
  if (list.empty())
    [card addArrangedSubview:Label(@"No mod installed yet. Take one in DISCOVERY, or install a .svrmod file from this iPhone.", 14.0, W12_DIM, NO)];
  else
    [card addArrangedSubview:Label(@"Changes are in the game at its next start. Before removing an added superstar, stop using them in your save (Universe, titles, teams).", 12.0, W12_DIM, NO)];
  for (const wwe12ios::Mod& m : list) {
    const wwe12ios::Mod mod = m;  // (a copy: the blocks below outlive the list)
    NSString* about = NS(mod.type + (mod.author.empty() ? "" : "  |  by " + mod.author) + (mod.version.empty() ? "" : "  |  v" + mod.version));
    UILabel* l = Label([NSString stringWithFormat:@"%@\n%@", NS(mod.name), about], 13.0, W12_TEXT, NO);
    [l setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    UIStackView* row = [[UIStackView alloc] initWithArrangedSubviews:@[ l, Toggle(mod.on, ^(BOOL on) {
      [weakSelf work:on ? @"Switching on..." : @"Switching off..." job:^NSString*(void) {
        std::string err;
        wwe12ios::Mods worker = MakeMods();
        return worker.SetOn(mod, on, err) ? (on ? @"Switched on." : @"Switched off.") : NS(err);
      }];
    }), Button(@"Remove", NO, ^{
      [weakSelf ask:@"Remove this mod?" text:NS(mod.name) yes:@"Remove" action:^{
        [weakSelf work:@"Removing..." job:^NSString*(void) {
          std::string err;
          wwe12ios::Mods worker = MakeMods();
          return worker.Remove(mod, err) ? @"Removed." : NS(err);
        }];
      }];
    }) ]];
    row.spacing = 10.0;
    row.alignment = UIStackViewAlignmentCenter;
    [card addArrangedSubview:row];
  }

  UIStackView* own = Card(stack, @"Your own game files");
  [own addArrangedSubview:Label(@"Files that replace the ones of the disc, without a mod: a .zip with the disc's folders (pac/..., movies/...). Same as the mods folder on PC.", 12.0, W12_DIM, NO)];
  [own addArrangedSubview:Button(@"Add files from a .zip", NO, ^{ [weakSelf pick:kPickGameFiles]; })];
  [self ownList:own pictures:NO];
}

- (void)buildTextures:(UIStackView*)stack {
  __weak Wwe12LauncherViewController* weakSelf = self;
  UIStackView* yours = Card(stack, @"Your textures");
  [yours addArrangedSubview:Label(@"A picture whose name ends with a texture's number (..._0123456789abcdef.png or .dds) replaces that texture in the game.", 12.0, W12_DIM, NO)];
  [yours addArrangedSubview:Button(@"Add textures (.png, .dds, .zip)", YES, ^{ [weakSelf pick:kPickTextures]; })];
  [self ownList:yours pictures:YES];

  UIStackView* dump = Card(stack, @"Get the game's textures");
  [dump addArrangedSubview:Label(@"Switch this on, play, and every texture shown is saved once as a picture with the right name, in the texture_dumps folder (Files app, this app's folder). Change the picture, then add it above.", 12.0, W12_DIM, NO)];
  [dump addArrangedSubview:TomlSwitch(@"Save the textures shown in the game", "wwe12_texture_dump", false)];
  NSString* dumps = NS(Docs() + "/texture_dumps");
  NSArray* saved = [[NSFileManager defaultManager] contentsOfDirectoryAtPath:dumps error:nil];
  if (saved.count) {
    [dump addArrangedSubview:Label([NSString stringWithFormat:@"%lu saved.", (unsigned long)saved.count], 13.0, W12_TEXT, NO)];
    [dump addArrangedSubview:Button(@"Delete the saved textures", NO, ^{
      [weakSelf ask:@"Delete the saved textures?" text:@"The textures you added stay." yes:@"Delete" action:^{
        [[NSFileManager defaultManager] removeItemAtPath:dumps error:nil];
        [weakSelf setMessage:@"Saved textures deleted."];
      }];
    })];
  }
}

// ---- DISCOVERY ----

- (void)loadIndex {
  if (_loading) return;
  _loading = YES;
  _problem = nil;
  [self showPage:_page];
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
    const BOOL test = TestFolder() != nil;
    NSString* copy = [NSSearchPathForDirectoriesInDomains(NSCachesDirectory, NSUserDomainMask, YES)[0]
        stringByAppendingPathComponent:@"discovery_index.json"];
    NSString* problem = nil;
    NSData* json = Fetch(@"index.json", kMaxIndex, &problem, nil);
    W12Index* got = ParseIndex(json);
    if (got && !test) [json writeToFile:copy atomically:YES];
    if (!got) {
      problem = [@"Could not read the list: " stringByAppendingString:problem ? problem : @"it is not readable."];
      if (!test) got = ParseIndex([NSData dataWithContentsOfFile:copy]);  // the last list read
      if (got) problem = @"No connection: this is the last list read.";
    }
    dispatch_async(dispatch_get_main_queue(), ^{
      self->_loading = NO;
      if (got) self->_index = got;
      self->_problem = problem;
      if (self->_page == 7 && self->_modsTab == 0) [self showPage:7];
    });
  });
}

// A picture of the repository, read once.
- (void)picture:(UIImageView*)view path:(NSString*)rel max:(uint64_t)max {
  if (rel.length == 0) return;
  id cached = [_pictures objectForKey:rel];
  if (cached) {
    if ([cached isKindOfClass:[UIImage class]]) view.image = cached;
    return;
  }
  static NSOperationQueue* queue = nil;
  if (!queue) {
    queue = [[NSOperationQueue alloc] init];
    queue.maxConcurrentOperationCount = 3;
  }
  __weak UIImageView* target = view;
  NSCache* cache = _pictures;
  [queue addOperationWithBlock:^{
    NSString* problem = nil;
    NSData* d = Fetch(rel, max, &problem, nil);
    UIImage* image = d ? [UIImage imageWithData:d] : nil;
    dispatch_async(dispatch_get_main_queue(), ^{
      [cache setObject:image ? (id)image : (id)[NSNull null] forKey:rel];
      target.image = image;
    });
  }];
}

- (BOOL)isInstalled:(W12Entry*)e mods:(const std::vector<wwe12ios::Mod>&)list {
  const std::string wanted = wwe12ios::Lower(wwe12ios::Mods::FolderId(e.ident.UTF8String));
  for (const wwe12ios::Mod& m : list)
    if (wwe12ios::Lower(m.folder) == wanted) return YES;
  return NO;
}

static NSString* Facts(W12Entry* e) {
  NSMutableString* s = [NSMutableString stringWithString:Human(e.size)];
  if (e.date.length) [s appendFormat:@"  |  %@", e.date];
  if (e.downloads > 0) [s appendFormat:@"  |  %.0f downloads", e.downloads];
  if (e.upvotes > 0) [s appendFormat:@"  |  %.0f votes", e.upvotes];
  return s;
}

- (void)install:(W12Entry*)e {
  __weak Wwe12LauncherViewController* weakSelf = self;
  [self work:@"Downloading..." job:^NSString*(void) {
    NSString* problem = nil;
    __block int shown = -1;
    NSData* data = DownloadEntry(e, &problem, ^(uint64_t done) {
      const int percent = (int)(done * 100 / e.size);
      if (percent == shown) return;
      shown = percent;
      [weakSelf setProgress:percent / 100.0
                       text:percent < 100 ? [NSString stringWithFormat:@"Downloading... %d %%", percent] : @"Installing..."];
    });
    if (!data) return [@"Download refused or cut: " stringByAppendingString:problem ? problem : @""];
    NSString* file = [NSTemporaryDirectory() stringByAppendingPathComponent:@"discovery_download.svrmod"];
    if (![data writeToFile:file atomically:NO]) return @"Can't write (is the phone full?).";
    wwe12ios::Mods mods = MakeMods();
    std::string name, err;
    const bool ok = mods.Install(file.UTF8String, e.ident.UTF8String, false, name, err);
    [[NSFileManager defaultManager] removeItemAtPath:file error:nil];
    return ok ? [NSString stringWithFormat:@"Installed: %@. It is in the game at its next start.", NS(name)] : NS(err);
  }];
}

- (void)buildModPage:(UIStackView*)stack {
  __weak Wwe12LauncherViewController* weakSelf = self;
  W12Entry* e = _open;
  UIStackView* box = Card(stack, nil);
  [box addArrangedSubview:Label(e.name, 22.0, W12_TEXT, YES)];
  [box addArrangedSubview:Label([NSString stringWithFormat:@"by %@%@", e.author,
                                                           e.version.length ? [@"   v" stringByAppendingString:e.version] : @""],
                                14.0, W12_SOFT, NO)];
  if (e.creator.length) [box addArrangedSubview:Label([@"Original creator: " stringByAppendingString:e.creator], 13.0, W12_SOFT, NO)];
  NSArray<NSString*>* pics = e.pics.count == 0 && e.preview.length ? @[ e.preview ] : e.pics;
  for (NSString* rel in pics) {
    UIImageView* v = [[UIImageView alloc] init];
    v.contentMode = UIViewContentModeScaleAspectFit;
    [v.heightAnchor constraintEqualToConstant:200.0].active = YES;
    [self picture:v path:rel max:kMaxPicture];
    [box addArrangedSubview:v];
  }
  [box addArrangedSubview:Label([@"Type: " stringByAppendingString:[e.types componentsJoinedByString:@", "]], 13.0, W12_SOFT, NO)];
  if (e.tags.count) [box addArrangedSubview:Label([@"Tags: " stringByAppendingString:[e.tags componentsJoinedByString:@", "]], 13.0, W12_SOFT, NO)];
  [box addArrangedSubview:Label(Facts(e), 13.0, W12_SOFT, NO)];
  if (e.port.length) [box addArrangedSubview:Label([@"Made for the port version: " stringByAppendingString:e.port], 13.0, W12_SOFT, NO)];
  if (e.about.length) [box addArrangedSubview:Label(e.about, 14.0, W12_TEXT, NO)];
  if (e.notes.length) [box addArrangedSubview:Label([@"Notes: " stringByAppendingString:e.notes], 13.0, W12_SOFT, NO)];
  const BOOL again = [self isInstalled:e mods:MakeMods().List()];
  if (again) [box addArrangedSubview:Label(@"Already installed (installing again replaces it).", 13.0, W12_GOOD, NO)];
  [box addArrangedSubview:Button(again ? @"Install again" : @"Install", YES, ^{
    [weakSelf ask:@"Download and install this mod?"
             text:[NSString stringWithFormat:@"%@\nby %@\n%@, from %@\n\nThe file is checked (size and SHA-256) before it is installed. A mod made by a player is not checked by us.",
                                             e.name, e.author, Human(e.size), RepoName()]
              yes:@"Install"
           action:^{ [weakSelf install:e]; }];
  })];
}

// The lines under the search bar: drawn again alone while the player types (the keyboard stays).
- (void)buildResults {
  UIStackView* results = _results;
  if (!results) return;
  for (UIView* v in [results.arrangedSubviews copy]) [v removeFromSuperview];
  __weak Wwe12LauncherViewController* weakSelf = self;
  UIStackView* box = Card(results, nil);
  if (_loading) [box addArrangedSubview:Label(@"Reading the list...", 14.0, W12_SOFT, NO)];
  if (_problem) [box addArrangedSubview:Label(_problem, 13.0, W12_WARN, NO)];
  if (!_index) return;
  if (_index.entries.count == 0) {
    [box addArrangedSubview:Label(@"No community mods yet.", 16.0, W12_TEXT, NO)];
    [box addArrangedSubview:Label(@"Share yours: docs/SHARING_MODS.md on the project's GitHub page (iMrBurn/wwe12-pc) says how, with the Mod Maker on a PC.", 12.0, W12_DIM, NO)];
  } else {
    NSString* needle = [[_search stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]] lowercaseString];
    NSString* type = _type;
    NSArray<W12Entry*>* found = [_index.entries filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(W12Entry* e, NSDictionary*) {
      if (type.length && ![e.types containsObject:type]) return NO;
      if (needle.length == 0 || [e.name.lowercaseString containsString:needle] || [e.author.lowercaseString containsString:needle]) return YES;
      for (NSString* t in e.tags)
        if ([t.lowercaseString containsString:needle]) return YES;
      return NO;
    }]];
    const NSInteger sort = _sort;
    found = [found sortedArrayUsingComparator:^NSComparisonResult(W12Entry* x, W12Entry* y) {
      if (sort == 1) return [x.name caseInsensitiveCompare:y.name];
      if (sort == 2) return [x.author caseInsensitiveCompare:y.author];
      return [y.date compare:x.date];
    }];
    const NSInteger perPage = 20, total = (NSInteger)found.count;
    const NSInteger pages = MAX(1, (total + perPage - 1) / perPage);
    _resultPage = MIN(_resultPage, pages - 1);
    [box addArrangedSubview:Label([NSString stringWithFormat:@"%ld found. Tap a mod for its page.", (long)total], 13.0, W12_SOFT, NO)];
    const std::vector<wwe12ios::Mod> list = MakeMods().List();
    for (NSInteger i = _resultPage * perPage; i < MIN(total, (_resultPage + 1) * perPage); ++i) {
      W12Entry* e = found[i];
      UIImageView* pic = [[UIImageView alloc] init];
      pic.contentMode = UIViewContentModeScaleAspectFill;
      pic.clipsToBounds = YES;
      pic.backgroundColor = W12_LINE;
      [pic.widthAnchor constraintEqualToConstant:112.0].active = YES;
      [pic.heightAnchor constraintEqualToConstant:63.0].active = YES;
      [self picture:pic path:e.preview max:kMaxPreview];
      UIStackView* words = [[UIStackView alloc] init];
      words.axis = UILayoutConstraintAxisVertical;
      UILabel* name = Label(e.name, 17.0, W12_TEXT, YES);
      name.numberOfLines = 1;
      [words addArrangedSubview:name];
      UILabel* by = Label([NSString stringWithFormat:@"by %@  |  %@", e.author, [e.types componentsJoinedByString:@", "]], 12.0, W12_SOFT, NO);
      by.numberOfLines = 1;
      [words addArrangedSubview:by];
      [words addArrangedSubview:Label(Facts(e), 12.0, W12_DIM, NO)];
      if ([self isInstalled:e mods:list]) [words addArrangedSubview:Label(@"INSTALLED", 12.0, W12_GOOD, NO)];
      UIStackView* line = [[UIStackView alloc] initWithArrangedSubviews:@[ pic, words ]];
      line.spacing = 10.0;
      line.alignment = UIStackViewAlignmentCenter;
      line.userInteractionEnabled = NO;
      line.translatesAutoresizingMaskIntoConstraints = NO;
      UIControl* card = [[UIControl alloc] init];
      card.backgroundColor = W12_SURFACE2;
      [card addSubview:line];
      [NSLayoutConstraint activateConstraints:@[
        [line.topAnchor constraintEqualToAnchor:card.topAnchor constant:8.0],
        [line.bottomAnchor constraintEqualToAnchor:card.bottomAnchor constant:-8.0],
        [line.leadingAnchor constraintEqualToAnchor:card.leadingAnchor constant:8.0],
        [line.trailingAnchor constraintEqualToAnchor:card.trailingAnchor constant:-8.0],
      ]];
      [card addAction:[UIAction actionWithHandler:^(__kindof UIAction*) {
        Wwe12LauncherViewController* s = weakSelf;
        if (!s) return;
        s->_open = e;
        if (!s->_busy) s->_message = nil;
        [s showPage:7];
      }] forControlEvents:UIControlEventTouchUpInside];
      [box addArrangedSubview:card];
    }
    if (pages > 1) {
      UIButton* previous = Button(@"Previous", NO, ^{ [weakSelf turn:-1]; });
      UIButton* next = Button(@"Next", NO, ^{ [weakSelf turn:1]; });
      previous.enabled = _resultPage > 0;
      next.enabled = _resultPage + 1 < pages;
      UILabel* where = Label([NSString stringWithFormat:@"Page %ld / %ld", (long)(_resultPage + 1), (long)pages], 14.0, W12_TEXT, NO);
      where.textAlignment = NSTextAlignmentCenter;
      UIStackView* nav = [[UIStackView alloc] initWithArrangedSubviews:@[ previous, where, next ]];
      nav.distribution = UIStackViewDistributionFillEqually;
      nav.alignment = UIStackViewAlignmentCenter;
      [box addArrangedSubview:nav];
    }
  }
  if (_index.forModMaker > 0)
    [box addArrangedSubview:Label([NSString stringWithFormat:@"%d creation(s) (CAW, logos) install from the Mod Maker on a PC.", _index.forModMaker], 12.0, W12_DIM, NO)];
  if (_index.skipped > 0)
    [box addArrangedSubview:Label([NSString stringWithFormat:@"%d entry(ies) of the list were refused (invalid or not allowed).", _index.skipped], 12.0, W12_DIM, NO)];
  [box addArrangedSubview:Button(@"Stop reading community mods", NO, ^{
    Wwe12LauncherViewController* s = weakSelf;
    if (!s) return;
    [[NSUserDefaults standardUserDefaults] setBool:NO forKey:@"discovery_consent"];
    s->_index = nil;
    s->_problem = nil;
    [s showPage:7];
  })];
}

- (void)turn:(NSInteger)by {
  _resultPage += by;
  [self buildResults];
  _scroll.contentOffset = CGPointZero;
}

- (UIButton*)drop:(NSString*)title names:(NSArray<NSString*>*)names now:(NSInteger)now picked:(void (^)(NSInteger))picked {
  W12Button* b = Bar([NSString stringWithFormat:@"%@: %@", title, names[now]], 15.0, 36.0, W12_SURFACE2, W12_TEXT, nil);
  NSMutableArray<UIMenuElement*>* items = [NSMutableArray array];
  for (NSInteger i = 0; i < (NSInteger)names.count; ++i) {
    UIAction* a = [UIAction actionWithTitle:names[i] image:nil identifier:nil handler:^(__kindof UIAction*) { picked(i); }];
    a.state = i == now ? UIMenuElementStateOn : UIMenuElementStateOff;
    [items addObject:a];
  }
  b.menu = [UIMenu menuWithTitle:@"" children:items];
  b.showsMenuAsPrimaryAction = YES;
  return b;
}

- (void)buildDiscovery:(UIStackView*)stack {
  __weak Wwe12LauncherViewController* weakSelf = self;
  if (![[NSUserDefaults standardUserDefaults] boolForKey:@"discovery_consent"]) {
    UIStackView* box = Card(stack, @"Community mods");
    [box addArrangedSubview:Label(@"DISCOVERY shows mods made by players and shared on GitHub.", 14.0, W12_TEXT, NO)];
    [box addArrangedSubview:Label(@"Nothing is read from the internet until you tap the button below. Then the launcher reads the list of mods and the pictures of the page you look at, from raw.githubusercontent.com. It sends nothing about you. A mod is downloaded only when you tap INSTALL and confirm.", 13.0, W12_SOFT, NO)];
    [box addArrangedSubview:Label(@"These mods are made by players and are not checked by us. The launcher refuses programs, and every file is checked against the list's SHA-256. Install only what you trust.", 13.0, W12_WARN, NO)];
    [box addArrangedSubview:Button(@"Look at the community mods", YES, ^{
      [[NSUserDefaults standardUserDefaults] setBool:YES forKey:@"discovery_consent"];
      [weakSelf loadIndex];
    })];
    return;
  }
  if (!_index && !_loading && !_problem) {
    dispatch_async(dispatch_get_main_queue(), ^{ [weakSelf loadIndex]; });
  }
  if (_open) {
    [self buildModPage:stack];
    return;
  }

  UIStackView* search = Card(stack, nil);
  UITextField* field = [[UITextField alloc] init];
  field.text = _search;
  field.placeholder = @"Name, author, tag";
  field.borderStyle = UITextBorderStyleRoundedRect;
  field.autocorrectionType = UITextAutocorrectionTypeNo;
  field.returnKeyType = UIReturnKeySearch;
  [field addAction:[UIAction actionWithHandler:^(__kindof UIAction* a) {
    Wwe12LauncherViewController* s = weakSelf;
    if (!s) return;
    s->_search = ((UITextField*)a.sender).text ? ((UITextField*)a.sender).text : @"";
    s->_resultPage = 0;
    [s buildResults];
  }] forControlEvents:UIControlEventEditingChanged];
  [field addAction:[UIAction actionWithHandler:^(__kindof UIAction* a) { [(UITextField*)a.sender resignFirstResponder]; }]
      forControlEvents:UIControlEventEditingDidEndOnExit];
  [search addArrangedSubview:field];

  NSMutableSet<NSString*>* all = [NSMutableSet set];
  for (W12Entry* e in _index.entries) [all addObjectsFromArray:e.types];
  NSArray<NSString*>* types = [@[ @"" ] arrayByAddingObjectsFromArray:[all.allObjects sortedArrayUsingSelector:@selector(compare:)]];
  if (![types containsObject:_type]) _type = @"";
  NSMutableArray<NSString*>* names = [types mutableCopy];
  names[0] = @"All types";
  UIStackView* drops = [[UIStackView alloc] init];
  drops.spacing = 2.0;
  drops.distribution = UIStackViewDistributionFillEqually;
  [drops addArrangedSubview:[self drop:@"Type" names:names now:(NSInteger)[types indexOfObject:_type] picked:^(NSInteger i) {
    Wwe12LauncherViewController* s = weakSelf;
    if (!s) return;
    s->_type = types[i];
    s->_resultPage = 0;
    [s showPage:7];
  }]];
  [drops addArrangedSubview:[self drop:@"Sort" names:@[ @"Newest", @"Name", @"Author" ] now:_sort picked:^(NSInteger i) {
    Wwe12LauncherViewController* s = weakSelf;
    if (!s) return;
    s->_sort = i;
    s->_resultPage = 0;
    [s showPage:7];
  }]];
  [drops addArrangedSubview:Button(@"Refresh", NO, ^{ [weakSelf loadIndex]; })];
  [search addArrangedSubview:drops];

  _results = [[UIStackView alloc] init];
  _results.axis = UILayoutConstraintAxisVertical;
  [stack addArrangedSubview:_results];
  [self buildResults];
}

- (UIView*)buildModsPage {
  UIStackView* stack = nil;
  UIScrollView* page = [self scrollPage:&stack];
  MakeDir(Docs() + "/mods");
  [self addProgressTo:stack];
  if (_busy) return page;  // the mods are being written: not read now
  if (_modsTab == 0) [self buildDiscovery:stack];
  else if (_modsTab == 1) [self buildInstalledMods:stack];
  else [self buildTextures:stack];
  return page;
}

// ---- Music: the player's own entrance songs ----
// Documents/music, as next to the PC exe: the game lists each song by its file name in Create an Entrance
// (USER PLAYLIST) and plays it with the iPhone's decoders (docs/ios/ios_sdk_edits.py). Same names as
// Android's MusicPage.java.

static std::string MusicDir() { return Docs() + "/music"; }
static const char* const kSongTypes[] = {".mp3", ".m4a", ".aac", ".wav", ".flac"};
static const NSUInteger kSongNameChars = 39;  // the longest name the game shows

static bool IsSong(const std::string& name) {
  for (const char* t : kSongTypes)
    if (EndsWith(name, t)) return true;
  return false;
}

// A name the game's font can write: accents removed, plain characters only, 39 at most.
static NSString* CleanSongName(NSString* s) {
  NSArray<NSString*>* whole = @[ @"ß", @"ss", @"æ", @"ae", @"Æ", @"AE", @"œ", @"oe", @"Œ", @"OE", @"ø", @"o", @"Ø", @"O",
                                 @"ł", @"l", @"Ł", @"L", @"đ", @"d", @"Đ", @"D", @"ı", @"i", @"’", @"'" ];
  for (NSUInteger i = 0; i < whole.count; i += 2) s = [s stringByReplacingOccurrencesOfString:whole[i] withString:whole[i + 1]];
  NSString* out = s.decomposedStringWithCanonicalMapping;
  NSArray<NSArray<NSString*>*>* rules = @[ @[ @"[^A-Za-z0-9 _'()&.-]", @"" ], @[ @" +", @" " ], @[ @"^[ .]+|[ .]+$", @"" ] ];
  for (NSArray<NSString*>* r in rules)
    out = [out stringByReplacingOccurrencesOfString:r[0] withString:r[1] options:NSRegularExpressionSearch
                                              range:NSMakeRange(0, out.length)];
  if (out.length > kSongNameChars)
    out = [[out substringToIndex:kSongNameChars] stringByTrimmingCharactersInSet:[NSCharacterSet characterSetWithCharactersInString:@" ."]];
  return out.length ? out : @"Song";
}

// Two songs can't share a name, whatever their types (the game shows the name alone): " (2)", " (3)"...
static std::string FreeSongPath(NSString* name, const std::string& type) {
  NSString* s = name;
  for (int n = 2;; ++n) {
    bool taken = false;
    for (const char* t : kSongTypes) taken = taken || IsFile(MusicDir() + "/" + s.UTF8String + t);
    if (!taken) return MusicDir() + "/" + s.UTF8String + type;
    NSString* end = [NSString stringWithFormat:@" (%d)", n];
    s = [[name substringToIndex:MIN(name.length, kSongNameChars - end.length)] stringByAppendingString:end];
  }
}

- (void)stopSong {
  [_player stop];
  _player = nil;
  _playing = nil;
}

- (void)addSongs:(const std::vector<std::filesystem::path>&)files {
  const std::vector<std::filesystem::path> picked = files;
  [self work:@"Copying..." job:^NSString*(void) {
    MakeDir(MusicDir());
    int added = 0;
    NSString* refused = @"";
    for (const std::filesystem::path& file : picked) {
      const std::string from = file.string();
      NSString* name = NS(file.filename().string());
      std::string type;
      for (const char* t : kSongTypes)
        if (EndsWith(from, t)) type = t;
      if (type.empty()) {
        refused = [refused stringByAppendingFormat:@"\nNot added: %@ (the game can't play this type of file)", name];
        continue;
      }
      const std::string to = FreeSongPath(CleanSongName(name.stringByDeletingPathExtension), type);
      if ([[NSFileManager defaultManager] copyItemAtPath:NS(from) toPath:NS(to) error:nil]) ++added;
      else refused = [refused stringByAppendingFormat:@"\nNot added: %@ (is the phone full?)", name];
    }
    return [NSString stringWithFormat:@"%d song(s) added. In the game: Create an Entrance, music, USER PLAYLIST.%@", added, refused];
  }];
}

- (UIView*)buildMusicPage {
  UIStackView* stack = nil;
  UIScrollView* page = [self scrollPage:&stack];
  __weak Wwe12LauncherViewController* weakSelf = self;
  [self addProgressTo:stack];
  UIStackView* card = Card(stack, @"Your entrance songs");
  [card addArrangedSubview:Label(@"Add your own songs (mp3, m4a, aac, wav, flac), then pick them for an entrance. In the game: Create an Entrance, music, USER PLAYLIST. Their volume is set to match the game's music.", 12.0, W12_DIM, NO)];
  UIButton* add = Button(@"Add songs", YES, ^{ [weakSelf pick:kPickMusic]; });
  add.enabled = !_busy;
  [card addArrangedSubview:add];
  if (_busy) return page;
  MakeDir(MusicDir());
  BOOL any = NO;
  for (const std::string& file : ListFiles(MusicDir())) {
    if (!IsSong(file)) continue;
    any = YES;
    NSString* ns = NS(file);
    NSString* title = ns.stringByDeletingPathExtension;
    uint64_t size = 0;
    IsFile(MusicDir() + "/" + file, &size);
    const BOOL mine = [_playing isEqualToString:ns];
    UILabel* l = Label([NSString stringWithFormat:@"%@\n%@", title, Human(size)], 13.0, W12_TEXT, NO);
    [l setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    UIStackView* row = [[UIStackView alloc] initWithArrangedSubviews:@[ l, Button(mine ? @"Stop" : @"Listen", NO, ^{
      [weakSelf listen:mine ? nil : ns];
    }), Button(@"Remove", NO, ^{
      [weakSelf ask:@"Remove this song?"
               text:[title stringByAppendingString:@"\nAn entrance that uses it will have no music."]
                yes:@"Remove"
             action:^{
               [weakSelf stopSong];
               unlink((MusicDir() + "/" + ns.UTF8String).c_str());
               [weakSelf setMessage:@"Removed."];
             }];
    }) ]];
    row.spacing = 8.0;
    row.alignment = UIStackViewAlignmentCenter;
    [card addArrangedSubview:row];
  }
  if (!any) [card addArrangedSubview:Label(@"No songs yet.", 14.0, W12_DIM, NO)];
  return page;
}

// file = nil: stop.
- (void)listen:(NSString*)file {
  [self stopSong];
  if (file) {
    [[AVAudioSession sharedInstance] setCategory:AVAudioSessionCategoryPlayback error:nil];
    _player = [[AVAudioPlayer alloc] initWithContentsOfURL:[NSURL fileURLWithPath:NS(MusicDir() + "/" + file.UTF8String)]
                                                     error:nil];
    if ([_player play]) _playing = file;
    else _message = @"This iPhone can't play that song: the game won't either.";
  }
  [self showPage:8];
}

// ---- Saves ----

- (void)confirm:(NSString*)message action:(void (^)(void))action {
  UIAlertController* a = [UIAlertController alertControllerWithTitle:nil message:message preferredStyle:UIAlertControllerStyleAlert];
  [a addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]];
  [a addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDestructive handler:^(UIAlertAction*) { action(); }]];
  [self presentViewController:a animated:YES completion:nil];
}

- (UIView*)buildSavesPage {
  UIStackView* stack = nil;
  UIScrollView* page = [self scrollPage:&stack];
  __weak Wwe12LauncherViewController* weakSelf = self;

  UIStackView* mk = Card(stack, @"Back up");
  [mk addArrangedSubview:Label(@"A backup copies your save and your achievements (not the DLC). Restoring or deleting always backs up your current save first.", 13.0, W12_DIM, NO)];
  _backupName = [[UITextField alloc] init];
  _backupName.placeholder = @"Backup name (optional)";
  _backupName.borderStyle = UITextBorderStyleRoundedRect;
  _backupName.autocorrectionType = UITextAutocorrectionTypeNo;
  [mk addArrangedSubview:_backupName];
  [mk addArrangedSubview:Button(@"Back up now", YES, ^{
    Wwe12LauncherViewController* s = weakSelf;
    if (!s) return;
    const std::string label = s->_backupName.text ? std::string([s->_backupName.text UTF8String]) : std::string();
    const std::string made = MakeBackup(label, false);
    [s setMessage:made.empty() ? @"Nothing to back up yet: play and save once first."
                               : [NSString stringWithFormat:@"Backup created: %@", NS(made)]];
  })];
  if (_message) [mk addArrangedSubview:Label(_message, 13.0, W12_GOLD, NO)];

  UIStackView* list = Card(stack, @"Backups");
  const std::vector<std::string> names = BackupNames();
  if (names.empty()) [list addArrangedSubview:Label(@"No backup yet.", 14.0, W12_DIM, NO)];
  for (const std::string& n : names) {
    NSString* ns = NS(n);
    UIStackView* row = [[UIStackView alloc] init];
    row.spacing = 8.0;
    row.alignment = UIStackViewAlignmentCenter;
    UILabel* l = Label(ns, 12.0, W12_TEXT, NO);
    [l setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    [row addArrangedSubview:l];
    [row addArrangedSubview:Button(@"Restore", NO, ^{
      [weakSelf confirm:@"Replace your current save with this backup? Your current save is backed up first." action:^{
        const std::string name = std::string([ns UTF8String]);
        const std::string from = BackupsDir() + "/" + name;
        MakeBackup("", true);
        [[NSFileManager defaultManager] removeItemAtPath:NS(SaveDir()) error:nil];
        [[NSFileManager defaultManager] removeItemAtPath:NS(AchFile()) error:nil];
        if (PathExists(from + "/B13EBABEBABEBABE/54510890")) CopyReplace(from + "/B13EBABEBABEBABE/54510890", SaveDir());
        if (PathExists(from + "/achievements/54510890.toml")) CopyReplace(from + "/achievements/54510890.toml", AchFile());
        [weakSelf setMessage:@"Save restored. It is used the next time you press PLAY."];
      }];
    })];
    [row addArrangedSubview:Button(@"Delete", NO, ^{
      [weakSelf confirm:@"Delete this backup?" action:^{
        [[NSFileManager defaultManager] removeItemAtPath:NS(BackupsDir() + "/" + std::string([ns UTF8String])) error:nil];
        [weakSelf setMessage:@"Backup deleted."];
      }];
    })];
    [list addArrangedSubview:row];
  }
  [list addArrangedSubview:Label(@"The backups are in Documents/wwe12/SaveBackups: copy a folder out with the Files app to keep it, or copy one in to restore it here.", 12.0, W12_DIM, NO)];

  UIStackView* del = Card(stack, @"Your save");
  [del addArrangedSubview:Label(@"Starts over with an empty save. It is backed up first.", 13.0, W12_DIM, NO)];
  [del addArrangedSubview:Button(@"Delete my save", NO, ^{
    [weakSelf confirm:@"Delete your save? A backup is made first." action:^{
      MakeBackup("", true);
      [[NSFileManager defaultManager] removeItemAtPath:NS(SaveDir()) error:nil];
      [[NSFileManager defaultManager] removeItemAtPath:NS(AchFile()) error:nil];
      [weakSelf setMessage:@"Save deleted (a backup was made)."];
    }];
  })];
  return page;
}

// ---- the screen ----

// The header of a page: back, title, PLAY; then MODS' tabs.
- (UIView*)frame:(UIView*)page index:(NSInteger)index {
  __weak Wwe12LauncherViewController* weakSelf = self;
  const BOOL mods = index == 2 || index == 7;
  NSString* titles[] = {@"", @"GAME", @"MODS", @"SETTINGS", @"CONTROLS", @"ABOUT", @"SAVES", @"MODS", @"MUSIC"};
  UILabel* title = [[UILabel alloc] init];
  title.text = titles[index];
  title.font = Heading(28.0);
  title.textColor = W12_GOLD;
  UIStackView* titleBox = [[UIStackView alloc] initWithArrangedSubviews:@[ title, Brush(120.0) ]];
  titleBox.axis = UILayoutConstraintAxisVertical;
  titleBox.alignment = UIStackViewAlignmentLeading;
  titleBox.spacing = 1.0;
  UIButton* back = Bar(@"< BACK", 16.0, 38.0, W12_SURFACE2, W12_TEXT, ^{
    Wwe12LauncherViewController* s = weakSelf;
    if (!s) return;
    if (s->_open) {  // a mod's page: back to the list
      s->_open = nil;
      [s showPage:s->_page];
    } else {
      [s open:0];
    }
  });
  UIButton* play = Bar(@"PLAY", 22.0, 42.0, W12_GOLD, W12_INK, ^{ [weakSelf play]; });
  play.enabled = !_busy && !FindGame().empty();
  [play.widthAnchor constraintEqualToConstant:130.0].active = YES;
  UIStackView* header = [[UIStackView alloc] initWithArrangedSubviews:@[ back, titleBox, [[UIView alloc] init], play ]];
  header.spacing = 14.0;
  header.alignment = UIStackViewAlignmentCenter;

  NSMutableArray<UIView*>* parts = [NSMutableArray arrayWithObject:header];
  if (mods) {
    UIStackView* tabs = [[UIStackView alloc] init];
    tabs.spacing = 2.0;
    tabs.distribution = UIStackViewDistributionFillEqually;
    NSArray<NSString*>* names = @[ @"DISCOVERY", @"INSTALLED", @"TEXTURES", @"DLC" ];
    const NSInteger on = index == 2 ? 3 : _modsTab;
    for (NSInteger i = 0; i < 4; ++i) {
      [tabs addArrangedSubview:Bar(names[i], 16.0, 36.0, i == on ? W12_GOLD : W12_SURFACE2, i == on ? W12_INK : W12_TEXT, ^{
        Wwe12LauncherViewController* s = weakSelf;
        if (!s) return;
        if (i < 3) s->_modsTab = i;
        [s open:i == 3 ? 2 : 7];
      })];
    }
    [parts addObject:tabs];
  }
  [parts addObject:page];
  UIStackView* all = [[UIStackView alloc] initWithArrangedSubviews:parts];
  all.axis = UILayoutConstraintAxisVertical;
  all.spacing = 8.0;
  return all;
}

- (void)showPage:(NSInteger)index {
  // The same page drawn again (a switch, a result) stays where it was.
  const NSInteger shown = index * 100 + (index == 7 ? _modsTab * 2 + (_open ? 1 : 0) : 0);
  const CGPoint at = _scroll && shown == _shown ? _scroll.contentOffset : CGPointZero;
  _shown = shown;
  _page = index;
  _scroll = nil;
  _results = nil;
  if (index != 8) [self stopSong];
  [self.view endEditing:YES];
  for (UIView* v in [_content.subviews copy]) [v removeFromSuperview];
  UIView* page = index == 0 ? [self buildHomePage]
                 : [self frame:index == 1   ? [self buildInstallPage]
                               : index == 2 ? [self buildDlcPage]
                               : index == 3 ? [self buildSettingsPage]
                               : index == 4 ? [self buildControlsPage]
                               : index == 5 ? [self buildSupportPage]
                               : index == 6 ? [self buildSavesPage]
                               : index == 8 ? [self buildMusicPage]
                                            : [self buildModsPage]
                         index:index];
  page.translatesAutoresizingMaskIntoConstraints = NO;
  [_content addSubview:page];
  [NSLayoutConstraint activateConstraints:@[
    [page.topAnchor constraintEqualToAnchor:_content.topAnchor],
    [page.bottomAnchor constraintEqualToAnchor:_content.bottomAnchor],
    [page.leadingAnchor constraintEqualToAnchor:_content.leadingAnchor],
    [page.trailingAnchor constraintEqualToAnchor:_content.trailingAnchor],
  ]];
  if (_scroll && at.y > 0) {
    [self.view layoutIfNeeded];
    const CGFloat end = MAX(0.0, _scroll.contentSize.height - _scroll.bounds.size.height);
    _scroll.contentOffset = CGPointMake(0, MIN(at.y, end));
  }
}

- (void)viewDidLoad {
  [super viewDidLoad];
  TomlRepair();
  self.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
  self.view.backgroundColor = W12_BG;
  _pictures = [[NSCache alloc] init];
  _search = @"";
  _type = @"";
  W12Fire* fire = [[W12Fire alloc] initWithStrength:0.55];
  fire.frame = self.view.bounds;
  fire.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
  [self.view addSubview:fire];
  _content = [[UIView alloc] init];
  _content.translatesAutoresizingMaskIntoConstraints = NO;
  [self.view addSubview:_content];
  UILayoutGuide* safe = self.view.safeAreaLayoutGuide;
  [NSLayoutConstraint activateConstraints:@[
    [_content.topAnchor constraintEqualToAnchor:safe.topAnchor constant:8.0],
    [_content.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:12.0],
    [_content.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-12.0],
    [_content.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor constant:-4.0],
  ]];
  [self showPage:0];
}

- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskLandscape; }
- (BOOL)prefersStatusBarHidden { return YES; }

@end

// Called at the start of main(), before the game makes its window: shows the launcher and returns when
// Play is pressed (SDL already owns UIApplicationMain, so a nested run loop keeps UIKit alive).
// While it is up, the on-screen controller (wwe12_touch_ios.mm) stays away so the buttons get the touches.
// For wwe12_bc_decode.cpp: true when the GPU cannot sample BC (DXT) textures.
extern "C" bool Wwe12IosLacksBC(void) {
  bool has = false;
  if (@available(iOS 16.4, *))
    has = MTLCreateSystemDefaultDevice().supportsBCTextureCompression;
  NSLog(@"[gpu] BC textures: %s", has ? "yes" : "no, decoded on the CPU");
  return !has;
}

extern "C" volatile int Wwe12IosLauncherActive = 0;

extern "C" void Wwe12IosLauncherShow(void) {
  @autoreleasepool {
    if (IsFile(Docs() + "/skip_launcher")) {
      std::fprintf(stderr, "[boot] launcher: skipped (skip_launcher file)\n");
      return;
    }
    UIWindowScene* scene = nil;
    for (UIScene* candidate in [UIApplication sharedApplication].connectedScenes) {
      if ([candidate isKindOfClass:[UIWindowScene class]]) {
        scene = (UIWindowScene*)candidate;
        break;
      }
    }
    if (!scene) {
      std::fprintf(stderr, "[boot] launcher: no window scene, starting the game directly\n");
      return;
    }
    __block BOOL play = NO;
    Wwe12LauncherViewController* controller = [[Wwe12LauncherViewController alloc] init];
    controller.onPlay = ^{ play = YES; };
    Wwe12IosLauncherActive = 1;
    UIWindow* window = [[UIWindow alloc] initWithWindowScene:scene];
    window.rootViewController = controller;
    [window makeKeyAndVisible];
    std::fprintf(stderr, "[boot] launcher: shown\n");
    NSRunLoop* loop = [NSRunLoop currentRunLoop];
    while (!play) {
      BOOL ran = [loop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
      if (!ran) usleep(10000);
    }
    std::fprintf(stderr, "[boot] launcher: Play pressed\n");
    window.hidden = YES;
    // let UIKit finish hiding it before the game makes its own window
    for (int i = 0; i < 6; ++i) {
      [loop runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
    }
    window.rootViewController = nil;
    Wwe12IosLauncherActive = 0;
  }
}

// ---- foreground / background ----
// iOS stops a game that submits GPU work while it is not the active app. These notifications keep
// Wwe12IosInactive, which wwe12_ios.cpp's per-frame hook waits on.
extern "C" volatile int Wwe12IosInactive = 0;

__attribute__((constructor(104))) static void Wwe12IosWatchActivity() {
  NSNotificationCenter* center = NSNotificationCenter.defaultCenter;
  void (^inactive)(NSNotification*) = ^(NSNotification*) { Wwe12IosInactive = 1; };
  void (^active)(NSNotification*) = ^(NSNotification*) { Wwe12IosInactive = 0; };
  [center addObserverForName:UIApplicationWillResignActiveNotification object:nil queue:nil usingBlock:inactive];
  [center addObserverForName:UIApplicationDidEnterBackgroundNotification object:nil queue:nil usingBlock:inactive];
  [center addObserverForName:UIApplicationDidBecomeActiveNotification object:nil queue:nil usingBlock:active];
  [center addObserverForName:UIApplicationWillEnterForegroundNotification object:nil queue:nil usingBlock:active];
}
