# PokerLibrary

A header-only C++20 library for poker hand evaluation, ranges and equity simulations.

- **Evaluators**: high poker (hold'em, stud, draw), Omaha (4-6 cards, high and 8-or-better low),
  A-5 lowball (razz), 2-7 lowball, Badugi and hi/lo combinations (stud8, Archie, Dramaha).
- **Ranges**: a range syntax (`AA,AKs`, suit patterns `AxKx`, spans `[65~T9]`, ...) expanded to all matching combos.
- **Equity**: Monte Carlo equity of hands or ranges, with an optional fixed board, for any of the games.

## Using it

Add this folder to your include path (`-I path/to/PokerLibrary`) and compile with `-std=c++20`,
or from CMake:

```cmake
add_subdirectory(PokerLibrary)
target_link_libraries(my_program PRIVATE poker::pokerlib)
```

## Building and running the tests

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure      # ~15 s
```

Without CMake: `g++ -std=c++20 -O2 -I. tests/run_tests.cpp tests/second_translation_unit.cpp -o run_tests && ./run_tests`.

Use `-DPOKER_SANITIZE=ON` (with `-DCMAKE_BUILD_TYPE=Debug`) to run the tests under AddressSanitizer and
UndefinedBehaviorSanitizer. GitHub Actions runs GCC, Clang, the sanitizer build and macOS on every push.

## Tests

`TestsBruteForce.h` checks the library against independent brute-force references:

- every one of the 2,598,960 five-card hands for high, 2-7, A-5 (with and without the 8 qualifier) and Badugi,
- random 6/7-card hands, Omaha hands (2 from the hand + 3 from the board) and the hi/lo evaluators against
  the best legal 5-card hand,
- Monte Carlo equity against exact enumeration,
- the range generator against the original brute-force generator.

See `CHANGES.md` for the history of fixes.
