#ifndef STARTINGHANDS_HEADER
#define STARTINGHANDS_HEADER

//=====================================================================================
// Starting-hand rankings
//
//   auto r = STARTINGHANDS::ComputeRanking<EvaluatorHighPoker, 2, 2, 5>();   // hold'em: 169 classes
//   r.print(std::cout, 20);
//   r.save("holdem.csv");                      // ... later: auto r = STARTINGHANDS::Ranking::load("holdem.csv");
//   auto combos = r.top_combos(25);            // the top 25% of combos as card masks
//   STARTINGHANDS::Register(r);                // makes "top25%" usable in range strings with 2-card hands
//
// Every possible starting hand of NCARDS_START cards is put in its class (hands that only differ by a
// renaming of the suits, e.g. AhKh and AsKs). Each class is ranked by its equity against `opponents`
// random hands, computed with the equity engine (the player's remaining cards and the board are dealt
// at random). The template parameters are those of EQUITY::CalculateEquity plus the number of starting
// cards, e.g.
//   hold'em            <EvaluatorHighPoker, 2, 2, 5>
//   Omaha (hi, hi-lo)  <EvaluatorOmaha, 4, 4, 5>, <EvaluatorOmahaHighLow, 4, 4, 5>
//   7-card stud        <EvaluatorHighPoker, 3, 7, 0>   (ranked by the first 3 cards)
//   razz / stud8       <EvaluatorA5Lowball, 3, 7, 0>, <EvaluatorHighA5Low<8,0>, 3, 7, 0>
//   draw games         <EvaluatorBadugi, 4, 4, 0> with RankingOptions::n_drawing_rounds and ::strategy
//=====================================================================================

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#include "Card.h"
#include "DrawingStrategy.h"
#include "Equity.h"
#include "Range.h"
#include "Utils.h"

namespace STARTINGHANDS {

  using CARDS::Card;

  //=====================================================================================
  // The classes of ncards-card starting hands with all their combos (as card masks), sorted by name
  //=====================================================================================
  struct HandClasses {
    std::vector<std::string> hands;                 // canonical representative, e.g. "AsKs"
    std::vector<std::vector<uint64_t>> combos;       // all the hands in each class
  };

  inline HandClasses BuildHandClasses(int ncards, bool ignore_suits) {
    if(ncards < 1 or ncards > 5) throw std::runtime_error("BuildHandClasses: 1 to 5 cards");
    std::map<std::string, std::vector<uint64_t>> classes;
    std::array<Card, 5> hand;
    auto rec = [&](auto && self, int pos, int start, uint64_t mask) -> void {
      if(pos == ncards) {
        classes[UTILS::CanonicalHandString(hand.data(), ncards, true, ignore_suits)].push_back(mask);
        return;
      }
      for(int i = start; i < Card::NCARDS; i++) { hand[pos] = Card(i); self(self, pos + 1, i + 1, mask | (uint64_t(1) << i)); }
    };
    rec(rec, 0, 0, 0);
    HandClasses result;
    for(auto & [hand_string, masks] : classes) {
      result.hands.push_back(hand_string);
      result.combos.push_back(std::move(masks));
    }
    return result;
  }

  // A readable name: hold'em style for 2 cards ("AKs", "AKo", "QQ"), only the ranks when suits do not
  // matter ("A53" in razz), the canonical hand otherwise ("AsAhKsKh" = double-suited AAKK)
  inline std::string ClassName(const std::string & hand, bool ignore_suits) {
    if(ignore_suits) {
      std::string ranks;
      for(size_t i = 0; i < hand.size(); i += 2) ranks += hand[i];
      return ranks;
    }
    if(hand.size() != 4) return hand;
    std::string name{hand[0], hand[2]};
    if(hand[0] != hand[2] and not ignore_suits) name += (hand[1] == hand[3] ? 's' : 'o');
    return name;
  }

  //=====================================================================================
  // A ranking
  //=====================================================================================
  struct HandClass {
    std::string hand;            // canonical representative ("AsKs")
    std::string name;            // "AKs"
    int combos = 0;              // number of hands in the class
    double equity = 0;           // vs the random opponent(s)
    double std_error = 0;
    double cumulative = 0;       // % of all combos in this class and the better ones
  };

  enum class Boundary { AtLeast, AtMost, Nearest };

