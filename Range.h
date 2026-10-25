#ifndef RANGE_HEADER
#define RANGE_HEADER

#include <vector>
#include <string>
#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <cassert>
#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>

#include "Card.h"
#include "BitOPS.h"
#include "Evaluator.h"
#include "CardCombos.h"

namespace RANGE {

  const bool GENERATE_ALL_PERMUTATIONS = true;

  using namespace CARDS;

  inline void remove_white_space(std::string & token) {
    std::string::iterator end_pos = std::remove(token.begin(), token.end(), ' ');
    token.erase(end_pos, token.end());
  }

  inline std::vector<std::string> split(std::string s, std::string delimiter) {
    size_t pos_start = 0, pos_end, delim_len = delimiter.length();
    std::string token;
    std::vector<std::string> res;

    while ((pos_end = s.find(delimiter, pos_start)) != std::string::npos) {
      token = s.substr (pos_start, pos_end - pos_start);
      pos_start = pos_end + delim_len;
      res.push_back (token);
    }

    res.push_back (s.substr (pos_start));
    return res;
  }

  //=============================================
  // Orderings of the starting hands, used by the "topX%" range clauses.
  // A HandOrder lists the starting-hand classes from best to worst, each with all its combos as card masks.
  // StartingHands.h computes them (e.g. by equity against a random hand) and registers them here;
  // one ordering per number of cards in a hand.
  //=============================================
  struct HandOrder {
    std::string name;                                  // e.g. "[HighPoker] equity vs 1 random hand"
    int ncards = 0;
    std::vector<std::vector<uint64_t>> classes;        // best first; the combos of each class
    std::vector<uint64_t> cumulative;                  // number of combos in classes[0..i]

    uint64_t total() const { return cumulative.empty() ? 0 : cumulative.back(); }

    // The number of classes in the top `percent` % of combos: the smallest number of classes whose combos
    // reach at least percent % of all combos (the class on the boundary is included)
    size_t classes_for_percent(double percent) const {
      if(percent <= 0) return 0;
      const double target = percent / 100.0 * double(total());
      size_t k = 0;
      while(k < cumulative.size() and double(cumulative[k]) < target - 1e-9) k++;
      return std::min(k + 1, cumulative.size());
    }
  };

  inline std::map<int, std::shared_ptr<const HandOrder>> & HandOrderRegistry() {
    static std::map<int, std::shared_ptr<const HandOrder>> registry;
    return registry;
  }

  // Makes "topX%" in ranges with order->ncards cards use this ordering
  inline void RegisterHandOrder(std::shared_ptr<const HandOrder> order) {
    HandOrderRegistry()[order->ncards] = std::move(order);
  }

  // Parses "top25%" (-> 0, 25) or "top10-25%" (-> 10, 25). Returns false if the clause is not of this form.
  inline bool ParseTopClause(const std::string & clause, double & from, double & to) {
    std::string c;
    for(char ch : clause) if(ch != ' ') c += ch;
    if(c.size() < 5 or c.compare(0, 3, "top") != 0 or c.back() != '%') return false;
    const std::string body = c.substr(3, c.size() - 4);
    auto is_number = [](const std::string & x) {
      if(x.empty()) return false;
      int dots = 0;
      for(char ch : x) { if(ch == '.') dots++; else if(ch < '0' or ch > '9') return false; }
      return dots <= 1 and x != ".";
    };
    const auto dash = body.find('-');
    if(dash == std::string::npos) {
      if(not is_number(body)) return false;
      from = 0; to = std::stod(body);
    } else {
      const std::string a = body.substr(0, dash), b = body.substr(dash + 1);
      if(not is_number(a) or not is_number(b)) return false;
      from = std::stod(a); to = std::stod(b);
    }
    if(from < 0 or to > 100 or from > to) throw std::runtime_error("Range clause [" + clause + "]: percentages must satisfy 0 <= from <= to <= 100");
    return true;
  }

  //=============================================
  // Standard range shorthand (hold'em style), translated to the general range syntax.
  //
  //   AA  KK+  TT-77  99-          pairs (KK+ = KK,AA;  99- = 99 down to 22)
  //   AK  AKs  AKo                 all / suited / offsuit
  //   A2s+  KTo+  QJ+              the kicker goes up to one below the top card
  //   A5s-A2s  KQo-K9o  K9-        kicker ranges (K9- = K9 down to K2)
  //
  // Returns the clauses in the general syntax (e.g. "A2s+" -> "Ax2x,Ax3x,...,AxKx"), or {clause} unchanged
  // if the clause is not shorthand. Suited/offsuit use the unspecified suits x/y, so for hands with more
  // than 2 cards (Omaha) "AKs" means "contains an A and a K of the same suit".
  //=============================================
  inline std::vector<std::string> ExpandShorthand(const std::string & clause) {
    static const std::string order = "23456789TJQKA";  // value = index + 2, the ace is high
    auto value = [&](char c) -> int { auto i = order.find(c); return i == std::string::npos ? -1 : int(i) + 2; };
    auto rank_char = [&](int v) { return order[v - 2]; };

    std::string c;
    for(char ch : clause) if(ch != ' ') c += ch;
    // Tokens: R R [s|o] [ + | - | - R R [s|o] ]
    auto read_token = [&](size_t pos, int & r1, int & r2, char & suitedness) -> size_t {
      if(pos + 2 > c.size()) return 0;
      r1 = value(c[pos]); r2 = value(c[pos+1]);
      if(r1 < 0 or r2 < 0) return 0;
      suitedness = ' ';
      size_t len = 2;
      if(pos + 2 < c.size() and (c[pos+2] == 's' or c[pos+2] == 'o')) { suitedness = c[pos+2]; len = 3; }
      return len;
    };
    int r1, r2; char suitedness;
    const size_t len = read_token(0, r1, r2, suitedness);
    if(len == 0) return {clause};
    char op = ' ';
    int q1 = 0, q2 = 0; char suitedness2 = ' ';
    if(len < c.size()) {
      op = c[len];
      if(op != '+' and op != '-') return {clause};
      if(op == '+' and len + 1 != c.size()) return {clause};
      if(op == '-' and len + 1 < c.size()) {
        const size_t len2 = read_token(len + 1, q1, q2, suitedness2);
        if(len2 == 0 or len + 1 + len2 != c.size()) return {clause};
        op = '~';
      }
    }

    const bool pair = r1 == r2;
    if(pair and suitedness != ' ')
      throw std::runtime_error("Range [" + clause + "]: a pair cannot be suited or offsuit");

    std::vector<std::string> out;
    if(pair) {
      int lo = r1, hi = r1;
      if(op == '+') hi = 14;
      if(op == '-') lo = 2;
      if(op == '~') {
        if(q1 != q2) throw std::runtime_error("Range [" + clause + "]: write pair ranges like TT-77");
        lo = std::min(r1, q1); hi = std::max(r1, q1);
      }
      for(int v = hi; v >= lo; v--) out.push_back(std::string(2, rank_char(v)));
      return out;
    }

    const int top = std::max(r1, r2);
    int klo = std::min(r1, r2), khi = klo;
    if(op == '+') khi = top - 1;
    if(op == '-') klo = 2;
    if(op == '~') {
      const int top2 = std::max(q1, q2), k2 = std::min(q1, q2);
      if(q1 == q2 or top2 != top or suitedness2 != suitedness)
        throw std::runtime_error("Range [" + clause + "]: write kicker ranges with the same top card and suitedness, like A5s-A2s");
      klo = std::min(klo, k2); khi = std::max(khi, k2);
    }
    for(int k = khi; k >= klo; k--) {
      const char t = rank_char(top), kc = rank_char(k);
      if(suitedness == 's') out.push_back(std::string{t, 'x', kc, 'x'});
      else if(suitedness == 'o') out.push_back(std::string{t, 'x', kc, 'y'});
      else out.push_back(std::string{t, kc});
    }
    return out;
  }

  //=============================================
  // A class for passing parameters to constraints
  // So far not used
  //=============================================
  typedef struct {
  } Params;
  inline Params empty_param;

  //=============================================
  // Constraint functions for selecting the range
  //=============================================

