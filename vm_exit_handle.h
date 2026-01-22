#pragma once
#include <ia32.hpp>
#include <ntddk.h>
#include "vcpu.h"

extern "C" bool vmx_exit_handle(guest_context* context);