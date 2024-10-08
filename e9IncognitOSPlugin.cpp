/*
 * Copyright (C) 2022 National University of Singapore
 * Copyright (C) 2024 Kha Dinh
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without evenr the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <cassert>

#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#include <getopt.h>

#include "CFG.h"
#include "e9codegen.h"
#include "e9elf.h"
#include "e9plugin.h"
#include "e9tool.h"

#define AREA_BASE 0x2A0000
#define AREA_SIZE ((size_t)1 << 16)

/*
 * Options.
 */
enum Option { OPTION_NEVER, OPTION_DEFAULT, OPTION_ALWAYS };
// Option option_debug = OPTION_ALWAYS;
Option option_debug = OPTION_DEFAULT;
Option option_Oselect = OPTION_DEFAULT;
// Option option_Oblock = OPTION_DEFAULT;
Option option_Oblock = OPTION_ALWAYS;
// Option option_Oblock = OPTION_NEVER;
CallABI option_abi = CallABI::ABI_CLEAN;

int option_inst_level = 0;
size_t option_Obblen = 0;

unsigned long option_call_addr = NULL;

static Option parseOption(const char *str)
{
	if (strcmp(str, "never") == 0)
		return OPTION_NEVER;
	if (strcmp(str, "default") == 0)
		return OPTION_DEFAULT;
	if (strcmp(str, "always") == 0)
		return OPTION_ALWAYS;
	error(
	    "bad option value \"%s\"; expected one of {\"never\", \"default\", "
	    "\"always\"}",
	    str);
}

static CallABI parseABI(const char *str)
{
	if (strcmp(str, "naked") == 0)
		return CallABI::ABI_NAKED;
	return CallABI::ABI_CLEAN;
}

struct PluginContext {
	const Call *call;
	CFG cfg;
} PluginContext;

/*
 * To compile:
 *      $ g++ -std=c++11 -fPIC -shared -o e9afl.so -O2 e9afl.cpp \
 *          -I .
 */

/*
 * All instrumentation points.
 */
// static std::set<intptr_t> instrument;

static std::map<intptr_t, size_t> instrument;

/*
 * Options.
 */
enum {
	OPTION_OBLOCK,
	OPTION_OSELECT,
	OPTION_DEBUG,
	OPTION_PATH,
	OPTION_ABI,
	OPTION_OBBLEN,
	OPTION_CALL_ADDR,
	OPTION_INST_LEVEL,
};

/*
 * Initialization.
 */