  inline std::function<bool(Card*,int,Params&)> no_pairs = [](Card *cs, int n, Params &) {
    if(n == 0) return true;
    EVALUATORS::CARD_TYPE rank_bits = cs[0].get_rank_bits();
    for(int i = 1; i < n; i++)
      rank_bits |= cs[i].get_rank_bits();
    return BitOPS::count_set_bits(rank_bits) == n;
  };
  inline std::function<bool(Card*,int,Params&)> atleast_one_pair = [](Card *cs, int n, Params & p) {
    return not no_pairs(cs, n, p);
  };
  inline std::function<bool(Card*,int,Params&)> atleast_two_pair = [](Card *cs, int n, Params & /*p*/) {
    assert(n <= 5);
    if(n == 0) return true;
    EVALUATORS::CARD_TYPE rank_bits = cs[0].get_rank_bits();
    for(int i = 1; i < n; i++)
      rank_bits |= cs[i].get_rank_bits();
    return BitOPS::count_set_bits(rank_bits) <= n - 2;
  };
  inline std::function<bool(Card*,int,Params&)> quads = [](Card *cs, int n, Params & /*p*/) {
    assert(n <= 5);
    if(n == 0) return true;
    EVALUATORS::CARD_TYPE rank_bits = cs[0].get_rank_bits();
    for(int i = 1; i < n; i++)
      rank_bits |= cs[i].get_rank_bits();
    return BitOPS::count_set_bits(rank_bits) == n - 3;
  };

  inline std::function<bool(Card*,int,Params&)> suited = [](Card *cs, int n, Params &) {
    if(n == 0) return true;
    auto suit = cs[0].get_suit();
    for(int i = 1; i < n; i++)
      if(cs[i].get_suit() != suit) return false;
    return true;
  };
  inline std::function<bool(Card*,int,Params&)> not_all_suited = [](Card *cs, int n, Params &) {
    if(n == 0) return true;
    auto suit = cs[0].get_suit();
    for(int i = 1; i < n; i++)
      if(cs[i].get_suit() != suit) return true;
    return false;
  };
  inline std::function<bool(Card*,int,int,Params&)> atleast_n_suited = [](Card *cs, int n, int nsuited, Params &) {
    if(n == 0) return true;
    std::array<int,Card::NSUITS> suit_count{};
    for(int i = 0; i < n; i++)
      suit_count[ cs[i].get_suit() ]++;
    for(int i = 0; i < Card::NSUITS; i++)
      if(suit_count[i] >= nsuited) return true;
    return false;
  };
  inline std::function<bool(Card&,int,bool)> less_than_or_equal_rank = [](Card & c, int max_rank, bool ace_low) {
    auto rank = c.get_rank();
    if(not ace_low and rank == 0) rank += 13;
    return rank <= max_rank;
  };
  inline std::function<bool(Card&,int,bool)> larger_than_or_equal_rank = [](Card & c, int min_rank, bool ace_high) {
    auto rank = c.get_rank();
    if(ace_high and rank == 0) rank += 13;
    return rank >= min_rank;
  };
  inline std::function<bool(Card&,int,int,bool,bool)> rank_range = [](Card & c, int min_rank, int max_rank, bool ace_low, bool ace_high) {
    auto rank = c.get_rank();
    if(ace_high and ace_low) {
      if(min_rank != 0 and rank == 0) rank = 13;
    } else if(ace_high) {
      if(rank == 0) rank = 13;
    }
    return rank >= min_rank and rank <= max_rank;
  };
  inline std::function<bool(Card&,int)> specific_rank = [](Card & c, int rank) {
    return c.get_rank() == rank;
  };
  inline std::function<bool(Card&,int)> specific_suit = [](Card & c, int suit) {
    return c.get_suit() == suit;
  };
  inline std::function<bool(Card&,int,int)> specific_card = [](Card & c, int rank, int suit) {
    return c.get_rank() == rank and c.get_suit() == suit;
  };
  inline std::function<bool(Card&)> no_constraint = [](Card & /*c*/) {
    return true;
  };
  inline std::function<bool(Card&)> is_wheel_card = [](Card & c) {
    auto rank = c.get_rank();
    return rank >= 0 and rank <= 4;
  };
  inline std::function<bool(Card&,bool)> is_broadway_card = [](Card & c, bool ace_high) {
    auto rank = c.get_rank();
    return rank >= 9 or (ace_high and rank == 0);
  };
  inline std::function<bool(Card&)> is_face_card = [](Card & c) {
    auto rank = c.get_rank();
    return rank >= 10;
  };
  inline std::function<bool(Card&)> is_low_card = [](Card & c) {
    auto rank = c.get_rank();
    return rank <= 7;
  };
  inline std::function<bool(Card&,bool)> is_big_card = [](Card & c, bool ace_high) {
    auto rank = c.get_rank();
    return rank >= 10 or (ace_high and rank == 0);
  };
  inline std::function<bool(Card&)> is_small_card = [](Card & c) {
    auto rank = c.get_rank();
    return rank >= 1 and rank <= 5;
  };

  inline std::function<bool(Card*,int,int,int)> pairwise_suited = [](Card *cs, int /*n*/, int i, int j) {
    return cs[i].get_suit() == cs[j].get_suit();
  };
  inline std::function<bool(Card*,int,int,int)> pairwise_paired = [](Card *cs, int /*n*/, int i, int j) {
    return cs[i].get_rank() == cs[j].get_rank();
  };
  inline std::function<bool(Card*,int)> double_suited = [](Card *cs, int n) {
    assert(n == 4);
    std::array<int,4> suit_count{};
    for(int i = 0; i < n; i++)
      suit_count[ cs[i].get_suit() ]++;
    int max_count = 0, min_count = n;
    for(int i = 0; i < n; i++) {
      max_count = std::max(max_count, suit_count[i]);
      min_count = std::min(min_count, suit_count[i]);
    }
    return min_count == 2 and max_count == 2;
  };
  inline std::function<bool(Card*,int)> double_paired = [](Card *cs, [[maybe_unused]] int n) {
    assert(n == 4);
    EVALUATORS::CARD_TYPE rank_bits = cs[0].get_rank_bits();
    EVALUATORS::CARD_TYPE rank_bits_xor = rank_bits;
    for(int i = 1; i < 4; i++) {
      rank_bits |= cs[i].get_rank_bits();
      rank_bits_xor ^= cs[i].get_rank_bits();
    }
    // Quads
    if(rank_bits_xor == 0) return false;
    // Trips or two-pair
    if(BitOPS::count_set_bits(rank_bits) == 2) return rank_bits != rank_bits_xor;
    return false;
  };
  inline std::function<bool(Card&,Params&)> constraint_AND(std::function<bool(Card&,Params&)> constraint1, std::function<bool(Card&,Params&)> constraint2) {
    std::function<bool(Card&,Params&)> new_constraint = [=](Card & c, Params & p) {
      return constraint1(c,p) and constraint2(c,p);
    };
    return new_constraint;
  }
  inline std::function<bool(Card&,Params&)> constraint_OR(std::function<bool(Card&,Params&)> constraint1, std::function<bool(Card&,Params&)> constraint2) {
    std::function<bool(Card&,Params&)> new_constraint = [=](Card & c, Params & p) {
      return constraint1(c,p) or constraint2(c,p);
    };
    return new_constraint;
  }

  //=============================================