  struct Ranking {
    std::string game;
    int ncards_start = 0, ncards = 0, ncommunity = 0, opponents = 1;
    int64_t trials_per_hand = 0;
    bool ignore_suits = false;
    std::vector<HandClass> hands;                     // best first
    std::vector<std::vector<uint64_t>> class_combos;  // combos of hands[i]
    int64_t total_combos = 0;

    // Number of classes in the top `percent` % of combos.
    //   AtLeast: include the class that crosses the boundary (default, as "topX%" in ranges)
    //   AtMost:  stop before it;  Nearest: whichever is closer to `percent`
    size_t count_for_percent(double percent, Boundary boundary = Boundary::AtLeast) const {
      if(percent <= 0) return 0;
      size_t k = 0;
      while(k < hands.size() and hands[k].cumulative < percent - 1e-9) k++;
      if(k == hands.size()) return hands.size();
      if(boundary == Boundary::AtLeast) return k + 1;
      const double below = k == 0 ? 0.0 : hands[k-1].cumulative;
      if(boundary == Boundary::AtMost) return std::abs(hands[k].cumulative - percent) < 1e-9 ? k + 1 : k;
      return (hands[k].cumulative - percent < percent - below) ? k + 1 : k;
    }

    // The classes in the top `percent` %
    std::vector<HandClass> top(double percent, Boundary boundary = Boundary::AtLeast) const {
      return {hands.begin(), hands.begin() + count_for_percent(percent, boundary)};
    }

    // The combos (card masks) in the top `percent` %, or in the band from `from` % to `to` %
    std::vector<uint64_t> top_combos(double percent, Boundary boundary = Boundary::AtLeast) const {
      return band_combos(0, percent, boundary);
    }
    std::vector<uint64_t> band_combos(double from, double to, Boundary boundary = Boundary::AtLeast) const {
      std::vector<uint64_t> combos;
      for(size_t k = count_for_percent(from, boundary); k < count_for_percent(to, boundary); k++)
        combos.insert(combos.end(), class_combos[k].begin(), class_combos[k].end());
      std::sort(combos.begin(), combos.end());
      return combos;
    }

    // As a player for the equity engine
    EQUITY::HandSpec top_hand_spec(double percent, Boundary boundary = Boundary::AtLeast) const {
      EQUITY::HandSpec h;
      h.combos = top_combos(percent, boundary);
      std::ostringstream label;
      label << "top " << percent << "%";
      h.label = label.str();
      return h;
    }

    // The top X% as names, e.g. "AA, KK, AKs, ..."
    std::string top_names(double percent, Boundary boundary = Boundary::AtLeast) const {
      std::string s;
      for(auto & h : top(percent, boundary)) s += (s.empty() ? "" : ", ") + h.name;
      return s;
    }

    // The ordering for the range syntax ("topX%")
    std::shared_ptr<const RANGE::HandOrder> hand_order() const {
      auto order = std::make_shared<RANGE::HandOrder>();
      order->name = game + " equity vs " + std::to_string(opponents) + " random hand(s)";
      order->ncards = ncards_start;
      order->classes = class_combos;
      uint64_t sum = 0;
      for(auto & c : class_combos) order->cumulative.push_back(sum += c.size());
      return order;
    }

    void print(std::ostream & out = std::cout, size_t max_lines = size_t(-1)) const {
      out << "Starting hands " << game << ": " << hands.size() << " classes, " << total_combos << " combos, ranked by equity vs "
          << opponents << " random hand(s), " << trials_per_hand << " showdowns per class\n";
      out << "  rank  hand          combos   equity    +-      cumulative\n";
      for(size_t i = 0; i < hands.size() and i < max_lines; i++) {
        auto & h = hands[i];
        out << std::setw(6) << i + 1 << "  " << std::left << std::setw(12) << h.name << std::right << std::setw(7) << h.combos
            << std::fixed << std::setprecision(2) << std::setw(9) << 100 * h.equity << "%" << std::setprecision(3)
            << std::setw(7) << 100 * h.std_error << "%" << std::setprecision(2) << std::setw(11) << h.cumulative << "%\n";
        out.unsetf(std::ios::fixed);
      }
    }

