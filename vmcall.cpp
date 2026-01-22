#include "vmcall.h"
#include "log.h"

#include <ntddk.h>
#include "vm_utils.h"
#include "vt.h"

bool vmcall_handle(vcpu* cpu)
{
	auto context = cpu->info.context;
	bool is_skip_instruction = true;
	u_vmcall_code vmcall_code;
	vmcall_code.flags =context->rax;


	log_debug_tag("vmx", "vmcall code %llx, key : %llx\r\n", vmcall_code.code, vmcall_code.key);

	if (vmcall_code.key == key)
	{
		switch (vmcall_code.code)
		{
		case vmcall_ept_hook:
		{
			DbgBreakPoint();
			auto ept_hook = reinterpret_cast<ept_hook_context*>(context->rcx);
			auto original_epet = get_ept_pte(cpu->ept, ept_hook->real_function_pfn << 12, true);
			auto fake_epte = get_ept_pte(cpu->ept, ept_hook->fake_page_pfn << 12, true);

			if (original_epet)
			{
				original_epet->read_access = 1;
				original_epet->write_access = 1;
                original_epet->execute_access = 0;

				invept_descriptor ret_desc;
				ret_desc.ept_pointer = original_epet->flags;
				vmx_invept(invept_all_context, ret_desc);
			}

			if (fake_epte)
			{
				fake_epte->read_access = 0;
				fake_epte->write_access = 0;
				fake_epte->execute_access = 1;

				invept_descriptor ret_desc;
				ret_desc.ept_pointer = fake_epte->flags;
				vmx_invept(invept_all_context, ret_desc);
			}
		}; break;
		case vmcall_ept_unhook:
		{
			auto ept_hook = reinterpret_cast<ept_hook_context*>(context->rcx);
			auto original_epet = get_ept_pte(cpu->ept, ept_hook->real_function_pfn << 12, true);
			if (original_epet)
			{
				original_epet->read_access = 1;
				original_epet->write_access = 1;
				original_epet->execute_access = 1;

				invept_descriptor ret_desc;
				ret_desc.ept_pointer = original_epet->flags;
				vmx_invept(invept_all_context, ret_desc);
			}
		}; break;
		case vmcall_unload:
		{
			cpu->info.is_treminaled = true;

		}; break;
		}
	}
	return is_skip_instruction;
}