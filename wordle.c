#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <ctype.h>

#define EXIT_OK 0
#define EXIT_BAD_ARGS 1
#define EXIT_BAD_WORDS_FILE 2
#define EXIT_BAD_MALLOC 3
#define EXIT_NO_SOLUTION 4

typedef uint16_t pattern_t;

enum pattern_cell {
  GRAY = 0,
  YELLOW = 2,
  GREEN = 3,
};

#define make_pattern(a, b, c, d, e) ((a) | ((b) << 2) | ((c) << 4) | ((d) << 6) | ((e) << 8))

#define is_green(pattern, i) ((pattern) & (1 << ((i)*2)))

#define assign_pattern(pattern, i, color) ((pattern) |= (color) << ((i)*2))

#define max_pattern_t (make_pattern(GREEN, GREEN, GREEN, GREEN, GREEN)+1)

typedef uint32_t word_t;

#define make_word(str) (((str)[0] - 'a') | (((str)[1] - 'a') << 5) | (((str)[2] - 'a') << 10) | (((str)[3] - 'a') << 15) | (((str)[4] - 'a') << 20))

#define get_letter(word, i) (((word) >> (i) * 5) & 0x1F)

#define decode_word(word, str) do {				\
    for (int _i=0; _i<5; _i++) {				\
      (str)[_i] = get_letter((word), _i) + 'a';			\
    }								\
  } while (false)

struct guess {
  word_t word;
  pattern_t pattern;
};

static inline pattern_t get_pattern(word_t guess, word_t solution) {
  pattern_t res = 0;

  int freqs['z'-'a'+1] = {0};
  for (unsigned int i=0; i<5; i++) {
    uint8_t solution_letter = get_letter(solution, i);
    uint8_t guess_letter = get_letter(guess, i);
    freqs[solution_letter]++;
    if (guess_letter == solution_letter) {
      freqs[solution_letter]--;
      assign_pattern(res, i, GREEN);
    }
  }

  for (unsigned int i=0; i<5; i++) {
    uint8_t guess_letter = get_letter(guess, i);
    if (is_green(res, i) != 0) {
      continue;
    }
    if (freqs[guess_letter] > 0) {
      freqs[guess_letter]--;
      assign_pattern(res, i, YELLOW);
    }
  }

  return res;
}

static inline bool matches(word_t word, struct guess guess) {
  pattern_t expected = get_pattern(guess.word, word);
  return expected == guess.pattern;
}

static inline word_t *filter_words(word_t *const words, size_t nwords, struct guess *const guesses, size_t nguesses, size_t *nres_ptr) {
  word_t *res = malloc(sizeof(*res)*nwords);
  if (res == NULL) {
    perror("malloc");
    exit(EXIT_BAD_MALLOC);
  }
  size_t nres = 0;
  for (size_t i=0; i<nwords; i++) {
    bool match = true;
    for (size_t j=0; j<nguesses; j++) {
      if (!matches(words[i], guesses[j])) {
	match = false;
	break;
      }
    }
    if (match) {
      res[nres++] = words[i];
    }
  }
  *nres_ptr = nres;
  return res;
}

static inline double get_entropy(size_t *cs, size_t N) {
  // we define log(0) = 0 and 0/0 = 0

  if (N == 0) return 0.0;
  double logN = log(N);
  double invN = 1.0 / (double)N;

  double sum = 0.0;
  for (size_t i=0; i<max_pattern_t; i++) {
    if (cs[i] == 0) continue;
    double logc = log((double)cs[i]);
    sum += ((double)cs[i]) * logc;
  }

  return logN - invN * sum;
}

struct solution_set {
  int total;
  word_t words[5];
  double scores[5];
};

static void add_solution(struct solution_set *solutions, word_t word, double score) {
  int pos = -1;
  for (int i=0; i<5; i++) {
    if (score > solutions->scores[i]) {
      pos = i;
      break;
    }
  }
  if (pos < 0) {
    return;
  }

  for (int j=4; j>pos; j--) {
    solutions->scores[j] = solutions->scores[j-1];
    solutions->words[j]  = solutions->words[j-1];
  }

  solutions->words[pos] = word;
  solutions->scores[pos] = score;

  if (solutions->total < 5) {
    solutions->total++;
  }
}

