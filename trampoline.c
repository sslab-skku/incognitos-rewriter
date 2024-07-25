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
  time_passed = 0;
  // printf("Reshulffling\n");
};

#define PUSH_REGS                                                              \
  asm volatile("lea -0x4000(%rsp),%rsp;"                                       \
               "push %rax;"                                                    \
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
               "pop %rax;"                                                     \
               "lea 0x4000(%rsp),%rsp;")

void trampoline() {
  // 0. push rax and rbx
  // 1. read last value into rbx
  // 2. rdtsc into rax
  // 3. rax -= rbx
  #if   0
  PUSH_REGS;
  PUSH_FLAGS;

  unsigned long cur = rdtsc();
  unsigned long elapsed = cur - last;
  // last = cur;
  time_passed += elapsed;
  hit++;
  // Single-stepping will inevitably exceed this.
  // fprintf(stderr, "elapsed time: %lu\n", elapsed);
  if (elapsed > 1000) {
    // if (__builtin_expect(elapsed > 1000, 0)) {
    bool exit = check_vmsa();
    if (exit) {
      validate_mapping();
      num_exit += elapsed / MIN_EXIT_TIME;
      exit_rate = calculate_exit_rate();
    }
  }

  if (exit_rate > CONFIGURED_THRESHOLD || num_exit > 100) {
    reshuffle();
  }
  last = rdtsc();

  POP_FLAGS;
  POP_REGS;
  #endif
  return;
}
void fini(void) {
  // printf("Validated: %d\n",validated);
  // printf("Hit: %d\n", hit);
  fflush(stdout);
}
