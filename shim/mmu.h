#pragma once
#include <stdint.h>

#define FB_PHYS	0x90001000UL	/* SLA ABL MDP SSPP source (splash_region + 0x1000) */

struct mmu_info {
	uint64_t img_lo, img_hi, ttbr;
	uint64_t sctlr_before, sctlr_after;
	int n_l3;
};

int mmu_enable(struct mmu_info *info);
uint64_t mmu_probe(uintptr_t va);