  // Hold the constraints on the cards for our range
  typedef struct CardSelector {
    // How many cards in the range
    int ncards;

    bool generate_all_permuations = GENERATE_ALL_PERMUTATIONS;

    // Constraints on the individual cards
    std::vector<std::function<bool(Card&,Params&)>> local_constraints;

    // Constraints on more than one card
    std::vector<std::function<bool(Card*,int,Params&)>> global_constraints;
    std::vector<std::string> local_labels;
    std::vector<std::string> global_labels;
    std::string constraint_string;

    // For keeping track of visible cards that cannot be selected
    // XXX This should be done by filtering the range? XXX
    std::map<Card,int> visible_cards_map;

    // Structural information used by GenericRange::generate_range to search efficiently:
    // - the positions belonging to each unspecified suit (w,x,y,z) group
    // - the positions that are part of a [...] or {...} bracket (referenced by global constraints)
    std::array<std::vector<int>,4> wxyz_positions{};
    std::vector<bool> in_bracket{};

    void init(int n) {
      ncards = n;
      local_constraints.reserve(n);
      global_constraints.reserve(n);
    }

    bool valid(std::vector<Card> & cs){
      if(not generate_all_permuations) {
        auto cs_copy = cs;
        if(valid_helper(cs_copy)) return true;
        while(std::next_permutation(cs_copy.begin(), cs_copy.end(),
              [](const Card &lhs, const Card &rhs){ return lhs.get_card_bits() < rhs.get_card_bits(); } )) {
          if(valid_helper(cs_copy)) return true;
        }
        return false;
      } else {
        return valid_helper(cs);
      }
    }

    // Check if a set of cards matches the range constraints
    bool valid_helper(std::vector<Card> & cs){
      // Check if cards are in visible map
      for(auto & c : cs) {
        auto it = visible_cards_map.find(c);
        if(it != visible_cards_map.end()) return false;
      }

#ifdef DEBUG
      const bool show_valid = false, show_failed = false;
#endif
      int n = cs.size();
      bool ok = true;
      for(int i = 0; i < ncards; i++){
        ok &= local_constraints[i](cs[i], empty_param);
#ifdef DEBUG
        if(ok == false and show_failed)
          std::cout << "- Constraint [" << local_labels[i] << "] failed at i = " << i << " for card " << cs[i].get_card_string() << "\n";
#endif
        if(ok == false) break;
      }
      for(size_t i = 0; i < global_constraints.size(); i++){
        ok &= global_constraints[i](cs.data(), n, empty_param);
#ifdef DEBUG
        if(ok == false and show_failed) 
          std::cout << "- Global constraint [" << global_labels[i] << "] failed at i = " << i << "\n";
#endif
        if(ok == false) break;
      }
#ifdef DEBUG
      if(not ok and show_failed) {
        std::cout << "*** Constraint [ " << constraint_string << " ] failed for: ";
        for(int i = 0; i < ncards; i++) 
          std::cout << cs[i].get_card_string() << " ";
        std::cout << " ***\n";
      } else if(ok and show_valid) {
        std::cout << "### Constraint [ " << constraint_string << " ] valid for: ";
        for(int i = 0; i < ncards; i++) 
          std::cout << cs[i].get_card_string() << " ";
        std::cout << " ###\n";
      }
#endif

      return ok;
    }
  } CardSelector;

  class GenericRange {
    private:

      // The number of cards in a hand
      bool _ace_low = true;
      bool _ace_high = true;

      // For later
      // The combos in the range as 52-bit card masks (bit i = Card(i)), sorted. Strings are only built on demand.
      std::vector<uint64_t> range_masks;
      std::vector<std::string> range_vec;   // cache for get_range_vec()

      // A list of selector functions holding the constraints
      // for each (comma separated) part of the range
      std::vector<CardSelector> selectors;
      std::string selector_str;

      // "topX%" / "topA-B%" clauses (percent from, percent to)
      std::vector<std::pair<double,double>> top_clauses;

      const std::function<bool(Card&,Params&)> true_constraint = [=](Card & /*c*/, Params & /*p*/) { return true; };

      // A list of all the visible cards
      std::map<Card,int> visible_cards_map;

      // Type of range
      enum TypeOfRange { 
        RANK_AND_SUIT = 0, 
        RANK_WITH_NO_SUIT, 
        SUIT_WITH_NO_RANK, 
        PLUS_RANGE,
        MINUS_RANGE 
      };

      // Type of suit
      enum SuitSpecified { 
        SPADES = 0,
        HEARTS, 
        CLUBS,
        DIAMONDS, 
        X_SUIT = 10, 
        Y_SUIT,
        Z_SUIT,
        W_SUIT 
      };

      // Type of character in range string
      // Brackets open/close must follow each other
      enum CharacterType {
        TYPE_BROADWAY, 
        TYPE_NUMERICAL, 
        TYPE_WILD_CARD, 
        TYPE_PLUS, TYPE_MINUS, 
        TYPE_SUIT_SPECIFIED,
        TYPE_SUIT_UNSPECIFIED,
        TYPE_NOT, 
        TYPE_SQUARE_BRACKET_OPEN,
        TYPE_SQUARE_BRACKET_CLOSE,
        TYPE_CURLY_BRACKET_OPEN,
        TYPE_CURLY_BRACKET_CLOSE,
        TYPE_BIG_CARD,
        TYPE_LOW_CARD, 
        TYPE_MEDIUM_CARD,
        TYPE_SPAN_SEPARATOR,
        TYPE_WHITE_SPACE,
      }; 

      // For parsing the characters in the range
      typedef struct CharacterData {
        int type{-1};
        int rank{-1};
        int suit{-1};
        int wxyz_suit{-1};
        int is_plus_minus_range{0};
        std::string specifier{};
        std::vector<int> type_of_specifier{};
      } CharacterData;

    public:

      GenericRange(bool ace_low = true, bool ace_high = true) : _ace_low(ace_low), _ace_high(ace_high) {
        assert(ace_low or ace_high);
      }

      // This method assigns a type to each character to ease the parsing
      // It also does some checks that the string is valid
      void characters_to_type(std::string & s, std::vector<int> & type_of_character) {
        type_of_character.resize(s.size(),0);

        // For keeping track of brackets
        int last_open_square_bracket = -1;
        int last_open_curly_bracket = -1;

        // Characters to tokens (determine the type of each character)
        for(size_t i = 0; i < s.size(); i++) {
#ifdef DEBUG
          std::cout << "Processing character " << s[i] << " i = " << i << " / " << s.size() << "\n";
#endif
          switch(s[i]) {
            case 'A': case 'K': case 'Q': case 'J': case 'T':
              type_of_character[i] = TYPE_BROADWAY; break;
            case '2': case '3': case '4': case '5': case '6': case '7': case '8': case '9':
              type_of_character[i] = TYPE_NUMERICAL; break;
            case '*':
              type_of_character[i] = TYPE_WILD_CARD; break;
            case '+':
              type_of_character[i] = TYPE_PLUS; break;
            case '-':
              type_of_character[i] = TYPE_MINUS; break;
            case 'h': case 'c': case 'd': case 's': 
              type_of_character[i] = TYPE_SUIT_SPECIFIED; break;
            case 'x': case 'y': case 'z': case 'w':
              type_of_character[i] = TYPE_SUIT_UNSPECIFIED; break;
            case '!':
              type_of_character[i] = TYPE_NOT; break;
            case 'B':
              type_of_character[i] = TYPE_BIG_CARD; break;
            case 'M':
              type_of_character[i] = TYPE_MEDIUM_CARD; break;
            case 'L':
              type_of_character[i] = TYPE_LOW_CARD; break;
            case '[':
              type_of_character[i] = TYPE_SQUARE_BRACKET_OPEN; 
              if(last_open_square_bracket != -1) 
                throw std::runtime_error("Bracket inside of bracket not allowed");
              last_open_square_bracket = i; break;
            case ']':
              type_of_character[i] = TYPE_SQUARE_BRACKET_CLOSE;
              if(last_open_square_bracket == -1)
                throw std::runtime_error("Closing bracket without opening bracket");
              last_open_square_bracket = -1;
              break;
            case '{':
              type_of_character[i] = TYPE_CURLY_BRACKET_OPEN; 
              if(last_open_curly_bracket != -1) 
                throw std::runtime_error("Bracket inside of bracket not allowed");
              last_open_curly_bracket = i; break;
            case '}':
              type_of_character[i] = TYPE_CURLY_BRACKET_CLOSE;
              if(last_open_curly_bracket == -1)
                throw std::runtime_error("Closing bracket without opening bracket");
              last_open_curly_bracket = -1;
              break;
            case ' ':
              type_of_character[i] = TYPE_WHITE_SPACE; break;
            case '~':
              type_of_character[i] = TYPE_SPAN_SEPARATOR; break;
            default:
              throw std::runtime_error("Unknown character in string " + s + ": " + s[i]);
          }
        }

#ifdef DEBUG
        std::cout << "Done with parsing characters -> type\n";
#endif

        // Add missing wild-cards if only suits are specified
        std::vector<int> insert_positions;
        int i = -1;
        while(++i < int(s.size())) {
          if(is_suit(type_of_character[i])) {
            if( i == 0 or not (is_card(type_of_character[i-1]) or type_of_character[i-1] == TYPE_WILD_CARD) ){
              insert_positions.push_back(i);
            }
          }
        }
        while(insert_positions.size() != 0) {
          i = insert_positions.back();
          insert_positions.pop_back();
          s.insert(i,"*");
          type_of_character.insert(type_of_character.begin() + i, TYPE_WILD_CARD);
#ifdef DEBUG
          if(insert_positions.size() == 0)
            std::cout << "Range string was corrected: " << s << "\n";
#endif
        }
      }

