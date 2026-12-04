#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/*
 * These are defined for each TIP program in the compiled code.
 */
int64_t _top_main();
extern int64_t _top_num_inputs;
extern int64_t _top_input_array[];

/*
 * runtime library functions for TIP IO expressions and statements
 *    x = input;
 *    output y;
 *    error y;
 */
int64_t _top_input() {
  int64_t x;
  printf("Enter input: ");
  scanf("%" SCNd64, &x);
  return x;
}

void _top_output(int64_t x) { printf("Program output: %" PRId64 "\n", x); }

void _top_error(int64_t x) {
  printf("[error] Error: Execution error, code: %" PRId64 "\n", x);
  exit(-1);
}

/*
 * Deliverable 5 (REQUIREMENTS5 D5-R14): the check counter. A program built
 * with `topc --count-checks` fails an index check by calling
 * _top_bounds_error, which behaves exactly like _top_error. The compiler's
 * SOPCheckCounter pass adds one to _top_bounds_checks before every index
 * check that survived optimization, and registers the report below.
 */
int64_t _top_bounds_checks = 0;

static void _top_report_checks(void) {
  fprintf(stderr, "bounds checks executed: %" PRId64 "\n", _top_bounds_checks);
}

void _top_enable_check_report(void) { atexit(_top_report_checks); }

void _top_bounds_error(int64_t x) { _top_error(x); }

/*
 * Integer division by zero, and INT64_MIN / -1, are runtime errors in TOP.
 * Generated code checks the operands and calls this before dividing.
 */
void _top_division_error(int64_t line, int64_t overflow) {
  printf("[error] Error: %s on line %" PRId64 "\n",
         overflow ? "integer division overflow" : "division by zero", line);
  exit(-1);
}

/*
 * Closure records for lambdas that capture values (Deliverable 4).
 * A lambda value is Copy: it can be copied, stored in a sequence, and
 * returned, so no single variable owns it and generated code cannot know
 * when the last copy dies. The runtime owns every record instead: each one
 * is linked into a list when it is made and all are freed when _top_main
 * returns. A record is (words) 8-byte words; a hidden header word in front
 * holds the link.
 */
static int64_t *_top_closures = NULL;

void *_top_closure_alloc(int64_t words) {
  int64_t *block = calloc((size_t)words + 1, sizeof(int64_t));
  block[0] = (int64_t)(intptr_t)_top_closures; /* link to the previous one */
  _top_closures = block;
  return block + 1; /* the record starts after the header */
}

static void _top_free_closures(void) {
  while (_top_closures != NULL) {
    int64_t *next = (int64_t *)(intptr_t)_top_closures[0];
    free(_top_closures);
    _top_closures = next;
  }
}

/*
 * If the compiled program has no "main" function then one is created
 * that calls this function.
 */
void _top_main_undefined() {
  printf("Error: missing main function\n");
  exit(-1);
}

/*
 * Set up the arguments to be read by the TIP "main" function.
 * The number of arguments is defined by the compiled TIP code
 * and read here to perform error checking.  All arguments to
 * the TIP "main" are passed through the "_top_input_array".
 * Finally, the TIP "main" is renamed during compilation to "_top_main",
 * its arguments are removed, and code to read them from "_top_input_array"
 * is generated.
 */
int main(int argc, char *argv[]) {
  // Throw an error if the wrong number of arguments are passed
  if (argc != _top_num_inputs + 1) {
    printf("expected %" PRId64 " integer arguments\n", _top_num_inputs);
    exit(-1);
  }

  // required by strtoll, but discarded
  char *eptr;

  for (size_t i = 0; i < _top_num_inputs; i++) {
    _top_input_array[i] = strtoll(argv[i + 1], &eptr, 10);
  }

  int64_t result = _top_main();
  _top_free_closures();
  printf("Program output: %" PRId64 "\n", result);

  return 0;
}
