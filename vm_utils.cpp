#include "vm_utils.h"
#include <ntddk.h>
#include <intrin.h>

void vmx_vmwrite(uint64_t const field, uint64_t const value)
{
	__vmx_vmwrite(field, value);
}

uint64_t vmx_vmread(uint64_t const field)
{
	uint64_t value;
	__vmx_vmread(field, &value);
	return value;
}

void vmx_set_read_msr_bitmap(vmx_msr_bitmap& bitmap, uint32_t msr, bool enable_exiting)
{
    auto const bit = 1 << (msr & 0b0111);

    if (msr <= MSR_ID_LOW_MAX)
    {
        // update the bit in the low bitmap
        if (enable_exiting)
            bitmap.rdmsr_low[msr / 8] |= bit;
        else
            bitmap.rdmsr_low[msr / 8] &= ~bit;
    }

    else if (msr >= MSR_ID_HIGH_MIN && msr <= MSR_ID_HIGH_MAX)
    {
        // update the bit in the high bitmap
        if (enable_exiting)
            bitmap.rdmsr_high[(msr - MSR_ID_HIGH_MIN) / 8] |= bit;
        else
            bitmap.rdmsr_high[(msr - MSR_ID_HIGH_MIN) / 8] &= ~bit;
    }
}

void vmx_set_write_msr_bitmap(vmx_msr_bitmap& bitmap, uint32_t msr, bool enable_exiting)
{
    auto const bit = 1 << (msr & 0b0111);

    if (msr <= MSR_ID_LOW_MAX)
    {
        // update the bit in the low bitmap
        if (enable_exiting)
            bitmap.wrmsr_low[msr / 8] |= bit;
        else
            bitmap.wrmsr_low[msr / 8] &= ~bit;
    }

    else if (msr >= MSR_ID_HIGH_MIN && msr <= MSR_ID_HIGH_MAX) 
    {
        // update the bit in the high bitmap
        if (enable_exiting)
            bitmap.wrmsr_high[(msr - MSR_ID_HIGH_MIN) / 8] |= bit;
        else
            bitmap.wrmsr_high[(msr - MSR_ID_HIGH_MIN) / 8] &= ~bit;
    }
}