    //=====================================================================================
    // CSV file: a few "# key: value" header lines, then rank,hand,name,combos,equity,std_error,cumulative
    //=====================================================================================
    void save(const std::string & path) const {
      std::ofstream out(path);
      if(not out) throw std::runtime_error("Cannot write " + path);
      out << "# PokerLibrary starting-hand ranking\n";
      out << "# game: " << game << "\n";
      out << "# ncards_start: " << ncards_start << "\n# ncards: " << ncards << "\n# ncommunity: " << ncommunity << "\n";
      out << "# opponents: " << opponents << "\n# trials_per_hand: " << trials_per_hand << "\n";
      out << "# ignore_suits: " << (ignore_suits ? 1 : 0) << "\n";
      out << "rank,hand,name,combos,equity,std_error,cumulative_percent\n";
      out << std::setprecision(10);
      for(size_t i = 0; i < hands.size(); i++) {
        auto & h = hands[i];
        out << i + 1 << "," << h.hand << "," << h.name << "," << h.combos << "," << h.equity << "," << h.std_error << "," << h.cumulative << "\n";
      }
    }

    static Ranking load(const std::string & path) {
      std::ifstream in(path);
      if(not in) throw std::runtime_error("Cannot read " + path);
      Ranking r;
      std::string line;
      std::map<std::string, std::string> header;
      std::vector<HandClass> rows;
      while(std::getline(in, line)) {
        if(line.empty()) continue;
        if(line[0] == '#') {
          auto colon = line.find(':');
          if(colon != std::string::npos) header[line.substr(2, colon - 2)] = line.substr(colon + 2);
          continue;
        }
        if(line.rfind("rank,", 0) == 0) continue;
        std::stringstream ss(line);
        std::string field;
        std::vector<std::string> f;
        while(std::getline(ss, field, ',')) f.push_back(field);
        if(f.size() != 7) throw std::runtime_error("Bad line in " + path + ": " + line);
        HandClass h;
        h.hand = f[1]; h.name = f[2]; h.combos = std::stoi(f[3]);
        h.equity = std::stod(f[4]); h.std_error = std::stod(f[5]); h.cumulative = std::stod(f[6]);
        rows.push_back(h);
      }
      auto get = [&](const std::string & key) {
        auto it = header.find(key);
        if(it == header.end()) throw std::runtime_error(path + ": missing header '" + key + "'");
        return it->second;
      };
      r.game = get("game");
      r.ncards_start = std::stoi(get("ncards_start"));
      r.ncards = std::stoi(get("ncards"));
      r.ncommunity = std::stoi(get("ncommunity"));
      r.opponents = std::stoi(get("opponents"));
      r.trials_per_hand = std::stoll(get("trials_per_hand"));
      r.ignore_suits = get("ignore_suits") == "1";
      r.hands = rows;
      // The combos of each class
      auto classes = BuildHandClasses(r.ncards_start, r.ignore_suits);
      std::unordered_map<std::string, size_t> index;
      for(size_t i = 0; i < classes.hands.size(); i++) index[classes.hands[i]] = i;
      if(classes.hands.size() != rows.size()) throw std::runtime_error(path + ": expected " + std::to_string(classes.hands.size()) + " hand classes");
      for(auto & h : r.hands) {
        auto it = index.find(h.hand);
        if(it == index.end()) throw std::runtime_error(path + ": unknown hand " + h.hand);
        r.class_combos.push_back(classes.combos[it->second]);
        r.total_combos += r.class_combos.back().size();
      }
      return r;
    }
  };

  // Makes "topX%" available in range strings for hands with ranking.ncards_start cards
  inline void Register(const Ranking & ranking) {
    RANGE::RegisterHandOrder(ranking.hand_order());
  }

  // Loads a saved ranking (e.g. rankings/holdem.csv), registers it for "topX%" ranges and returns it
  inline Ranking LoadAndRegister(const std::string & path) {
    Ranking r = Ranking::load(path);
    Register(r);
    return r;
  }

  //=====================================================================================
  // Computing a ranking
  //=====================================================================================
  struct RankingOptions {
    int64_t trials_per_hand = 1000000;   // Monte Carlo showdowns per class (std error ~ 0.5 / sqrt(trials))
    int opponents = 1;                    // number of random opponents
    int threads = 0;                      // 0 = all hardware threads
    uint64_t seed = 1;                    // fixed by default so rankings are reproducible
    int n_drawing_rounds = 0;             // draw games
    std::shared_ptr<STRATEGY::DrawingStrategy> strategy;  // used by every player in draw games
    bool progress = true;                 // print progress to std::cerr
  };

