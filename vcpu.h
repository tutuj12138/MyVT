#pragma once
#include <ia32.hpp>
#include "vm_exit.h"
#include <ntddk.h>
#include "ept.h"
#pragma warning(disable: 4201)

struct alignas(16) guest_context {
    union {
        uint64_t gpr[16];

        // aliases for general-purpose registers
        struct {
            union {
                uint64_t rax;
                uint32_t eax;
                uint16_t ax;
                uint8_t  al;
            };
            union {
                uint64_t rcx;
                uint32_t ecx;
                uint16_t cx;
                uint8_t  cl;
            };
            union {
                uint64_t rdx;
                uint32_t edx;
                uint16_t dx;
                uint8_t  dl;
            };
            union {
                uint64_t rbx;
                uint32_t ebx;
                uint16_t bx;
                uint8_t  bl;
            };

            // this is where RSP would be if it wasn't saved in the vmcs
            uint64_t _padding;

            union {
                uint64_t rbp;
                uint32_t ebp;
                uint16_t bp;
                uint8_t  bpl;
            };
            union {
                uint64_t rsi;
                uint32_t esi;
                uint16_t si;
                uint8_t  sil;
            };
            union {
                uint64_t rdi;
                uint32_t edi;
                uint16_t di;
                uint8_t  dil;
            };
            union {
                uint64_t r8;
                uint32_t r8d;
                uint16_t r8w;
                uint8_t  r8b;
            };
            union {
                uint64_t r9;
                uint32_t r9d;
                uint16_t r9w;
                uint8_t  r9b;
            };
            union {
                uint64_t r10;
                uint32_t r10d;
                uint16_t r10w;
                uint8_t  r10b;
            };
            union {
                uint64_t r11;
                uint32_t r11d;
                uint16_t r11w;
                uint8_t  r11b;
            };
            union {
                uint64_t r12;
                uint32_t r12d;
                uint16_t r12w;
                uint8_t  r12b;
            };
            union {
                uint64_t r13;
                uint32_t r13d;
                uint16_t r13w;
                uint8_t  r13b;
            };
            union {
                uint64_t r14;
                uint32_t r14d;
                uint16_t r14w;
                uint8_t  r14b;
            };
            union {
                uint64_t r15;
                uint32_t r15d;
                uint16_t r15w;
                uint8_t  r15b;
            };
        };
    };

    // control registers
    uint64_t cr2;
    uint64_t cr8;

    // debug registers
    uint64_t dr0;
    uint64_t dr1;
    uint64_t dr2;
    uint64_t dr3;
    uint64_t dr6;

    // SSE registers
    M128A xmm0;
    M128A xmm1;
    M128A xmm2;
    M128A xmm3;
    M128A xmm4;
    M128A xmm5;
    M128A xmm6;
    M128A xmm7;
    M128A xmm8;
    M128A xmm9;
    M128A xmm10;
    M128A xmm11;
    M128A xmm12;
    M128A xmm13;
    M128A xmm14;
    M128A xmm15;
};
// remember to update this value in vm-exit.asm
static_assert(sizeof(guest_context) == 0x1C0);


inline constexpr size_t host_stack_size = 0x6000;
struct vcpu
{
	struct 
	{
		bool is_vmon;
		bool is_virtualized;
		bool is_treminaled;
        uint32_t processor_number;
        guest_context* context;
	}info;
	// 4 KiB vmxon region
	alignas(0x1000) vmxon vmxon;

	// 4 KiB vmcs region
	alignas(0x1000) vmcs vmcs;

	// 4 KiB msr bitmap
	alignas(0x1000) vmx_msr_bitmap msr_bitmap;

	// host stack used for handling vm-exits
	alignas(0x1000) uint8_t host_stack[host_stack_size];

    // EPT paging structures
    alignas(0x1000) vcpu_ept_data ept;
};


bool launch_vm(vcpu* cpu);
bool unlaunch_vm(vcpu* cpu);