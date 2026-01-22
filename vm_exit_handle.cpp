#include "vm_exit_handle.h"
#include "arch.h"
#include "vmcall.h"
#include "log.h"
#include "utils.h"

#include <intrin.h>
#include "vm_utils.h"

void skip_instruction() 
{
    auto rip = vmx_vmread(VMCS_GUEST_RIP);
    auto instruction_length = vmx_vmread(VMCS_VMEXIT_INSTRUCTION_LENGTH);
    vmx_vmwrite(VMCS_GUEST_RIP, rip + instruction_length);
}


cr0 read_effective_guest_cr0() {
	// TODO: cache this value
	auto const mask = vmx_vmread(VMCS_CTRL_CR0_GUEST_HOST_MASK);

	// bits set to 1 in the mask are read from CR0, otherwise from the shadow
	cr0 cr0;
	cr0.flags = (vmx_vmread(VMCS_CTRL_CR0_READ_SHADOW) & mask)
		| (vmx_vmread(VMCS_GUEST_CR0) & ~mask);

	return cr0;
}

cr4 read_effective_guest_cr4() {
	// TODO: cache this value
	auto const mask = vmx_vmread(VMCS_CTRL_CR4_GUEST_HOST_MASK);

	// bits set to 1 in the mask are read from CR4, otherwise from the shadow
	cr4 cr4;
	cr4.flags = (vmx_vmread(VMCS_CTRL_CR4_READ_SHADOW) & mask)
		| (vmx_vmread(VMCS_GUEST_CR4) & ~mask);

	return cr4;
}

void cpuid_handle(vcpu* cpu)
{
	auto context = cpu->info.context;
	if (context->rax == 0x12138)
	{
		DbgBreakPoint();
		context->rax = 0x11111111;
		context->rbx = 0x22222222;
		context->rcx = 0x33333333;
		context->rdx = 0x44444444;
	}
	else if (context->rax == 0x12131)
	{
		DbgBreakPoint();
		// 事件注入测试
		vmentry_interrupt_information interrupt;
		interrupt.flags = 0;
		interrupt.vector = breakpoint;
		interrupt.interruption_type = software_exception;
		interrupt.deliver_error_code = 0;
		interrupt.valid = 1;
		vmx_vmwrite(VMCS_CTRL_VMENTRY_INTERRUPTION_INFORMATION_FIELD, interrupt.flags);
	}
	else
	{
		int cpu_info[4];
		__cpuidex(cpu_info, context->eax, context->ecx);
		context->rax = cpu_info[0];
		context->rbx = cpu_info[1];
		context->rcx = cpu_info[2];
		context->rdx = cpu_info[3];
	}
	skip_instruction();
}

void exception_handle(vcpu* cpu)
{
	UNREFERENCED_PARAMETER(cpu);
	auto codelen = vmx_vmread(VMCS_VMEXIT_INSTRUCTION_LENGTH);
	auto guest_rip = vmx_vmread(VMCS_GUEST_RIP);
	auto guest_cr3 = vmx_vmread(VMCS_GUEST_CR3);

	vmexit_interrupt_information info;
	info.flags = static_cast<uint32_t>(vmx_vmread(VMCS_VMEXIT_INTERRUPTION_INFORMATION));
	auto err_code = vmx_vmread(VMCS_VMEXIT_INTERRUPTION_ERROR_CODE);

	log_debug_tag("vmx", "exception or nmi exit, info: %x, error code: %llx\r\n", info.flags, err_code);

	if (!info.valid)
	{
		skip_instruction();
		return;
	}

	if (info.error_code_valid)
	{
		__vmx_vmwrite(VMCS_CTRL_VMENTRY_EXCEPTION_ERROR_CODE, err_code);
	}

	switch (info.interruption_type)
	{
	case external_interrupt: break;
	case non_maskable_interrupt: break;
	case hardware_exception: break;
	case software_interrupt: break;
	case privileged_software_exception: break;
	case software_exception:
	{
		if (info.vector == breakpoint)
		{
			log_debug_tag("vmx", "breakpoint exception intercepted : %llx ==> %llx\r\n", guest_cr3, guest_rip);

			//eventInfo->vector = 0x1d;
			vmx_vmwrite(VMCS_CTRL_VMENTRY_INTERRUPTION_INFORMATION_FIELD, info.flags);
			vmx_vmwrite(VMCS_CTRL_VMENTRY_INSTRUCTION_LENGTH, codelen);
			codelen = 0;
		}
	}; break;
	case other_event: break;
	default: break;
	}
	skip_instruction();
}