      // Takes a character and makes CharacterData out of it
      void character_to_CharacterData(std::string str, int i, std::vector<int> & type_of_character, CharacterData & cd) {
#ifdef DEBUG
        std::cout << "character_to_CharacterData index = " << i << " of [" << str << "], i.e. [" << str[i] << "]\n";
#endif
        cd.type = type_of_character[i];

        // If white space skip it
        if(cd.type == TYPE_WHITE_SPACE) return;

        // Deal with just suit
        if(is_suit(cd.type)) {
          if(is_unspecific_suit(cd.type)) {
            cd.wxyz_suit = (str[i] - 'w');
          } else {
            cd.suit = char_to_suit(str[i]);
          }
          return;
        }

        // Deal with brackets
        if(is_bracket(cd.type)){
          // NB: this assumes that TYPE_..._CLOSE directly follows TYPE_..._OPEN
          int index = find_next_occurance(str, i, cd.type+1, type_of_character);
          cd.specifier = str.substr(i, index-i+1);
          cd.type_of_specifier.resize(cd.specifier.size());
          for(int j = 0; j < int(cd.specifier.size()); j++)
            cd.type_of_specifier[j] = type_of_character[i+j];
#ifdef DEBUG
          std::cout << "Found bracket in parse_character at i = " << index << " length = " << cd.specifier.size() << "\n";
#endif
          return;
        }

#ifdef DEBUG
        std::cout << "i = " << i << " char: [" << str[i] << "] type = " << cd.type << "\n";
#endif
        cd.rank = is_card(cd.type) ? char_to_rank(str[i]) : -1;
        cd.suit = -1;
        cd.is_plus_minus_range = 0;
#ifdef DEBUG
        std::cout << "rank = " << cd.rank << " suit = " << cd.suit << "\n";
#endif
        // Extract any specifier
        int n_specifier = 0;
        if(is_card(cd.type) or is_card_range(cd.type)) {
          n_specifier = get_specifier_length(str, i, type_of_character);
          cd.type_of_specifier = std::vector<int>(n_specifier);
          cd.specifier.resize(n_specifier, ' ');
          // Extract the specifier(s)
          for(size_t j = 0; j < size_t(n_specifier); j++) {
            auto cur_char = str[i + j + 1];
#ifdef DEBUG
            std::cout << "Specifier j = " << j << " s = " << cur_char << "\n";
#endif
            int tt = type_of_character[i + j + 1];
            cd.type_of_specifier[j] = tt;
            cd.specifier[j] = cur_char;

            if(is_plus(tt)) cd.is_plus_minus_range = +1;
            else if(is_minus(tt)) cd.is_plus_minus_range = -1;
            else if(is_specific_suit(tt)) cd.suit = char_to_suit(cur_char);
            else if(is_unspecific_suit(tt)) {
              // Store the generic suit label
              cd.wxyz_suit = (cur_char - 'w');
            }
            else throw std::runtime_error("Unknown character " + std::to_string(cur_char));

#ifdef DEBUG
            if(cd.is_plus_minus_range != 0) std::cout << "Plus/minus range = " << cd.is_plus_minus_range << "\n";
            if(cd.suit != -1) std::cout << "Suit = " << cd.suit << "\n";
#endif
          }

          // For now we only allow 2 char specifier
          assert(n_specifier <= 2);
        }
      }

      // Methods for determining token type
      bool is_card(int type) { return (type == TYPE_BROADWAY) or (type == TYPE_NUMERICAL); }
      bool is_card_range(int type) { return (type == TYPE_WILD_CARD) or (type == TYPE_BIG_CARD) or (type == TYPE_LOW_CARD) or (type == TYPE_MEDIUM_CARD); }
      bool is_plus(int type) { return (type == TYPE_PLUS); }
      bool is_minus(int type) { return (type == TYPE_MINUS); }
      bool is_plus_minus(int type) { return is_plus(type) or is_minus(type); }
      bool is_suit(int type) { return (type == TYPE_SUIT_UNSPECIFIED) or (type == TYPE_SUIT_SPECIFIED); }
      bool is_specific_suit(int type) { return (type == TYPE_SUIT_SPECIFIED); }
      bool is_unspecific_suit(int type) { return (type == TYPE_SUIT_UNSPECIFIED); }
      bool is_card_specifier(int type) { return is_plus_minus(type) or is_suit(type); }
      bool is_square_bracket(int type) { return (type == TYPE_SQUARE_BRACKET_OPEN) or (type == TYPE_SQUARE_BRACKET_CLOSE); }
      bool is_curly_bracket(int type) { return (type == TYPE_CURLY_BRACKET_OPEN) or (type == TYPE_CURLY_BRACKET_CLOSE); }
      bool is_bracket(int type) { return is_square_bracket(type) or is_curly_bracket(type); }
      int find_next_occurance(std::string s, int i, int type, std::vector<int> & type_of_character) {
        while(++i < int(s.size())){
          if(type_of_character[i] == type) return i;
        }
        throw std::runtime_error("Cannot find next instance");
      }
      int get_specifier_length(std::string s, int i, std::vector<int> & type_of_character) {
        int n = 0;
        while(i+n+1 < int(s.size())) {
          int type = type_of_character[i+n+1];
          if(not is_card_specifier(type)) break;
          n++;
        }
        return n;
      }

      void make_local_constraint(CharacterData & cd, std::function<bool(Card&,Params&)> & local_constraint, std::string & label) {
        // Take copy to avoid having to capture *this in the lambdas below
        bool ace_low = _ace_low;
        bool ace_high = _ace_high;

        // Start with basic constraint
        std::vector<std::function<bool(Card&,Params&)>> local_constraints;
        std::vector<std::string> labels;
        local_constraints.push_back( true_constraint );
        labels.push_back("");

        //===========================================
        // If suited add that as a constraint
        //===========================================
        if(cd.suit >= 0) {
#ifdef DEBUG
          std::cout << "Adding suit constraint " << cd.suit << "\n";
#endif
          std::function<bool(Card&,Params&)> suited_constraint = [=](Card & c, Params & /*p*/) { return specific_suit(c, cd.suit); };
          local_constraints.push_back( constraint_AND(local_constraints.back(), suited_constraint) );
          labels.push_back(labels.back() + "Suit["+ std::to_string(cd.suit)+"]");
        }

        //===========================================
        // Specific rank and plus/minus range
        //===========================================
        if(is_card(cd.type)) {
          if(cd.is_plus_minus_range == +1) {
#ifdef DEBUG
            std::cout << "Adding + constraint " << cd.rank << "\n";
#endif
            assert(cd.rank != -1);
            std::function<bool(Card&,Params&)> plus_constraint = [=](Card & c, Params & /*p*/) { return larger_than_or_equal_rank(c, cd.rank, ace_high); };
            local_constraints.push_back( constraint_AND(local_constraints.back(), plus_constraint) );
            labels.push_back(labels.back() + " Plus["+std::to_string(cd.rank+1)+"]");
          } else if(cd.is_plus_minus_range == -1) {
#ifdef DEBUG
            std::cout << "Adding - constraint " << cd.rank << "\n";
#endif
            assert(cd.rank != -1);
            std::function<bool(Card&,Params&)> minus_constraint = [=](Card & c, Params & /*p*/) { return less_than_or_equal_rank(c, cd.rank, ace_low); };
            local_constraints.push_back( constraint_AND(local_constraints.back(), minus_constraint) );
            labels.push_back(labels.back() + " Minus["+std::to_string(cd.rank+1)+"]");
          } else {
#ifdef DEBUG
            std::cout << "Adding rank constraint " << cd.rank << "\n";
#endif
            std::function<bool(Card&,Params&)> rank_constraint = [=](Card & c, Params & /*p*/) {
              return specific_rank(c, cd.rank); 
            };
            local_constraints.push_back( constraint_AND(local_constraints.back(), rank_constraint) );
            labels.push_back(labels.back() + " Rank["+std::to_string(cd.rank+1)+"]");
          }
        }

        //===========================================
        // General range
        //===========================================
        if(is_card_range(cd.type)){
          if(cd.type == TYPE_WILD_CARD) {
            local_constraints.push_back( constraint_AND(local_constraints.back(), true_constraint) );
            labels.push_back(labels.back() + " Wild");
          } else if(cd.type == TYPE_LOW_CARD) {
            std::function<bool(Card&,Params&)> low_constraint = [=](Card & c, Params & /*p*/) { return less_than_or_equal_rank(c, 8-1, ace_low); };
            local_constraints.push_back( constraint_AND(local_constraints.back(), low_constraint) );
            labels.push_back(labels.back() + " Low");
          } else if(cd.type == TYPE_MEDIUM_CARD) {
            // Medium = 7, 8, 9, T (the ace is never medium; before, it counted as both low and high and matched)
            std::function<bool(Card&,Params&)> medium_constraint = [=](Card & c, Params & /*p*/) {
              const int rank = c.get_rank();
              return rank >= 7-1 and rank <= 10-1; };
            local_constraints.push_back( constraint_AND(local_constraints.back(), medium_constraint) );
            labels.push_back(labels.back() + " Medium");
          } else if(cd.type == TYPE_BIG_CARD) {
            std::function<bool(Card&,Params&)> big_constraint = [=](Card & c, Params & /*p*/) { 
              return larger_than_or_equal_rank(c, 11-1, ace_high); };
            local_constraints.push_back( constraint_AND(local_constraints.back(), big_constraint) );
            labels.push_back(labels.back() + " Big");
          }
        }

        //===========================================
        // Add the constraint
        //===========================================
        local_constraint = local_constraints.back();
        label = labels.back();

      }

