#pragma once
#include <ia32.hpp>

void vmx_vmwrite(uint64_t const field, uint64_t const value);

uint64_t vmx_vmread(uint64_t const field);

void vmx_set_read_msr_bitmap(vmx_msr_bitmap& bitmap, uint32_t msr, bool enable_exiting);

void vmx_set_write_msr_bitmap(vmx_msr_bitmap& bitmap, uint32_t msr, bool enable_exiting);

extern "C" void vmx_invept(invept_type type, invept_descriptor const& desc);

