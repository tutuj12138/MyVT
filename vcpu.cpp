#include "vcpu.h"
#include "vm_launch.h"
#include "vt.h"
#include "vm_exit.h"
#include "Arch.h"
#include "utils.h"
#include "log.h"
#include "ept.h"

#include <ntddk.h>
#include <intrin.h>
#include "vmcall.h"
#include "vm_utils.h"
#include "check_support.h"

#pragma warning(disable: 4996)

#pragma  intrinsic(_disable)
#pragma  intrinsic(_enable)

bool load_vmcs_point(vmcs& vmcs_region)
{
	ia32_vmx_basic_register vmx_basic;
	vmx_basic.flags = __readmsr(IA32_VMX_BASIC);

	vmcs_region.revision_id = static_cast<uint32_t>(vmx_basic.vmcs_revision_id);
	vmcs_region.shadow_vmcs_indicator = 0;

	auto vmcs_phys = MmGetPhysicalAddress(&vmcs_region).QuadPart;
	NT_ASSERT(vmcs_phys % 0x1000 == 0);

	// initialize vmcs
	auto error_code = __vmx_vmclear(reinterpret_cast<unsigned __int64*>(&vmcs_phys));
	if (error_code != 0)
	{
		log_error("vmclear failed : %d\r\n", error_code);
		return false;
	};

	// active vmcs
	error_code = __vmx_vmptrld(reinterpret_cast<unsigned __int64*>(&vmcs_phys));
	if (error_code != 0)
	{
		log_error("vmptrld failed : %d\r\n", error_code);
		return false;
	}

	return true;
}

bool vmx_on(vcpu* cpu)
{
	cpu->info.processor_number = KeGetCurrentProcessorNumberEx(NULL);
	cpu->info.is_vmon = false;
	//_disable();
	auto cr0 = __readcr0();
	auto cr4 = __readcr4();

	auto vmx_cr0_fixed0 = __readmsr(IA32_VMX_CR0_FIXED0);
	auto vmx_cr0_fixed1 = __readmsr(IA32_VMX_CR0_FIXED1);
	auto vmx_cr4_fixed0 = __readmsr(IA32_VMX_CR4_FIXED0);
	auto vmx_cr4_fixed1 = __readmsr(IA32_VMX_CR4_FIXED1);

	cr0 |= vmx_cr0_fixed0;
	cr0 &= vmx_cr0_fixed1;
	cr4 |= vmx_cr4_fixed0;
	cr4 &= vmx_cr4_fixed1;

	__writecr0(cr0);
	__writecr4(cr4);
	//_enable();

	auto phys_addr = MmGetPhysicalAddress(&cpu->vmxon);
	if (phys_addr.QuadPart % 0x1000 != 0) 
	{
		log_error("VMXON region not 4KB aligned\n");
		return false;
	}
	ia32_vmx_basic_register vmx_base;
	vmx_base.flags = __readmsr(IA32_VMX_BASIC);

	cpu->vmxon.revision_id = static_cast<uint32_t>(vmx_base.vmcs_revision_id);
	cpu->vmxon.must_be_zero = 0;

	__try 
	{
		auto status = __vmx_on(reinterpret_cast<unsigned __int64*>(&phys_addr.QuadPart));
		if (status != 0) 
		{
			return false;
		}
		cpu->info.is_vmon = true;
		return true;
	}
	__except (EXCEPTION_EXECUTE_HANDLER) 
	{
		return false;
	}
}

bool vmx_off(vcpu* cpu)
{
	if (cpu->info.is_virtualized == false)
	{
		__vmx_off();
	}

	cr4 _cr4;
	_cr4.flags= __readcr4();
	// 只清除VMXE位（第13位），保留其他位不变
	_cr4.vmx_enable = 0;

	// 确保满足CR4固定位要求
	auto cr4_fixed0 = __readmsr(IA32_VMX_CR4_FIXED0);

	// CR4必须满足: (CR4 & fixed1) == fixed0
	_cr4.flags &= ~cr4_fixed0;

	__writecr4(_cr4.flags);
	cpu->info.is_vmon = false;

	return true;
}

