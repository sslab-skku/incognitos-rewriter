#include "e9patch-2af20197b8060de8eb682db595d7714a0ef34df7/examples/stdlib.c"

#define CONFIGURED_THRESHOLD 100
#define MIN_EXIT_TIME 4000

static __inline__ unsigned long long rdtsc(void) {
  unsigned hi, lo;
  __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
  return ((unsigned long long)lo) | (((unsigned long long)hi) << 32);
}

static unsigned long last = 0;
static unsigned long time_passed = 0;
static unsigned long num_exit = 0;
static unsigned long exit_rate = 0;
static unsigned long validated = 0;
static unsigned long hit = 0;
static bool vmsa = false;

bool check_vmsa() {

  int r = rand();
  if (r % 2 == 0) {
    return true;
  }
  return false;
};
unsigned long calculate_exit_rate() {
  return num_exit * 1000000000 / time_passed;
}

void validate_mapping() { validated++; };
void reshuffle() {

  num_exit = 0;
  /* time_passed = 0; */
  // printf("Reshulffling\n");
};

#define ADJUST_STACK asm volatile("lea -0x4000(%rsp),%rsp;")
#define RESTORE_STACK asm volatile("lea 0x4000(%rsp),%rsp;")

#define PUSH_REGS                                                              \
  asm volatile("push %rax;"                                                    \
               "push %rcx;"                                                    \
               "push %rdx;"                                                    \
               "push %rbp;"                                                    \
               "push %rsi;")

#define PUSH_FLAGS                                                             \
  asm volatile("seto %al;"                                                     \
               "lahf;"                                                         \
               "push %rax;")

#define POP_FLAGS                                                              \
  asm volatile("pop %rax;"                                                     \
               "add $0x7f, %al;"                                               \
               "sahf;")

#define POP_REGS                                                               \
  asm volatile("pop %rsi;"                                                     \
               "pop %rbp;"                                                     \
               "pop %rdx;"                                                     \
               "pop %rcx;"                                                     \
               "pop %rax;")

static uint32_t *all_elapsed;
void trampoline() {
  // 0. push rax and rbx
  // 1. read last value into rbx
  // 2. rdtsc into rax
  // 3. rax -= rbx
  /* #if 0 */
  PUSH_REGS;
  PUSH_FLAGS;

  unsigned long cur = rdtsc();
  unsigned long elapsed = cur - last;
  last = cur;
  time_passed += elapsed;
  all_elapsed[hit] = elapsed;
  /* hit++; */
  // Single-stepping will inevitably exceed this.
  /* fprintf(stderr, "elapsed time: %lu\n", elapsed); */
  /* if (elapsed > 1000) { */
  /* if (__builtin_expect(elapsed > 1000, 0)) { */
  /*   bool exit = check_vmsa(); */
  /*   if (exit) { */
  /*     validate_mapping(); */
  /*     num_exit += elapsed / MIN_EXIT_TIME; */
  /*     exit_rate = calculate_exit_rate(); */
  /*   } */
  /* } */

  /* if (exit_rate > CONFIGURED_THRESHOLD || num_exit > 100) { */
  /*   reshuffle(); */
  /* } */
  /* last = rdtsc(); */

  POP_FLAGS;
  POP_REGS;
  /* #endif */
  return;
}

void init(void) {
  all_elapsed = (uint32_t *)malloc(1000000000 * sizeof(uint32_t));
}
void print_stats() {
  unsigned long max, i, min, size;
  unsigned long arit = 0, sum = 0;
  unsigned long avg = 0;
  int high_count = 0;

  max = all_elapsed[0];
  min = all_elapsed[0];

  for (i = 0; i < hit; i++) { // just one loop
    if (all_elapsed[i] > max) {
      max = all_elapsed[i];
    }
    if (all_elapsed[i] < min) {
      min = all_elapsed[i];
    }

    /* avg = (avg * i + all_elapsed[i]) / (i + 1); */

    /* printf("val: %d\n", all_elapsed[i]); */
    /* printf("avg: %d\n", avg); */
    /* sum += all_elapsed[i]; */
    if (all_elapsed[i] > 10000) {
      printf("%d High value observed: %d\n", i, all_elapsed[i]);
      high_count++;
    }
  }

  /* arit = sum / size; */

  printf("%lu is high count\n", high_count); // reposition newlines
  printf("%lu is maximum\n", max);           // reposition newlines
  printf("%lu is minimum\n", min);
  /* printf("%d is avg\n", avg); */
}
void fini(void) {
  // printf("Validated: %d\n",validated);
  printf("Hit: %d\n", hit);
  print_stats();
  fflush(stdout);
}