static void best_guess(struct guess *const guesses, size_t nguesses, word_t *const words, size_t nwords, struct solution_set *solutions) {
  size_t num_filtered_words;
  word_t *filtered_words = filter_words(words, nwords, guesses, nguesses, &num_filtered_words);

  if (num_filtered_words == 0) {
    fprintf(stderr, "Impossible to find any candidate words with given guesses.\n");
    free(filtered_words);
    exit(EXIT_NO_SOLUTION);
  }

  // Degenerate case, all words have the same entropy
  if (num_filtered_words == 1) {
    solutions->words[0] = filtered_words[0];
    solutions->scores[0] = 0.0;
    solutions->total = 1;

    free(filtered_words);
    return;
  }

  // Another degenerate case, same entropy
  if (num_filtered_words == 2) {
    solutions->words[0] = filtered_words[0];
    solutions->words[1] = filtered_words[1];
    solutions->scores[0] = solutions->scores[1] = log(2) - 1.0/2.0 * (log(1) + log(1));
    solutions->total = 2;

    free(filtered_words);
    return;
  }

  size_t *buckets = malloc(sizeof(*buckets)*max_pattern_t);
  if (buckets == NULL) {
    perror("malloc");
    exit(EXIT_BAD_MALLOC);
  }

  for (int i=0; i<5; i++) {
    solutions->words[i] = 0;
    solutions->scores[i] = -INFINITY;
  }

  solutions->total = 0;
  for (size_t i=0; i<nwords; i++) {
    word_t candidate = words[i];

    bool already_guessed = false;
    for (size_t j=0; j<nguesses; j++) {
      if (candidate == guesses[j].word) {
	already_guessed = true;
	break;
      }
    }
    if (already_guessed) {
      continue;
    }

    memset(buckets, 0, sizeof(*buckets)*max_pattern_t);
    for (size_t j=0; j<num_filtered_words; j++) {
      pattern_t pattern = get_pattern(candidate, filtered_words[j]);
      buckets[pattern]++;
    }
    double entropy = get_entropy(buckets, num_filtered_words);

    add_solution(solutions, candidate, entropy);
  }

  free(buckets);
  free(filtered_words);
}

__attribute__((noreturn)) void print_usage_and_exit(const char *name) {
  fprintf(stderr, "Usage: %.16s [<guess> <feedback>]...\n", name);
  fprintf(stderr, "Feedback pattern must use G for green, Y for yellow and _ for gray\n");
  fprintf(stderr, "Only up to six guesses.\n");
  exit(EXIT_BAD_ARGS);
}

static word_t validate_word_or_exit(char *const s, const char *program_name) {
  if (strnlen(s, 6) != 5) {
    fprintf(stderr, "Invalid word must be length 5: %.16s\n", s);
    print_usage_and_exit(program_name);
  }
  return make_word(s);
}

static pattern_t validate_pattern_or_exit(char *const s, const char *program_name) {
  if (strnlen(s, 6) != 5) {
    fprintf(stderr, "Invalid pattern must be length 5: %.16s\n", s);
    print_usage_and_exit(program_name);
  }
  enum pattern_cell cells[5];
  for (int i=0; i<5; i++) {
    switch (s[i]) {
    case 'G':
      cells[i] = GREEN;
      break;
    case 'Y':
      cells[i] = YELLOW;
      break;
    case '_':
      cells[i] = GRAY;
      break;
    default:
      fprintf(stderr, "Invalid feedback pattern character: %c\n", s[i]);
      print_usage_and_exit(program_name);
    }
  }
  return make_pattern(cells[0], cells[1], cells[2], cells[3], cells[4]);

}

static void validate_char(int c) {
  if (c == EOF) {
    fprintf(stderr, "Unexpected EOF on valid-wordle-words.txt\n");
    exit(EXIT_BAD_WORDS_FILE);
  }
  if (c < 'a' || c > 'z') {
    fprintf(stderr, "Unexpected character '%c' on valid-wordle-words.txt\n", c);
    exit(EXIT_BAD_WORDS_FILE);
  }
}

static char fgetc_or_fail(FILE *f) {
  int c = fgetc(f);
  validate_char(c);
  return c;
}

static word_t *read_words_file(const char *filename, size_t *len_ptr) {
  size_t cap = 1024;
  word_t *words = malloc(sizeof(*words) * cap);
  if (words == NULL) {
    perror("malloc");
    exit(EXIT_BAD_MALLOC);
  }
  size_t len = 0;

  FILE *f = fopen(filename, "r");
  if (f == NULL) {
    fprintf(stderr, "Failed to open %s\n", filename);
    perror("fopen");
    exit(EXIT_BAD_WORDS_FILE);
  }
  for (;;) {
    int c;
    while (isspace(c = fgetc(f)));
    if (c == EOF) {
      break;
    }
    char cs[5];

    validate_char(c);
    cs[0] = c;
    cs[1] = fgetc_or_fail(f);
    cs[2] = fgetc_or_fail(f);
    cs[3] = fgetc_or_fail(f);
    cs[4] = fgetc_or_fail(f);

    if (len >= cap) {
      cap *= 2;
      words = realloc(words, sizeof(*words) * cap);
      if (words == NULL) {
        perror("realloc");
        exit(EXIT_BAD_MALLOC);
      }
    }

    words[len] = make_word(cs);
    if (words[len] > make_word("zzzzz")) {
      fprintf(stderr, "Failed to parse %s\n", filename);
      exit(EXIT_BAD_WORDS_FILE);
    }
    len++;
  }
  fclose(f);

  *len_ptr = len;
  return words;
}