void dispatch_reason(vcpu* cpu, uint32_t exit_reason)
{
	auto context = cpu->info.context;
	switch (exit_reason)
	{
	case VMX_EXIT_REASON_EXCEPTION_OR_NMI:
	{
		exception_handle(cpu);
	}; break;
	case VMX_EXIT_REASON_EXTERNAL_INTERRUPT: break;
	case VMX_EXIT_REASON_TRIPLE_FAULT: break;
	case VMX_EXIT_REASON_INIT_SIGNAL: break;
	case VMX_EXIT_REASON_STARTUP_IPI: break;
	case VMX_EXIT_REASON_IO_SMI: break;
	case VMX_EXIT_REASON_SMI: break;
	case VMX_EXIT_REASON_INTERRUPT_WINDOW: break;
	case VMX_EXIT_REASON_NMI_WINDOW: break;
	case VMX_EXIT_REASON_TASK_SWITCH: break;
	case VMX_EXIT_REASON_EXECUTE_CPUID:
	{
		cpuid_handle(cpu);
	}; break;
	case VMX_EXIT_REASON_EXECUTE_GETSEC: break;
	case VMX_EXIT_REASON_EXECUTE_HLT: break;
	case VMX_EXIT_REASON_EXECUTE_INVD:
	{
		asm_invd();
		skip_instruction();
	}; break;
	case VMX_EXIT_REASON_EXECUTE_INVLPG: break;
	case VMX_EXIT_REASON_EXECUTE_RDPMC: break;
	case VMX_EXIT_REASON_EXECUTE_RDTSC: break;
	case VMX_EXIT_REASON_EXECUTE_RSM_IN_SMM: break;
	case VMX_EXIT_REASON_EXECUTE_VMCALL:
	{
		if (vmcall_handle(cpu)) skip_instruction();
	}; break;
	case VMX_EXIT_REASON_EXECUTE_VMCLEAR:
	case VMX_EXIT_REASON_EXECUTE_VMLAUNCH:
	case VMX_EXIT_REASON_EXECUTE_VMPTRLD:
	case VMX_EXIT_REASON_EXECUTE_VMPTRST:
	case VMX_EXIT_REASON_EXECUTE_VMREAD:
	case VMX_EXIT_REASON_EXECUTE_VMRESUME:
	case VMX_EXIT_REASON_EXECUTE_VMWRITE:
	case VMX_EXIT_REASON_EXECUTE_VMXOFF:
	case VMX_EXIT_REASON_EXECUTE_VMXON:
	{
		rflags guest_flags;
		guest_flags.flags = vmx_vmread(VMCS_GUEST_RFLAGS);

		guest_flags.carry_flag = 1;
		guest_flags.zero_flag = 1;

		vmx_vmwrite(VMCS_GUEST_RFLAGS, guest_flags.flags);

		skip_instruction();
	}; break;
	case VMX_EXIT_REASON_MOV_CR: break;
	case VMX_EXIT_REASON_MOV_DR: break;
	case VMX_EXIT_REASON_EXECUTE_IO_INSTRUCTION: break;
	case VMX_EXIT_REASON_EXECUTE_RDMSR:
	{
		if (context->rcx == IA32_LSTAR)
		{			
			log_debug_tag("vmx", "read msr index = %llx\r\n", context->rcx);
			auto lstar = __readmsr(IA32_LSTAR);
			context->rax = lstar & 0xFFFFFFFF;
			context->rdx = (lstar >> 32) & 0xFFFFFFFF;
		}

		skip_instruction();
	}; break;
	case VMX_EXIT_REASON_EXECUTE_WRMSR:
	{
		skip_instruction();
	}; break;
	case VMX_EXIT_REASON_ERROR_INVALID_GUEST_STATE: break;
	case VMX_EXIT_REASON_ERROR_MSR_LOAD: break;
	case VMX_EXIT_REASON_EXECUTE_MWAIT: break;
	case VMX_EXIT_REASON_MONITOR_TRAP_FLAG:
	{
		log_debug_tag("vmx", "MTF触发: 单条指令执行完成\n");


		ia32_vmx_procbased_ctls_register proc_ctrl;
		proc_ctrl.flags = static_cast<uint32_t>(vmx_vmread(VMCS_CTRL_PROCESSOR_BASED_VM_EXECUTION_CONTROLS));
		proc_ctrl.monitor_trap_flag = 0;

		ia32_vmx_basic_register vmx_basic = { 0 };
		vmx_basic.flags = __readmsr(IA32_VMX_BASIC);

		auto contrl_msr = vmx_basic.vmx_controls ? IA32_VMX_TRUE_PROCBASED_CTLS : IA32_VMX_PROCBASED_CTLS;
		auto msr_value = __readmsr(contrl_msr);
		// adjust the control according to the capability msr
		proc_ctrl.flags |= (msr_value & 0xFFFFFFFF); // allowed 0 settings
		proc_ctrl.flags &= (msr_value >> 32);        // allowed 1 settings
		vmx_vmwrite(VMCS_CTRL_PROCESSOR_BASED_VM_EXECUTION_CONTROLS, proc_ctrl.flags);

	}; break;
	case VMX_EXIT_REASON_EXECUTE_MONITOR: break;
	case VMX_EXIT_REASON_EXECUTE_PAUSE: break;
	case VMX_EXIT_REASON_ERROR_MACHINE_CHECK: break;
	case VMX_EXIT_REASON_TPR_BELOW_THRESHOLD: break;
	case VMX_EXIT_REASON_APIC_ACCESS: break;
	case VMX_EXIT_REASON_VIRTUALIZED_EOI: break;
	case VMX_EXIT_REASON_GDTR_IDTR_ACCESS: break;
	case VMX_EXIT_REASON_LDTR_TR_ACCESS: break;
	case VMX_EXIT_REASON_EPT_VIOLATION:
	{
		vmx_exit_qualification_ept_violation qualification;
		qualification.flags = vmx_vmread(VMCS_EXIT_QUALIFICATION);

		auto guest_linear_address = vmx_vmread(VMCS_EXIT_GUEST_LINEAR_ADDRESS);
		auto guest_physical_address = vmx_vmread(VMCS_GUEST_PHYSICAL_ADDRESS);

		UNREFERENCED_PARAMETER(guest_linear_address);

		auto epte = get_ept_pte(cpu->ept, guest_physical_address, true);
		ept_hook_context* hook_ctx = nullptr;

		for (size_t i = 0; i < MAX_HOOK_NUM; i++)
		{
			if (g_vt.ept_hooks[i].is_hooked == true)
			{
				if (g_vt.ept_hooks[i].real_function_pfn == guest_physical_address >> 12)
				{
					hook_ctx = &g_vt.ept_hooks[i];
					break;	
				}
			}
		}

		/*log_debug_tag("vmx", "EPT Violation: qual=%llx, gla=%llx, gpa=%llx, epte=%p, hook_ctx=%p\r\n",
			qualification.flags,
			guest_linear_address,
			guest_physical_address,
			epte,
			hook_ctx);*/

		if(epte == nullptr || hook_ctx == nullptr)
		{
			log_debug_tag("vmx", "EPT Violation: no hook context found! GPA=%llx\r\n", guest_physical_address);
			return;
		}

		if (qualification.read_access || qualification.write_access)
		{
			epte->page_frame_number = hook_ctx->real_function_pfn;
			epte->read_access = 1;
			epte->write_access = 1;
			epte->execute_access = 0;

			invept_descriptor ret_desc;
			ret_desc.ept_pointer = epte->flags;
			vmx_invept(invept_all_context, ret_desc);
		}
		else if (qualification.execute_access)
		{
			epte->page_frame_number = hook_ctx->fake_page_pfn;
			epte->read_access = 0;
			epte->write_access = 0;
			epte->execute_access = 1;

			invept_descriptor ret_desc;
			ret_desc.ept_pointer = epte->flags;
			vmx_invept(invept_all_context, ret_desc);
		}

	}; break;
	case VMX_EXIT_REASON_EPT_MISCONFIGURATION: break;
	case VMX_EXIT_REASON_EXECUTE_INVEPT: break;
	case VMX_EXIT_REASON_EXECUTE_RDTSCP:
	{
		unsigned int aux = 0;
		auto const tsc = __rdtscp(&aux);
		// return current TSC
		context->rax = tsc & 0xFFFFFFFF;
		context->rdx = (tsc >> 32) & 0xFFFFFFFF;
		context->rcx = aux;

		skip_instruction();
	}; break;
	case VMX_EXIT_REASON_VMX_PREEMPTION_TIMER_EXPIRED: break;
	case VMX_EXIT_REASON_EXECUTE_INVVPID: break;
	case VMX_EXIT_REASON_EXECUTE_WBINVD: break;
	case VMX_EXIT_REASON_EXECUTE_XSETBV:
	{
		auto value = (context->rax << 32) | (context->rdx & 0xffffffff);
		_xsetbv(context->ecx, value);
		skip_instruction();
	}; break;
	case VMX_EXIT_REASON_APIC_WRITE: break;
	case VMX_EXIT_REASON_EXECUTE_RDRAND: break;
	case VMX_EXIT_REASON_EXECUTE_INVPCID: break;
	case VMX_EXIT_REASON_EXECUTE_VMFUNC: break;
	case VMX_EXIT_REASON_EXECUTE_ENCLS: break;
	case VMX_EXIT_REASON_EXECUTE_RDSEED: break;
	case VMX_EXIT_REASON_PAGE_MODIFICATION_LOG_FULL: break;
	case VMX_EXIT_REASON_EXECUTE_XSAVES: break;
	case VMX_EXIT_REASON_EXECUTE_XRSTORS: break;
	case VMX_EXIT_REASON_EXECUTE_PCONFIG: break;
	case VMX_EXIT_REASON_SPP_RELATED_EVENT: break;
	case VMX_EXIT_REASON_EXECUTE_UMWAIT: break;
	case VMX_EXIT_REASON_EXECUTE_TPAUSE: break;
	case VMX_EXIT_REASON_EXECUTE_LOADIWKEY: break;
	case VMX_EXIT_REASON_EXECUTE_ENCLV: break;
	case VMX_EXIT_REASON_EXECUTE_ENQCMD: break;
	case VMX_EXIT_REASON_EXECUTE_ENQCMDS: break;
	case VMX_EXIT_REASON_BUS_LOCK_ASSERTION: break;
	case VMX_EXIT_REASON_INSTRUCTION_TIMEOUT: break;
	case VMX_EXIT_REASON_EXECUTE_SEAMCALL: break;
	case VMX_EXIT_REASON_EXECUTE_TDCALL: break;
	case VMX_EXIT_REASON_EXECUTE_RDMSRLIST: break;
	case VMX_EXIT_REASON_EXECUTE_WRMSRLIST: break;
	}

}

