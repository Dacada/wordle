Simple wordle solver. Compile with

```bash
gcc -lm -o wordle wordle.c
```


A `valid-wordle-words.txt` file must exist on the same directory when running. Run with

```bash
./wordle [<guess> <feedback>]...
```

For example, this prints the optimal starter word

```bash
./wordle
```

This prints the optimal next guess given two guesses with their feedback pattern. For the feedback pattern, uses G for
green, Y for yellow and _ for gray.

```bash
./wordle tares Y_Y__ pitot _YY__
```

---

Uses the information theoretic approach but is constrained to a single list of possible words rather than trying to do
anything smarter, like using the list of acceptable answers for the set of words to calculate entropy over.
