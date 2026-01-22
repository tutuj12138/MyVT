#pragma once
#include <ia32.hpp>
#include <ntddk.h>

extern "C" segment_selector asm_read_es();
extern "C" segment_selector asm_read_cs();
extern "C" segment_selector asm_read_ss();
extern "C" segment_selector asm_read_ds();
extern "C" segment_selector asm_read_fs();
extern "C" segment_selector asm_read_gs();
extern "C" segment_selector asm_read_tr();
extern "C" segment_selector asm_read_ldtr();

extern "C" void asm_write_ds(uint16_t selector);

extern "C" void asm_write_es(uint16_t selector);

extern "C" void asm_write_fs(uint16_t selector);

extern "C" void asm_write_gs(uint16_t selector);

extern "C" void asm_write_tr(uint16_t selector);

extern "C" void asm_write_ldtr(uint16_t selector);

extern "C" int asm_invd();

extern "C" void _sgdt(segment_descriptor_register_64* gdtr);

extern "C" void _lgdt(segment_descriptor_register_64* gdtr);