static size_t parse_arguments(const char *program_name, char *argv[], int argc,
                              struct guess *guesses, size_t max_guesses) {
  for (int i=0;; i+=2) {
    size_t idx = i/2;
    if (i == argc) {
      return idx;
    }
    if (i + 1 == argc) {
      fprintf(stderr, "Unbalanced number of guesses, expecting pairs.\n");
      print_usage_and_exit(program_name);
    }
    if (idx >= max_guesses) {
      fprintf(stderr, "Too many guesses.\n");
      print_usage_and_exit(program_name);
    }

    guesses[idx].word = validate_word_or_exit(argv[i], program_name);
    guesses[idx].pattern = validate_pattern_or_exit(argv[i+1], program_name);
  }
}

int main(int argc, char *argv[]) {
  if (argc < 1) {
    exit(EXIT_BAD_ARGS);
  }

  // skip the program name
  const char *const program_name = argv[0];
  argv++;
  argc--;

  struct guess guesses[6];
  size_t nguesses = parse_arguments(program_name, argv, argc, guesses, 6);

  size_t nwords;
  word_t *words = read_words_file("valid-wordle-words.txt", &nwords);

  struct solution_set solutions;
  best_guess(guesses, nguesses, words, nwords, &solutions);
  free(words);

  for (int i=0; i<solutions.total; i++) {
    char solution_str[6];
    decode_word(solutions.words[i], solution_str);
    solution_str[5] = 0;
    printf("%s %f\n", solution_str, solutions.scores[i]);
  }

  return EXIT_OK;
}

// okay but what are the universal optimal first 3 guesses? (this gets a bit messy)

/* static void */
/* compute_candidate_scores(word_t *valid_guesses, size_t len_valid_guesses, */
/*                          word_t *valid_solutions, size_t len_valid_solutions, */
/*                          double *candidate_scores, size_t *patterns) { */
/*   for (size_t i = 0; i < len_valid_guesses; i++) { */
/*     candidate_scores[i] = 0.0; */
/*   } */

/*   for (size_t i = 0; i < len_valid_guesses; i++) { */
/*     word_t candidate = valid_guesses[i]; */

/*     memset(patterns, 0, sizeof(*patterns)*max_pattern_t); */
/*     for (size_t j = 0; j < len_valid_solutions; j++) { */
/*       word_t solution = valid_solutions[j]; */
/*       pattern_t pattern = get_pattern(candidate, solution); */
/*       patterns[pattern]++; */
/*     } */
/*     double entropy = get_entropy(patterns, len_valid_solutions); */

/*     candidate_scores[i] = entropy; */
/*   } */
/* } */

/* static double find_best_candidate(double *candidate_scores, word_t *valid_guesses, size_t len_valid_guesses, char *word_str, word_t *best_word) { */
/*   double best_score = -INFINITY; */
/*   word_t best_candidate = 0; */
/*   for (size_t i = 0; i < len_valid_guesses; i++) { */
/*     word_t candidate = valid_guesses[i]; */
/*     double score = candidate_scores[i]; */
/*     if (score > best_score) { */
/*       best_candidate = candidate; */
/*       best_score = score; */
/*     } */
/*   } */

/*   decode_word(best_candidate, word_str); */
/*   word_str[5] = 0; */
/*   *best_word = best_candidate; */
/*   return best_score; */
/* } */

/* #include <time.h> */

/* static inline struct timespec now(void) { */
/*     struct timespec t; */
/*     clock_gettime(CLOCK_MONOTONIC, &t); */
/*     return t; */
/* } */

/* // Returns elapsed seconds as double */
/* static inline double elapsed(struct timespec start, struct timespec end) { */
/*     return (end.tv_sec - start.tv_sec) + */
/*            (end.tv_nsec - start.tv_nsec) / 1e9; */
/* } */

/* int main(void) { */
/*   size_t len_valid_guesses; */
/*   word_t *valid_guesses = read_words_file("valid-wordle-words.txt", &len_valid_guesses); */

/*   size_t len_valid_solutions; */
/*   word_t *valid_solutions = read_words_file("valid-wordle-solutions.txt", &len_valid_solutions); */

