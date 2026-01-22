#include "check_support.h"
#include <ntddk.h>
#include <intrin.h>

#include <ia32.hpp>

bool support_vmx_by_cpuid()
{
	cpuid_eax_01 result = {0};
	__cpuidex(reinterpret_cast<int*>(&result), CPUID_VERSION_INFORMATION, 0); // Call CPUID with function 1
	return result.cpuid_feature_information_ecx.virtual_machine_extensions == 1;// VMX is bit 5 of ECX for CPUID function 1
}

bool support_vmx_by_msr()
{
	ia32_feature_control_register control;
	control.flags = __readmsr(IA32_FEATURE_CONTROL); // Read the IA32_FEATURE_CONTROL MSR
	return (control.enable_vmx_outside_smx == 1 && control.lock_bit == 1); 	
}

bool support_vmx_by_cr4()
{
	cr4 cr4_;
	cr4_.flags = __readcr4();
	return cr4_.vmx_enable != 1;
}

bool support_ept()
{
	ia32_vmx_ept_vpid_cap_register ept_vpid_cap;
	ept_vpid_cap.flags = __readmsr(IA32_VMX_EPT_VPID_CAP);	
	return IA32_VMX_EPT_VPID_CAP_EXECUTE_ONLY_PAGES(ept_vpid_cap.flags) &&
		IA32_VMX_EPT_VPID_CAP_PAGE_WALK_LENGTH_4(ept_vpid_cap.flags);
}