bool init_vmcs_guest_state_fields()
{
	// gdtr idtr
	segment_descriptor_register_64 gdtr, idtr = { 0 };
	__sidt(&idtr);
	_sgdt(&gdtr);

	// cr0 cr3 cr4
	vmx_vmwrite(VMCS_GUEST_CR0, __readcr0());
	vmx_vmwrite(VMCS_GUEST_CR3, __readcr3());
	vmx_vmwrite(VMCS_GUEST_CR4, __readcr4());

	// dr7
	vmx_vmwrite(VMCS_GUEST_DR7, __readdr(7));

	// rsp rip rflags
	// 在vm_launch 中设置
	vmx_vmwrite(VMCS_GUEST_RSP, 0);
	vmx_vmwrite(VMCS_GUEST_RIP, 0);
	vmx_vmwrite(VMCS_GUEST_RFLAGS, __readeflags());

	// cs ss ds es fs gs ldtr tr
	// selectors
	vmx_vmwrite(VMCS_GUEST_CS_SELECTOR, asm_read_cs().flags);
	vmx_vmwrite(VMCS_GUEST_SS_SELECTOR, asm_read_ss().flags);
	vmx_vmwrite(VMCS_GUEST_DS_SELECTOR, asm_read_ds().flags);
	vmx_vmwrite(VMCS_GUEST_ES_SELECTOR, asm_read_es().flags);
	vmx_vmwrite(VMCS_GUEST_FS_SELECTOR, asm_read_fs().flags);
	vmx_vmwrite(VMCS_GUEST_GS_SELECTOR, asm_read_gs().flags);
	vmx_vmwrite(VMCS_GUEST_LDTR_SELECTOR, asm_read_ldtr().flags);
	vmx_vmwrite(VMCS_GUEST_TR_SELECTOR, asm_read_tr().flags);
	// limits
	vmx_vmwrite(VMCS_GUEST_CS_LIMIT, __segmentlimit(asm_read_cs().flags));
	vmx_vmwrite(VMCS_GUEST_SS_LIMIT, __segmentlimit(asm_read_ss().flags));
	vmx_vmwrite(VMCS_GUEST_DS_LIMIT, __segmentlimit(asm_read_ds().flags));
	vmx_vmwrite(VMCS_GUEST_ES_LIMIT, __segmentlimit(asm_read_es().flags));
	vmx_vmwrite(VMCS_GUEST_FS_LIMIT, __segmentlimit(asm_read_fs().flags));
	vmx_vmwrite(VMCS_GUEST_GS_LIMIT, __segmentlimit(asm_read_gs().flags));
	vmx_vmwrite(VMCS_GUEST_LDTR_LIMIT, __segmentlimit(asm_read_ldtr().flags));
	vmx_vmwrite(VMCS_GUEST_TR_LIMIT, __segmentlimit(asm_read_tr().flags));
	// bases  
	vmx_vmwrite(VMCS_GUEST_CS_BASE, segment_base(gdtr, asm_read_cs().flags));
	vmx_vmwrite(VMCS_GUEST_SS_BASE, segment_base(gdtr, asm_read_ss().flags));
	vmx_vmwrite(VMCS_GUEST_DS_BASE, segment_base(gdtr, asm_read_ds().flags));
	vmx_vmwrite(VMCS_GUEST_ES_BASE, segment_base(gdtr, asm_read_es().flags));
	vmx_vmwrite(VMCS_GUEST_FS_BASE, __readmsr(IA32_FS_BASE));
	vmx_vmwrite(VMCS_GUEST_GS_BASE, __readmsr(IA32_GS_BASE));
	vmx_vmwrite(VMCS_GUEST_LDTR_BASE, segment_base(gdtr, asm_read_ldtr().flags));
	vmx_vmwrite(VMCS_GUEST_TR_BASE, segment_base(gdtr, asm_read_tr().flags));
	// access rights
	vmx_vmwrite(VMCS_GUEST_CS_ACCESS_RIGHTS, segment_access(gdtr, asm_read_cs().flags).flags);
	vmx_vmwrite(VMCS_GUEST_SS_ACCESS_RIGHTS, segment_access(gdtr, asm_read_ss().flags).flags);
	vmx_vmwrite(VMCS_GUEST_DS_ACCESS_RIGHTS, segment_access(gdtr, asm_read_ds().flags).flags);
	vmx_vmwrite(VMCS_GUEST_ES_ACCESS_RIGHTS, segment_access(gdtr, asm_read_es().flags).flags);
	vmx_vmwrite(VMCS_GUEST_FS_ACCESS_RIGHTS, segment_access(gdtr, asm_read_fs().flags).flags);
	vmx_vmwrite(VMCS_GUEST_GS_ACCESS_RIGHTS, segment_access(gdtr, asm_read_gs().flags).flags);
	vmx_vmwrite(VMCS_GUEST_LDTR_ACCESS_RIGHTS, segment_access(gdtr, asm_read_ldtr().flags).flags);
	vmx_vmwrite(VMCS_GUEST_TR_ACCESS_RIGHTS, segment_access(gdtr, asm_read_tr().flags).flags);
	
	// gdtr idtr
	// limits
	vmx_vmwrite(VMCS_GUEST_GDTR_LIMIT, gdtr.limit);
	vmx_vmwrite(VMCS_GUEST_IDTR_LIMIT, idtr.limit);
	// bases
	vmx_vmwrite(VMCS_GUEST_GDTR_BASE, gdtr.base_address);
	vmx_vmwrite(VMCS_GUEST_IDTR_BASE, idtr.base_address);

	// msrs
	vmx_vmwrite(VMCS_GUEST_SYSENTER_CS, __readmsr(IA32_SYSENTER_CS));
	vmx_vmwrite(VMCS_GUEST_SYSENTER_ESP, __readmsr(IA32_SYSENTER_ESP));
	vmx_vmwrite(VMCS_GUEST_SYSENTER_EIP, __readmsr(IA32_SYSENTER_EIP));
	vmx_vmwrite(VMCS_GUEST_DEBUGCTL, __readmsr(IA32_DEBUGCTL));
	//vmx_vmwrite(VMCS_GUEST_PERF_GLOBAL_CTRL, __readmsr(IA32_PERF_GLOBAL_CTRL));
	//vmx_log_error_info;
	vmx_vmwrite(VMCS_GUEST_PAT, __readmsr(IA32_PAT));
	vmx_vmwrite(VMCS_GUEST_EFER, __readmsr(IA32_EFER));
	//vmx_vmwrite(VMCS_GUEST_BNDCFGS, __readmsr(IA32_BNDCFGS));
	//vmx_log_error_info;

	vmx_vmwrite(VMCS_GUEST_ACTIVITY_STATE, vmx_active);
	vmx_vmwrite(VMCS_GUEST_INTERRUPTIBILITY_STATE, 0);
	vmx_vmwrite(VMCS_GUEST_PENDING_DEBUG_EXCEPTIONS, 0);
	vmx_vmwrite(VMCS_GUEST_VMCS_LINK_POINTER, MAXULONG64);
	//vmx_vmwrite(VMCS_GUEST_VMX_PREEMPTION_TIMER_VALUE, MAXULONG64);
	//vmx_log_error_info

	log_debug("set vmcs guest fields success\r\n");
	return true;
}

