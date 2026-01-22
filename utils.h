#pragma once
#include <ia32.hpp>
#include "vt.h"

// Get the base address of a segment given its selector and the GDTR
uint64_t segment_base(segment_descriptor_register_64 const& gdtr, segment_selector const selector);

// Get the base address of a segment given its selector (as uint16_t) and the GDTR
uint64_t segment_base(segment_descriptor_register_64 const& gdtr, uint16_t const selector);

// Get the access rights of a segment given its selector and the GDTR
vmx_segment_access_rights segment_access(segment_descriptor_register_64 const& gdtr, segment_selector const selector);

// Get the access rights of a segment given its selector (as uint16_t) and the GDTR
vmx_segment_access_rights segment_access(segment_descriptor_register_64 const& gdtr, uint16_t const selector);
