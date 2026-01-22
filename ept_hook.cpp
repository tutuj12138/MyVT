#include "ept_hook.h"
#include "nmd_assembly.h"
#include "vt.h"
#include "vmcall.h"
#include "log.h"

#pragma warning(disable: 4201)
#pragma warning(disable: 4996)

uint64_t get_write_code_len(void* buffer)
{
	const char* const buffer_end = (char*)buffer + 45;

	nmd_x86_instruction instruction;
	char formatted_instruction[128];

	for (size_t i = 0; i < 45; i += instruction.length)
	{
		if (!nmd_decode_x86((char*)buffer + i, buffer_end - ((char*)buffer + i), &instruction, NMD_X86_MODE_64, NMD_X86_DECODER_FLAGS_MINIMAL))
			break;
#pragma warning(push)
#pragma warning(disable:4245)
		nmd_format_x86(&instruction, formatted_instruction, NMD_X86_INVALID_RUNTIME_ADDRESS, NMD_X86_FORMAT_FLAGS_DEFAULT);
#pragma warning(pop)
		if (i >= 12) return i;
	}

	return 0;
}

uint64_t install_ept_hook(uint64_t target_function_address, uint64_t hook_function_address)
{
	union virtual_address{
		void const* address;
		struct {
			uint64_t offset : 12;
			uint64_t pt_idx : 9;
			uint64_t pd_idx : 9;
			uint64_t pdpt_idx : 9;
			uint64_t pml4_idx : 9;
		};
	};

	// origin jmp fake
	// and
	// hook func jmp origin
	UCHAR jmp_code[] = "\x48\xB8\x00\x00\x00\x00\x00\x00\x00\x00\x50\xC3";

	auto target_function_virtual_address = virtual_address{ reinterpret_cast<void*>(target_function_address) };
	auto hook_function_virtual_address = virtual_address{ reinterpret_cast<void*>(hook_function_address) };

	auto real_function_physical_address = MmGetPhysicalAddress(reinterpret_cast<void*>(target_function_address));
	auto real_function_pfn = real_function_physical_address.QuadPart >> 12;

	// 分配一个物理页用来存放伪造的函数页，MmAllocateContiguousMemory 分配的内存是线性地址连续且物理地址连续的
	auto fake_page_linear_address = MmAllocateContiguousMemory(PAGE_SIZE, { static_cast<uint32_t>(-1) });
	if (fake_page_linear_address == nullptr)
	{
		log_error("Failed to allocate memory for EPT hook fake page.\r\n");
		return 0;
	}
	memset(fake_page_linear_address, 0, PAGE_SIZE);
	log_debug("fake_page_linear_address : %p\r\n", fake_page_linear_address);

	auto write_len = get_write_code_len(reinterpret_cast<void*>(target_function_address));
	auto jmp_back_address = MmAllocateContiguousMemory(0x100, { static_cast<uint32_t>(-1) });
	if (jmp_back_address == nullptr)
	{
		log_error("Failed to allocate memory for EPT hook jmp back address.\r\n");
		return 0;
	}
	memset(jmp_back_address,0, 0x100);
	log_debug("jmp_back_address : %p\twrite_len : %d\r\n", jmp_back_address, write_len);


	// 伪造fake物理页
	RtlCopyMemory(fake_page_linear_address, reinterpret_cast<void*>(target_function_address & (~0xfff)), PAGE_SIZE);
	// 构造hook
	*(uint64_t*)(&jmp_code[2]) = hook_function_address;
	RtlCopyMemory(reinterpret_cast<void*>(reinterpret_cast<uint64_t>(fake_page_linear_address) + 
		target_function_virtual_address.offset), jmp_code, sizeof(jmp_code));
	auto fake_page_physical_address = MmGetPhysicalAddress(reinterpret_cast<void*>(fake_page_linear_address));
	auto fake_page_pfn = fake_page_physical_address.QuadPart >> 12;

	// 伪造跳转页
	RtlFillMemory(jmp_back_address, 0x100, 0x90);
	RtlCopyMemory(jmp_back_address, reinterpret_cast<void*>(target_function_address), write_len);
	// 构造jmp back
	*(uint64_t*)(&jmp_code[2]) = target_function_address + write_len;
	RtlCopyMemory(reinterpret_cast<void*>(reinterpret_cast<uint64_t>(jmp_back_address) +
		write_len), jmp_code, sizeof(jmp_code));

	for (size_t i = 0; i < MAX_HOOK_NUM; i++)
	{
		if (g_vt.ept_hooks[i].is_hooked == true) continue;
		
		g_vt.ept_hooks[i].real_function_linear_address = target_function_address;
		g_vt.ept_hooks[i].real_function_physical_address = real_function_physical_address;
		g_vt.ept_hooks[i].real_function_pfn = real_function_pfn;
		g_vt.ept_hooks[i].hook_function_linear_address = hook_function_address;
		g_vt.ept_hooks[i].fake_page_linear_address = reinterpret_cast<uint64_t>(fake_page_linear_address);
		g_vt.ept_hooks[i].fake_page_physical_address = fake_page_physical_address;
		g_vt.ept_hooks[i].fake_page_pfn = fake_page_pfn;
		g_vt.ept_hooks[i].jmp_back_address = reinterpret_cast<uint64_t>(jmp_back_address);;
		g_vt.ept_hooks[i].is_hooked = true;
		vmcall_args args;
		args.code.code = vmcall_ept_hook;
		args.code.key = key;
		args.args[0] = reinterpret_cast<uint64_t>(&g_vt.ept_hooks[i]);
		vmx_vmcall(args);
		g_vt.ept_hook_count++;
		break;
	}
	
	return reinterpret_cast<uint64_t>(jmp_back_address);
}