      // To parse a single clause in the full range
      // that is separated by commas (A, B, C, ... , D)
      // Allowed cases:
      // 1) Just rank     5
      // 2) Rank+suit     5h
      // 3) Random card   *, *h
      // 5) Plus range    5+
      // 6) Minus range   5-
      // 7) Just suit     s
      // 8) Rank, suit and +  5+s
      CardSelector parse_single(std::string s, int N) {

        // Characters to type
        // Appends *'s to string if not enough cards
        std::vector<int> type_of_character;
        characters_to_type(s, type_of_character);

        // Set up the card selector
        CardSelector select;
        select.init(N);
        select.constraint_string = s;
        select.visible_cards_map = visible_cards_map;

        // Unspecific suits (wxyz)
        std::array<std::vector<int>,4> unspecific_suits;
        for(int i = 0; i < 4; i++)
          unspecific_suits[i].reserve(N);

        // Parse the string into constraints
        for(size_t i = 0; i < s.size(); i++) {
          if(type_of_character[i] == TYPE_WHITE_SPACE) continue;

          //===========================================
          // Get the data about the character
          //===========================================
          CharacterData cd;
          character_to_CharacterData(s, i, type_of_character, cd);

          //===========================================
          // Creat the constraint for cards and card ranges
          //===========================================
          if(is_card(cd.type) or is_card_range(cd.type)) {
            std::function<bool(Card&,Params&)> local_constraint;
            std::string label;
            make_local_constraint(cd, local_constraint, label);
            select.local_constraints.push_back( local_constraint );
            select.local_labels.push_back( label );
#ifdef DEBUG
            std::cout << "Adding local constraint [" << label << "]\n";
#endif

            // Jump past card specifier
            i += cd.specifier.size();
          }

          // If the card has a wxyz suit specifier then we store info about this and
          // add a global constraint in the end
          if(cd.wxyz_suit >= 0) {
#ifdef DEBUG
            std::cout << "Adding " << cd.wxyz_suit << " with " << select.local_constraints.size()-1 << "\n";
#endif
            unspecific_suits[cd.wxyz_suit].push_back(select.local_constraints.size()-1);
          }

          //===========================================
          // Deal with brackets
          //===========================================
          if(is_bracket(cd.type)) {
            const size_t first_bracket_position = select.local_constraints.size();

#ifdef DEBUG
            std::cout << "Solving bracket [" << cd.specifier << "]\n";
#endif
            // Count the number of cards in the specifier
            int ncards_in_bracket = 0;
            const int index_of_first_card = select.local_constraints.size();

            // Loop and parse everything *except* the brackets
            if(is_curly_bracket(cd.type)) {
              for(int j = 1; j < int(cd.specifier.size())-1; j++) {
                CharacterData cd1;
                character_to_CharacterData(cd.specifier, j, cd.type_of_specifier, cd1);

                //===========================================
                // Create the constraint for cards and card ranges
                // We don't allow brackets within brackets at this point
                // This will require doing this recursively
                //===========================================
                if(is_card(cd1.type) or is_card_range(cd1.type)) {
                  std::function<bool(Card&,Params&)> local_constraint;
                  std::string label;
                  make_local_constraint(cd1, local_constraint, label);
#ifdef DEBUG
                  std::cout << "Adding constraint for bracket element [" << label << "]\n";
#endif
                  select.local_constraints.push_back( local_constraint );
                  select.local_labels.push_back( label );
                  ncards_in_bracket++;

                  // If the card has a wxyz suit specifier then we store info about this and
                  // add a global constraint in the end
                  if(cd1.wxyz_suit >= 0) {
#ifdef DEBUG
                    std::cout << "Adding " << cd1.wxyz_suit << " with " << select.local_constraints.size()-1 << "\n";
#endif
                    unspecific_suits[cd1.wxyz_suit].push_back(select.local_constraints.size()-1);
                  }

                  // Jump past card specifier
                  j += cd1.specifier.size();
                }
              }

              // Add global no-pair constraint
              std::function<bool(Card*,int,Params&)> no_pairs_in_bracket = [=](Card * cs, int /*n*/, Params & p){
                return no_pairs(&cs[index_of_first_card], ncards_in_bracket, p);
              };
#ifdef DEBUG
              std::cout << "Adding constraint for curly bracket element [NoPairs]\n";
#endif
              select.global_constraints.push_back( no_pairs_in_bracket );
              select.global_labels.push_back(" NoPairs");


            } else if(is_square_bracket(cd.type)){

              // This can be two things [abc~def] range-span
              // ...or [abc+], [abc-] +/- span

              // Fetch the character data
              std::vector<CharacterData> cd1(cd.specifier.size());
              for(int j = 1; j < int(cd.specifier.size())-1; j++) 
                character_to_CharacterData(cd.specifier, j, cd.type_of_specifier, cd1[j]);

              // Find index of allowed span symbols ~,+ or -
              // and count how many cards we have before and after
              const int n_allowed = 3;
              std::array<char,n_allowed> allowed = {'~','+','-'};
              std::array<size_t,n_allowed> index_allowed{};
              for(int j = 0; j < n_allowed; j++)
                index_allowed[j] = cd.specifier.find(allowed[j]);
              std::array<int,n_allowed> count_left{};
              std::array<int,n_allowed> count_right{};
              for(int j = 1; j < int(cd.specifier.size())-1; j++){
                if(is_card(cd.type_of_specifier[j])){
                  for(int k = 0; k < n_allowed; k++) {
                    if(index_allowed[k] == std::string::npos) continue;
                    if(size_t(j) < index_allowed[k]) count_left[k]++;
                    if(size_t(j) > index_allowed[k]) count_right[k]++;
                  }
                }
              }

              // Sanity check: only one of ~,+,- allowed
              [[maybe_unused]] int n_present = 0;
              for(int k = 0; k < n_allowed; k++) 
                n_present += (index_allowed[k] != std::string::npos);
              assert(n_present == 1);

              // Fetch the left and right cards (only one is present here so only having one array is ok)
              std::vector<CharacterData> cleft, cright;
              for(int j = 1; j < int(cd.specifier.size())-1; j++){
                if(is_card(cd.type_of_specifier[j])){
                  for(int k = 0; k < n_allowed; k++) {
                    if(index_allowed[k] == std::string::npos) continue;
                    if(size_t(j) < index_allowed[k]) cleft.push_back(cd1[j]);
                    if(size_t(j) > index_allowed[k]) cright.push_back(cd1[j]);
                  }
                }
              }
              // We only need to count the left cards
              const int ncards_in_bracket = cleft.size();

              // Span [abc~def]. Both directions are allowed: [65~T9] and [T9~65] are the same range.
              // (Before, a span written high~low silently gave an empty range.)
              const bool is_span = index_allowed[0] != std::string::npos;
              if(is_span) {
                if(cleft.size() == 0 or cleft.size() != cright.size())
                  throw std::runtime_error("Span " + cd.specifier + " must have the same (non-zero) number of cards on each side of ~");
                // Is every card going up (left <= right) or down (left >= right)? Try the ace both as low and as high
                auto value = [](int rank, bool ace_as_high) { return (rank == 0 and ace_as_high) ? 13 : rank; };
                auto all_pairs = [&](bool ace_as_high, bool up) {
                  for(size_t j = 0; j < cleft.size(); j++) {
                    const int l = value(cleft[j].rank, ace_as_high), r = value(cright[j].rank, ace_as_high);
                    if(up ? (l > r) : (l < r)) return false;
                  }
                  return true;
                };
                const bool up = all_pairs(false, true) or all_pairs(true, true);
                const bool down = all_pairs(false, false) or all_pairs(true, false);
                if(not up and down) {
                  for(size_t j = 0; j < cleft.size(); j++) std::swap(cleft[j].rank, cright[j].rank);
                } else if(not up) {
                  throw std::runtime_error("Span " + cd.specifier + ": every card must move in the same direction");
                }
              }

              // For + range we expand by making right be just A (or K)
              if(index_allowed[1] != std::string::npos) {
                assert(cleft.size() > 0 and cright.size() == 0);
                for(int j = 0; j < int(cleft.size()); j++) {
                  cright.push_back( cleft[j] );
                  cright.back().rank = _ace_high ? 13 : 12;
                }
              }
              // For - range we switch left and right and make left be just A (or 2)
              if(index_allowed[2] != std::string::npos) {
                assert(cleft.size() > 0 and cright.size() == 0);
                for(int j = 0; j < int(cleft.size()); j++) {
                  cright.push_back( cleft[j] );
                  cleft[j].rank = _ace_low ? 0 : 1;
                }
              }

              // Deal with A high/low XXX Working for A high
              // If ace_low and not ace_high then no changes needed
              // If not ace_low but ace_high, add 13 to all 0's
              // If ace_low and ace_high
              //      - If cleft = cright = 0 then change to 13 (AA counted as high pair)
              //      - If cleft = 0 do nothing (Range starting at A then this is considered low)
              //      - If cright = 0 change to 13 (Range ending at A is considered high)
              if(_ace_high and _ace_low) {
                for(int j = 0; j < ncards_in_bracket; j++) {
                  if(cleft[j].rank == 0 and cright[j].rank == 0)
                    cleft[j].rank = cright[j].rank = 13;
                  else if(cright[j].rank == 0)
                    cright[j].rank = 13;
                }
              } else if(_ace_high and not _ace_low) {
                for(int j = 0; j < ncards_in_bracket; j++) {
                  if(cleft[j].rank == 0) cleft[j].rank = 13;
                  if(cright[j].rank == 0) cright[j].rank = 13;
                }
              }

              // In a span every card that moves must move by the same number of steps, e.g. [65~T9] (6->T and 5->9).
              // [A2~54] (A->5 is 4 steps, 2->4 is 2 steps) is ambiguous and used to silently drop hands.
              if(is_span) {
                int step = -1;
                for(int j = 0; j < ncards_in_bracket; j++) {
                  if(cleft[j].rank == cright[j].rank) continue;
                  const int d = cright[j].rank - cleft[j].rank;
                  if(step == -1) step = d;
                  else if(d != step)
                    throw std::runtime_error("Span " + cd.specifier + ": all cards must move by the same number of steps "
                        "(write the hands with the same card order on both sides, e.g. [2A~54] for A2,32,43,54)");
                }
              }

              // Now we can finally loop over the cards and add the constraints
              for(int j = 0; j < ncards_in_bracket; j++) {
                auto cd_left = cleft[j];
                auto cd_right = cright[j];

                // Start with basic constraint
                std::vector<std::function<bool(Card&,Params&)>> local_constraints;
                std::vector<std::string> labels;
                local_constraints.push_back( true_constraint );
                labels.push_back("");

                // Add range constraint
                int rank_min = cd_left.rank;
                int rank_max = cd_right.rank;
                bool ace_high = _ace_high, ace_low = _ace_low;
                std::function<bool(Card&,Params&)> range_constraint = [=](Card & c, Params & /*p*/) { 
                  return rank_range(c, rank_min, rank_max, ace_low, ace_high); };
                local_constraints.push_back( constraint_AND(local_constraints.back(), range_constraint) );
                labels.push_back(labels.back() + "Range["+ std::to_string(cd_left.rank)+"-"+std::to_string(cd_right.rank)+"]");

                // Add suited constraint
                if(cd_left.suit >= 0) {
#ifdef DEBUG
                  std::cout << "Adding suit constraint " << cd_left.suit << "\n";
#endif
                  std::function<bool(Card&,Params&)> suited_constraint = [=](Card & c, Params & /*p*/) { return specific_suit(c, cd_left.suit); };
                  local_constraints.push_back( constraint_AND(local_constraints.back(), suited_constraint) );
                  labels.push_back(labels.back() + "Suit["+ std::to_string(cd_left.suit)+"]");
                }

                // Push the constraint
                select.local_constraints.push_back( local_constraints.back() );
                select.local_labels.push_back( labels.back() );

                // Add unspecified suits constraint
                if(cd_left.wxyz_suit >= 0) {
#ifdef DEBUG
                  std::cout << "Adding " << cd_left.wxyz_suit << " with " << select.local_constraints.size()-1 << "\n";
#endif
                  unspecific_suits[cd_left.wxyz_suit].push_back(select.local_constraints.size()-1);
                }
              }

              // Finally add a global constraint for the span
              bool minus_range = index_allowed[2] != std::string::npos;
              std::function<bool(Card*,int,Params&)> span_constraint = [=](Card * cs, int /*n*/, Params & /*p*/){
                Card *cs1 = &cs[index_of_first_card]; 

                if(minus_range) {
                  int offset = 0;
                  for(int j = 0; j < ncards_in_bracket; j++) {
                    if(cright[j].rank == cleft[j].rank) continue;
                    auto rank = cs1[j].get_rank();
                    offset = cright[j].rank - rank;
                    break;
                  }
                  for(int j = 0; j < ncards_in_bracket; j++) {
                    if(cright[j].rank == cleft[j].rank) continue;
                    auto rank = cs1[j].get_rank();
                    int diff = cright[j].rank - rank;
                    if(diff != offset) return false;
                  }
                  return true;
                }

                int offset = 0;
                for(int j = 0; j < ncards_in_bracket; j++) {
                  if(cright[j].rank == cleft[j].rank) continue;
                  auto rank = cs1[j].get_rank();
                  if(rank == 0 and cleft[j].rank != 0) rank = 13;
                  offset = rank - cleft[j].rank;
                  break;
                }
                for(int j = 0; j < ncards_in_bracket; j++) {
                  if(cright[j].rank == cleft[j].rank) continue;
                  auto rank = cs1[j].get_rank();
                  if(rank == 0 and cleft[j].rank != 0) rank = 13;
                  int diff = rank - cleft[j].rank;
                  if(diff != offset) return false;
                }
                return true;
              };
#ifdef DEBUG
              std::cout << "Adding constraint for square bracket element [Span]\n";
#endif
              select.global_constraints.push_back( span_constraint );
              select.global_labels.push_back(" Span");

            } else {
              throw std::runtime_error("Unknown bracket type");
            }

            // Remember which positions belong to the bracket
            if(select.in_bracket.size() < select.local_constraints.size())
              select.in_bracket.resize(select.local_constraints.size(), false);
            for(size_t k = first_bracket_position; k < select.local_constraints.size(); k++)
              select.in_bracket[k] = true;

            // Skip past bracket
            i += cd.specifier.size()-1;
          }
        }

        //===========================================
        // Count how many unspecific suits
        //===========================================
        std::array<int,4> suit_counts{};
        int nnonzero = 0;
        for(int j = 0; j < 4; j++) {
          suit_counts[j] = unspecific_suits[j].size();
          nnonzero += suit_counts[j] > 0;
          if(j > 0) assert(suit_counts[j-1] >= suit_counts[j]);
        }
#ifdef DEBUG
        std::cout << "nonzero = " << nnonzero << "\n";
#endif

        //===========================================
        // Add global constraint for unspecified suits
        //===========================================
        if(nnonzero > 0) {
          std::function<bool(Card*,int,Params&)> unspecified_suit_constraint = [=](Card * cs, int /*n*/, Params & /*p*/){
            for(int i1 = 0; i1 < 4; i1++) {
              if(suit_counts[i1] == 0) break;
              for(int j1 = i1; j1 < 4; j1++) {
                if(suit_counts[j1] == 0) break;
                if(i1 == j1) {
                  // Ensure ranks in unspecific_suit[i] are equal
                  int suit_0 = cs[ unspecific_suits[i1][0] ].get_suit();
                  for(int k1 = 1; k1 < suit_counts[i1]; k1++) {
                    int suit_1 = cs[ unspecific_suits[i1][k1] ].get_suit();
                    if(suit_0 != suit_1) return false;
                  }
                } else {
                  // Ensure first rank in unspecific_suit[i] are different
                  int suit_0 = cs[ unspecific_suits[i1][0] ].get_suit();
                  int suit_1 = cs[ unspecific_suits[j1][0] ].get_suit();
                  if(suit_0 == suit_1) return false;
                }
              }
            }
            return true;
          };
          select.global_constraints.push_back( unspecified_suit_constraint );
          select.global_labels.push_back(" XYZWSuit");
        }

        select.wxyz_positions = unspecific_suits;
        select.in_bracket.resize(select.local_constraints.size(), false);
        return select;
      }