bool init_vmcs_host_state_fields(const vcpu* vcpu)
{
	segment_descriptor_register_64 gdtr, idtr = { 0 };
	_sgdt(&gdtr);
	__sidt(&idtr);

	// cr0 cr3 cr4
	vmx_vmwrite(VMCS_HOST_CR0, __readcr0());

	/*cr3 host_cr3;
	host_cr3.flags = __readcr3();
	host_cr3.page_level_cache_disable = 0;
	host_cr3.page_level_write_through = 0;
	host_cr3.address_of_page_directory = MmGetPhysicalAddress(&g_vt.host_page_tables.pml4).QuadPart >> 12;
	vmx_vmwrite(VMCS_HOST_CR3, host_cr3.flags);*/
	vmx_vmwrite(VMCS_HOST_CR3, __readcr3());

	cr4 host_cr4;
	host_cr4.flags = __readcr4();
	host_cr4.fsgsbase_enable = 1;
	host_cr4.os_xsave = 1;
	host_cr4.smap_enable = 0;
	host_cr4.smep_enable = 0;
	vmx_vmwrite(VMCS_HOST_CR4, host_cr4.flags);

	// rip(vm_exit) rsp
	// ensure that rsp is NOT aligned to 16 bytes when execution starts
	auto const rsp = ((reinterpret_cast<size_t>(vcpu->host_stack) + host_stack_size) & ~0b1111ull) - 8;
	vmx_vmwrite(VMCS_HOST_RSP, rsp);
	vmx_vmwrite(VMCS_HOST_RIP, reinterpret_cast<uint64_t>(vm_exit));

	// cs ss ds es 
	// & 0xfff8 to clear RPL bits
	// selectors
	vmx_vmwrite(VMCS_HOST_CS_SELECTOR, asm_read_cs().flags & 0xfff8);
	vmx_vmwrite(VMCS_HOST_SS_SELECTOR, asm_read_ss().flags & 0xfff8);
	vmx_vmwrite(VMCS_HOST_DS_SELECTOR, asm_read_ds().flags & 0xfff8);
	vmx_vmwrite(VMCS_HOST_ES_SELECTOR, asm_read_es().flags & 0xfff8);

	// fs gs tr
	// selectors
	vmx_vmwrite(VMCS_HOST_FS_SELECTOR, asm_read_fs().flags & 0xfff8);
	vmx_vmwrite(VMCS_HOST_GS_SELECTOR, asm_read_gs().flags & 0xfff8);
	vmx_vmwrite(VMCS_HOST_TR_SELECTOR, asm_read_tr().flags & 0xfff8);
	// bases
	//vmx_vmwrite(VMCS_HOST_FS_BASE, __readmsr(IA32_FS_BASE));
	vmx_vmwrite(VMCS_HOST_FS_BASE, reinterpret_cast<size_t>(vcpu));
	vmx_vmwrite(VMCS_HOST_GS_BASE, __readmsr(IA32_GS_BASE));
	vmx_vmwrite(VMCS_HOST_TR_BASE, segment_base(gdtr, asm_read_tr().flags));

	// gdtr idtr
	vmx_vmwrite(VMCS_HOST_GDTR_BASE, gdtr.base_address);
	vmx_vmwrite(VMCS_HOST_IDTR_BASE, idtr.base_address);

	// ia32_sysenter_cs ia32_sysenter_esp ia32_sysenter_eip
	vmx_vmwrite(VMCS_HOST_SYSENTER_CS, __readmsr(IA32_SYSENTER_CS));
	vmx_vmwrite(VMCS_HOST_SYSENTER_ESP, __readmsr(IA32_SYSENTER_ESP));
	vmx_vmwrite(VMCS_HOST_SYSENTER_EIP, __readmsr(IA32_SYSENTER_EIP));

	// ia32_perf_global_ctrl
	//vmx_vmwrite(VMCS_HOST_PERF_GLOBAL_CTRL, 0);

	// ia32_pat
	ia32_pat_register host_pat;
	host_pat.flags = 0;
	host_pat.pa0 = MEMORY_TYPE_WRITE_BACK;
	host_pat.pa1 = MEMORY_TYPE_WRITE_THROUGH;
	host_pat.pa2 = MEMORY_TYPE_UNCACHEABLE_MINUS;
	host_pat.pa3 = MEMORY_TYPE_UNCACHEABLE;
	host_pat.pa4 = MEMORY_TYPE_WRITE_BACK;
	host_pat.pa5 = MEMORY_TYPE_WRITE_THROUGH;
	host_pat.pa6 = MEMORY_TYPE_UNCACHEABLE_MINUS;
	host_pat.pa7 = MEMORY_TYPE_UNCACHEABLE;
	vmx_vmwrite(VMCS_HOST_PAT, host_pat.flags);

	// ia32_efer
	vmx_vmwrite(VMCS_HOST_EFER, __readmsr(IA32_EFER));

	log_debug("set vmcs host fields success\r\n");
	return true;
}

