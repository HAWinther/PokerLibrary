#ifndef BITOPS_HEADER
#define BITOPS_HEADER
#include <bit>
#include <cstdint>
#include <algorithm>  
#include <numeric>
#include <cassert>
#include <limits>
#include <stdexcept>
#include <string>

namespace BitOPS {

  // Integer log2
  constexpr unsigned numberOfBits(unsigned x){
    return x < 2 ? x : 1+numberOfBits(x >> 1);
  }

  // Count the number of set bits in a number
  template<typename T>
    int count_set_bits(T x) {
      return std::popcount(x);
    }
  
  template<typename T>
    unsigned int get_lowest_set_bit_index(T value){
      return std::countr_zero(value);
    }

  template<typename T>
    unsigned int get_highest_set_bit_index(T value) {
      // Index of the highest set bit (0 if value == 0, as before)
      return value == 0 ? 0 : static_cast<unsigned int>(std::bit_width(value) - 1);
    }

  // Create a string with the bit-respresentation of the number
  template<typename T>
    std::string to_bit_string(T c) {
      std::string s(8*sizeof(T),'0');
      int i = 0;
      while(c > 0) {
        s[i] = '0' + (c % 2);
        c >>= 1;
        i++;
      }
      std::reverse(s.begin(),s.end());
      return s;
    }

  // Extract the n highest bits in a number and return a
  // number with just these n bits set
  template<typename T>
  T extract_n_highest_bits(T c, int n) {
    static_assert(not std::numeric_limits<T>::is_signed);
    int n_present = count_set_bits(c);
    assert(n_present >= n);
    while(n_present > n) {
      auto index = std::countr_zero(c);
      c &= ~(T(1) << index);
      n_present--;
    }
    return c;
  }

  // Zeros out the cards it returns from c
  // In the end (c | result) equals the original c
  template<typename T>
  T extract_and_remove_n_highest_bits(T & c, int n) {
    static_assert(not std::numeric_limits<T>::is_signed);
    assert(count_set_bits(c) >= n);
    T result = 0;
    for(int i = 0; i < n; i++) {
      auto index = get_highest_set_bit_index(c);
      T v = (T(1) << index);
      c &= ~v;
      result |= v;
    }
    return result;
  }
  
  template<typename T>
  T extract_n_lowest_bits(T c, int n) {
    static_assert(not std::numeric_limits<T>::is_signed);
    assert(count_set_bits(c) >= n);
    T result = 0;
    for(int i = 0; i < n; i++) {
      auto index = get_lowest_set_bit_index(c);
      T v = (T(1) << index);
      c &= ~v;
      result |= v;
    }
    return result;
  }

  // Zeros out the cards it returns from c
  // In the end (c | result) equals the original c
  template<typename T>
  T extract_and_remove_n_lowest_bits(T & c, int n) {
    static_assert(not std::numeric_limits<T>::is_signed);
    assert(count_set_bits(c) >= n);
    T result = 0;
    for(int i = 0; i < n; i++) {
      auto index = get_lowest_set_bit_index(c);
      T v = (T(1) << index);
      c &= ~v;
      result |= v;
    }
    return result;
  }

  template<typename T>
  T remove_lowest_set_bit_and_return_value(T & rank_bits) {
    static_assert(not std::numeric_limits<T>::is_signed);
    if(rank_bits == 0) throw std::runtime_error("Cannot remove lowest bit on number = 0");
    auto index = get_lowest_set_bit_index(rank_bits);
    rank_bits &= ~(T(1) << index);
    return (T(1) << index);
  }

  template<typename T>
  T remove_highest_set_bit_and_return_value(T & rank_bits) {
    static_assert(not std::numeric_limits<T>::is_signed);
    if(rank_bits == 0) throw std::runtime_error("Cannot remove highest bit on number = 0");
    auto index = get_highest_set_bit_index(rank_bits);
    rank_bits -= (T(1) << index);
    return (T(1) << index);
  }
}

#endif
