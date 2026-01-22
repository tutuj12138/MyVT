#pragma once
#include <ia32.hpp>
#include "vcpu.h"

enum e_vmcall_code : uint64_t
{
    vmcall_test = 0,
    vmcall_ept_hook,
    vmcall_ept_unhook,
    vmcall_unload
}; 

const uint64_t key = 0x121381;

union u_vmcall_code {
    struct
    {
        e_vmcall_code code : 0x10;
        uint64_t key : 0x30;
    };

    uint64_t flags;
};
struct vmcall_args {
    u_vmcall_code code;
    // rcx, rdx, r8, r9, r10, r11
    uint64_t args[6];
};

extern "C" uint64_t vmx_vmcall(vmcall_args& args);

// bool 控制是否跳过指令
bool vmcall_handle(vcpu* cpu);