/*   double *candidate_scores = malloc(sizeof(*candidate_scores) * len_valid_guesses); */
/*   if (candidate_scores == NULL) { */
/*     perror("malloc"); */
/*     exit(EXIT_BAD_MALLOC); */
/*   } */

/*   size_t *patterns = malloc(sizeof(*patterns) * max_pattern_t); */
/*   if (patterns == NULL) { */
/*     perror("malloc"); */
/*     exit(EXIT_BAD_MALLOC); */
/*   } */

/*   char word_str[6]; */

/*   struct timespec t0, t1; */

/*   t0 = now(); */
/*   compute_candidate_scores(valid_guesses, len_valid_guesses, valid_solutions, */
/*                            len_valid_solutions, candidate_scores, patterns); */
/*   word_t best_word; */
/*   double best_score = find_best_candidate( */
/*       candidate_scores, valid_guesses, len_valid_guesses, word_str, &best_word); */
/*   t1 = now(); */

/*   printf("Best first guess: %s (%f) in %f seconds\n", word_str, best_score, elapsed(t0, t1)); */

/*   for (size_t i = 0; i < len_valid_guesses; i++) { */
/*     candidate_scores[i] = 0.0; */
/*   } */

/*   double *temp_candidate_scores = */
/*       malloc(sizeof(*candidate_scores) * len_valid_guesses); */

/*   t0 = now(); */
/*   for (pattern_t pattern = 0; pattern < max_pattern_t; pattern++) { */
/*     struct guess guess; */
/*     guess.word = best_word; */
/*     guess.pattern = pattern; */

/*     size_t len_filtered_valid_solutions; */
/*     word_t *filtered_valid_solutions = */
/*         filter_words(valid_solutions, len_valid_solutions, &guess, 1, */
/*                      &len_filtered_valid_solutions); */


/*     compute_candidate_scores( */
/*         valid_guesses, len_valid_guesses, filtered_valid_solutions, */
/*         len_filtered_valid_solutions, temp_candidate_scores, patterns); */
/*     for (size_t i = 0; i < len_valid_guesses; i++) { */
/*       candidate_scores[i] += temp_candidate_scores[i] * (double)len_filtered_valid_solutions; */
/*     } */

/*     free(filtered_valid_solutions); */
/*   } */

/*   word_t best_second_word; */
/*   double best_second_score = */
/*       find_best_candidate(candidate_scores, valid_guesses, len_valid_guesses, */
/*                           word_str, &best_second_word); */
/*   t1 = now(); */

/*   printf("Best second guess: %s (%f) in %f seconds\n", word_str, best_second_score, elapsed(t0, t1)); */

/*   for (size_t i = 0; i < len_valid_guesses; i++) { */
/*     candidate_scores[i] = 0.0; */
/*   } */

/*   t0 = now(); */
/*   for (pattern_t pattern_first = 0; pattern_first < max_pattern_t; */
/*        pattern_first++) { */
/*     for (pattern_t pattern_second = 0; pattern_second < max_pattern_t; */
/*          pattern_second++) { */
/*       struct guess guesses[2]; */
/*       guesses[0].word = best_word; */
/*       guesses[0].pattern = pattern_first; */
/*       guesses[1].word = best_second_word; */
/*       guesses[1].pattern = pattern_second; */

/*       size_t len_filtered_valid_solutions; */
/*       word_t *filtered_valid_solutions = */
/*         filter_words(valid_solutions, len_valid_solutions, guesses, 2, */
/*                      &len_filtered_valid_solutions); */
/*       if (len_filtered_valid_solutions == 0) { */
/*         free(filtered_valid_solutions); */
/*         continue; */
/*       } */

/*       compute_candidate_scores(valid_guesses, len_valid_guesses, filtered_valid_solutions, len_filtered_valid_solutions, temp_candidate_scores, patterns); */
/*     for (size_t i = 0; i < len_valid_guesses; i++) { */
/*       candidate_scores[i] += temp_candidate_scores[i] * (double)len_filtered_valid_solutions; */
/*     } */

/*       free(filtered_valid_solutions); */
/*     } */
/*   } */

/*   word_t best_third_word; */
/*   double best_third_score = */
/*       find_best_candidate(candidate_scores, valid_guesses, len_valid_guesses, */
/*                           word_str, &best_third_word); */
/*   t1 = now(); */

/*   printf("Best third guess: %s (%f) in %f seconds\n", word_str, best_third_score, elapsed(t0, t1)); */

/*   free(temp_candidate_scores); */
/*   free(patterns); */
/*   free(candidate_scores); */
/*   free(valid_guesses); */
/*   free(valid_solutions); */
/*   return EXIT_OK; */
/* } */
