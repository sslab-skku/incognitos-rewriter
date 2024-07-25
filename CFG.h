#ifndef _CFG_H
#define _CFG_H

/*
 * CFG
 */
#include <cstdint>
#include <map>
#include <set>
#include <vector>

#include "e9tool.h"

using namespace e9tool;

struct BasicBlock {
  std::vector<intptr_t> preds; // Predecessor BBs
  std::vector<intptr_t> succs; // Successor BBs
  intptr_t instrument = -1;    // Instrumentation point
  size_t len;
  int id = -1;                 // ID
  bool optimized = false;      // Optimize block?
  bool bad = false;            // Bad block?
};

typedef std::map<intptr_t, BasicBlock> CFG;
#define BB_INDIRECT (-1)

/*
 * Paths
 */
typedef std::map<BasicBlock *, BasicBlock *> Paths;

void buildCFG(const ELF *elf, const Instr *Is, size_t size,
              const Targets &targets, CFG &cfg);
void optimizeBlock(CFG &cfg, BasicBlock &bb);
void verify(CFG &cfg);
void calcInstrumentPoints(const ELF *elf, const Instr *Is, size_t size,
                                 Targets &targets,
                                 std::set<intptr_t> &instrument, CFG &cfg) ;
#endif /* _CFG_H */