extern void *e9_plugin_init(const Context *cxt)
{
	static const struct option long_options[] = {
	    {"Oblock", required_argument, nullptr, OPTION_OBLOCK},
	    {"Oselect", required_argument, nullptr, OPTION_OSELECT},
	    {"debug", no_argument, nullptr, OPTION_DEBUG},
	    {"path", required_argument, nullptr, OPTION_PATH},
	    {"abi", required_argument, nullptr, OPTION_ABI},
	    {"Obblen", required_argument, nullptr, OPTION_OBBLEN},
	    {"call-addr", required_argument, nullptr, OPTION_CALL_ADDR},
	    {"inst-level", required_argument, nullptr, OPTION_INST_LEVEL},
	    {nullptr, no_argument, nullptr, 0}};

	std::string option_path(".");
	optind = 1;
	char *const *argv = cxt->argv->data();
	int argc = (int)cxt->argv->size();
	while (true) {
		int idx;
		int opt =
		    getopt_long_only(argc, argv, "Po:v", long_options, &idx);
		if (opt < 0)
			break;
		switch (opt) {
		case OPTION_OBLOCK:
			option_Oblock = parseOption(optarg);
			break;
		case OPTION_OSELECT:
			option_Oselect = parseOption(optarg);
			break;
		case OPTION_OBBLEN:
			fprintf(stderr, "%s, %d\n", optarg, atoi(optarg));
			option_Obblen = atoi(optarg);
			break;
		case OPTION_INST_LEVEL:
			fprintf(stderr, "%s, %d\n", optarg, atoi(optarg));
			option_inst_level = atoi(optarg);
			break;
		case OPTION_DEBUG:
			option_debug = OPTION_ALWAYS;
			break;
		case OPTION_PATH:
			option_path = optarg;
			break;
		case OPTION_ABI:
			option_abi = parseABI(optarg);
			break;
		case OPTION_CALL_ADDR:
			fprintf(stderr, "%s, 0x%lx\n", optarg,
				strtol(optarg, NULL, 0));
			option_call_addr = strtol(optarg, NULL, 0);
			break;

		default:
			error("invalid command-line options for %s", argv[0]);
		}
	}
	if (option_Oblock == OPTION_ALWAYS)
		warning("always removing AFL instrumentation for bad blocks; "
			"coverage "
			"may be incomplete");

	const char *filename = getELFFilename(cxt->elf);

	std::stringstream code;
	if (option_call_addr == NULL) {
		error("call address is not specified\n");
	}

	//
	bool clean = true;
	bool state = false;
	bool conditional = false;
	// const int *rsave =
	//     getCallerSaveRegs(true, clean, state, conditional, 0);

	Register rscratch = (clean || state ? REGISTER_RAX : REGISTER_INVALID);
	int32_t offset = 0x4000;
	int num_rsave = 0;

	// lea -0x4000(%rsp),%rsp
	code << 0x48 << ',' << 0x8d << ',' << 0xa4 << ',' << 0x24 << ',' << 0x00
	     << ',' << 0xc0 << ',' << 0xff << ',' << 0xff << ',';

	// push rax
	// push rdi
	// 0:  48 b8 c0 cb 1c 10 00    movabs rax,{call_addr}
	// mov rdi,{basic block size}
	// call rax
	// pop rdi
	// pop rax
	//
	code << 0x50 << ',';
	code << 0x57 << ',';
	code << 0x48 << ',' << 0xc7 << ',' << 0xc7 << ",\"$bb_size\",";
	code << 0x48 << ',' << 0xb8 << ",{\"int64\":" << option_call_addr
	     << "},";

	code << 0xff << ',' << 0xd0 << ',';
	code << 0x5f << ',';
	code << 0x58 << ',';

	// lea 0x4000(%rsp),%rsp
	code << 0x48 << ',' << 0x8d << ',' << 0xa4 << ',' << 0x24 << ',' << 0x00
	     << ',' << 0x40 << ',' << 0x00 << ',' << 0x00;
	//
	// bool preserve_rax = (conditional || !clean);
	// int rmin = (conditional ? 1 : 0);
	sendTrampolineMessage(cxt->out, "$afl", code.str().c_str());
	// #endif
	// std::string path(option_path);
	// path += "/trampoline";
	// std::vector<ArgumentKind> sig;
	// const Call &call =
	//     makeCall(cxt->elf, path.c_str(), "trampoline", option_abi,
	// 	     CallJump::JUMP_NONE, PatchPos::POS_REPLACE, sig);
	//
	// sendCallTrampolineMessage(cxt->out, "$afl", call);
	// PluginContext.call = &call;

	return nullptr;
}
#define MAX_BB_SIZE 200

int bb_sizes[MAX_BB_SIZE] = {0};

/*
 * Events.
 */