      void check_and_fix_spans(std::string & s) {
        std::string s_old = s;

        auto valid_card = [](char c) {
          switch(c) {
            case 'A': case 'K': case 'Q': case 'J': case 'T':
            case '2': case '3': case '4': case '5': case '6': case '7': case '8': case '9':
              return true;
            default:
              return false;
          }
        };
        auto valid_specifier = [](char c) {
          switch(c) {
            case 's': case 'h': case 'c': case 'd':
            case 'x': case 'y': case 'z': case 'w': 
              return true;
            default:
              return false;
          }
        };

        int i = 0;
        // We use ~ as the span character
        for(size_t found = s.find("~"); found != std::string::npos; found = s.find("~", size_t(i))) {
          i = int(found);
          if(i == 0 or i == int(s.size())-1) throw std::runtime_error("Span character cannot be at the start or end");
          int nleft = 0, j = 0;
          while(i-1-j >= 0) {
            bool card = valid_card( s[i-1-j] );
            bool specifier = valid_specifier( s[i-1-j] );
            nleft += (card == true), j++;
            if( (not card) and (not specifier) ) break;
          }
          int nright = 0;
          j = 0;
          while(i+1+j < int(s.size())) {
            bool card = valid_card( s[i+1+j] );
            bool specifier = valid_specifier( s[i+1+j] );
            nright += (card == true), j++;
            if( (not card) and (not specifier) ) break;
          }
#ifdef DEBUG
          std::cout << "For {" << s << "} pos = " << i << " nleft = " << nleft << " nright = " << nright << "\n";
#endif
          if(nleft != nright) throw std::runtime_error("Spans must have an equal number of cards to the left and right");
          if(nleft == 0) throw std::runtime_error("Spans must have a non-zero number of cards to the left and right");

          // XXX Add square brackets if not present
          //s.insert(i+nright+1,"]");
          //s.insert(i-nleft,"[");

          i += 2;
        }
#ifdef DEBUG
        if(s_old != s)
          std::cout << "New string: " << s_old << " -> " << s << "\n";
#endif
      }

