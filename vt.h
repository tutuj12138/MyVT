#pragma once
#include <ia32.h>

#include "page_tables.h"
#include "vcpu.h"

// ept hook max num
inline const uint64_t MAX_HOOK_NUM = 0x100;

struct vt_struct
{
	host_page_tables host_page_tables;
	unsigned long vcpu_count;
	vcpu* vcpus;
	// ept hook
	ept_hook_context* ept_hooks;
	uint64_t ept_hook_count;
	uint64_t system_eprocess;
	cr3 system_cr3;
};

extern vt_struct g_vt;

#define ALLOCATE_TAG 'mVT'

bool vm_start(bool(*callback)(vcpu*));

void vm_stop(bool(*callback)(vcpu*));
