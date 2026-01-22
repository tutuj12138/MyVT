#include "vt.h"
#include <ntddk.h>
#include "check_support.h"
#include "log.h"

#pragma warning(disable: 4996)

vt_struct g_vt = { 0 };

bool init_vt()
{
	memset(&g_vt, 0, sizeof(g_vt));
	g_vt.vcpu_count = KeQueryActiveProcessorCount(nullptr);
	g_vt.vcpus = reinterpret_cast<vcpu*>(ExAllocatePoolWithTag(NonPagedPoolNx, sizeof(vcpu) * g_vt.vcpu_count, ALLOCATE_TAG));

	if(g_vt.vcpus == nullptr)
	{
		log_error("Failed to allocate memory for vcpus\n");
		return false;
	}
	memset(g_vt.vcpus, 0, sizeof(vcpu) * g_vt.vcpu_count);
	log_debug("Initialized VT structure with %lu vcpus\n", g_vt.vcpu_count);

	// ept hook initialization
	g_vt.ept_hook_count = 0;
	g_vt.ept_hooks = reinterpret_cast<ept_hook_context*>(
		ExAllocatePoolWithTag(NonPagedPoolNx, sizeof(ept_hook_context) * MAX_HOOK_NUM, ALLOCATE_TAG));
	if (g_vt.ept_hooks == nullptr)
    {
        log_error("Failed to allocate memory for ept hooks\n");
        return false;
    }
	memset(g_vt.ept_hooks, 0, sizeof(ept_hook_context) * MAX_HOOK_NUM);
	log_debug("Initialized EPT hook context with max %llu hooks\n", MAX_HOOK_NUM);

	// other initialization
	// code here...
	{
		g_vt.system_eprocess = reinterpret_cast<uint64_t>(PsInitialSystemProcess);
		auto kprocess_directory_table_base_offset = 0x28;
		g_vt.system_cr3 = *reinterpret_cast<cr3*>(g_vt.system_eprocess +
			kprocess_directory_table_base_offset);
	}

	//prepare_host_page_tables();
	log_debug("Prepared host page tables for VT\n");
	return true;
}

bool vm_start(bool(*callback)(vcpu*))
{
	if(init_vt() == false) 
	{
		log_error("Failed to initialize VT struct\n");
		return false;
	}
	
	NT_ASSERT(KeGetCurrentIrql() <= APC_LEVEL); // VMX can only be started at IRQL <= APC_LEVEL
	for (size_t i = 0; i < g_vt.vcpu_count; i++)
	{
		// set affinity to processor i
		auto const orig_affinity = KeSetSystemAffinityThreadEx(1ull << i);
		// start vmx on this processor
		bool support_vmx = support_vmx_by_cpuid() && support_vmx_by_msr() && support_vmx_by_cr4();
		if (!support_vmx)
		{
			log_error("Processor %d does not support VMX\n", KeGetCurrentProcessorNumberEx(nullptr));
			KeRevertToUserAffinityThreadEx(orig_affinity);
			return false;
		}
		else
		{
			log_debug("Processor %d (%lu) supports VMX\n", KeGetCurrentProcessorNumberEx(nullptr), KeGetCurrentProcessorNumberEx(nullptr));
			if (callback(&g_vt.vcpus[i]) == false)
			{
				log_error("Processor %llu failed to start VMX\n", i);
				KeRevertToUserAffinityThreadEx(orig_affinity);
				return false;
			}
			else
			{
				log_debug("Processor %d started VMX successfully\n", KeGetCurrentProcessorNumberEx(nullptr));
			}
		}
		KeRevertToUserAffinityThreadEx(orig_affinity);
	}

	log_debug("All %d processors support VMX\n", g_vt.vcpu_count);
	return true;
}
	
void vm_stop(bool(*callback)(vcpu*))
{
	NT_ASSERT(KeGetCurrentIrql() <= APC_LEVEL); // VMX can only be started at IRQL <= APC_LEVEL
	for (size_t i = 0; i < g_vt.vcpu_count; i++)
	{
		auto const orig_affinity = KeSetSystemAffinityThreadEx(1ull << i);
		callback(&g_vt.vcpus[i]);
		log_debug("Processor %d stopped VMX successfully\n", KeGetCurrentProcessorNumberEx(nullptr));
		KeRevertToUserAffinityThreadEx(orig_affinity);
	}

	ExFreePoolWithTag(g_vt.vcpus, ALLOCATE_TAG);
	ExFreePoolWithTag(g_vt.ept_hooks, ALLOCATE_TAG);
}
