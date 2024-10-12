#include "CFG.h"

#include "e9tool.h"
#include <cassert>
#include <set>
#include <vector>

/*
 * Options.
 */
enum Option { OPTION_NEVER, OPTION_DEFAULT, OPTION_ALWAYS };
extern Option option_debug;
extern Option option_Oselect;
extern Option option_Oblock;
extern size_t option_Obblen;
extern int option_inst_level;

/*
 * Normalize a block address.
 */
static intptr_t normalize(intptr_t addr, const Targets &targets) {
  if (addr == BB_INDIRECT)
    return BB_INDIRECT;
  auto i = targets.lower_bound(addr);
  if (i == targets.end())
    return BB_INDIRECT;
  return i->first;
}

/*
 * Add a predecessor block.
 */
static void addPredecessor(intptr_t pred, intptr_t succ, const Targets &targets,
                           CFG &cfg) {
  pred = normalize(pred, targets);
  succ = normalize(succ, targets);
  auto j = cfg.find(succ);
  if (j == cfg.end()) {
    BasicBlock empty;
    auto r = cfg.insert({succ, empty});
    j = r.first;
  }
  j->second.preds.push_back(pred);
}

/*
 * Add a successor block.
 */
static void addSuccessor(intptr_t pred, intptr_t succ, const Targets &targets,
                         CFG &cfg) {
  pred = normalize(pred, targets);
  succ = normalize(succ, targets);
  auto j = cfg.find(pred);
  if (j == cfg.end()) {
    BasicBlock empty;
    auto r = cfg.insert({pred, empty});
    j = r.first;
  }
  j->second.succs.push_back(succ);
}

/*
 * Build the CFG from the set of jump targets.
 */
void buildCFG(const ELF *elf, const Instr *Is, size_t size,
              const Targets &targets, CFG &cfg) {
  for (const auto &entry : targets) {
    intptr_t target = entry.first, bb = target;
    TargetKind kind = entry.second;

    size_t i = findInstr(Is, size, target);
    size_t count = 0;
    if (i >= size)
      continue;

    BasicBlock empty;
    (void)cfg.insert({bb, empty});

    if ((kind & TARGET_INDIRECT) != 0)
      addPredecessor(BB_INDIRECT, bb, targets, cfg);

    const Instr *I = Is + i;

    for (++i; i < size; i++) {
      count++;
      InstrInfo info0, *info = &info0;
      getInstrInfo(elf, I, info);
      bool end = false;
      intptr_t target = -1, next = -1;
      switch (info->mnemonic) {
      case MNEMONIC_RET:
        end = true;
        break;
      case MNEMONIC_JMP:
        end = true;
        // Fallthrough:
      case MNEMONIC_CALL:
        if (info->op[0].type == OPTYPE_IMM)
          target = (intptr_t)info->address + (intptr_t)info->size +
                   (intptr_t)info->op[0].imm;
        break;
      case MNEMONIC_JO:
      case MNEMONIC_JNO:
      case MNEMONIC_JB:
      case MNEMONIC_JAE:
      case MNEMONIC_JE:
      case MNEMONIC_JNE:
      case MNEMONIC_JBE:
      case MNEMONIC_JA:
      case MNEMONIC_JS:
      case MNEMONIC_JNS:
      case MNEMONIC_JP:
      case MNEMONIC_JNP:
      case MNEMONIC_JL:
      case MNEMONIC_JGE:
      case MNEMONIC_JLE:
      case MNEMONIC_JG:
      case MNEMONIC_JRCXZ:
      case MNEMONIC_JECXZ:
        end = true;
        next = (intptr_t)info->address + (intptr_t)info->size;
        target = next + (intptr_t)info->op[0].imm;
        break;
      default:
        break;
      }
      if (target > 0x0)
        addPredecessor(bb, target, targets, cfg);
      if (next > 0x0)
        addPredecessor(bb, next, targets, cfg);
      if (end) {
        if (target > 0)
          addSuccessor(bb, target, targets, cfg);
        if (next > 0)
          addSuccessor(bb, next, targets, cfg);
        if (!(target > 0 || next > 0))
          addSuccessor(bb, BB_INDIRECT, targets, cfg);

        auto block = cfg.find(bb);
        assert(block != cfg.end());
        block->second.len = count;
        break;
      }
      const Instr *J = I + 1;
      if (I->address + I->size != J->address) {
        auto block = cfg.find(bb);
        assert(block != cfg.end());
        block->second.len = count;
        break;
      }
      if (targets.find(J->address) != targets.end()) {
        // Fallthrough:
        addPredecessor(bb, J->address, targets, cfg);
        addSuccessor(bb, J->address, targets, cfg);

        auto block = cfg.find(bb);
        assert(block != cfg.end());
        block->second.len = count;
        break;
      }
      I = J;
    }
  }


  int id = 0;
  for (auto &entry : cfg)
    entry.second.id = id++;
}

/*
 * Attempt to optimize away a bad block.
 */