bool vmx_exit_handle(guest_context* context)
{
	vcpu* cpu = reinterpret_cast<vcpu*>(_readfsbase_u64());
	cpu->info.context = context;
	cpu->info.is_treminaled = false;

	vmx_vmexit_reason exit_reason;
	exit_reason.flags = static_cast<uint32_t>(vmx_vmread(VMCS_EXIT_REASON));

    vmexit_interrupt_information info;
    info.flags = static_cast<uint32_t>(vmx_vmread(VMCS_VMEXIT_INTERRUPTION_INFORMATION));

	//uint64_t exit_interruption_error_code = vmx_vmread(VMCS_VMEXIT_INTERRUPTION_ERROR_CODE);

	//uint64_t exit_qualification = vmx_vmread(VMCS_EXIT_QUALIFICATION);

	//log_debug_tag("vmx", "%llx VM-Exit: reason=%x\n", vmx_vmread(VMCS_CTRL_VIRTUAL_PROCESSOR_IDENTIFIER), exit_reason.basic_exit_reason);

	dispatch_reason(cpu, exit_reason.basic_exit_reason);
	
	if (cpu->info.is_treminaled == true)
	{
		// TODO: assert that CPL is 0

	// ensure that the control register shadows reflect the guest values
		vmx_vmwrite(VMCS_CTRL_CR0_READ_SHADOW, read_effective_guest_cr0().flags);
		vmx_vmwrite(VMCS_CTRL_CR4_READ_SHADOW, read_effective_guest_cr4().flags);

		// DR7
		__writedr(7, vmx_vmread(VMCS_GUEST_DR7));

		// MSRs
		__writemsr(IA32_SYSENTER_CS, vmx_vmread(VMCS_GUEST_SYSENTER_CS));
		__writemsr(IA32_SYSENTER_ESP, vmx_vmread(VMCS_GUEST_SYSENTER_ESP));
		__writemsr(IA32_SYSENTER_EIP, vmx_vmread(VMCS_GUEST_SYSENTER_EIP));
		__writemsr(IA32_PAT, vmx_vmread(VMCS_GUEST_PAT));
		__writemsr(IA32_DEBUGCTL, vmx_vmread(VMCS_GUEST_DEBUGCTL));
		//__writemsr(IA32_PERF_GLOBAL_CTRL, cpu->msr_exit_store.perf_global_ctrl.msr_data);

		// CR3
		__writecr3(vmx_vmread(VMCS_GUEST_CR3));

		// GDT
		segment_descriptor_register_64 gdtr;
		gdtr.base_address = vmx_vmread(VMCS_GUEST_GDTR_BASE);
		gdtr.limit = static_cast<uint16_t>(vmx_vmread(VMCS_GUEST_GDTR_LIMIT));
		_lgdt(&gdtr);

		// IDT
		segment_descriptor_register_64 idtr;
		idtr.base_address = vmx_vmread(VMCS_GUEST_IDTR_BASE);
		idtr.limit = static_cast<uint16_t>(vmx_vmread(VMCS_GUEST_IDTR_LIMIT));
		__lidt(&idtr);

		segment_selector guest_tr;
		guest_tr.flags = static_cast<uint16_t>(vmx_vmread(VMCS_GUEST_TR_SELECTOR));

		// TSS
		(reinterpret_cast<segment_descriptor_32*>(gdtr.base_address)
			+ guest_tr.index)->type = SEGMENT_DESCRIPTOR_TYPE_TSS_AVAILABLE;
		asm_write_tr(guest_tr.flags);

		// segment selectors
		asm_write_ds(static_cast<uint16_t>(vmx_vmread(VMCS_GUEST_DS_SELECTOR)));
		asm_write_es(static_cast<uint16_t>(vmx_vmread(VMCS_GUEST_ES_SELECTOR)));
		asm_write_fs(static_cast<uint16_t>(vmx_vmread(VMCS_GUEST_FS_SELECTOR)));
		asm_write_gs(static_cast<uint16_t>(vmx_vmread(VMCS_GUEST_GS_SELECTOR)));
		asm_write_ldtr(static_cast<uint16_t>(vmx_vmread(VMCS_GUEST_LDTR_SELECTOR)));

		// FS and GS base address
		_writefsbase_u64(vmx_vmread(VMCS_GUEST_FS_BASE));
		_writegsbase_u64(vmx_vmread(VMCS_GUEST_GS_BASE));
		return true;
	}

	
	return false;

}