  template<class EVALUATOR, int NCARDS_START, int NCARDS, int NCOMMUNITY>
  Ranking ComputeRanking(const RankingOptions & options = {}) {
    static_assert(NCARDS_START >= 1 and NCARDS_START <= NCARDS and NCARDS_START <= 5);
    const EVALUATOR e;
    Ranking r;
    r.game = e.get_name();
    r.ncards_start = NCARDS_START;
    r.ncards = NCARDS;
    r.ncommunity = NCOMMUNITY;
    r.opponents = options.opponents;
    r.trials_per_hand = options.trials_per_hand;
    r.ignore_suits = not e.suits_are_relevant();

    auto classes = BuildHandClasses(NCARDS_START, r.ignore_suits);
    const size_t n = classes.hands.size();

    EQUITY::EquityOptions eo;
    eo.trials = options.trials_per_hand;
    eo.allow_exact = false;
    eo.threads = options.threads;
    eo.n_drawing_rounds = options.n_drawing_rounds;
    if(options.n_drawing_rounds > 0) {
      if(not options.strategy) throw std::runtime_error("ComputeRanking: a draw game needs a drawing strategy");
      eo.strategies.assign(1 + options.opponents, options.strategy);
    }

    std::vector<HandClass> hands(n);
    const auto start = std::chrono::steady_clock::now();
    for(size_t i = 0; i < n; i++) {
      std::vector<EQUITY::HandSpec> players{EQUITY::HandSpec::Cards(classes.hands[i])};
      for(int o = 0; o < options.opponents; o++) players.push_back(EQUITY::HandSpec::Cards(""));
      eo.seed = options.seed * 1000003ull + i + 1;     // reproducible, different for every class
      auto res = EQUITY::CalculateEquity<EVALUATOR, NCARDS, NCOMMUNITY>(players, "", eo);
      hands[i].hand = classes.hands[i];
      hands[i].name = ClassName(classes.hands[i], r.ignore_suits);
      hands[i].combos = int(classes.combos[i].size());
      hands[i].equity = res.players[0].equity;
      hands[i].std_error = res.players[0].std_error;
      if(options.progress and (i + 1) % std::max<size_t>(1, n / 20) == 0) {
        const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::cerr << "  ranking " << r.game << ": " << i + 1 << " / " << n << " classes, "
                  << std::fixed << std::setprecision(0) << t << " s (about " << t / (i + 1) * (n - i - 1) << " s left)\n";
        std::cerr.unsetf(std::ios::fixed);
      }
    }

    // Sort best first (ties by name, so the order is deterministic)
    std::vector<size_t> order(n);
    for(size_t i = 0; i < n; i++) order[i] = i;
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
      if(hands[a].equity != hands[b].equity) return hands[a].equity > hands[b].equity;
      return hands[a].hand < hands[b].hand;
    });
    for(size_t i : order) {
      r.hands.push_back(hands[i]);
      r.class_combos.push_back(classes.combos[i]);
      r.total_combos += classes.combos[i].size();
    }
    int64_t sum = 0;
    for(auto & h : r.hands) { sum += h.combos; h.cumulative = 100.0 * double(sum) / double(r.total_combos); }
    return r;
  }
  //=====================================================================================
  // Reads the ranking from `path` if the file exists and was made for the same game, cards and number of
  // opponents; otherwise computes it, saves it to `path` and returns it. Either way it is registered for
  // "topX%" ranges. So the (slow) computation only runs the first time:
  //
  //   auto r = STARTINGHANDS::LoadOrComputeRanking<EvaluatorHighPoker, 2, 2, 5>("rankings/holdem.csv");
  //=====================================================================================
  template<class EVALUATOR, int NCARDS_START, int NCARDS, int NCOMMUNITY>
  Ranking LoadOrComputeRanking(const std::string & path, const RankingOptions & options = {}) {
    if(std::ifstream(path).good()) {
      Ranking r = Ranking::load(path);
      const bool matches = r.game == EVALUATOR().get_name() and r.ncards_start == NCARDS_START and r.ncards == NCARDS
        and r.ncommunity == NCOMMUNITY and r.opponents == options.opponents;
      if(matches) {
        Register(r);
        return r;
      }
      if(options.progress)
        std::cerr << "The ranking in " << path << " is for " << r.game << " (" << r.ncards_start << " of " << r.ncards
                  << " cards, " << r.opponents << " opponent(s)); computing a new one\n";
    }
    Ranking r = ComputeRanking<EVALUATOR, NCARDS_START, NCARDS, NCOMMUNITY>(options);
    r.save(path);
    Register(r);
    return r;
  }
}

#endif