static void optimizePaths(CFG &cfg, BasicBlock *pred_bb, BasicBlock *succ_bb,
    Paths &paths)
{
    auto i = paths.find(succ_bb);
    if (i != paths.end())
    {
        // Multiple paths to succ_bb;
        BasicBlock *unopt_bb = nullptr;
        if (pred_bb != nullptr)
            unopt_bb = pred_bb;
        else if (i->second != nullptr)
            unopt_bb = i->second;

        // Note: (unopt_bb == nullptr) can happen in degenerate cases, e.g.:
        // jne .Lnext; .Lnext: ...
        if (unopt_bb != nullptr)
        {
            unopt_bb->optimized = false;
            optimizeBlock(cfg, *unopt_bb);
        }
        return;
    }
    paths.insert({succ_bb, pred_bb});
    if (succ_bb == nullptr || !succ_bb->optimized)
        return;

    pred_bb = succ_bb;
    for (auto succ: succ_bb->succs)
    {
        auto i = cfg.find(succ);
        succ_bb = (i == cfg.end()? nullptr: &i->second);
        optimizePaths(cfg, pred_bb, succ_bb, paths);
    }
}

void optimizeBlock(CFG &cfg, BasicBlock &bb) {
  if (bb.optimized)
    return;
  Paths paths;
  for (auto succ : bb.succs) {
    auto i = cfg.find(succ);
    BasicBlock *succ_bb = (i == cfg.end() ? nullptr : &i->second);
    optimizePaths(cfg, nullptr, succ_bb, paths);
  }
}
extern int bb_sizes[1000];
/*
 * Verify the optimization is correct (for debugging).
 */
static void verify(CFG &cfg, intptr_t curr, BasicBlock *bb,
                   std::set<BasicBlock *> &seen) {
  for (auto succ : bb->succs) {
    auto i = cfg.find(succ);
    BasicBlock *succ_bb = (i == cfg.end() ? nullptr : &i->second);
    if (succ_bb == nullptr)
      fprintf(stderr, " BB_%d->indirect", bb->id);
    else
      fprintf(stderr, " BB_%d->BB_%d", bb->id, cfg.find(succ)->second.id);
    auto r = seen.insert(succ_bb);
    if (!r.second) {
      putc('\n', stderr);
      error("multiple non-instrumented paths detected");
    }
    if (succ_bb != nullptr && succ_bb->optimized)
      verify(cfg, succ, succ_bb, seen);
  }
}

void verify(CFG &cfg) {
  if (option_Oblock == OPTION_ALWAYS)
    return;
  putc('\n', stderr);
  for (auto &entry : cfg) {
    BasicBlock *bb = &entry.second;
    if (bb->optimized)
      continue;
    fprintf(stderr,
            "\33[32mVERIFY\33[0m BB_%d:", cfg.find(entry.first)->second.id);
    std::set<BasicBlock *> seen;
    verify(cfg, entry.first, bb, seen);
    putc('\n', stderr);
  }
  putc('\n', stderr);
}

size_t straightline_optimized = 0;
size_t split_optimzied = 0;
size_t size_optimized = 0;
/*
 * Calculate all instrumentation points.
 */
