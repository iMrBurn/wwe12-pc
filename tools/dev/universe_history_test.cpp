// Prints the Universe encyclopedia's pages (wwe12_universe_history.h) from a universe_stats.txt, without the game:
//   clang++ -std=c++20 -I port/src/native tools/dev/universe_history_test.cpp -o history_test.exe
//   history_test <universe_stats.txt> <today> [language 0-4] [page: shows titles records rivals duel profile slammy stories,
//   and with pictures: shows+ records+ duel+ profile+ rivals+ slammy+ stories+]
// Superstars and titles have made-up names here ("SUPERSTAR 139").
#include "wwe12_universe_history.h"

#include <fstream>
#include <iostream>

using namespace wwe12::history;

int main(int argc, char **argv) {
  if (argc < 3)
    return 1;
  World w;
  w.now = u32(std::stoul(argv[2]));
  w.lang = argc > 3 ? std::stoi(argv[3]) : 0;
  const std::string only = argc > 4 ? argv[4] : "";
  w.name = [](u32 id) { return "SUPERSTAR " + std::to_string(id); };
  w.title = [](u32 t) { return "TITLE NUMBER " + std::to_string(t) + " CHAMPIONSHIP"; };
  w.show = [](u32 s) { return s < 10 ? "SHOW " + std::to_string(s) : "PPV NAME " + std::to_string(s); };
  w.type = [](u32 t) { return "MATCH TYPE " + std::to_string(t); };
  w.date = [&](u32 d) {
    return "M" + std::to_string(d / 28 % 12 + 1) + " WEEK " + std::to_string(d / 7 % 4 + 1) + "  -  YEAR " +
           std::to_string(d / kYearDays + 1);
  };
  w.woman = [](u32 id) { return id == 61 || id == 290 || id == 182 || id == 66 || id == 62; };
  w.titles = {0, 5, 11, 4, 1, 12, 9, 8};
  w.majors = {0, 1};
  Timeline t;
  std::ifstream f(argv[1]);
  t.Load(f, w.now);
  t.MakeReigns(w);
  std::cout << t.matches.size() << " matches, " << t.events.size() << " events, " << t.reigns.size() << " reigns, "
            << t.rewinds << " rewinds\n";
  size_t widest = 0;
  const auto print = [&](const char *what, const Rows &rows) {
    if (!only.empty() && only != what)
      return;
    std::cout << "\n===== " << what << ": " << rows.size() << " rows\n";
    for (size_t i = 0; i < rows.size(); ++i) {
      if (i % kPageRows == 0)
        std::cout << "--- page " << i / kPageRows + 1 << "\n";
      widest = std::max(widest, rows[i].label.size());
      if (rows[i].label.size() > 63 || rows[i].value.size() > 12)
        std::cout << "TOO LONG ";
      std::cout << (rows[i].section ? "# " : "  ") << rows[i].label << std::string(rows[i].label.size() < 56 ? 56 - rows[i].label.size() : 1, ' ')
                << rows[i].value << "\n";
    }
  };
  // the pages with pictures: a banner ("="), four cards ("-"): "label | name | detail | value", portraits, belt, logo
  const auto item = [&](const char *mark, const Item &x) {
    std::cout << mark << " " << x.label << " | " << x.name << " | " << x.detail << " | " << x.value << "   [" << x.a << " " << x.b
              << (x.versus ? " versus" : "") << "] belt " << x.title << " logo " << x.show << (x.top.empty() ? "" : "  top: " + x.top)
              << (x.label.size() > 63 || x.name.size() > 63 || x.detail.size() > 63 || x.value.size() > 6 ? "  TOO LONG" : "") << "\n";
  };
  const auto cards = [&](const char *what, const Items &items) {
    if (!only.empty() && only != what)
      return;
    std::cout << "\n===== " << what << ": " << items.size() << " items\n";
    for (size_t i = 0; i < items.size(); ++i)
      item(i % 5 ? " -" : "=", items[i]);
  };
  const auto under = [&](const char *what, const Rows &rows, const Heads &heads) {
    if (!only.empty() && only != what)
      return;
    print(what, rows);
    for (const Head &h : heads)
      item(("banner from page " + std::to_string(h.page + 1) + " =").c_str(), h.item);
  };
  {
    Heads heads;
    const Rows rows = PastShows(w, t, {}, &heads, 6);
    under("shows+", rows, heads);
  }
  {
    Heads heads;
    const Rows rows = Records(w, t, &heads);
    under("records+", rows, heads);
  }
  {
    Heads heads;
    const Rows rows = Duel(w, t, 51, 50, &heads);
    under("duel+", rows, heads);
  }
  cards("profile+", {ProfileItem(w, t, 268, "")});
  cards("rivals+", RivalryItems(w, t));
  cards("slammy+", SlammyItems(w, t));
  cards("stories+", StoryItems(w, t));
  print("shows", PastShows(w, t, {}, nullptr, 6));
  print("ppvs", PastShows(w, t, {-2, w.now}, nullptr, 4));
  for (const u32 title : w.titles)
    print("titles", TitleReigns(w, t, title));
  print("records", Records(w, t));
  print("rivals", Rivalries(w, t));
  print("duel", Duel(w, t, 51, 50));
  print("profile", Profile(w, t, 268));
  print("slammy", SlammyPages(w, t));
  print("stories", Stories(w, t));
  std::cout << "widest label " << widest << "\n";
}