extern void e9_plugin_event(const Context *cxt, Event event)
{
	switch (event) {
	case EVENT_DISASSEMBLY_COMPLETE: {
		Targets targets;
		e9tool::buildTargets(cxt->elf, cxt->Is->data(), cxt->Is->size(),
				     targets);
		calcInstrumentPoints(cxt->elf, cxt->Is->data(), cxt->Is->size(),
				     targets, instrument, PluginContext.cfg);
		break;
	}

	case EVENT_PATCHING_COMPLETE: {
		// Setp #5: Print debugging information (if necessary)
		size_t num_opt = 0;
		CFG &cfg = PluginContext.cfg;
		size_t size = cfg.size();

		// Analysis over CFG
		for (size_t i = 0; i < size; i++) {
			InstrInfo I0, *I = &I0;
			e9tool::getInstrInfo(cxt->elf, cxt->Is->data() + i, I);
			auto j = cfg.find(I->address);
			if (j != cfg.end()) {
				if (j->second.len < MAX_BB_SIZE)
					bb_sizes[j->second.len]++;

				if (j->second.optimized)
					num_opt++;
			}
		}
		for (size_t i = 0; (option_debug == OPTION_ALWAYS) && i < size;
		     i++) {
			InstrInfo I0, *I = &I0;
			e9tool::getInstrInfo(cxt->elf, cxt->Is->data() + i, I);

			auto j = cfg.find(I->address);
			if (j != cfg.end()) {

				fprintf(stderr, "\n# \33[32mBB_%d\33[0m%s%s\n",
					cfg[I->address].id,
					(j->second.bad ? " [\33[31mBAD\33[0m]"
						       : ""),
					(j->second.bad && !j->second.optimized
					     ? " [\33[31mUNOPTIMIZED\33[0m]"
					     : ""));
				fprintf(stderr, "# size = %zu\n",
					j->second.len);
				fprintf(stderr, "# preds = ");
				int count = 0;
				for (auto pred : j->second.preds) {
					if (count++ != 0)
						putc(',', stderr);
					if (pred == BB_INDIRECT) {
						fprintf(stderr, "indirect");
						continue;
					}
					auto l = cfg.find(pred);
					if (l != cfg.end())
						fprintf(stderr, "BB_%u",
							l->second.id);
					else
						fprintf(stderr, "%p",
							(void *)pred);
				}
				fprintf(stderr, "\n# succs = ");
				count = 0;
				for (auto succ : j->second.succs) {
					if (count++ != 0)
						putc(',', stderr);
					if (succ == BB_INDIRECT) {
						fprintf(stderr, "indirect");
						continue;
					}
					auto l = cfg.find(succ);
					if (l != cfg.end())
						fprintf(stderr, "BB_%u",
							l->second.id);
					else
						fprintf(stderr, "%p",
							(void *)succ);
				}
				putc('\n', stderr);
			}
			if (instrument.find(I->address) != instrument.end())
				fprintf(stderr, "%lx: \33[33m%s\33[0m\n",
					I->address, I->string.instr);
			else
				fprintf(stderr, "%lx: %s\n", I->address,
					I->string.instr);
		}

		fprintf(stderr, "Optimized blocks: %zu\n", num_opt);
		int sum = 0;
		int count = 0;
		for (int i = 0; i < MAX_BB_SIZE; i++) {
			sum += i * bb_sizes[i];
			count += bb_sizes[i];
			if (bb_sizes[i] != 0)
				fprintf(stderr, "size[%d]: %d\t", i,
					bb_sizes[i]);
		}
		fprintf(stderr, "\nAverage size: %d\n", sum / count);
		// if (option_debug == OPTION_ALWAYS)
		//   verify(cfg);
	}
	default:
		break;
	}
}

/*
 * Matching.  Return `true' iff we should instrument this instruction.
 */
extern intptr_t e9_plugin_match(const Context *cxt)
{
#define JUMP_INSTR 0

#if JMP_INSTR
	switch (cxt->I->mnemonic) {
	case MNEMONIC_RET:
		return 1;
	case MNEMONIC_JB:
	case MNEMONIC_JBE:
	case MNEMONIC_JCXZ:
	case MNEMONIC_JECXZ:
	case MNEMONIC_JKNZD:
	case MNEMONIC_JKZD:
	case MNEMONIC_JL:
	case MNEMONIC_JLE:
	case MNEMONIC_JMP:
	case MNEMONIC_JNB:
	case MNEMONIC_JNBE:
	case MNEMONIC_JNL:
	case MNEMONIC_JNLE:
	case MNEMONIC_JNO:
	case MNEMONIC_JNP:
	case MNEMONIC_JNS:
	case MNEMONIC_JNZ:
	case MNEMONIC_JO:
	case MNEMONIC_JP:
	case MNEMONIC_JRCXZ:
	case MNEMONIC_JS:
	case MNEMONIC_JZ:
		return 2;
	case MNEMONIC_CALL:
		return 3;
	default:
		return 0;
	}
#else
	auto I = instrument.find(cxt->I->address);

	if (I != instrument.end() && I->second < INT32_MAX)
		return true;
	return false;
	// return (instrument.find(cxt->I->address) != instrument.end());
#endif
}

/*
 * Patch template.
 */
extern void e9_plugin_code(const Context *cxt)
{
	fputs("\"$afl\",", cxt->out);
}

/*
 * Patching.
 */
extern void e9_plugin_patch(const Context *cxt)
{
#if !JMP_INSTR
	auto I = instrument.find(cxt->I->address);
	if (I != instrument.end() && I->second < INT32_MAX)
		fprintf(cxt->out, "\"$bb_size\":{\"int32\":\"%ld\"},",
			I->second);

		// printf("%lu\t", I->second);

#endif

	std::vector<Argument> args;
}