void calcInstrumentPoints(const ELF *elf, const Instr *Is, size_t size,
                          Targets &targets, std::map<intptr_t,size_t> &instrument,
                          CFG &cfg) {
  // Step #1: build the CFG:
  buildCFG(elf, Is, size, targets, cfg);

  // Step #2: find all instrumentation-points/bad-blocks
  for (const auto &entry : targets) {
    intptr_t target = entry.first, bb = target;
    TargetKind kind = entry.second;

    size_t i = findInstr(Is, size, target);
    if (i >= size)
      continue;
    const Instr *I = Is + i;

    uint8_t target_size = I->size;
    for (++i; option_Oselect != OPTION_NEVER && i < size &&
              target_size < /*sizeof(jmpq)=*/5;
         i++) {
      InstrInfo info0, *info = &info0;
      getInstrInfo(elf, I, info);
      bool end = false;
      switch (info->mnemonic) {
      case MNEMONIC_RET:
      case MNEMONIC_CALL:
      case MNEMONIC_JMP:
      case MNEMONIC_JO:
      case MNEMONIC_JNO:
      case MNEMONIC_JB:
      case MNEMONIC_JAE:
      case MNEMONIC_JE:
      case MNEMONIC_JNE:
      case MNEMONIC_JBE:
      case MNEMONIC_JA:
      case MNEMONIC_JS:
      case MNEMONIC_JNS:
      case MNEMONIC_JP:
      case MNEMONIC_JNP:
      case MNEMONIC_JL:
      case MNEMONIC_JGE:
      case MNEMONIC_JLE:
      case MNEMONIC_JG:
        end = true;
        break;
      case MNEMONIC_INT:
      case MNEMONIC_INT1:
      case MNEMONIC_INT3:
      case MNEMONIC_INTO:
      case MNEMONIC_UD0:
      case MNEMONIC_UD1:
      case MNEMONIC_UD2:
      case MNEMONIC_HLT:
        end = true; // Treat as end-of-BB
        break;

      default:
        break;
      }
      if (end)
        break;
      const Instr *J = I + 1;
      if (I->address + I->size != J->address)
        break;
      if (targets.find(J->address) != targets.end())
        break;
      if (J->size > target_size) {
        target = J->address;
        target_size = J->size;
      }
      I = J;
    }
    auto j = cfg.find(bb);
    assert(j != cfg.end());
    j->second.instrument = target;

    // j->second.optimized = ((j->second.len < option_Obblen);

    // bool should_optimize = true;
    // should_optimize = j->second.len < option_Obblen;
    // should_optimize = should_optimize && ((kind & TARGET_DIRECT) == 0);
    // should_optimize = should_optimize && ((kind & TARGET_DIRECT) == 0);
    // should_optimize = should_optimize && (j->second.preds.size() == 1);
    // fprintf(stderr, "opt %d\n", should_optimize);

    // j->second.optimized = should_optimize;
    // j->second.bad = should_optimize;

    // j->second.bad = j->second.len <= 1;
    // j->second.optimized && = (kind & TARGET_DIRECT) == 0;
    // j->second.optimized = (j->second.preds.size() == 1);

    // NOTE: Without this, it has VERY high overheads (on normal Linux) due to
    // page faults
    //
    // j->second.bad = (target_size < /*sizeof(jmpq)=*/5);
    //
    // INCOGNITOS: Mark as bad if bb len is too short
    if (j->second.len <= option_Obblen) {
	    j->second.optimized = true;
	    j->second.len = 0;
	    size_optimized++;
    }

		#define MAX_BB_SIZE  50

#define COMBINE 1
#if COMBINE
    // Combine straight-line blocks
    else if (j->second.succs.size() == 1 && j->second.preds.size() == 1) {
	    auto succ = j->second.succs.front();
	    auto pred = j->second.preds.front();

	    if (succ != -1 && succ != j->first) {
		    // printf("succ: %lx\n", succ);
		    auto next = cfg.find(succ);
		    if (next->second.len + j->second.len < MAX_BB_SIZE) {
			    next->second.len += j->second.len;
			    j->second.optimized = true;
			    j->second.len = 0;
			    // printf("new size: %zu\n", next->second.len);
			    // printf("BB%d new size: %zu\n", next->second.id,
			    // next->second.len);
			    straightline_optimized++;
		    }
	    } else if (pred != -1 && succ != j->first) {
		    // printf("pred: %lx\n", pred);
		    auto next = cfg.find(pred);
		    if (next->second.len + j->second.len < MAX_BB_SIZE) {
		    next->second.len += j->second.len;
		    j->second.len = 0;
		    j->second.optimized = true;
		    // printf("new size: %zu\n", next->second.len);
		    //
		    // printf("BB%d new size: %zu\t", next->second.id,
		    // next->second.len);
		    straightline_optimized++;
				}
	    }
    }
#endif

#define SPLIT 1
#if SPLIT
    // Distributing ticks to sucessors
    else if (j->second.preds.size() > 1) {
	    // auto succ = j->second.succs.front();
	    bool skip = false;
	    for (auto p : j->second.preds) {
		    auto next = cfg.find(p);

		    if (next->second.len + j->second.len > MAX_BB_SIZE) {
			    skip = true;
		    }
		    if (p == -1) {
			    // printf("BB%d: Skipping indirect\n", j->second.id);
			    skip = true;
		    }
		    if (p == j->first) {
			    // printf("BB%d: Skipping self jumping\n",
			    // j->second.id);
			    skip = true;
		    }
		    if (skip == true)
			    break;
	    }
	    if (!skip) {
		    for (auto p : j->second.preds) {
			    auto next = cfg.find(p);
			    next->second.len += j->second.len;
			    j->second.optimized = true;
			    // printf("BB%d new size: %zu\t", next->second.id,
			    // next->second.len);
		    }
		    j->second.len = 0;
		    // printf("\n");
		    split_optimzied++;
	    }

	    // if (succ != -1) {
	    //  // printf("succ: %lx\n", succ);
	    //  auto next = cfg.find(succ);
	    //  next->second.len += j->second.len;
	    //  j->second.optimized = true;
	    // } else if (pred != -1) {
	    //  // printf("pred: %lx\n", pred);
	    //  auto next = cfg.find(pred);
	    //  next->second.len += j->second.len;
	    //  j->second.optimized = true;
	    //  // printf("new size: %zu\n", next->second.len);
	    // }
    }
#endif
    // if (j->second.succs.size() == 1 && j->second.preds.size() >= 1) {
    //
    // }
  }
  printf("size_optimized: %zu\n", size_optimized);
  printf("straightline_optimized: %zu\n", straightline_optimized);
  printf("split_optimized: %zu\n", split_optimzied);

  // Step #3: Optimize away bad blocks:
  // if (option_Oblock == OPTION_DEFAULT)
  //   for (auto &entry : cfg)
  //     optimizeBlock(cfg, entry.second);

  // Step #4: Collect final instrumentation points.
  for (auto &entry : cfg) {
    if (!entry.second.optimized)
      instrument.insert({entry.second.instrument, entry.second.len});
  }
  fprintf(stderr, "Total Instrumented blocks: %zu\n", instrument.size());
}