bool init_vmcs_entry()
{
	ia32_vmx_entry_ctls_register entry;
	entry.flags = 0;
	entry.ia32e_mode_guest = 1;
	entry.load_ia32_perf_global_ctrl = 1;
	entry.load_ia32_pat = 1;
	entry.load_ia32_efer = 1;
	//entry.conceal_vmx_from_pt = 1;

	ia32_vmx_basic_register vmx_basic = { 0 };
	vmx_basic.flags = __readmsr(IA32_VMX_BASIC);

	auto contrl_msr = vmx_basic.vmx_controls ? IA32_VMX_TRUE_ENTRY_CTLS : IA32_VMX_ENTRY_CTLS;
	auto msr_value = __readmsr(contrl_msr);

	// adjust the control according to the capability msr
	entry.flags |= (msr_value & 0xFFFFFFFF); // allowed 0 settings
	entry.flags &= (msr_value >> 32);        // allowed 1 settings

	vmx_vmwrite(VMCS_CTRL_VMENTRY_CONTROLS, entry.flags);
	//vmx_vmwrite(VMCS_CTRL_VMENTRY_MSR_LOAD_COUNT, 0);
	//vmx_vmwrite(VMCS_CTRL_VMENTRY_INTERRUPTION_INFORMATION_FIELD, 0);

	log_debug("set vmcs entry controls success\r\n");
	return true;
}

