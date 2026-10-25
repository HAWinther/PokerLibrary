#ifndef CARDCOMBOS_HEADER
#define CARDCOMBOS_HEADER

// Small helpers for lists of card combinations (used by Range.h and Utils.h)

#include <algorithm>
#include <cassert>
#include <numeric>
#include <vector>

#include "Card.h"

namespace UTILS {

  using namespace CARDS;

  inline void CombinationUtil(
      int ind,
      int r, 
      std::vector<int> &temp_data,
      std::vector<std::vector<int>> &result, 
      std::vector<int> &arr) {
    int n = arr.size();
    if (int(temp_data.size()) == r) {
      result.push_back(temp_data);
      return;
    }
    // If no more elements are left to put in data
    if (ind >= n) return;
    // Include the current element
    temp_data.push_back(arr[ind]);
    // Recur for next elements
    CombinationUtil(ind + 1, r, temp_data, result, arr);
    // Backtrack to find other combinations
    temp_data.pop_back();
    // Exclude the current element and move to the next
    CombinationUtil(ind + 1, r, temp_data, result, arr);
  }

  inline void sort_combo(std::vector<Card> & combo, bool ace_high, bool sort_high_to_low) {
    std::sort(combo.begin(),combo.end(),
        [&](const auto & lhs, const auto & rhs){
        auto r1 = lhs.get_rank(), r2 = rhs.get_rank();
        if(ace_high and r1 == 0) r1 += 13;
        if(ace_high and r2 == 0) r2 += 13;
        // Equal ranks: break the tie by suit so that every combo has exactly one string
        // (otherwise e.g. AcAd and AdAc both end up in a range and pairs get double weight)
        if(r1 == r2) return lhs.get_suit() < rhs.get_suit();
        // Sort highest to lowest
        return sort_high_to_low ? r1 > r2 : r1 < r2;
        });
  }

  inline std::vector<std::vector<int>> GenerateAllCombinations(std::vector<int> &arr, int r) {
    std::vector<std::vector<int>> result;
    std::vector<int> temp_data;
    // Reserve some memory to avoid reallocs
    temp_data.reserve(r);
    // We reserve (n choose r) elements for result
    // n choose r = prod_{i<r} (n-i)/(i+1)
    double nmax = 1;
    const int n = arr.size();
    for(int i = 0; i < r; i++)
      nmax *= (n-i)/double(i+1);
    result.reserve(size_t(1.01 * nmax));
    CombinationUtil(0, r, temp_data, result, arr);
    return result;
  }

  //===============================================
  // Generate all combinations of ncards cards
  //===============================================
  inline void generate_all_hands(
      std::vector<std::vector<Card>> & all_combos, 
      int ncards, 
      bool sort_high_to_low = true, 
      bool ace_high = true,
      bool generate_all_permutations = false) { 

    all_combos.clear();

    // If suit does not matter than we can loop over 0...12 instead and add 13 for cards 
    std::vector<std::vector<int>> all_permutations;
    size_t nperm = 1;
    if(generate_all_permutations) {
      // Make a list 0..ncards-1
      std::vector<int> xx(ncards);
      std::iota(xx.begin(), xx.end(), 0);
      for(int i = 1; i <= ncards; i++) nperm *= i;
      all_permutations.reserve(nperm);
      all_permutations.push_back(xx);
      while (std::next_permutation(xx.begin(), xx.end())){
        all_permutations.push_back(xx);
      }
      assert(all_permutations.size() == nperm); 
    }

    // Make a list of 0..51
    std::vector<int> vv(Card::NCARDS);
    std::iota(vv.begin(), vv.end(), 0);

    // Generate list of all ncard combinations of ints from the list above
    auto all_combos_int = GenerateAllCombinations(vv, ncards);

    // Turn the ints into cards
    all_combos.reserve(all_combos_int.size());
    for(size_t i = 0; i < all_combos_int.size(); i++) {
      std::vector<Card> combo(ncards);
      for(int j = 0; j < ncards; j++) {
        combo[j] = Card(all_combos_int[i][j]);
      }

      if(generate_all_permutations) {
        // Here we add all the possible permutations of the selected cards
        for(size_t k = 0; k < nperm; k++) {
          std::vector<Card> new_combo(ncards);
          for(int l = 0; l < ncards; l++) {
            new_combo[l] = combo[ all_permutations[k][l] ];
          }
          all_combos.push_back(new_combo);
        }
      } else {
        // Sort and add combo
        sort_combo(combo, ace_high, sort_high_to_low);
        all_combos.push_back(combo);
      }
    }
  }
}

#endif
