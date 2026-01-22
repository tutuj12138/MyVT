#pragma once
#include <ia32.hpp>
#include <ntddk.h>

struct ept_hook_context
{
	bool is_hooked;
	uint64_t real_function_linear_address;
	PHYSICAL_ADDRESS real_function_physical_address;
	uint64_t real_function_pfn;

	uint64_t hook_function_linear_address;

	uint64_t fake_page_linear_address;
	PHYSICAL_ADDRESS fake_page_physical_address;
	uint64_t fake_page_pfn;

	uint64_t jmp_back_address;
};

uint64_t install_ept_hook(uint64_t target_function_address, uint64_t hook_function_address);
void remove_ept_hook(uint64_t target_function_address);
void remove_all_ept_hooks();