bool init_vmcs_exit()
{
	ia32_vmx_exit_ctls_register exit_ctrl;
	exit_ctrl.flags = 0;
	exit_ctrl.host_address_space_size = 1;
	exit_ctrl.load_ia32_perf_global_ctrl = 1;
	exit_ctrl.save_ia32_pat = 1;
	exit_ctrl.load_ia32_pat = 1;
	exit_ctrl.save_ia32_efer = 1;
	//exit_ctrl.conceal_vmx_from_pt = 1;

	ia32_vmx_basic_register vmx_basic = { 0 };
	vmx_basic.flags = __readmsr(IA32_VMX_BASIC);

	auto contrl_msr = vmx_basic.vmx_controls ? IA32_VMX_TRUE_EXIT_CTLS : IA32_VMX_EXIT_CTLS;
	auto msr_value = __readmsr(contrl_msr);
	// adjust the control according to the capability msr
	exit_ctrl.flags |= (msr_value & 0xFFFFFFFF); // allowed 0 settings
	exit_ctrl.flags &= (msr_value >> 32);        // allowed 1 settings
	vmx_vmwrite(VMCS_CTRL_PRIMARY_VMEXIT_CONTROLS, exit_ctrl.flags);

	log_debug("set vmcs exit controls success\r\n");
	return true;
}

bool init_vmcs_pin()
{
	ia32_vmx_pinbased_ctls_register pin_ctrl;
	pin_ctrl.flags = 0;

	ia32_vmx_basic_register vmx_basic = { 0 };
	vmx_basic.flags = __readmsr(IA32_VMX_BASIC);

	auto contrl_msr = vmx_basic.vmx_controls ? IA32_VMX_TRUE_PINBASED_CTLS : IA32_VMX_PINBASED_CTLS;
	auto msr_value = __readmsr(contrl_msr);
	// adjust the control according to the capability msr
	pin_ctrl.flags |= (msr_value & 0xFFFFFFFF); // allowed 0 settings
	pin_ctrl.flags &= (msr_value >> 32);        // allowed 1 settings

	vmx_vmwrite(VMCS_CTRL_PIN_BASED_VM_EXECUTION_CONTROLS, pin_ctrl.flags);

	log_debug("set vmcs pin controls success\r\n");
	return true;
}