void remove_ept_hook(uint64_t target_function_address)
{
	for (size_t i = 0; i < MAX_HOOK_NUM; i++)
	{
		if (g_vt.ept_hooks[i].is_hooked)
		{
			if (g_vt.ept_hooks[i].real_function_linear_address == target_function_address)
			{
				vmcall_args args;
				args.code.code = vmcall_ept_unhook;
				args.code.key = key;
				args.args[0] = reinterpret_cast<uint64_t>(&g_vt.ept_hooks[i]);
				vmx_vmcall(args);
				g_vt.ept_hook_count--;

				g_vt.ept_hooks[i].is_hooked = false;
				if (reinterpret_cast<void*>(g_vt.ept_hooks[i].fake_page_linear_address) != 0)
					MmFreeContiguousMemory(reinterpret_cast<void*>(g_vt.ept_hooks[i].fake_page_linear_address));
				if (reinterpret_cast<void*>(g_vt.ept_hooks[i].jmp_back_address) != 0)
					MmFreeContiguousMemory(reinterpret_cast<void*>(g_vt.ept_hooks[i].jmp_back_address));
				break;
			}
		}
	}
}

void remove_all_ept_hooks()
{
	for (size_t i = 0; i < MAX_HOOK_NUM; i++)
	{
		if (g_vt.ept_hooks[i].is_hooked)
		{
			vmcall_args args;
			args.code.code = vmcall_ept_unhook;
			args.code.key = key;
			args.args[0] = reinterpret_cast<uint64_t>(&g_vt.ept_hooks[i]);
			vmx_vmcall(args);
			g_vt.ept_hook_count--;

			g_vt.ept_hooks[i].is_hooked = false;
			if(reinterpret_cast<void*>(g_vt.ept_hooks[i].fake_page_linear_address) != 0) 
				MmFreeContiguousMemory(reinterpret_cast<void*>(g_vt.ept_hooks[i].fake_page_linear_address));
			if (reinterpret_cast<void*>(g_vt.ept_hooks[i].jmp_back_address) != 0)
				MmFreeContiguousMemory(reinterpret_cast<void*>(g_vt.ept_hooks[i].jmp_back_address));			
		}
	}
}