      void check_and_fix_unspecific_suits(std::string & s) {
        std::string s_old = s;
        // Count how many we have of each unspecific suits
        std::array<int,4> suit_counts{};
        std::string labels = "wxyz";
        for(int i = 0; i < 4; i++)
          suit_counts[i] = std::count(s.begin(), s.end(), labels[i]);
        // Make sure the suit-counts are sorted from more to less
        for(int i = 0; i < 3; i++) {
          for(int j = i+1; j < 4; j++) {
            if(suit_counts[j] > suit_counts[i]) {
              // We want to replace 'x' with 'y' in the string
              std::replace( s.begin(), s.end(), labels[i], '#');       // Replace x by § 
              std::replace( s.begin(), s.end(), labels[j], labels[i]); // Replace y by x
              std::replace( s.begin(), s.end(), '#', labels[j]);       // Replace § by y 
              std::swap(suit_counts[i], suit_counts[j]);
            }
          }
        }
#ifdef DEBUG
        if(s_old != s)
          std::cout << "New string: " << s_old << " -> " << s << "\n";
#endif
      }

      void parse_selector(std::string s, int N) {

        // Store the string
        selector_str = s;

        //===========================================
        // Step 1: split into hidden and visible cards
        //===========================================
        // The visible part ("|...") is optional
        auto hidden_visible_range = split(s, "|");
        if(hidden_visible_range.size() > 2)
          throw std::runtime_error("Range string can contain at most one '|': " + s);
        auto hidden_range = hidden_visible_range[0];
        std::string visible_range = hidden_visible_range.size() > 1 ? hidden_visible_range[1] : "";
#ifdef DEBUG
        std::cout << "Hidden range:  " << hidden_range << "\n";
        std::cout << "Visible range: " << visible_range << "\n";
#endif

        //===========================================
        // Step 2: parse the visible cards and add to map
        // We require rank and suit for all visible cards for now
        //===========================================
        remove_white_space(visible_range);
        visible_cards_map.clear();
        for(int i = 0; i < int(visible_range.size()/2); i++) {
          Card c(visible_range.substr(2*i,2));
          auto it = visible_cards_map.find(c);
          if(it != visible_cards_map.end())
            throw std::runtime_error("Card cannot be added as it has already been added");
          visible_cards_map[c] = 1;
        }

        //===========================================
        // Step 3: parse each part in the hidden
        //===========================================
        // Expand the standard shorthand (KK+, AKs, A2s+, TT-77, ...) into the general syntax
        std::vector<std::string> hidden_range_vector;
        top_clauses.clear();
        for(auto & clause : split(hidden_range, ",")) {
          double from, to;
          if(ParseTopClause(clause, from, to)) { top_clauses.push_back({from, to}); continue; }
          for(auto & expanded : ExpandShorthand(clause)) hidden_range_vector.push_back(expanded);
        }
        selectors.reserve(hidden_range_vector.size());
        for(auto & r : hidden_range_vector) {
          // Ensure that unspecific suits (wxyz) are such that 'w' has most and 'x' fewest
          // to ease parsing later on
          check_and_fix_unspecific_suits(r);
          // Make sure 234~456 type expressions always are inside square brackets
          check_and_fix_spans(r);
#ifdef DEBUG
          std::cout << "Parsing: " << r << "\n";
#endif
          auto selector = parse_single(r, N);
          selectors.push_back( selector );
        }
      }

      //==========================================================================
      // Generate all N-card combos that match the range.
      //
      // A combo is in the range if *some ordering* of its cards satisfies one of the comma separated
      // selectors (position-wise local constraints + global constraints). Instead of testing every
      // ordering of every possible hand (N! * C(52,N) hands, ~6.5M vectors and ~370MB for N=4) we do a
      // depth-first search over positions, trying only the cards allowed at each position, and we
      //   - check the unspecified suits (w,x,y,z) while placing cards, not only at the end
      //   - visit interchangeable positions (same local constraint, not referenced by any global
      //     constraint) only in increasing card order, so each combo is found once instead of k! times.
      // The result is identical to the old brute force (checked by TestsBruteForce.h).
      //==========================================================================
      void generate_range(std::string s, int N) {
        if(N < 1 or N > Card::NCARDS) throw std::runtime_error("generate_range: invalid number of cards");

        // If the string is given then use this to parse the range (and forget any previous range)
        if(s == "") {
          if(selector_str.size() == 0) throw std::runtime_error("No selector has been parsed");
        } else {
          selectors.clear();
          parse_selector(s, N);
        }

        // Pad the selectors with wild-cards
        size_t ncards_in_range = 0;
        for(size_t i = 0; i < selectors.size(); i++)
          ncards_in_range = std::max(ncards_in_range, selectors[i].local_constraints.size());
        if(size_t(N) < ncards_in_range)
          throw std::runtime_error("Range [" + selector_str + "] has more cards than the " + std::to_string(N) + " asked for");
        for(size_t i = 0; i < selectors.size(); i++) {
          while(selectors[i].local_constraints.size() < size_t(N)) {
            selectors[i].local_constraints.push_back( true_constraint );
            selectors[i].local_labels.push_back( " Wild" );
          }
          selectors[i].ncards = N;
        }

        // Search for the matching combos (as 52-bit card masks)
        std::vector<uint64_t> found;
        for(auto & selector : selectors)
          search_selector(selector, N, found);

        // "topX%" clauses: the combos of the classes in the band, from the registered ordering for N cards
        if(not top_clauses.empty()) {
          auto it = HandOrderRegistry().find(N);
          if(it == HandOrderRegistry().end())
            throw std::runtime_error("Range [" + selector_str + "]: no starting-hand ranking is registered for " + std::to_string(N)
                + "-card hands (compute or load one with STARTINGHANDS and register it)");
          const HandOrder & order = *it->second;
          uint64_t visible = 0;
          for(auto & [card, unused] : visible_cards_map) visible |= uint64_t(1) << (card.get_rank() + Card::NRANKS * card.get_suit());
          for(auto [from, to] : top_clauses) {
            const size_t first = order.classes_for_percent(from), last = order.classes_for_percent(to);
            for(size_t k = first; k < last; k++)
              for(uint64_t mask : order.classes[k])
                if((mask & visible) == 0) found.push_back(mask);
          }
        }
        std::sort(found.begin(), found.end());
        found.erase(std::unique(found.begin(), found.end()), found.end());

        range_masks = std::move(found);
        range_vec.clear();
#ifdef DEBUG
        std::cout << "generate_range [" << selector_str << "] N = " << N << ": " << range_masks.size() << " combos\n";
#endif
      }