bool init_vmcs_expand(vcpu* cpu)
{
	memset(&cpu->msr_bitmap.rdmsr_low, 0, sizeof(cpu->msr_bitmap.rdmsr_low));
	memset(&cpu->msr_bitmap.rdmsr_high, 0, sizeof(cpu->msr_bitmap.rdmsr_high));
	memset(&cpu->msr_bitmap.wrmsr_low, 0, sizeof(cpu->msr_bitmap.wrmsr_low));
	memset(&cpu->msr_bitmap.wrmsr_high, 0, sizeof(cpu->msr_bitmap.wrmsr_high));

	// vmcs_msr_bitmap
	vmx_set_read_msr_bitmap(cpu->msr_bitmap, IA32_LSTAR, true);
	vmx_vmwrite(VMCS_CTRL_MSR_BITMAP_ADDRESS, MmGetPhysicalAddress(&cpu->msr_bitmap).QuadPart);

	// vmcs_exception_bitmap
	auto mask = 0;
	// 拦截INT3
	//mask |= 1 << breakpoint;
	vmx_vmwrite(VMCS_CTRL_EXCEPTION_BITMAP, mask);

	// 拦截页异常
	// 参考页表结构Figure 4-7. Formats of CR3 and Paging-Structure Entries with PAE Paging
	// VMCS_CTRL_PAGEFAULT_ERROR_CODE_MASK 设置的值的二进制，置1就是要检查的位
	// VMCS_CTRL_PAGEFAULT_ERROR_CODE_MATCH  设置的值的二进制，置1就是该所在位置应该匹配的值
	// 都为0 就不会触发vm-exit
	//vmx_vmwrite(VMCS_CTRL_PAGEFAULT_ERROR_CODE_MASK, 0);
	//vmx_vmwrite(VMCS_CTRL_PAGEFAULT_ERROR_CODE_MATCH, 0);

	log_debug("set vmcs expand success\r\n");
	return true;
}


bool init_ept(vcpu* cpu)
{
	if (support_ept() == true)
	{
		prepare_ept(cpu->ept);
		ept_pointer eptp;
		eptp.flags = 0;
		eptp.memory_type = MEMORY_TYPE_WRITE_BACK;
		eptp.page_walk_length = 3;
		eptp.enable_access_and_dirty_flags = 0;
		eptp.enable_supervisor_shadow_stack_pages = 0;
		eptp.page_frame_number = MmGetPhysicalAddress(&cpu->ept.pml4).QuadPart >> 12;
		vmx_vmwrite(VMCS_CTRL_EPT_POINTER, eptp.flags);
		return true;
	}
	return false;
}

// 二级控制
bool init_vmcs_proc2(vcpu* cpu)
{
	ia32_vmx_procbased_ctls2_register proc2_ctrl;
	proc2_ctrl.flags = 0;
	proc2_ctrl.enable_rdtscp = 1;
	proc2_ctrl.enable_invpcid = 1;
	proc2_ctrl.enable_xsaves = 1;

	// ept
	if (init_ept(cpu) == true)
	{

		vmx_vmwrite(VMCS_CTRL_VIRTUAL_PROCESSOR_IDENTIFIER, cpu->info.processor_number + 1);

		// 开启ept
		proc2_ctrl.enable_ept = 1;
		// 开启vpid
		proc2_ctrl.enable_vpid = 1;
	}

	auto contrl_msr = IA32_VMX_PROCBASED_CTLS2;
	auto msr_value = __readmsr(contrl_msr);
	// adjust the control according to the capability msr
	proc2_ctrl.flags |= (msr_value & 0xFFFFFFFF); // allowed 0 settings
	proc2_ctrl.flags &= (msr_value >> 32);        // allowed 1 settings
	vmx_vmwrite(VMCS_CTRL_SECONDARY_PROCESSOR_BASED_VM_EXECUTION_CONTROLS, proc2_ctrl.flags);

	log_debug("set vmcs proc2 controls success\r\n");
	return true;
}

