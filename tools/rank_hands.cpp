// rank_hands: computes a starting-hand ranking (equity against random hands) and saves it as CSV.
//
//   rank_hands <game> [--trials N] [--opponents K] [--threads T] [--seed S] [--out file.csv] [--show N]
//
// Games: holdem, omaha, omaha8, omaha5, stud, razz, stud8, badugi
// Example: rank_hands holdem --trials 10000000 --out rankings/holdem.csv
#include <cstdlib>
#include <functional>
#include <iostream>
#include <map>
#include <string>

#include "StartingHands.h"
#include "EvaluatorHigh.h"
#include "EvaluatorOmaha.h"
#include "EvaluatorA5Lowball.h"
#include "EvaluatorHighLow.h"
#include "EvaluatorBadugi.h"
#include "DrawingStrategy.h"

using namespace EVALUATORS;
using STARTINGHANDS::ComputeRanking;
using STARTINGHANDS::Ranking;
using STARTINGHANDS::RankingOptions;

int main(int argc, char ** argv) {
  const std::map<std::string, std::pair<std::string, std::function<Ranking(RankingOptions)>>> games{
    {"holdem", {"Texas hold'em (2 hole cards)",          [](RankingOptions o) { return ComputeRanking<HighPoker::EvaluatorHighPoker, 2, 2, 5>(o); }}},
    {"omaha",  {"Omaha high (4 hole cards)",              [](RankingOptions o) { return ComputeRanking<Omaha::EvaluatorOmaha, 4, 4, 5>(o); }}},
    {"omaha8", {"Omaha hi-lo 8 or better",                [](RankingOptions o) { return ComputeRanking<Omaha::EvaluatorOmahaHighLow, 4, 4, 5>(o); }}},
    {"omaha5", {"5-card Omaha high (slow: 134459 classes)", [](RankingOptions o) { return ComputeRanking<Omaha::EvaluatorOmaha, 5, 5, 5>(o); }}},
    {"stud",   {"7-card stud, by the first 3 cards",      [](RankingOptions o) { return ComputeRanking<HighPoker::EvaluatorHighPoker, 3, 7, 0>(o); }}},
    {"razz",   {"Razz, by the first 3 cards",             [](RankingOptions o) { return ComputeRanking<A5Lowball::EvaluatorA5Lowball, 3, 7, 0>(o); }}},
    {"stud8",  {"Stud hi-lo 8 or better, first 3 cards",  [](RankingOptions o) { return ComputeRanking<HighLow::EvaluatorHighA5Low<8,0>, 3, 7, 0>(o); }}},
    {"badugi", {"Badugi, 3 draws with the fiducial strategy", [](RankingOptions o) {
                  o.n_drawing_rounds = 3;
                  o.strategy = std::make_shared<STRATEGY::DrawingStrategyBadugiFiducial>();
                  return ComputeRanking<Badugi::EvaluatorBadugi, 4, 4, 0>(o); }}},
  };

  auto usage = [&]() {
    std::cerr << "Usage: rank_hands <game> [--trials N] [--opponents K] [--threads T] [--seed S] [--out file.csv] [--show N]\nGames:\n";
    for(auto & [name, g] : games) std::cerr << "  " << name << std::string(10 - name.size(), ' ') << g.first << "\n";
    return 1;
  };
  if(argc < 2 or games.find(argv[1]) == games.end()) return usage();

  RankingOptions options;
  std::string out;
  size_t show = 30;
  for(int i = 2; i < argc; i++) {
    const std::string arg = argv[i];
    if(i + 1 >= argc) return usage();
    const std::string value = argv[++i];
    if(arg == "--trials") options.trials_per_hand = std::stoll(value);
    else if(arg == "--opponents") options.opponents = std::stoi(value);
    else if(arg == "--threads") options.threads = std::stoi(value);
    else if(arg == "--seed") options.seed = std::stoull(value);
    else if(arg == "--out") out = value;
    else if(arg == "--show") show = std::stoul(value);
    else return usage();
  }

  try {
    const auto ranking = games.at(argv[1]).second(options);
    ranking.print(std::cout, show);
    if(not out.empty()) {
      ranking.save(out);
      std::cout << "Saved to " << out << "\n";
    }
  } catch(std::exception & e) {
    std::cerr << "Error: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
