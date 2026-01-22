#include "ept.h"
#include <intrin.h>
#include <ntddk.h>

#pragma warning(disable: 4201)

void prepare_ept(vcpu_ept_data& ept)
{
	// Zero out the EPT structures
	memset(&ept, 0, sizeof(vcpu_ept_data));	
	ept.num_used_free_pages = 0;

	for (size_t i = 0; i < ept_free_page_count; ++i)
		ept.free_page_pfns[i] = MmGetPhysicalAddress(&ept.free_pages[i]).QuadPart >> 12;

	ia32_vmx_ept_vpid_cap_register ept_vpid_cap;
	ept_vpid_cap.flags = __readmsr(IA32_VMX_EPT_VPID_CAP);
	auto mem_type = IA32_VMX_EPT_VPID_CAP_MEMORY_TYPE_WRITE_BACK(ept_vpid_cap.flags) ? 
		MEMORY_TYPE_WRITE_BACK : MEMORY_TYPE_UNCACHEABLE;

	auto& pml4e = ept.pml4[0];
	pml4e.flags = 0;
	pml4e.read_access = 1;
	pml4e.write_access = 1;
	pml4e.execute_access = 1;
	pml4e.accessed = 0;
	pml4e.user_mode_execute = 1;
	pml4e.page_frame_number = MmGetPhysicalAddress(&ept.pdpt).QuadPart >> 12;

	for (size_t i = 0; i < ept_pd_count; ++i) {
		// point each PDPTE to the corresponding PD
		auto& pdpte = ept.pdpt[i];
		pdpte.flags = 0;
		pdpte.read_access = 1;
		pdpte.write_access = 1;
		pdpte.execute_access = 1;
		pdpte.accessed = 0;
		pdpte.user_mode_execute = 1;
		pdpte.page_frame_number = MmGetPhysicalAddress(&ept.pds[i]).QuadPart >> 12;

		for (size_t j = 0; j < 512; ++j) {
			// identity-map every GPA to the corresponding HPA
			auto& pde = ept.pds_2mb[i][j];
			pde.flags = 0;
			pde.read_access = 1;
			pde.write_access = 1;
			pde.execute_access = 1;
			pde.ignore_pat = 0;
			pde.large_page = 1;
			pde.accessed = 0;
			pde.dirty = 0;
			pde.user_mode_execute = 1;
			pde.suppress_ve = 0;
			pde.page_frame_number = (i << 9) + j;
			pde.memory_type = mem_type;
		}
	}
}

// split a 2MB EPT PDE so that it points to an EPT PT
void split_ept_pde(vcpu_ept_data& ept, ept_pde_2mb* const pde_2mb) 
{
	// this PDE is already split
	if (!pde_2mb->large_page)
		return;

	// no available free pages
	if (ept.num_used_free_pages >= ept_free_page_count)
		return;

	// allocate a free page for the PT
	auto const pt_pfn = ept.free_page_pfns[ept.num_used_free_pages];
	auto const pt = reinterpret_cast<ept_pte*>(
		&ept.free_pages[ept.num_used_free_pages]);
	++ept.num_used_free_pages;

	for (size_t i = 0; i < 512; ++i) {
		auto& pte = pt[i];
		pte.flags = 0;

		// copy the parent PDE flags
		pte.read_access = pde_2mb->read_access;
		pte.write_access = pde_2mb->write_access;
		pte.execute_access = pde_2mb->execute_access;
		pte.memory_type = pde_2mb->memory_type;
		pte.ignore_pat = pde_2mb->ignore_pat;
		pte.accessed = pde_2mb->accessed;
		pte.dirty = pde_2mb->dirty;
		pte.user_mode_execute = pde_2mb->user_mode_execute;
		pte.verify_guest_paging = pde_2mb->verify_guest_paging;
		pte.paging_write_access = pde_2mb->paging_write_access;
		pte.supervisor_shadow_stack = pde_2mb->supervisor_shadow_stack;
		pte.suppress_ve = pde_2mb->suppress_ve;
		pte.page_frame_number = (pde_2mb->page_frame_number << 9) + i;
	}

	auto const pde = reinterpret_cast<ept_pde*>(pde_2mb);
	pde->flags = 0;
	pde->read_access = 1;
	pde->write_access = 1;
	pde->execute_access = 1;
	pde->user_mode_execute = 1;
	pde->page_frame_number = pt_pfn;
}


// get the corresponding EPT PTE for a given physical address
ept_pte* get_ept_pte(vcpu_ept_data& ept,
	uint64_t const physical_address, bool const force_split) 
{
	// represents a 4-level virtual address
	union pml4_virtual_address {
		void const* address;
		struct {
			uint64_t offset : 12;
			uint64_t pt_idx : 9;
			uint64_t pd_idx : 9;
			uint64_t pdpt_idx : 9;
			uint64_t pml4_idx : 9;
		};
	};
	pml4_virtual_address const addr = { reinterpret_cast<void*>(physical_address) };

	if (addr.pml4_idx != 0)
		return nullptr;

	if (addr.pdpt_idx >= ept_pd_count)
		return nullptr;

	auto& pde_2mb = ept.pds_2mb[addr.pdpt_idx][addr.pd_idx];

	if (pde_2mb.large_page) {
		if (!force_split)
			return nullptr;

		split_ept_pde(ept, &pde_2mb);

		// failed to split the PDE
		if (pde_2mb.large_page)
			return nullptr;
	}

	PHYSICAL_ADDRESS pt_physical_address;
	pt_physical_address.QuadPart = ept.pds[addr.pdpt_idx][addr.pd_idx].page_frame_number << 12;
	auto const pt = reinterpret_cast<ept_pte*>(MmGetVirtualForPhysical(pt_physical_address));

	return &pt[addr.pt_idx];
}