bool init_vmcs_proc(vcpu* cpu)
{
	ia32_vmx_procbased_ctls_register proc_ctrl;
	proc_ctrl.flags = 0;
	proc_ctrl.monitor_trap_flag = 1;
	proc_ctrl.use_msr_bitmaps = 1;
	proc_ctrl.activate_secondary_controls = 1;

	ia32_vmx_basic_register vmx_basic = { 0 };
	vmx_basic.flags = __readmsr(IA32_VMX_BASIC);

	auto contrl_msr = vmx_basic.vmx_controls ? IA32_VMX_TRUE_PROCBASED_CTLS : IA32_VMX_PROCBASED_CTLS;
	auto msr_value = __readmsr(contrl_msr);
	// adjust the control according to the capability msr
	proc_ctrl.flags |= (msr_value & 0xFFFFFFFF); // allowed 0 settings
	proc_ctrl.flags &= (msr_value >> 32);        // allowed 1 settings
	vmx_vmwrite(VMCS_CTRL_PROCESSOR_BASED_VM_EXECUTION_CONTROLS, proc_ctrl.flags);

	log_debug("set vmcs proc controls success\r\n");

	// 设置二级控制
	if (proc_ctrl.activate_secondary_controls == 1 && init_vmcs_proc2(cpu) == false)
	{
		log_error("init vmcs proc2 failed\r\n");
		return false;
	}
	log_debug("init vmcs proc2 successfully\r\n");

	return true;

}

//////////////////////////////////////////////////////////////////////////////////

uint64_t unload_vm()
{
	vmcall_args args;
	args.code.code = vmcall_unload;
	args.code.key = key;
	return vmx_vmcall(args);
}

bool unlaunch_vm(vcpu* cpu)
{
	unload_vm();
	vmx_off(cpu);
	return true;
}

bool launch_vm(vcpu* cpu)
{
	cpu->info.is_virtualized = false;

	if (vmx_on(cpu) == false)
	{
		log_error("vmx on failed\r\n");
		cpu->info.is_vmon = false;
		return false;
	}
	log_debug("vmx on successfully\r\n");

	if (load_vmcs_point(cpu->vmcs) == false)
	{
		log_error("load_vmcs_point failed\r\n");
		vmx_off(cpu);
		return false;
	}
	log_debug("VMCS loaded successfully\n");
	
	if (init_vmcs_guest_state_fields() == false)
	{
		log_error("init vmcs guest state failed\r\n");
		vmx_off(cpu);
		return false;
	}
	log_debug("init vmcs guest state successfully\r\n");

	if (init_vmcs_host_state_fields(cpu) == false)
	{
		log_error("init vmcs host state failed\r\n");
		vmx_off(cpu);
		return false;
	}
	log_debug("init vmcs host state successfully\r\n");

	{
		if (init_vmcs_entry() == false)
		{
			log_error("init vmcs entry failed\r\n");
			vmx_off(cpu);
			return false;
		}
		log_debug("init vmcs entry successfully\r\n");

		if (init_vmcs_exit() == false)
		{
			log_error("init vmcs exit failed\r\n");
			vmx_off(cpu);
			return false;
		}
		log_debug("init vmcs exit successfully\r\n");

		if (init_vmcs_pin() == false)
		{
			log_error("init vmcs pin failed\r\n");
			vmx_off(cpu);
			return false;
		}
		log_debug("init vmcs pin successfully\r\n");

		if (init_vmcs_proc(cpu) == false)
		{
			log_error("init vmcs proc failed\r\n");
			vmx_off(cpu);
			return false;
		}
		log_debug("init vmcs proc successfully\r\n");

		if (init_vmcs_expand(cpu) == false)
		{
			log_error("init vmcs expand failed\r\n");
			vmx_off(cpu);
			return false;
		}
		log_debug("init vmcs expand successfully\r\n");
	}


	if (!vm_launch()) {
		log_error("[hv] VMLAUNCH failed. Instruction error = %lli.\n", vmx_vmread(VMCS_VM_INSTRUCTION_ERROR));
		vmx_off(cpu);
		return false;
	}
	log_debug("vmx launch successfully\r\n");

	cpu->info.is_virtualized = true;

	return true;

}