#pragma once
#include <ia32.hpp>
#include "ept_hook.h"

// number of PDs in the EPT paging structures
inline constexpr size_t ept_pd_count = 64;
inline constexpr size_t ept_free_page_count = 100;

struct vcpu_ept_data
{
    // EPT PML4
    alignas(0x1000) ept_pml4e pml4[512];

    // EPT PDPT - a single one covers 512GB of physical memory
    alignas(0x1000) ept_pdpte pdpt[512];
    static_assert(ept_pd_count <= 512, "Only 512 EPT PDs are supported!");

    // an array of EPT PDs - each PD covers 1GB
    union {
        alignas(0x1000) ept_pde     pds[ept_pd_count][512];
        alignas(0x1000) ept_pde_2mb pds_2mb[ept_pd_count][512];
    };

    // free pages that can be used to split PDEs or for other purposes
    alignas(0x1000) uint8_t free_pages[ept_free_page_count][0x1000];

    // an array of PFNs that point to each free page in the free page array
    uint64_t free_page_pfns[ept_free_page_count];

    // # of free pages that are currently in use
    size_t num_used_free_pages;
};


void prepare_ept(vcpu_ept_data& ept);
ept_pte* get_ept_pte(vcpu_ept_data& ept,
    uint64_t const physical_address, bool const force_split);