      // The original brute-force algorithm: test every ordering of every N-card hand against the selectors.
      // Very slow and memory hungry for N >= 4 - only kept as a reference for the tests.
      std::vector<std::string> generate_range_reference(std::string s, int N) {
        generate_range(s, N); // parses and pads the selectors (and gives the fast result, which we ignore here)
        std::vector<std::vector<Card>> all_combos;
        UTILS::generate_all_hands(all_combos, N, true, _ace_high, true);
        std::vector<std::string> result;
        for(auto & combo : all_combos) {
          for(auto & selector : selectors) {
            if(selector.valid(combo)) {
              UTILS::sort_combo(combo, _ace_high, true);
              std::string str;
              for(auto & c : combo) str += c.get_card_string();
              result.push_back(str);
              break;
            }
          }
        }
        std::sort(result.begin(), result.end());
        result.erase(std::unique(result.begin(), result.end()), result.end());
        return result;
      }

    private:

      void search_selector(CardSelector & sel, const int N, std::vector<uint64_t> & found) {
        // Cards that are allowed at each position (local constraints + not visible)
        std::vector<std::vector<int>> allowed(N);
        for(int pos = 0; pos < N; pos++) {
          for(int id = 0; id < Card::NCARDS; id++) {
            Card c(id);
            if(sel.visible_cards_map.count(c)) continue;
            if(sel.local_constraints[pos](c, empty_param)) allowed[pos].push_back(id);
          }
          if(allowed[pos].empty()) return;
        }

        // Unspecified suit groups: group of each position and the first position of each group
        std::vector<int> group(N, -1);
        std::array<int,4> group_first{-1,-1,-1,-1};
        for(int g = 0; g < 4; g++) {
          for(int pos : sel.wxyz_positions[g]) {
            if(pos < 0 or pos >= N) continue;
            group[pos] = g;
            if(group_first[g] == -1 or pos < group_first[g]) group_first[g] = pos;
          }
        }

        // Interchangeable positions: same local constraint (label), not in a bracket and in the same suit
        // group (or both in no group). Swapping the cards of two such positions never changes whether the
        // hand matches, so we only visit them with increasing cards.
        // For each position, the previous position of the same class (or -1).
        sel.in_bracket.resize(N, false);
        std::vector<int> previous_in_class(N, -1);
        for(int pos = 0; pos < N; pos++) {
          if(sel.in_bracket[pos]) continue;
          for(int q = pos - 1; q >= 0; q--) {
            if(sel.in_bracket[q] or group[q] != group[pos]) continue;
            if(sel.local_labels[q] == sel.local_labels[pos]) { previous_in_class[pos] = q; break; }
          }
        }

        std::vector<Card> cards(N);
        std::vector<int> ids(N);
        uint64_t used = 0;
        size_t dedup_threshold = std::max<size_t>(2 * found.size(), 1 << 20);

        // Depth first search over positions
        auto search = [&](auto && self, int pos) -> void {
          if(pos == N) {
            for(auto & g : sel.global_constraints)
              if(not g(cards.data(), N, empty_param)) return;
            found.push_back(used);
            // The same combo can be found from several orderings: de-duplicate as we go to bound the memory
            if(found.size() >= dedup_threshold) {
              std::sort(found.begin(), found.end());
              found.erase(std::unique(found.begin(), found.end()), found.end());
              dedup_threshold = std::max<size_t>(2 * found.size(), 1 << 20);
            }
            return;
          }
          const int prev = previous_in_class[pos];
          const int g = group[pos];
          for(int id : allowed[pos]) {
            if(used >> id & 1) continue;
            if(prev >= 0 and id < ids[prev]) continue;
            Card c(id);
            // Unspecified suits: same suit within a group, different suits between groups
            if(g != -1) {
              const int suit = c.get_suit();
              if(group_first[g] < pos) {
                if(cards[group_first[g]].get_suit() != suit) continue;
              } else {
                bool clash = false;
                for(int h = 0; h < 4; h++)
                  if(h != g and group_first[h] != -1 and group_first[h] < pos and cards[group_first[h]].get_suit() == suit) clash = true;
                if(clash) continue;
              }
            }
            cards[pos] = c; ids[pos] = id; used |= uint64_t(1) << id;
            self(self, pos + 1);
            used &= ~(uint64_t(1) << id);
          }
        };
        search(search, 0);
      }

    public:

      // Number of combos in the range
      size_t size() const { return range_masks.size(); }

      // The combos as 52-bit masks (bit i set = Card(i) is in the hand), sorted
      const std::vector<uint64_t> & get_range_masks() const { return range_masks; }

      // A combo as a string, highest card first (ties broken by suit), e.g. "AsKd"
      std::string mask_to_string(uint64_t mask) const {
        std::vector<Card> combo;
        for(uint64_t m = mask; m; m &= m - 1) combo.push_back(Card(std::countr_zero(m)));
        UTILS::sort_combo(combo, _ace_high, true);
        std::string str;
        for(auto & c : combo) str += c.get_card_string();
        return str;
      }

      std::string get_random_element() const {
        if(range_masks.empty()) throw std::runtime_error("The range is empty");
        // One generator per thread, seeded once (seeding a new mt19937 from random_device on every call is very slow)
        thread_local std::mt19937 gen{std::random_device{}()};
        std::uniform_int_distribution<size_t> dist(0, range_masks.size() - 1);
        return mask_to_string(range_masks[dist(gen)]);
      }

      void test_selector(const CardSelector & select) {
        std::cout << "Selector works on " << select.ncards << " cards\n";
        std::cout << "Selector has " << select.local_constraints.size() << " constraints\n";
        int n_true = 0;
        for(int k = 0; k < 52; k++) {
          Card cc(k); Params p;
          for(size_t i = 0; i < select.local_constraints.size(); i++) {
            bool valid = select.local_constraints[i](cc,p);
            if(valid) std::cout << "Valid i = " << i << " Card: " << cc.get_card_string() << "\n";
            n_true += valid;
          }
        }
        if(n_true == 0) {
          std::cout << "Constraint is always false\n";
        }
      }

      // All combos as strings, sorted (built on first use and cached; for big ranges prefer get_range_masks())
      const std::vector<std::string> & get_range_vec() {
        if(range_vec.size() != range_masks.size()) {
          range_vec.clear();
          range_vec.reserve(range_masks.size());
          for(uint64_t mask : range_masks) range_vec.push_back(mask_to_string(mask));
          std::sort(range_vec.begin(), range_vec.end());
        }
        return range_vec;
      }

      // Kept for compatibility: every combo with count 1 (built on demand)
      std::map<std::string,int> get_range_map() {
        std::map<std::string,int> m;
        for(auto & str : get_range_vec()) m.emplace_hint(m.end(), str, 1);
        return m;
      }
  };

}

#endif
